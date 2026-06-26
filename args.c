#include "args.h"

#include "lct_misc.h"
#include "lct_print.h"

#include <getopt.h>

enum ope_index {
    kOptIndex_GetHelp = 'H',
    kOptIndex_GetVersion = 'v',

    kOptIndex_UseUdp = 'u',
    kOptIndex_UseUnixDomain = 's',
    kOptIndex_UseUnixDomain_SeqPacket = 'x',

    kOptIndex_Host = 'h',
    kOptIndex_Client = 'c',

    kOptIndex_DataLength = 'l',
    kOptIndex_AsyncMode = 'a',
    kOptIndex_Number = 'n',
};

void show_usage()
{
    lct_declare_local_constant_variable(char *) usage_context =
            "usage: lcttcp {-v|--version|-h|--help}\n"
            "[-u | --udp]\trun the demo with UDP instead of TCP, default is TCP\n"
            "[-s | --unix-domain]\trun the demo with Unix Domain instead of TCP, default is TCP\n"
            "[-x | --unix-domain]\trun the demo with Unix Domain with SEQPACKET instead of TCP, default is TCP\n"
            "[-u] [-x] and [-s] are mutually exclusive\n"
            "[-h | --host [endpoint]]\tset this argument order run a server program on specified address or unix domain path\n"
            "\t\tfor example: \" -s 220.135.241.47:10000 \" order program create a local transport endpoint on specified IP address and port\n"
            "\t\tdomain string are avaliable for endpoint string, for example: \" -s www.baidu.com:80 \", inet module of lct will parse it automaticly\n"
            "\t\tor in unix-domain mode this parameter indicates the server domain file path\n"
            "\t\tor when you specify -c|--client argument meanwhile, this parameter indicate the remote server host IP address and port\n"
            "[-c | --client [[opt]endpoint]]\tset this argument indicate run a client program.[endpoint] can be both local IP address and port or local unix domain path\n"
            "\t\tfor example: \" -c 192.168.0.9:14231 \" order program create a client local endpoint on specified IP address\n"
            "[-l | --data-length [bytes]]\tset the data block size in bytes, default is 1024\n"
            "[-n | --number [count]]\tset concurrent client link/object count, default is 1\n"
            "[-a | --async-mode]\tset this argument to run in async mode, default is sync mode\n"
            "if -n is specified, -c must not carry an explicit local endpoint argument\n"
            "TCP/Unix server means listen/accept on the local endpoint or path, UDP server means bind and receive datagrams on the local endpoint\n"
            ;
    lct_output_info("%s", usage_context);
}

void show_author_information()
{
    char author_context[512];

    (void)snprintf(author_context, sizeof(author_context) - 1, "lct-iperf\n\n"
            "Copyright (C) 2017 Neo.Anderson\n"
            "lct-project:%s\n"
            "For bug reporting instructions, please see:\n"
            "<http://www.nsplibrary.com.cn/>.\n"
            "For help, type \"help\".\n", "1.0.0");
    lct_output_info("%s", author_context);
}

lct_declare_local_variable(struct startup_parameters) __startup_parameters = {
    .protocol = 't',
    .type = 's',
    .shost = { 0 },
    .chost = { 0 },
    .length = 0,
    .async_mode = 0,
    .number = 1,
};

lct_declare_local_function(lct_error_t) verify_and_display_args()
{
    char text[1024];
    int off;
    lct_error_t e = lct_init_noerror;

    memset(text, 0, sizeof(text));
    off = 0;

    if ('t' == __startup_parameters.protocol) {
        off += snprintf(&text[off], sizeof(text)-off, "Protocol:TCP,");
    } else if ('u' == __startup_parameters.protocol) {
        off += snprintf(&text[off], sizeof(text)-off, "Protocol:UDP,");
    } else if ('s' == __startup_parameters.protocol) {
        off += snprintf(&text[off], sizeof(text)-off, "Protocol:Unix,");
    } else if ('x' == __startup_parameters.protocol) {
        off += snprintf(&text[off], sizeof(text)-off, "Protocol:UnixSeqPacket,");
    } else if ('S' == __startup_parameters.protocol) {
        off += snprintf(&text[off], sizeof(text)-off, "Protocol:UnixLPA,");
    } else {
        e = lct_set_error(lct_err_illegal_parameter, 0, &e);
    }

    if ('s' == __startup_parameters.type) {
        off += snprintf(&text[off], sizeof(text)-off, "Type:Server,");
        off += snprintf(&text[off], sizeof(text)-off, "Host:%s,", __startup_parameters.shost);
    } else if ('c' == __startup_parameters.type) {
        off += snprintf(&text[off], sizeof(text)-off, "Type:Client,");
        off += snprintf(&text[off], sizeof(text)-off, "Server:%s,", __startup_parameters.shost);
        off += snprintf(&text[off], sizeof(text)-off, "Local:%s,", __startup_parameters.chost);
    } else {
        e = lct_set_error(lct_err_illegal_parameter, 0, &e);
    }

    if (!lct_ok(e)) {
        return e;
    }

    off += snprintf(&text[off], sizeof(text)-off, "AsyncMode:%d,Numbers:%d,PacketSize:%d", __startup_parameters.async_mode, __startup_parameters.number,__startup_parameters.length);
    iperf_print_info("%s", text);
    return e;
}

lct_error_t check_startup_args(int argc, char **argv)
{
    int opt_index;
    int opt;
    lct_declare_local_constant_variable(char *) shortopts = "Hvux:s:h:p:c::l:an:";
    lct_error_t e = lct_init_noerror;

    lct_declare_local_constant_variable(struct option) long_options[] = {
        {"help", no_argument, lct_nullptr, kOptIndex_GetHelp},
        {"version", no_argument, lct_nullptr, kOptIndex_GetVersion},
        {"udp", no_argument, lct_nullptr, kOptIndex_UseUdp},
        {"unix-domain", no_argument, lct_nullptr, kOptIndex_UseUnixDomain},
        {"unix-seqpacket", no_argument, lct_nullptr, kOptIndex_UseUnixDomain_SeqPacket},
        {"host", required_argument, lct_nullptr, kOptIndex_Host},
        {"client", optional_argument, lct_nullptr, kOptIndex_Client},
        {"data-length", required_argument, lct_nullptr, kOptIndex_DataLength},
        {"async-mode", no_argument, lct_nullptr, kOptIndex_AsyncMode},
        {"number", required_argument, lct_nullptr, kOptIndex_Number},
        {lct_nullptr, 0, lct_nullptr, 0}
    };

    /*
     * Start from a transport-agnostic default. Later branches only overwrite fields that
     * were explicitly provided, which makes final validation straightforward.
     */
    memset(&__startup_parameters, 0, sizeof(__startup_parameters));
    __startup_parameters.protocol = 't';
    __startup_parameters.type = 's';
    __startup_parameters.length = 1024;
    __startup_parameters.async_mode = 0;
    __startup_parameters.number = 1;

    /*
     * Parsing stage: record what the user asked for, but defer cross-field reasoning.
     *
     * Common mistake:
     * do not "fix up" transport-specific defaults in the switch body. That would make the
     * parse result depend on whether `-d` appeared before or after `-s/-c`.
     *
     * double '::' meat option may have argument or not,
        one ':' meat option MUST have argument,
        no ':' meat option MUST NOT have argument */
    opt = getopt_long(argc, argv, shortopts, long_options, &opt_index);
    while (opt != -1) {
        switch (opt) {
            case kOptIndex_GetHelp:
                show_usage();
                return lct_set_error(lct_err_generic_failure, 0, &e);
            case kOptIndex_GetVersion:
                show_author_information();
                return lct_set_error(lct_err_generic_failure, 0, &e);
            case kOptIndex_UseUdp:
                if ('s' == __startup_parameters.protocol || 'x' == __startup_parameters.protocol) {
                    show_usage();
                    return lct_set_error(lct_err_illegal_parameter, 0, &e);
                }
                __startup_parameters.protocol = 'u';
                break;
            case kOptIndex_UseUnixDomain:
                if ('u' == __startup_parameters.protocol || 'x' == __startup_parameters.protocol) {
                    show_usage();
                    return lct_set_error(lct_err_illegal_parameter, 0, &e);
                }
                if (optarg) {
                    lct_misc_safe_strcpy(__startup_parameters.shost, optarg, sizeof(__startup_parameters.shost));
                }
                __startup_parameters.protocol = 's';
                break;
            case kOptIndex_UseUnixDomain_SeqPacket:
                if ('u' == __startup_parameters.protocol || 's' == __startup_parameters.protocol) {
                    show_usage();
                    return lct_set_error(lct_err_illegal_parameter, 0, &e);
                }
                if (optarg) {
                    lct_misc_safe_strcpy(__startup_parameters.shost, optarg, sizeof(__startup_parameters.shost));
                }
                __startup_parameters.protocol = 'x';
                break;
            case kOptIndex_Host:
                lct_misc_safe_strcpy(__startup_parameters.shost, optarg, sizeof(__startup_parameters.shost));
                break;
            case kOptIndex_Client:
                if (optarg) {
                    lct_misc_safe_strcpy(__startup_parameters.chost, optarg, sizeof(__startup_parameters.chost));
                }
                __startup_parameters.type = 'c';
                break;
            case kOptIndex_DataLength:
                __startup_parameters.length = atoi(optarg);
                if (__startup_parameters.length <= 0) {
                    show_usage();
                    return lct_set_error(lct_err_illegal_parameter, 0, &e);
                }
                break;
            case kOptIndex_AsyncMode:
                __startup_parameters.async_mode = 1;
                break;
            case kOptIndex_Number:
                __startup_parameters.number = atoi(optarg);
                if (__startup_parameters.number <= 0) {
                    show_usage();
                    return lct_set_error(lct_err_illegal_parameter, 0, &e);
                }
                break;
            case '?':
                lct_output_info("?\n");
            case 0:
                lct_output_info("0\n");
            default:
                show_usage();
                return lct_set_error(lct_err_generic_failure, 0, &e);
        }
        opt = getopt_long(argc, argv, shortopts, long_options, &opt_index);
    }

    return verify_and_display_args();
}

struct startup_parameters *fetch_startup_args()
{
    return &__startup_parameters;
}

static volatile int __global_exit = 0;

int get_global_exit()
{
    return lct_atomic_load(&__global_exit);
}

int set_global_exit(int e)
{
    if (e) {
        if (__startup_parameters.protocol == 't') {
            lct_inet_tcp_uninit();
        } else if (__startup_parameters.protocol == 'u') {
            lct_inet_udp_uninit();
        } else if (__startup_parameters.protocol == 's') {
            lct_unix_domain_uninit();
        } else {
            ;
        }
    }

    return lct_atomic_exchange(&__global_exit, e);
}
