#if !defined IPERF_STATISTIC_H
#define IPERF_STATISTIC_H

#include "args.h"

extern lct_error_t statistic_initialize();
extern void statistic_uninitialize();
extern void statistic_increase_transfer(int rx_bytes, int tx_bytes, int rx_times, int tx_times);

#endif
