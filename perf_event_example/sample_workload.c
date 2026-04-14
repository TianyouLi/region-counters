/*
 * sample_workload.c - Demonstrates direct perf_event_open/close usage
 *
 * Three code regions with different performance characteristics:
 *   1. matrix_multiply  -- compute-bound  (high IPC, low cache misses)
 *   2. random_access     -- memory-bound   (low IPC, high cache misses)
 *   3. branch_test       -- branch-heavy   (high branch mispredictions)
 *
 * Build:  make
 * Run:    ./sample_workload            (may need: sudo sysctl kernel.perf_event_paranoid=-1)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "perf_counter.h"

#define MATRIX_SIZE 256
#define ARRAY_SIZE  (4 * 1024 * 1024)

static double A[MATRIX_SIZE][MATRIX_SIZE];
static double B[MATRIX_SIZE][MATRIX_SIZE];
static double C[MATRIX_SIZE][MATRIX_SIZE];

/* ------------------------------------------------------------------ */
/* Region 1: compute-bound matrix multiplication                      */
/* ------------------------------------------------------------------ */
static void matrix_multiply(void)
{
    for (int i = 0; i < MATRIX_SIZE; i++)
        for (int j = 0; j < MATRIX_SIZE; j++) {
            A[i][j] = (double)(i + j);
            B[i][j] = (double)(i - j);
        }

    for (int i = 0; i < MATRIX_SIZE; i++)
        for (int j = 0; j < MATRIX_SIZE; j++) {
            C[i][j] = 0;
            for (int k = 0; k < MATRIX_SIZE; k++)
                C[i][j] += A[i][k] * B[k][j];
        }
}

/* ------------------------------------------------------------------ */
/* Region 2: memory-bound random pointer chasing                      */
/* ------------------------------------------------------------------ */
static void random_access(int *array, int n)
{
    unsigned int idx = 0;
    for (int i = 0; i < n; i++)
        idx = array[idx];
    /* Prevent dead-code elimination */
    if (idx == 0xDEADBEEF)
        printf("%u\n", idx);
}

/* ------------------------------------------------------------------ */
/* Region 3: branch-heavy with unpredictable branches                 */
/* ------------------------------------------------------------------ */
static void branch_heavy(int *array, int n)
{
    volatile int sum = 0;
    for (int i = 0; i < n; i++) {
        if (array[i] > n / 2)
            sum += array[i];
        else
            sum -= array[i];
    }
}

/* ------------------------------------------------------------------ */
int main(void)
{
    struct perf_counter_group grp;
    uint64_t results[MAX_PERF_EVENTS];

    printf("=== perf_event_open/close example ===\n");
    printf("Opening hardware performance counters...\n");

    if (perf_counters_open(&grp) < 0) {
        fprintf(stderr,
            "Failed to open perf counters.\n"
            "Try:  sudo sysctl kernel.perf_event_paranoid=-1\n"
            "  or: run with sudo\n");
        return 1;
    }

    /* --- Region 1: compute-bound --- */
    perf_counters_enable(&grp);
    matrix_multiply();
    perf_counters_disable_and_read(&grp, results);
    perf_counters_print(&grp, results,
                        "Region 1: matrix_multiply (compute-bound)");

    /* --- Region 2: memory-bound --- */
    int *array = malloc(ARRAY_SIZE * sizeof(int));
    if (!array) { perror("malloc"); perf_counters_close(&grp); return 1; }

    /* Build a random permutation for pointer chasing */
    for (int i = 0; i < ARRAY_SIZE; i++)
        array[i] = i;
    for (int i = ARRAY_SIZE - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int tmp = array[i]; array[i] = array[j]; array[j] = tmp;
    }

    perf_counters_enable(&grp);
    random_access(array, ARRAY_SIZE);
    perf_counters_disable_and_read(&grp, results);
    perf_counters_print(&grp, results,
                        "Region 2: random_access (memory-bound)");

    /* --- Region 3: branch-heavy --- */
    /* Re-shuffle for unpredictable branch targets */
    for (int i = ARRAY_SIZE - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int tmp = array[i]; array[i] = array[j]; array[j] = tmp;
    }

    perf_counters_enable(&grp);
    branch_heavy(array, ARRAY_SIZE);
    perf_counters_disable_and_read(&grp, results);
    perf_counters_print(&grp, results,
                        "Region 3: branch_test (branch-heavy)");

    /* Clean up */
    free(array);
    perf_counters_close(&grp);

    printf("\nDone. Counters closed.\n");
    return 0;
}
