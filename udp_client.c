#include "args.h"

#include "statistic.h"

#include "lct_thread.h"
#include "lct_dqueue.h"

struct iperf_udp_client_item
{
    lct_inet_udp_oh_t oh;
    lct_os_tcb_pt tcb;
};

lct_declare_local_variable(struct {
    struct iperf_udp_client_item *items;
    int count_of_ohc;
    lct_mem_region_t send_block;
    const struct startup_parameters *args;

}) __iperf_udp_client = {
    .items = lct_nullptr,
    .count_of_ohc = 0,
    .send_block = lct_mem_region_zero_initializer,
    .args = lct_nullptr,
};

lct_declare_local_function(void) iperf_on_client_receive_data(lct_inet_udp_oh_t oh, const lct_constant_mem_region_pt datablock, const lct_inet_endpoint_pt remote)
{
    lct_error_t e;
    int sent;

    e = lct_inet_udp_send(oh, (const lct_constant_mem_region_pt)&__iperf_udp_client.send_block, remote, &sent);
    if (!lct_ok(e)) {
        iperf_print_error("Failed on send,error:%d %d", lct_user_err(e), lct_sys_err(e));
        return;
    }
    statistic_increase_transfer(datablock->len, sent, 1, 1);
}

lct_declare_local_function(void) iperf_on_client_closed(lct_inet_udp_oh_t oh, lct_error_t e)
{
    iperf_print_info("oh:%d has been closed.", oh);
}

static void *__iperf_udp_client_sync(lct_os_tcb_pt tcb)
{
    lct_inet_udp_oh_t oh;
    unsigned char recv_buffer[lct_inet_udp_limit_normal_packet_size];
    lct_mem_region_t recv_block = lct_mem_region_static_buffer_initializer(recv_buffer);
    lct_error_t e = lct_init_noerror;
    struct iperf_udp_client_item *item;
    lct_inet_endpoint_t eps;
    int sent;

    item = (struct iperf_udp_client_item *)lct_os_thread_getpar(tcb);
    oh = item->oh;

    e = lct_inet_endpoint_parse(__iperf_udp_client.args->shost, lct_little_endian, &eps);
    if (!lct_ok(e)) {
        return lct_nullptr;
    }

    while (1) {
        e = lct_inet_udp_send(oh, (const lct_constant_mem_region_pt)&__iperf_udp_client.send_block, &eps, &sent);
        if (!lct_ok(e)) {
            iperf_print_error("Failed on send,error:%d %d", lct_user_err(e), lct_sys_err(e));
            break;
        }
        statistic_increase_transfer(0, sent, 0, 1);

        e = lct_inet_udp_recv(oh, &recv_block, lct_nullptr);
        if (!lct_ok(e)) {
           iperf_print_error("Failed on recv,error:%d %d", lct_user_err(e), lct_sys_err(e));
           break;
        }
        statistic_increase_transfer(recv_block.len, 0, 1, 0);
    }

    lct_os_thread_exit(lct_nullptr);
    return lct_nullptr;
}

lct_error_t iperf_startup_udp_client(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;
    int i;
    lct_inet_udp_ucr_t ucr = lct_inet_udp_ucr_initializer(iperf_on_client_receive_data, iperf_on_client_closed);
    lct_inet_endpoint_t eps;
    char chost[108];
    int sent;

    if (args->number <= 0) {
        return lct_set_error(lct_err_illegal_parameter, 0, &e);
    }

    __iperf_udp_client.items = (struct iperf_udp_client_item *)iperf_crt_safe_malloc(sizeof(*__iperf_udp_client.items) * args->number);
    if (!__iperf_udp_client.items) {
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }
    memset(__iperf_udp_client.items, 0, sizeof(*__iperf_udp_client.items) * args->number);

    if (!lct_mem_region_allocate(args->length, &__iperf_udp_client.send_block)) {
        lct_crt_safe_free(__iperf_udp_client.items);
        __iperf_udp_client.items = lct_nullptr;
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }

    __iperf_udp_client.args = args;
    __iperf_udp_client.count_of_ohc = args->number;

    if (0 == args->chost[0]) {
        lct_misc_safe_strcpy(chost, "0.0.0.0:0", sizeof(chost));
    }

    for (i = 0; i < args->number; i++) {
        if (args->async_mode) {
            e = lct_inet_udp_create(chost, &ucr, lct_inet_mode_sched, &__iperf_udp_client.items[i].oh);
            if (!lct_ok(e)) {
                break;
            }

            e = lct_inet_endpoint_parse(args->shost, lct_little_endian, &eps);
            if (!lct_ok(e)) {
                break;
            }

            e = lct_inet_udp_send(__iperf_udp_client.items[i].oh, (const lct_constant_mem_region_pt)&__iperf_udp_client.send_block, &eps, &sent);
            if (!lct_ok(e)) {
                break;
            }
            statistic_increase_transfer(0, sent, 0, 1);
        } else {
            e = lct_inet_udp_create(chost, lct_nullptr, lct_inet_mode_sync, &__iperf_udp_client.items[i].oh);
            if (!lct_ok(e)) {
                break;
            }

            e = lct_os_thread_create_default(__iperf_udp_client_sync, (lct_os_thread_user_par_t)&__iperf_udp_client.items[i], &__iperf_udp_client.items[i].tcb);
            if (!lct_ok(e)) {
                break;
            }
        }
    }

    while (!get_global_exit() && lct_ok(e)) {
        lct_os_utils_safe_sleep(1);
    }

    for (i = 0; i < args->number; i++) {
        lct_os_thread_join(__iperf_udp_client.items[i].tcb, lct_nullptr);
    }

    lct_crt_safe_free(__iperf_udp_client.items);
    lct_mem_region_deallocate(&__iperf_udp_client.send_block);
    return e;
}
