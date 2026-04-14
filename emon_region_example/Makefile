# EMON API Marker Mode Example
#
# Prerequisites:
#   - Intel VTune / SEP installed
#   - SEP driver loaded:  sudo /opt/intel/oneapi/vtune/2025.4/sepdk/src/insmod-sep -g $(id -gn)
#   - Or use driverless mode: add --driverless to <additional_options> in XML config

VTUNE_DIR    = /opt/intel/oneapi/vtune/2025.4
EMON_API_INC = $(VTUNE_DIR)/config/emon_api
EMON_API_LIB = $(VTUNE_DIR)/lib64

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -I$(EMON_API_INC)
LDFLAGS = -L$(EMON_API_LIB) -lprog_api -lstdc++ -Wl,-rpath,$(EMON_API_LIB)

TARGET  = sample_workload

all: $(TARGET)

$(TARGET): sample_workload.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Generate full EDP config from event file
EDP_EVENTS = $(VTUNE_DIR)/config/edp/icelake_server_events.txt
EDP_METRICS = $(VTUNE_DIR)/config/edp/icelake_server.xml

gen-full-config:
	python3 edp_events_to_xml.py $(EDP_EVENTS) \
		-o emon_api_config_full.xml \
		--output-file emon_output.dat

gen-full-config-with-metrics:
	python3 edp_events_to_xml.py $(EDP_EVENTS) \
		-o emon_api_config_full.xml \
		--output-file emon_output.dat \
		--metrics $(EDP_METRICS)

clean:
	rm -f $(TARGET) emon_output.dat emon_api_config_full.xml

.PHONY: all clean gen-full-config gen-full-config-with-metrics
