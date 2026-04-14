/*
 * sample_workload.c - EMON API Marker Mode demonstration
 *
 * Uses the official Intel EMON API to collect hardware performance
 * counter data for specific code regions (markers), then retrieves
 * both raw event counts and computed metrics per region.
 *
 * Features demonstrated:
 *   - EMONMarkerCreate / Enter / Leave for region-based collection
 *   - EMONReadMarkerCounts / EMONReadMarkerMetric for per-region results
 *   - EMONDataGetSingleEntry for extracting individual event values
 *   - EMONDataPrintAll for printing all data
 *   - Accumulation: same marker called multiple times in a loop
 *
 * Build:
 *   make
 *
 * Run (requires SEP driver loaded, or use --driverless):
 *   sudo ./sample_workload [config.xml]
 *
 * The EMON output file (emon_output.dat) can be fed to EDP/pyEDP:
 *   python3 mpp.py -i emon_output.dat -m icelake_server.xml -o report.xlsx
 */
#include "emon_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----- Error checking helper ----- */
#define CHECK_EMON(call, msg) do {                           \
    unsigned int _ret = (call);                              \
    if (_ret != 0) {                                         \
        fprintf(stderr, "EMON error %u: %s\n", _ret, msg);  \
        return 1;                                            \
    }                                                        \
} while (0)

/* ----- Workload parameters ----- */
#define MATRIX_SIZE 256
#define ARRAY_SIZE  (4 * 1024 * 1024)

static double A[MATRIX_SIZE][MATRIX_SIZE];
static double B[MATRIX_SIZE][MATRIX_SIZE];
static double C[MATRIX_SIZE][MATRIX_SIZE];

/* ------------------------------------------------------------------ */
/* Workload functions                                                 */
/* ------------------------------------------------------------------ */

/* Compute-bound: dense matrix multiplication */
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

/* Memory-bound: random pointer chasing */
static void random_access(int *array, int n)
{
    unsigned int idx = 0;
    for (int i = 0; i < n; i++)
        idx = array[idx];
    if (idx == 0xDEADBEEF)
        printf("%u\n", idx);
}

/* Branch-heavy: unpredictable branching */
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
/* Helper: print marker results (counts + metrics + single entries)   */
/* ------------------------------------------------------------------ */
static void print_marker_results(const char *marker_name)
{
    EMON_DATA counts  = NULL;
    EMON_DATA metrics = NULL;

    printf("\n============================================================\n");
    printf("  Marker: %s\n", marker_name);
    printf("============================================================\n");

    /* 1) Raw event counts */
    if (EMONReadMarkerCounts(marker_name, &counts) == 0) {
        printf("\n  [Raw Event Counts]\n");
        EMONDataPrintAll(counts);

        /* 2) Extract individual events for programmatic use */
        double       *values;
        unsigned int  num_units;
        unsigned long long tsc;

        if (EMONDataGetTimestamp(counts, &tsc) == 0)
            printf("\n  TSC elapsed: %llu\n", tsc);

        /* Show per-CPU values for a key event */
        if (EMONDataGetSingleEntry(counts, "INST_RETIRED.ANY",
                                   &values, &num_units) == 0) {
            printf("  INST_RETIRED.ANY per CPU (%u CPUs):", num_units);
            unsigned long long total = 0;
            for (unsigned int i = 0; i < num_units && i < 8; i++) {
                printf(" %.0f", values[i]);
                total += (unsigned long long)values[i];
            }
            if (num_units > 8)
                printf(" ...");
            printf("\n  Total instructions: %llu\n", total);
        }

        EMONDataFree(&counts);
    }

    /* 3) Computed metrics */
    if (EMONReadMarkerMetric(marker_name, &metrics) == 0) {
        printf("\n  [Computed Metrics]\n");
        EMONDataPrintAll(metrics);
        EMONDataFree(&metrics);
    }
}

/* ------------------------------------------------------------------ */
int main(int argc, char *argv[])
{
    const char *config_file = "emon_api_config.xml";
    if (argc > 1)
        config_file = argv[1];

    printf("=== EMON API Marker Mode Example ===\n");
    printf("Config: %s\n\n", config_file);

    /* ---- Initialize and start EMON ---- */
    CHECK_EMON(EMONConfig(config_file), "EMONConfig failed");
    CHECK_EMON(EMONStart(),             "EMONStart failed");

    /* ---- Prepare data ---- */
    int *array = malloc(ARRAY_SIZE * sizeof(int));
    if (!array) {
        perror("malloc");
        EMONStop();
        return 1;
    }
    for (int i = 0; i < ARRAY_SIZE; i++)
        array[i] = i;
    for (int i = ARRAY_SIZE - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int tmp = array[i]; array[i] = array[j]; array[j] = tmp;
    }

    /* ---- Create markers ---- */
    CHECK_EMON(EMONMarkerCreate("matrix_multiply"), "MarkerCreate");
    CHECK_EMON(EMONMarkerCreate("random_access"),   "MarkerCreate");
    CHECK_EMON(EMONMarkerCreate("branch_test"),     "MarkerCreate");
    CHECK_EMON(EMONMarkerCreate("matmul_repeated"), "MarkerCreate");

    /* ---- Region 1: compute-bound ---- */
    EMONMarkerEnter("matrix_multiply");
    matrix_multiply();
    EMONMarkerLeave("matrix_multiply");

    /* ---- Region 2: memory-bound ---- */
    EMONMarkerEnter("random_access");
    random_access(array, ARRAY_SIZE);
    EMONMarkerLeave("random_access");

    /* ---- Region 3: branch-heavy ---- */
    EMONMarkerEnter("branch_test");
    branch_heavy(array, ARRAY_SIZE);
    EMONMarkerLeave("branch_test");

    /* ---- Region 4: accumulated (3 iterations) ---- */
    for (int iter = 0; iter < 3; iter++) {
        EMONMarkerEnter("matmul_repeated");
        matrix_multiply();
        EMONMarkerLeave("matmul_repeated");
    }

    /* ---- Print results for each marker ---- */
    print_marker_results("matrix_multiply");
    print_marker_results("random_access");
    print_marker_results("branch_test");
    print_marker_results("matmul_repeated");

    /* ---- Also print what events and metrics were collected ---- */
    char        **event_names;
    unsigned int  num_events;
    if (EMONDataGetEventList(&event_names, &num_events) == 0) {
        printf("\n\nCollected %u events:\n", num_events);
        for (unsigned int i = 0; i < num_events; i++)
            printf("  [%2u] %s\n", i, event_names[i]);
    }

    char        **metric_names;
    unsigned int  num_metrics;
    if (EMONDataGetMetricList(&metric_names, &num_metrics) == 0) {
        printf("\nDefined %u metrics:\n", num_metrics);
        for (unsigned int i = 0; i < num_metrics; i++)
            printf("  [%2u] %s\n", i, metric_names[i]);
    }

    /* ---- Cleanup ---- */
    free(array);
    EMONStop();

    printf("\nDone. EMON output written to the file specified in config.\n");
    printf("Feed it to EDP:  python3 mpp.py -i emon_output.dat "
           "-m icelake_server.xml -o report.xlsx\n");
    return 0;
}
