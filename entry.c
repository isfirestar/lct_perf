#include "args.h"

#include "lct_threadpool.h"
#include "lct_os_utils.h"

#include "statistic.h"

#include <signal.h>

extern lct_error_t iperf_startup_tcp_client(const struct startup_parameters *args);
extern lct_error_t iperf_startup_tcp_server(const struct startup_parameters *args);

extern lct_error_t iperf_startup_unix_domain_client(const struct startup_parameters *args);
extern lct_error_t iperf_startup_unix_domain_server(const struct startup_parameters *args);

extern lct_error_t iperf_startup_udp_client(const struct startup_parameters *args);
extern lct_error_t iperf_startup_udp_server(const struct startup_parameters *args);

lct_declare_local_function(lct_error_t) iperf_startup_tcp(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;

    e = lct_inet_tcp_init(args->async_mode ? lct_os_utils_getnprocs() : 0, 1);
    if (!lct_ok(e)) {
        return e;
    }

    e = (args->type == 'c') ? iperf_startup_tcp_client(args) : iperf_startup_tcp_server(args);
    return e;
}

lct_declare_local_function(lct_error_t) iperf_startup_udp(const struct startup_parameters *args)
{
    lct_error_t e = lct_init_noerror;

    e = lct_inet_udp_init(4,1);
    if (!lct_ok(e)) {
        return e;
    }

    e = (args->type == 'c') ? iperf_startup_udp_client(args) : iperf_startup_udp_server(args);
    return e;
}

lct_declare_local_function(lct_error_t) iperf_startup_unix_domain(const struct startup_parameters *args, lct_object_handle_t tpoh)
{
    lct_error_t e = lct_init_noerror;

    (void)tpoh;
    e = lct_unix_domain_init(args->async_mode ? lct_os_utils_getnprocs() : 0, 1);
    if (!lct_ok(e)) {
        return e;
    }

    e = (args->type == 'c') ? iperf_startup_unix_domain_client(args) : iperf_startup_unix_domain_server(args);
    return e;
}

void sigint_handler(int signo)
{
    if (signo == SIGINT) {
        if (get_global_exit() == 0) {
            set_global_exit(1);
        } else {
            exit(1);
        }
    }
}

int regist_sys_exit()
{
    struct sigaction sa;

    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        return 1;
    }

    return 0;
}

int main(int argc, char *argv[])
{
    lct_object_handle_t tpoh;
    lct_error_t e = lct_init_noerror;
    struct startup_parameters *args;
    lct_inet_endpoint_t ep;

    tpoh = lct_object_unknown_handle;

    if (0 != regist_sys_exit()) {
        return 1;
    }

    e = check_startup_args(argc, argv);
    if (!lct_ok(e)) {
        return 1;
    }

    args = fetch_startup_args();

    // multiple client can not specify local port
    if (args->type == 'c' && args->number > 1 && args->protocol != 's' && args->protocol != 'x') {
        e = lct_inet_endpoint_parse(args->chost, lct_little_endian, &ep);
        if (lct_ok(e)) {
            if (ep.port != 0) {
                iperf_print_error("can not specify fix port when using multiple client:%s", args->chost);
                return 1;
            }
        }
    }

    // limit single packet size
    if (args->protocol == 'u' && args->length >= lct_inet_udp_limit_normal_packet_size) {
        args->length = lct_inet_udp_limit_normal_packet_size;
        iperf_print_warning("can not specify UDP packet size greater than MTU, using max packet size instead.");
    }
    if (args->protocol == 't' && args->length >= lct_inet_tcp_limit_single_packet_size) {
        args->length = lct_inet_tcp_limit_single_packet_size;
        iperf_print_warning("can not specify UDP packet size greater than MTU, using max packet size instead.");
    }
    if (args->protocol == 's' && args->length >= lct_unix_domain_limit_single_packet_size) {
        args->length = lct_unix_domain_limit_single_packet_size;
        iperf_print_warning("can not specify UDP packet size greater than MTU, using max packet size instead.");
    }

    e = statistic_initialize();
    if (!lct_ok(e)) {
        return 1;
    }

    if (args->async_mode && 'u' != args->protocol) {
        e = lct_os_threadpool_create(0, "iperf-unix", lct_nullptr, &tpoh);
        if (!lct_ok(e)) {
            iperf_print_error("Failed create pooled threads.");
            return 1;
        }
    }

    switch(args->protocol) {
        case 't':
            e = iperf_startup_tcp(args);
            break;
        case 'u':
            e = iperf_startup_udp(args);
            break;
        case 's':
        case 'x':
            e = iperf_startup_unix_domain(args, tpoh);
            break;
        default:
            iperf_print_error("Unknown protocol type specify:%c", args->protocol);
            break;
    }

    if (tpoh != lct_object_unknown_handle) {
        lct_os_threadpool_destroy(tpoh, lct_os_threadpool_drop_remain);
    }

    statistic_uninitialize();
    return 0;
}
