#include "args.h"

#include "statistic.h"

#include "lct_thread.h"

struct __iperf_unix_domain_client_in_server {
    lct_unix_domain_oh_t oh;
    lct_dequeue_entry_t entry;
    lct_os_tcb_pt tcb;
    char remote[108];
};
typedef struct __iperf_unix_domain_client_in_server iperf_unix_domain_client_in_server_t, *iperf_unix_domain_client_in_server_pt;

lct_declare_local_variable(struct {
    lct_unix_domain_oh_t oh;
    lct_dqueue_container_t container_of_clients;
    lct_os_mutex_t mutex;
    unsigned char *packet;
    lct_mem_region_t send_block;
    const struct startup_parameters *args;
}) __iperf_unix_domain_server = {
    .oh = lct_object_unknown_handle,
    .container_of_clients = lct_cont_dqueue_container_initializer,
    .packet = lct_nullptr,
    .send_block = lct_mem_region_zero_initializer,
    .args = lct_nullptr,
};

lct_declare_local_function(void) iperf_on_unix_domain_server_receive_data(lct_unix_domain_oh_t oh, const lct_constant_mem_region_pt datablock)
{
    int sent;
    lct_error_t e = lct_init_noerror;

    e  = lct_unix_domain_send(oh, (const lct_constant_mem_region_pt)&__iperf_unix_domain_server.send_block, &sent);
    if (!lct_ok(e)) {
        iperf_print_info("e=%d:%d sent:%lu", e.lct_user_error, e.lct_sys_error, sent);
    }

    statistic_increase_transfer(datablock->len, sent, 1, 1);
}

lct_declare_local_function(void) iperf_on_unix_domain_server_closed(lct_unix_domain_oh_t oh, lct_error_t e)
{
    iperf_print_info("oh:%ld has been closed", oh);
}

static void *__iperf_unix_domain_client_on_server_sync(lct_os_tcb_pt tcb)
{
    lct_unix_domain_oh_t oh;
    unsigned char recv_buffer[lct_unix_domain_limit_single_packet_size];
    lct_mem_region_t recv_block = lct_mem_region_initializer(recv_buffer, sizeof(recv_buffer));
    lct_error_t e = lct_init_noerror;
    int sent;

    oh = (lct_unix_domain_oh_t)lct_os_thread_getpar(tcb);

    while (1) {
        e = lct_unix_domain_recv(oh, &recv_block);
        if (!lct_ok(e)) {
            if (!lct_is_user_err(e, lct_err_truncated)) {
                break;
            }
        }

        e = lct_unix_domain_send(oh, (const lct_constant_mem_region_pt)&__iperf_unix_domain_server.send_block, &sent);
        if (!lct_ok(e)) {
            iperf_print_info("e=%d:%d sent:%lu", e.lct_user_error, e.lct_sys_error, sent);
            break;
        }

        statistic_increase_transfer(recv_block.len, sent, 1, 1);
    }

    lct_os_thread_exit(lct_nullptr);
    return lct_nullptr;
}

lct_declare_local_function(iperf_unix_domain_client_in_server_pt) iperf_on_server_sync_accepted(lct_unix_domain_oh_t oh, lct_unix_domain_oh_t ohc)
{
    iperf_unix_domain_client_in_server_pt client_in_server;

    client_in_server = iperf_crt_safe_malloc(sizeof(*client_in_server));
    if (!client_in_server) {
        lct_unix_domain_destroy(ohc);
        return lct_nullptr;
    }

    lct_cont_dqueue_entry_init(&client_in_server->entry);
    client_in_server->oh = ohc;
    lct_unix_domain_get_addr(client_in_server->oh, lct_nullptr, 0, client_in_server->remote, sizeof(client_in_server->remote));

    lct_os_mutex_lock(&__iperf_unix_domain_server.mutex);
    lct_cont_dqueue_push_back(&__iperf_unix_domain_server.container_of_clients, &client_in_server->entry);
    lct_os_mutex_unlock(&__iperf_unix_domain_server.mutex);

    iperf_print_info("oh:%ld accept remote connect from:[%s], oh:%ld", oh, client_in_server->remote ,client_in_server->oh);
    return client_in_server;
}

lct_declare_local_function(void) iperf_on_unix_server_accepted(lct_unix_domain_oh_t oh, lct_unix_domain_oh_t ohc)
{
    iperf_on_server_sync_accepted(oh, ohc);
}

lct_error_t iperf_startup_unix_domain_server(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;
    lct_unix_domain_ucr_t ucr = lct_unix_domain_ucr_initializer(iperf_on_unix_domain_server_receive_data,
                                                                iperf_on_unix_domain_server_closed,
                                                                lct_nullptr,
                                                                iperf_on_unix_server_accepted);
    lct_unix_domain_oh_t ohc;
    iperf_unix_domain_client_in_server_pt client_in_server;
    lct_dequeue_entry_pt entry;
    int mode;

    (void)lct_os_mutex_init(&__iperf_unix_domain_server.mutex, lct_os_thread_mutex_default);
    __iperf_unix_domain_server.args = args;

    __iperf_unix_domain_server.packet = (unsigned char *)iperf_crt_safe_malloc(args->length);
    if (!__iperf_unix_domain_server.packet) {
        return lct_set_error(lct_err_insufficient_memory, 0, &e);
    }
    lct_mem_region_init(__iperf_unix_domain_server.packet, args->length, args->length, &__iperf_unix_domain_server.send_block);

    do {
        if (args->async_mode) {
            mode = lct_inet_mode_sched;
            if (args->protocol == 'x') {
                mode |= lct_unix_domain_mode_seq_packet;
            }

            e = lct_unix_domain_create(args->shost, &ucr, lct_nullptr, mode, &__iperf_unix_domain_server.oh);
            if (!lct_ok(e)) {
                return e;
            }

            e = lct_unix_domain_listen(__iperf_unix_domain_server.oh, 127);
            if (!lct_ok(e)) {
                break;
            }

        } else {
            mode = lct_inet_mode_sync;
            if (args->protocol == 'x') {
                mode |= lct_unix_domain_mode_seq_packet;
            }

            e = lct_unix_domain_create(args->shost, lct_nullptr, lct_nullptr, mode, &__iperf_unix_domain_server.oh);
            if (!lct_ok(e)) {
                return e;
            }

            e = lct_unix_domain_listen(__iperf_unix_domain_server.oh, 127);
            if (!lct_ok(e)) {
                break;
            }

            while (1) {
                e = lct_unix_domain_accept(__iperf_unix_domain_server.oh, &ohc);
                if (lct_ok(e)) {
                    client_in_server = iperf_on_server_sync_accepted(__iperf_unix_domain_server.oh, ohc);
                    if (!client_in_server) {
                        break;
                    }

                    e = lct_os_thread_create_default(__iperf_unix_domain_client_on_server_sync, (lct_os_thread_user_par_t)ohc, &client_in_server->tcb);
                    if (!lct_ok(e)) {
                        break;
                    }
                }
            }
        }
    } while(0);

    while (!get_global_exit() && lct_ok(e)) {
        lct_os_utils_safe_sleep(5);
    }

    lct_os_mutex_lock(&__iperf_unix_domain_server.mutex);
    while (lct_nullptr != (entry = lct_cont_dqueue_front_entry_or_null(&__iperf_unix_domain_server.container_of_clients))) {
        client_in_server = lct_container_of(entry, iperf_unix_domain_client_in_server_t, entry);
        lct_os_thread_join(client_in_server->tcb, lct_nullptr);
        lct_crt_safe_free(client_in_server);
        lct_cont_dqueue_pop_front(&__iperf_unix_domain_server.container_of_clients);
    }
    lct_os_mutex_unlock(&__iperf_unix_domain_server.mutex);

    lct_crt_safe_free(__iperf_unix_domain_server.packet);

    return e;
}
