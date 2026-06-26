#include "args.h"

#include "statistic.h"

#include "lct_thread.h"

struct __iperf_tcp_client_in_server {
    lct_inet_tcp_oh_t oh;
    lct_dequeue_entry_t entry;
    lct_inet_endpoint_t remote;
    lct_os_tcb_pt tcb;
};
typedef struct __iperf_tcp_client_in_server iperf_tcp_client_in_server_t, *iperf_tcp_client_in_server_pt;

lct_declare_local_variable(struct {
    lct_inet_tcp_oh_t oh;
    lct_dqueue_container_t container_of_clients;
    lct_os_mutex_t mutex;
    lct_mem_region_t send_block;
    const struct startup_parameters *args;
}) __iperf_tcp_server = {
    .oh = lct_object_unknown_handle,
    .container_of_clients = lct_cont_dqueue_container_initializer,
    .send_block = lct_mem_region_zero_initializer,
    .args = lct_nullptr,
};

static void *__iperf_tcp_client_on_tcp_server_sync(lct_os_tcb_pt tcb)
{
    lct_inet_tcp_oh_t oh;
    unsigned char recv_buffer[lct_inet_tcp_limit_single_packet_size];
    lct_mem_region_t recv_block = lct_mem_region_static_buffer_initializer(recv_buffer);
    lct_error_t e = lct_init_noerror;
    int sent;

    oh = (lct_inet_tcp_oh_t)lct_os_thread_getpar(tcb);

    while (1) {
        e = lct_inet_tcp_recv(oh, &recv_block);
        if (!lct_ok(e)) {
            iperf_print_error("Failed on recv,error:%d %d", lct_user_err(e), lct_sys_err(e));
            break;
        }
        statistic_increase_transfer(recv_block.len, 0, 1, 0);

        e = lct_inet_tcp_send(oh, (const lct_constant_mem_region_pt)&__iperf_tcp_server.send_block, &sent);
        if (!lct_ok(e)) {
            iperf_print_error("Failed on send,error%d %d",lct_user_err(e), lct_sys_err(e));
            break;
        }
        statistic_increase_transfer(0, sent, 0, 1);
    }

    lct_os_thread_exit(lct_nullptr);
    return lct_nullptr;
}

lct_declare_local_function(void) iperf_on_tcp_server_receive_data(lct_inet_tcp_oh_t oh, const lct_constant_mem_region_pt datablock)
{
    lct_error_t e;
    int sent;

    e = lct_inet_tcp_send(oh, (const lct_constant_mem_region_pt)&__iperf_tcp_server.send_block, &sent);
    if (!lct_ok(e)) {
        iperf_print_error("Failed on recv,error:%d %d", lct_user_err(e), lct_sys_err(e));
        return;
    }
    statistic_increase_transfer(datablock->len, sent, 1, 1);
}

lct_declare_local_function(void) iperf_on_tcp_server_closed(lct_inet_tcp_oh_t oh, lct_error_t e)
{
    iperf_print_info("oh:%ld has been closed", oh);
}

lct_declare_local_function(iperf_tcp_client_in_server_pt) iperf_on_tcp_server_sync_accepted(lct_inet_tcp_oh_t oh, lct_inet_tcp_oh_t ohc);
lct_declare_local_function(void) iperf_on_tcp_server_accepted(lct_inet_tcp_oh_t oh, lct_inet_tcp_oh_t ohc)
{
    iperf_on_tcp_server_sync_accepted(oh, ohc);
}

lct_declare_local_function(iperf_tcp_client_in_server_pt) iperf_on_tcp_server_sync_accepted(lct_inet_tcp_oh_t oh, lct_inet_tcp_oh_t ohc)
{
    iperf_tcp_client_in_server_pt client_in_server;

    client_in_server = iperf_crt_safe_malloc(sizeof(*client_in_server));
    if (!client_in_server) {
        lct_inet_tcp_destroy(ohc);
        return lct_nullptr;
    }

    lct_cont_dqueue_entry_init(&client_in_server->entry);
    client_in_server->oh = ohc;
    lct_inet_tcp_get_addr(client_in_server->oh, lct_nullptr, &client_in_server->remote);

    lct_os_mutex_lock(&__iperf_tcp_server.mutex);
    lct_cont_dqueue_push_back(&__iperf_tcp_server.container_of_clients, &client_in_server->entry);
    lct_os_mutex_unlock(&__iperf_tcp_server.mutex);

    iperf_print_info("oh:%ld accept remote connect from:%s:%u, oh:%ld", oh, client_in_server->remote.ip, client_in_server->remote.port ,client_in_server->oh);
    return client_in_server;
}

lct_error_t iperf_startup_tcp_server(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;
    lct_inet_lpa_t lpa = lct_inet_lpa_def_initializer;
    lct_inet_tcp_ucr_t ucr = lct_inet_tcp_ucr_initializer(iperf_on_tcp_server_receive_data, iperf_on_tcp_server_closed, lct_nullptr, iperf_on_tcp_server_accepted);
    lct_inet_tcp_oh_t ohc;
    iperf_tcp_client_in_server_pt client_in_server;
    lct_dequeue_entry_pt entry;

    (void)lct_os_mutex_init(&__iperf_tcp_server.mutex, lct_os_thread_mutex_default);
    __iperf_tcp_server.args = args;

    if (!lct_mem_region_allocate(args->length, &__iperf_tcp_server.send_block)) {
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }

    do {
        if (args->async_mode) {
            e = lct_inet_tcp_create(args->shost, &ucr, &lpa, lct_inet_mode_sched, &__iperf_tcp_server.oh);
            if (!lct_ok(e)) {
                return e;
            }

            e = lct_inet_tcp_listen(__iperf_tcp_server.oh, lct_inet_tcp_max_conn);
            if (!lct_ok(e)) {
                break;
            }

        } else {
            e = lct_inet_tcp_create(args->shost, lct_nullptr, &lpa, lct_inet_mode_sync, &__iperf_tcp_server.oh);
            if (!lct_ok(e)) {
                return e;
            }

            e = lct_inet_tcp_listen(__iperf_tcp_server.oh, lct_inet_tcp_max_conn);
            if (!lct_ok(e)) {
                break;
            }

            while (1) {
                e = lct_inet_tcp_accept(__iperf_tcp_server.oh, &ohc);
                if (lct_ok(e)) {
                    client_in_server = iperf_on_tcp_server_sync_accepted(__iperf_tcp_server.oh, ohc);
                    if (!client_in_server) {
                        break;
                    }

                    e = lct_os_thread_create_default(__iperf_tcp_client_on_tcp_server_sync, (lct_os_thread_user_par_t)ohc, &client_in_server->tcb);
                    if (!lct_ok(e)) {
                        break;
                    }
                } else {
                    break;
                }
            }
        }
    } while(0);

    while (!get_global_exit() && lct_ok(e)) {
        lct_os_utils_safe_sleep(5);
    }

    lct_os_mutex_lock(&__iperf_tcp_server.mutex);
    while (lct_nullptr != (entry = lct_cont_dqueue_front_entry_or_null(&__iperf_tcp_server.container_of_clients))) {
        client_in_server = lct_container_of(entry, iperf_tcp_client_in_server_t, entry);
        lct_os_thread_join(client_in_server->tcb, lct_nullptr);
        lct_crt_safe_free(client_in_server);
        lct_cont_dqueue_pop_front(&__iperf_tcp_server.container_of_clients);
    }
    lct_os_mutex_unlock(&__iperf_tcp_server.mutex);

    lct_mem_region_deallocate(&__iperf_tcp_server.send_block);
    return e;
}
