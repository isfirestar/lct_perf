#include "statistic.h"

#include "lct_thread.h"
#include "lct_thread_sync.h"
#include "lct_os_utils.h"
#include "lct_atomic.h"

static struct {
    int exit;
    lct_uint64_t rx_bytes;
    lct_uint64_t tx_bytes;
    lct_uint64_t rx_times;
    lct_uint64_t tx_times;
    lct_os_tcb_pt tcb;
} __iperf_statistic = {
    .exit = 0,
    .rx_bytes = 0,
    .tx_bytes = 0,
    .rx_times = 0,
    .tx_times = 0,
    .tcb = lct_nullptr,
};

static void *__statistic_update_routine(lct_os_tcb_pt tcb)
{
    lct_uint64_t total_rx_bytes;
    lct_uint64_t total_tx_bytes;
    lct_uint64_t rx_bytes;
    lct_uint64_t tx_bytes;
    lct_uint64_t rx_times;
    lct_uint64_t tx_times;
    char display_text[2048];
    int off;
    double x;
    enum lct_misc_binary_length_unit length_unit;

    total_rx_bytes = 0;
    total_tx_bytes = 0;

    while (!__iperf_statistic.exit) {
        lct_os_utils_safe_sleep(2);

        rx_bytes = lct_atomic_exchange(&__iperf_statistic.rx_bytes, 0);
        tx_bytes = lct_atomic_exchange(&__iperf_statistic.tx_bytes, 0);
        rx_times = lct_atomic_exchange(&__iperf_statistic.rx_times, 0);
        tx_times = lct_atomic_exchange(&__iperf_statistic.tx_times, 0);

        total_rx_bytes += rx_bytes;
        total_tx_bytes += tx_bytes;

        rx_bytes <<= 3;
        tx_bytes <<= 3;

        off = 0;

        length_unit = lct_misc_binary_length_human_readable(tx_bytes / 2, &x);
        off += snprintf(&display_text[off], sizeof(display_text) - off, " TxR:%.2f", x);
        switch(length_unit) {
            case kMiscBinaryUnit_Kilo:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Kbps ");
                break;
            case kMiscBinaryUnit_Mega:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Mbps ");
                break;
            case kMiscBinaryUnit_Giga:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Gbps ");
                break;
            case kMiscBinaryUnit_Tera:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Tbps ");
                break;
            default:
                break;
        }

        length_unit = lct_misc_binary_length_human_readable(rx_bytes / 2, &x);
        off += snprintf(&display_text[off], sizeof(display_text) - off, " RxR:%.2f", x);
        switch(length_unit) {
            case kMiscBinaryUnit_Kilo:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Kbps ");
                break;
            case kMiscBinaryUnit_Mega:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Mbps ");
                break;
            case kMiscBinaryUnit_Giga:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Gbps ");
                break;
            case kMiscBinaryUnit_Tera:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " Tbps ");
                break;
            default:
                break;
        }

        length_unit = lct_misc_binary_length_human_readable(total_tx_bytes, &x);
        off += snprintf(&display_text[off], sizeof(display_text) - off, " Tx:%.2f", x);
        switch(length_unit) {
            case kMiscBinaryUnit_Kilo:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " KB ");
                break;
            case kMiscBinaryUnit_Mega:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " MB ");
                break;
            case kMiscBinaryUnit_Giga:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " GB ");
                break;
            case kMiscBinaryUnit_Tera:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " TB ");
                break;
            default:
                break;
        }

        length_unit = lct_misc_binary_length_human_readable(total_rx_bytes, &x);
        off += snprintf(&display_text[off], sizeof(display_text) - off, " Rx:%.2f", x);
        switch(length_unit) {
            case kMiscBinaryUnit_Kilo:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " KB ");
                break;
            case kMiscBinaryUnit_Mega:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " MB ");
                break;
            case kMiscBinaryUnit_Giga:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " GB ");
                break;
            case kMiscBinaryUnit_Tera:
                off += snprintf(&display_text[off], sizeof(display_text) - off, " TB ");
                break;
            default:
                break;
        }

        off += snprintf(&display_text[off], sizeof(display_text) - off, " qps:%lu", tx_times / 2);
        off += snprintf(&display_text[off], sizeof(display_text) - off, " tps:%lu", rx_times / 2);

        iperf_print_info("%s", display_text);
    }
    lct_os_thread_exit(lct_nullptr);
    return lct_nullptr;
}

lct_error_t statistic_initialize()
{
    return lct_os_thread_create_default(__statistic_update_routine, 0, &__iperf_statistic.tcb);
}

void statistic_uninitialize()
{
    __iperf_statistic.exit = 1;
    if (__iperf_statistic.tcb) {
        lct_os_thread_join(__iperf_statistic.tcb, lct_nullptr);
    }
}

void statistic_increase_transfer(int rx_bytes, int tx_bytes, int rx_times, int tx_times)
{
    lct_atomic_increase(&__iperf_statistic.rx_bytes, rx_bytes);
    lct_atomic_increase(&__iperf_statistic.tx_bytes, tx_bytes);
    lct_atomic_increase(&__iperf_statistic.rx_times, rx_times);
    lct_atomic_increase(&__iperf_statistic.tx_times, tx_times);
}
