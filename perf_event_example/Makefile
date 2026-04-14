CC      = gcc
CFLAGS  = -Wall -Wextra -O2
LDFLAGS =

TARGET  = sample_workload
SRCS    = sample_workload.c perf_counter.c
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

%.o: %.c perf_counter.h
	$(CC) $(CFLAGS) -c -o $@ $<

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
