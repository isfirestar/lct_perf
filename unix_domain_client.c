#include "args.h"

#include "statistic.h"

#include "lct_thread.h"

struct iperf_unix_domain_client_item
{
    lct_unix_domain_oh_t oh;
    lct_os_tcb_pt tcb;
};

lct_declare_local_variable(struct {
    struct iperf_unix_domain_client_item *items;
    int count_of_ohc;
    lct_mem_region_t send_block;
    const struct startup_parameters *args;
    lct_os_tcb_pt tcb;
}) __iperf_unix_domain_client = {
    .items = lct_nullptr,
    .count_of_ohc = 0,
    .send_block = lct_mem_region_zero_initializer,
    .args = lct_nullptr,
    .tcb = lct_nullptr,
};

lct_declare_local_function(void) iperf_on_unx_domain_client_receive_data(lct_unix_domain_oh_t oh, const lct_constant_mem_region_pt datablock)
{
    int sent;
    lct_error_t e = lct_init_noerror;

    e = lct_unix_domain_send(oh, (const lct_constant_mem_region_pt)&__iperf_unix_domain_client.send_block, &sent);
    if (!lct_ok(e)) {
        iperf_print_info("e=%d:%d sent:%lu", e.lct_user_error, e.lct_sys_error, sent);
    }
    statistic_increase_transfer(datablock->len, sent, 1, 1);
}

lct_declare_local_function(void) iperf_on_unix_domain_client_closed(lct_unix_domain_oh_t oh, lct_error_t e)
{
    iperf_print_info("oh:%ld has been closed", oh);
}

lct_declare_local_function(void) iperf_on_unix_domain_client_connected(lct_unix_domain_oh_t oh, lct_error_t socketerr)
{
    int sent;
    lct_error_t e = lct_init_noerror;

    e = lct_unix_domain_send(oh, (const lct_constant_mem_region_pt)&__iperf_unix_domain_client.send_block, &sent);
    if (!lct_ok(e)) {
        iperf_print_info("e=%d:%d sent:%lu", e.lct_user_error, e.lct_sys_error, sent);
    }
    statistic_increase_transfer(0, sent, 0, 1);
}

static void *__iperf_unix_domain_client_sync(lct_os_tcb_pt tcb)
{
    lct_unix_domain_oh_t oh;
    unsigned char recv_buffer[lct_unix_domain_limit_single_packet_size];
    lct_mem_region_t recv_block = lct_mem_region_initializer(recv_buffer, sizeof(recv_buffer));
    lct_error_t e = lct_init_noerror;
    struct iperf_unix_domain_client_item *item;

    item = (struct iperf_unix_domain_client_item *)lct_os_thread_getpar(tcb);
    oh = item->oh;
    int sent;

    while (1) {
        lct_unix_domain_send(oh, (const lct_constant_mem_region_pt)&__iperf_unix_domain_client.send_block, &sent);
        statistic_increase_transfer(0, sent, 0, 1);

        e = lct_unix_domain_recv(oh, &recv_block);
        if (lct_ok(e)) {
            statistic_increase_transfer(recv_block.len, 0, 1, 0);
        } else {
            break;
        }
    }

    lct_os_thread_exit(lct_nullptr);
    return lct_nullptr;
}

lct_error_t iperf_startup_unix_domain_client(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;
    int i;
    lct_unix_domain_ucr_t ucr = lct_unix_domain_ucr_initializer(iperf_on_unx_domain_client_receive_data,
                                                                iperf_on_unix_domain_client_closed,
                                                                iperf_on_unix_domain_client_connected,
                                                                lct_nullptr);
    int mode;

    if (args->number <= 0) {
        return lct_set_error(lct_err_illegal_parameter, 0, &e);
    }

    __iperf_unix_domain_client.items = (struct iperf_unix_domain_client_item *)iperf_crt_safe_malloc(sizeof(struct iperf_unix_domain_client_item) * args->number);
    if (!__iperf_unix_domain_client.items) {
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }

    if (!lct_mem_region_allocate(args->length, &__iperf_unix_domain_client.send_block)) {
        lct_crt_safe_free(__iperf_unix_domain_client.items);
        __iperf_unix_domain_client.items = lct_nullptr;
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }
    __iperf_unix_domain_client.args = args;
    __iperf_unix_domain_client.count_of_ohc = args->number;


    if (args->async_mode) {
        mode = lct_inet_mode_sched;
        if (args->protocol == 'x') {
            mode |= lct_unix_domain_mode_seq_packet;
        }

        for (i = 0; i < args->number; i++) {
            e = lct_unix_domain_create(args->chost, &ucr, lct_nullptr, mode, &__iperf_unix_domain_client.items[i].oh);
            if (!lct_ok(e)) {
                break;
            }

            e = lct_unix_domain_async_connect(__iperf_unix_domain_client.items[i].oh, args->shost);
            if (!lct_ok(e)) {
                if (!lct_is_user_err(e, lct_err_io_pending)) {
                    iperf_print_error("Failed to connect to remote:%s, error:%d %d", args->shost, lct_user_err(e), lct_sys_err(e));
                    break;
                }
            }

        //     lct_unix_domain_send(__iperf_unix_domain_client.items[i].oh, (const lct_constant_mem_region_pt)&__iperf_unix_domain_client.send_block);
        //  statistic_increase_transfer(0, __iperf_unix_domain_client.args->length, 0, 1);
        }
    } else {
        mode = lct_inet_mode_sync;
        if (args->protocol == 'x') {
            mode |= lct_unix_domain_mode_seq_packet;
        }

        for (i = 0; i < args->number; i++) {
            e = lct_unix_domain_create(args->chost, lct_nullptr, lct_nullptr, mode, &__iperf_unix_domain_client.items[i].oh);
            if (!lct_ok(e)) {
                break;
            }

            e = lct_unix_domain_connect(__iperf_unix_domain_client.items[i].oh, args->shost);
            if (!lct_ok(e)) {
                iperf_print_error("Failed to connect to remote:%s, error:%d %d", args->shost, lct_user_err(e), lct_sys_err(e));
                break;
            }

            e = lct_os_thread_create_default(__iperf_unix_domain_client_sync, (lct_os_thread_user_par_t)&__iperf_unix_domain_client.items[i], &__iperf_unix_domain_client.tcb);
            if (!lct_ok(e)) {
                break;
            }
        }
    }

    while (!get_global_exit() && lct_ok(e)) {
        lct_os_utils_safe_sleep(1);
    }

    for (i = 0; i < args->number; i++) {
        lct_os_thread_join(__iperf_unix_domain_client.items[i].tcb, lct_nullptr);
    }

    lct_crt_safe_free(__iperf_unix_domain_client.items);
    lct_mem_region_deallocate(&__iperf_unix_domain_client.send_block);
    return e;
}
