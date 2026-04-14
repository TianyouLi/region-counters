/*
 * perf_counter.c - Implementation using Linux perf_event_open syscall
 */
#include "perf_counter.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <linux/perf_event.h>

static long sys_perf_event_open(struct perf_event_attr *attr, pid_t pid,
                                int cpu, int group_fd, unsigned long flags)
{
    return syscall(__NR_perf_event_open, attr, pid, cpu, group_fd, flags);
}

static const struct {
    uint32_t    type;
    uint64_t    config;
    const char *name;
} default_events[] = {
    { PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES,          "cpu_cycles"          },
    { PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS,        "instructions"        },
    { PERF_TYPE_HARDWARE, PERF_COUNT_HW_CACHE_REFERENCES,    "cache_references"    },
    { PERF_TYPE_HARDWARE, PERF_COUNT_HW_CACHE_MISSES,        "cache_misses"        },
    { PERF_TYPE_HARDWARE, PERF_COUNT_HW_BRANCH_INSTRUCTIONS, "branch_instructions" },
    { PERF_TYPE_HARDWARE, PERF_COUNT_HW_BRANCH_MISSES,       "branch_misses"       },
};

#define NUM_DEFAULT_EVENTS (int)(sizeof(default_events) / sizeof(default_events[0]))

int perf_counters_open(struct perf_counter_group *grp)
{
    memset(grp, 0, sizeof(*grp));
    grp->num_events = NUM_DEFAULT_EVENTS;

    for (int i = 0; i < grp->num_events; i++) {
        struct perf_event_attr attr;
        memset(&attr, 0, sizeof(attr));
        attr.size           = sizeof(attr);
        attr.type           = default_events[i].type;
        attr.config         = default_events[i].config;
        attr.disabled       = 1;
        attr.exclude_kernel = 1;
        attr.exclude_hv     = 1;

        grp->fds[i] = sys_perf_event_open(&attr, 0, -1, -1, 0);
        if (grp->fds[i] < 0) {
            perror("perf_event_open");
            fprintf(stderr, "  failed to open event: %s\n",
                    default_events[i].name);
            for (int j = 0; j < i; j++)
                close(grp->fds[j]);
            return -1;
        }
        grp->event_names[i] = default_events[i].name;
    }
    return 0;
}

void perf_counters_enable(struct perf_counter_group *grp)
{
    for (int i = 0; i < grp->num_events; i++) {
        ioctl(grp->fds[i], PERF_EVENT_IOC_RESET,  0);
        ioctl(grp->fds[i], PERF_EVENT_IOC_ENABLE, 0);
    }
}

void perf_counters_disable_and_read(struct perf_counter_group *grp,
                                    uint64_t *results)
{
    for (int i = 0; i < grp->num_events; i++) {
        ioctl(grp->fds[i], PERF_EVENT_IOC_DISABLE, 0);
        if (read(grp->fds[i], &results[i], sizeof(uint64_t)) < 0)
            perror("read perf counter");
    }
}

void perf_counters_print(const struct perf_counter_group *grp,
                         const uint64_t *results, const char *label)
{
    printf("\n=== %s ===\n", label);
    for (int i = 0; i < grp->num_events; i++)
        printf("  %-25s %15lu\n", grp->event_names[i], results[i]);

    /* Derived metrics */
    if (results[1] > 0) {
        printf("  %-25s %15.3f\n", "CPI",
               (double)results[0] / results[1]);
        printf("  %-25s %15.3f\n", "IPC",
               (double)results[1] / results[0]);
    }
    if (results[2] > 0)
        printf("  %-25s %14.2f%%\n", "cache_miss_rate",
               100.0 * results[3] / results[2]);
    if (results[4] > 0)
        printf("  %-25s %14.2f%%\n", "branch_miss_rate",
               100.0 * results[5] / results[4]);
}

void perf_counters_close(struct perf_counter_group *grp)
{
    for (int i = 0; i < grp->num_events; i++) {
        if (grp->fds[i] >= 0)
            close(grp->fds[i]);
        grp->fds[i] = -1;
    }
}
