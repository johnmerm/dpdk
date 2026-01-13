# DPDK application Makefile

APP = netwatch-dpdk

# Source files
SRCS = main.c packet_processor.c flow_tracker.c api_server.c

# Build directory
BUILDDIR = build

# DPDK configuration
PKGCONF ?= pkg-config

# Check if DPDK is installed
ifeq ($(shell $(PKGCONF) --exists libdpdk && echo 0),0)
	CFLAGS += -O3 $(shell $(PKGCONF) --cflags libdpdk)
	LDFLAGS += $(shell $(PKGCONF) --libs libdpdk)
	LDFLAGS += -pthread
else
$(error DPDK is not installed or pkg-config cannot find it)
endif

# Compiler flags
CFLAGS += -Wall -Wextra -I../common
CFLAGS += -D_GNU_SOURCE

# Object files
OBJS = $(SRCS:%.c=$(BUILDDIR)/%.o)

.PHONY: all clean

all: $(BUILDDIR) $(BUILDDIR)/$(APP)

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/$(APP): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)
	@echo "Built $(APP)"

$(BUILDDIR)/%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILDDIR)
	@echo "Cleaned build directory"

run: $(BUILDDIR)/$(APP)
	@echo "Note: This application requires root privileges and hugepages configured"
	@echo "Run with: sudo $(BUILDDIR)/$(APP) -l 0-1 -n 4"
