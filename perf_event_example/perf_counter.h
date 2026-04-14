/*
 * perf_counter.h - Lightweight wrapper around Linux perf_event_open
 *
 * Provides direct open/enable/disable/read/close operations on
 * hardware performance counters. No abstraction layers -- the caller
 * controls exactly when counters run.
 */
#ifndef PERF_COUNTER_H
#define PERF_COUNTER_H

#include <stdint.h>

#define MAX_PERF_EVENTS 8

struct perf_counter_group {
    int      fds[MAX_PERF_EVENTS];
    int      num_events;
    const char *event_names[MAX_PERF_EVENTS];
};

/* Open a default set of HW performance counters (disabled).
 * Returns 0 on success, -1 on failure. */
int  perf_counters_open(struct perf_counter_group *grp);

/* Reset and enable all counters. */
void perf_counters_enable(struct perf_counter_group *grp);

/* Disable all counters and read values into results[]. */
void perf_counters_disable_and_read(struct perf_counter_group *grp,
                                    uint64_t *results);

/* Print counter values with a label. */
void perf_counters_print(const struct perf_counter_group *grp,
                         const uint64_t *results, const char *label);

/* Close all counter file descriptors. */
void perf_counters_close(struct perf_counter_group *grp);

#endif /* PERF_COUNTER_H */
