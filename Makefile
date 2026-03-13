CC ?= gcc
TARGET := log_analyzer
LOG ?= access.log
THREADS ?= 4

SRC := main_linux.c log_processor.c
OBJ := $(SRC:.c=.o)
COMMON_FLAGS := -std=c11 -Wall -Wextra -pthread
RELEASE_FLAGS := -O2
DEBUG_FLAGS := -O0 -g -DDEBUG

.PHONY: all release debug run run1 run4 benchmark clean rebuild help

all: release

release: CFLAGS = $(COMMON_FLAGS) $(RELEASE_FLAGS)
release: $(TARGET)

debug: CFLAGS = $(COMMON_FLAGS) $(DEBUG_FLAGS)
debug: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $(TARGET)

%.o: %.c log_processor.h
	$(CC) $(CFLAGS) -c $< -o $@

run: release
	./run.sh $(LOG) $(THREADS)

run1: release
	./run.sh $(LOG) 1

run4: release
	./run.sh $(LOG) 4

benchmark: release
	@if [ ! -f "$(LOG)" ]; then \
		echo "Log file not found: $(LOG)"; \
		exit 1; \
	fi
	@for t in 1 2 4 8; do \
		echo ""; \
		echo "===== Running with $$t thread(s) ====="; \
		./run.sh "$(LOG)" $$t; \
	done

clean:
	rm -f $(TARGET) $(OBJ)

rebuild: clean release

help:
	@echo "Targets available:"
	@echo "  make                -> compile release version"
	@echo "  make debug          -> compile debug version"
	@echo "  make run            -> compile and run with LOG=$(LOG) THREADS=$(THREADS)"
	@echo "  make run1           -> run with 1 thread"
	@echo "  make run4           -> run with 4 threads"
	@echo "  make benchmark      -> run 1, 2, 4 and 8 threads"
	@echo "  make clean          -> remove binary and objects"
	@echo "  make rebuild        -> clean and compile again"
	@echo ""
	@echo "Examples:"
	@echo "  make run LOG=access.log THREADS=4"
	@echo "  make benchmark LOG=access_large.log"