# emon-tools

Region-level hardware performance counter collection using Intel EMON, with EDP-compatible output for post-processing.

Instead of profiling an entire workload run, these tools let you instrument specific code blocks and collect PMU data only for the regions you care about.

## Examples

### 1. `perf_event_example/` — Direct `perf_event_open` (no driver required)

A lightweight, standalone approach using Linux `perf_event_open` syscall. No Intel SEP driver or VTune installation needed — works on any Linux system with an Intel CPU.

**Features:**
- Thin C wrapper (`perf_counter.h`) around `perf_event_open` / `ioctl` / `read` / `close`
- Collects 6 hardware events: cycles, instructions, cache refs/misses, branch insns/misses
- Derived metrics printed inline (CPI, IPC, cache miss rate, branch misprediction rate)

**Quick start:**
```bash
cd perf_event_example
make
./sample_workload    # may need: sudo sysctl kernel.perf_event_paranoid=-1
```

**Limitations:**
- Only generic `PERF_TYPE_HARDWARE` events (no Intel architectural event names)
- Output is not EDP-compatible
- No uncore events, no TMA breakdown

---

### 2. `emon_region_example/` — Intel EMON API Marker Mode (EDP-compatible)

Uses the official Intel EMON API (`libprog_api`) to collect hardware counters for named code regions. Output is in EMON `.dat` format, directly consumable by EDP/pyEDP for full metric computation (TMA, memory bandwidth, etc.).

**Features:**
- `EMONMarkerCreate` / `EMONMarkerEnter` / `EMONMarkerLeave` for named regions
- Automatic accumulation when the same region is called multiple times
- Configurable events via XML (reuses EDP event definitions)
- Raw counts + computed metrics per region
- `edp_events_to_xml.py` converts existing EDP event files to EMON API XML config

**Prerequisites:**
- Intel VTune / SEP installed (tested with VTune 2025.4)
- SEP kernel driver loaded

**Quick start:**
```bash
cd emon_region_example

# 1. Load SEP driver (one-time, requires sudo)
sudo ./setup_sep_driver.sh

# 2. Build
make

# 3. Run with the included config (18 core events + 6 metrics)
./sample_workload emon_api_config.xml

# 4. Or generate a full EDP config from the platform event file and run with that
make gen-full-config
./sample_workload emon_api_config_full.xml

# 5. Post-process with EDP
python3 /opt/intel/oneapi/vtune/2025.4/config/edp/pyedp/mpp.py \
    -i emon_output.dat \
    -m /opt/intel/oneapi/vtune/2025.4/config/edp/icelake_server.xml \
    -o report.xlsx
```

## Instrumenting Your Own Code

### Using `perf_event_open` (Example 1)

```c
#include "perf_counter.h"

struct perf_counter_group grp;
uint64_t results[MAX_PERF_EVENTS];

perf_counters_open(&grp);

perf_counters_enable(&grp);
my_function();
perf_counters_disable_and_read(&grp, results);
perf_counters_print(&grp, results, "my_function");

perf_counters_close(&grp);
```

### Using EMON API Markers (Example 2)

```c
#include "emon_api.h"

EMONConfig("emon_api_config.xml");
EMONStart();

EMONMarkerCreate("my_function");

EMONMarkerEnter("my_function");
my_function();
EMONMarkerLeave("my_function");

// Read per-region results
EMON_DATA counts;
EMONReadMarkerCounts("my_function", &counts);
EMONDataPrintAll(counts);
EMONDataFree(&counts);

EMONStop();
```

For accumulated regions (e.g., a function called in a loop):

```c
EMONMarkerCreate("hot_loop_body");

for (int i = 0; i < N; i++) {
    EMONMarkerEnter("hot_loop_body");
    hot_loop_body();
    EMONMarkerLeave("hot_loop_body");
}

// Counts are accumulated across all iterations
EMON_DATA counts;
EMONReadMarkerCounts("hot_loop_body", &counts);
EMONDataPrintAll(counts);
EMONDataFree(&counts);
```

## EDP Event File Converter

`edp_events_to_xml.py` converts standard EDP event files (`.txt`) to EMON API XML configs:

```bash
# Basic conversion (events only, with default CPI/IPC/utilization metrics)
python3 edp_events_to_xml.py \
    /opt/intel/oneapi/vtune/2025.4/config/edp/icelake_server_events.txt \
    -o my_config.xml

# Include metrics from the EDP metric XML
python3 edp_events_to_xml.py \
    /opt/intel/oneapi/vtune/2025.4/config/edp/icelake_server_events.txt \
    --metrics /opt/intel/oneapi/vtune/2025.4/config/edp/icelake_server.xml \
    -o my_config.xml
```

Supported platforms (event files available in VTune 2025.4):
- Ice Lake Server
- Sapphire Rapids Server
- Emerald Rapids Server
- Granite Rapids Server
- Sierra Forest Server
- Grand Ridge Server

## Comparison

| | `perf_event_example` | `emon_region_example` |
|---|---|---|
| Driver required | No | Yes (SEP) |
| EDP compatible | No | Yes |
| Event types | Generic HW counters | Full Intel architectural events + uncore |
| TMA support | No | Yes (via `TOPDOWN.SLOTS:perf_metrics`) |
| Setup complexity | Minimal | Moderate (driver + XML config) |
| Use case | Quick spot-checks | Production profiling with full EDP reports |

## Tested On

- Intel Xeon Platinum 8380 (Ice Lake Server)
- Intel VTune 2025.4
- Linux 7.0.0-rc5+
