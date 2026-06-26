#if !defined LCT_IPERF_ARGS_H
#define LCT_IPERF_ARGS_H

#include "lct.h"
#include "lct_error.h"
#include "lct_print.h"
#include "lct_unix_domain.h"
#include "lct_inet_tcp.h"
#include "lct_inet_udp.h"
#include "lct_crt_mem.h"
#include "lct_os_utils.h"
#include "lct_thread_sync.h"
#include "lct_dqueue.h"
#include "lct_misc.h"

struct startup_parameters {
    char protocol; // 't' for tcp, 'u' for udp, 's' for unix domain, 'x' for unix domain seqpacket mode
    char type; // 's' for server, 'c' for client, or 'N' for none
    char shost[lct_unix_domain_max_path_size]; // server host address or unix domain path
    char chost[lct_unix_domain_max_path_size]; // client host address or unix domain path
    int length; // -l specify the data length
    int async_mode; // async mode
    int number; //-n specify the numbers of client enable
};

#define iperf_print_info(format, ...) \
    lct_print_call(lct_print_level_info, lct_print_info_option, "lctiperf", format, ##__VA_ARGS__)
#define iperf_print_warning(format, ...) \
    lct_print_call(lct_print_level_warning, lct_print_warning_option, "lctiperf", format, ##__VA_ARGS__)
#define iperf_print_error(format, ...) \
    lct_print_call(lct_print_level_error, lct_print_error_option, "lctiperf", format, ##__VA_ARGS__)
#define iperf_print_fatal(format, ...) \
    lct_print_call(lct_print_level_fatal, lct_print_error_option, "lctiperf", format, ##__VA_ARGS__)

extern lct_error_t check_startup_args(int argc, char **argv);
extern struct startup_parameters *fetch_startup_args();
extern int get_global_exit();
extern int set_global_exit(int e);
extern void iperf_format_local_bind(const struct startup_parameters *args, char *chost, lct_size_t chost_size);
extern lct_error_t iperf_validate_startup_args(const struct startup_parameters *args);

#define iperf_safe_heap_tag (lct_safe_heap_tag_user + 1)
#define iperf_crt_safe_malloc(size) lct_crt_safe_malloc_withtag(size, iperf_safe_heap_tag)

#endif
