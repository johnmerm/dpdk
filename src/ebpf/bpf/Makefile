# Makefile for eBPF XDP program

CLANG ?= clang
LLVM_STRIP ?= llvm-strip
BPFTOOL ?= bpftool

INCLUDES := -I/usr/include -I/usr/include/x86_64-linux-gnu
CFLAGS := -O2 -g -Wall -target bpf $(INCLUDES)

TARGET = xdp_filter
BPF_OBJ = $(TARGET).o

.PHONY: all clean

all: $(BPF_OBJ)

$(BPF_OBJ): $(TARGET).c
	$(CLANG) $(CFLAGS) -c $< -o $@
	$(LLVM_STRIP) -g $@

clean:
	rm -f *.o *.ll
	rm -f *~

# Generate vmlinux.h if needed (requires running kernel with BTF)
vmlinux.h:
	$(BPFTOOL) btf dump file /sys/kernel/btf/vmlinux format c > vmlinux.h
