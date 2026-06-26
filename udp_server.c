#include "args.h"

#include "statistic.h"

#include "lct_thread.h"

struct __iperf_udp_client_in_server {
    lct_inet_udp_oh_t oh;
    lct_inet_endpoint_t remote;
    lct_os_tcb_pt tcb;
};
typedef struct __iperf_udp_client_in_server iperf_udp_client_in_server_t, *iperf_udp_client_in_server_pt;

lct_declare_local_variable(struct {
    lct_inet_udp_oh_t oh;
    lct_mem_region_t send_block;
    const struct startup_parameters *args;
}) __iperf_udp_server = {
    .oh = lct_object_unknown_handle,
    .send_block = lct_mem_region_zero_initializer,
    .args = lct_nullptr,
};

lct_declare_local_function(void) iperf_on_udp_server_receive_data(lct_inet_udp_oh_t oh, const lct_constant_mem_region_pt datablock, const lct_inet_endpoint_pt remote)
{
    lct_error_t e;
    int sent;

    e = lct_inet_udp_send(oh, (const lct_constant_mem_region_pt)&__iperf_udp_server.send_block, remote, &sent);
    if (!lct_ok(e)) {
        iperf_print_error("Failed on send,error:%d %d", lct_user_err(e), lct_sys_err(e));
        return;
    }
    statistic_increase_transfer(datablock->len, sent, 1, 1);
}

lct_declare_local_function(void) iperf_on_udp_server_closed(lct_inet_udp_oh_t oh, lct_error_t e)
{
    iperf_print_info("oh:%ld has been closed", oh);
}

lct_error_t iperf_startup_udp_server(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;
    lct_inet_udp_ucr_t ucr = lct_inet_udp_ucr_initializer(iperf_on_udp_server_receive_data, iperf_on_udp_server_closed);
    lct_inet_endpoint_t remote;
    unsigned char recv_buffer[lct_inet_udp_limit_normal_packet_size];
    lct_mem_region_t recv_block = lct_mem_region_static_buffer_initializer(recv_buffer);
    int sent;

    __iperf_udp_server.args = args;

    if (!lct_mem_region_allocate(args->length, &__iperf_udp_server.send_block)) {
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }

    do {
        if (args->async_mode) {
            e = lct_inet_udp_create(args->shost, &ucr, lct_inet_mode_sched, &__iperf_udp_server.oh);
            if (!lct_ok(e)) {
                return e;
            }

        } else {
            e = lct_inet_udp_create(args->shost, lct_nullptr, lct_inet_mode_sync, &__iperf_udp_server.oh);
            if (!lct_ok(e)) {
                return e;
            }

            while (1) {
                e = lct_inet_udp_recv(__iperf_udp_server.oh, &recv_block, &remote);
                if (!lct_ok(e)) {
                    break;
                }

                e = lct_inet_udp_send(__iperf_udp_server.oh, (const lct_constant_mem_region_pt)&__iperf_udp_server.send_block, &remote, &sent);
                if (!lct_ok(e)) {
                    break;
                }
                statistic_increase_transfer(recv_block.len, sent, 1, 1);
            }
        }
    } while(0);

    while (!get_global_exit() && lct_ok(e)) {
        lct_os_utils_safe_sleep(5);
    }

    lct_mem_region_deallocate(&__iperf_udp_server.send_block);
    return e;
}
