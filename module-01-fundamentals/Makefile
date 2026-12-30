# Module 01 Make targets
SHELL := /usr/bin/bash

CC = gcc
CFLAGS = -Wall -Wextra -O2
CFLAGS_EXTRA = -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wformat=2 -g -O2
CFLAGS_DEBUG = -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1 
OPATH = ./bin

.PHONY: create-test-file, compile-exercise-1, trace-exercise-1, perf-exercise-1, run-exercise-1, stats, clean

# Create test data files
BS ?= 1M
COUNT ?= 512
BUFFER ?= 1048576

create-test-file:
	@ [ -d data ] || mkdir data
	dd if=/dev/urandom of=data/bs$(BS)_count$(COUNT).bin bs=$(BS) count=$(COUNT)

# Exercise 1
DATA_PATH ?= data/bs1M_count512.bin

compile-exercise-1:
	@[ -d $(OPATH) ] || mkdir $(OPATH)
	$(CC) $(if $(EXTRA), $(CFLAGS_EXTRA), $(CFLAGS)) ex01-reader.c -o $(OPATH)/reader

trace-exercise-1:
	@strace -e trace=openat,read,close $(OPATH)/reader data/bs1M_count16.bin $(BUFFER)

perf-exercise-1:
	@/usr/bin/time -v $(OPATH)/reader $(DATA_PATH) $(BUFFER)

run-exercise-1:
	@echo "Pre-warm cache" && $(OPATH)/reader $(DATA_PATH) $(BUFFER)

	@for size in 32768 65536 131072 262144 524288 1048576 2097152 4194304; do \
		for run in {1..10}; do \
			echo "" && echo "Buffer size $${size}, run $${run}"; \
			$(OPATH)/reader $(DATA_PATH) $$size; \
		done; \
	done

# Utilities
stats:
	@echo "Stack limit $$(ulimit -s) KB"
	@echo "Max number FDs: $$(ulimit -n)"
	@echo "Cache sizes:"
	@lscpu -C
	@echo "Page size: $$(getconf PAGESIZE) B"

clean:
	rm -r $(OPATH)
