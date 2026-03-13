CC ?= gcc
WINCC := x86_64-w64-mingw32-gcc
TARGET := log_analyzer
WIN_TARGET := log_analyzer.exe
LOG ?= access.log
THREADS ?= 4

BUILD_DIR := build
WIN_BUILD_DIR := build/windows

SRC := main_linux.c log_processor.c
OBJ := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC))
COMMON_FLAGS := -std=c11 -Wall -Wextra -pthread
RELEASE_FLAGS := -O2
DEBUG_FLAGS := -O0 -g -DDEBUG

WIN_SRC := windows/main_windows.c windows/log_processor_win.c windows/hash_table.c
WIN_OBJ := $(patsubst windows/%.c,$(WIN_BUILD_DIR)/%.o,$(WIN_SRC))
WIN_FLAGS := -std=c11 -Wall -Wextra -O2

.PHONY: all release debug windows run run1 run4 run-win benchmark clean rebuild help

all: release

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(WIN_BUILD_DIR):
	mkdir -p $(WIN_BUILD_DIR)

release: CFLAGS = $(COMMON_FLAGS) $(RELEASE_FLAGS)
release: $(BUILD_DIR)/$(TARGET)

debug: CFLAGS = $(COMMON_FLAGS) $(DEBUG_FLAGS)
debug: $(BUILD_DIR)/$(TARGET)

$(BUILD_DIR)/$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@

$(BUILD_DIR)/%.o: %.c log_processor.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

windows: $(BUILD_DIR)/$(WIN_TARGET)

$(BUILD_DIR)/$(WIN_TARGET): $(WIN_OBJ)
	$(WINCC) $(WIN_FLAGS) $(WIN_OBJ) -o $@

$(WIN_BUILD_DIR)/%.o: windows/%.c windows/hash_table.h windows/log_processor_win.h | $(WIN_BUILD_DIR)
	$(WINCC) $(WIN_FLAGS) -c $< -o $@

run: release
	./run.sh $(LOG) $(THREADS)

run1: release
	./run.sh $(LOG) 1

run4: release
	./run.sh $(LOG) 4

run-win: windows
	./run.sh --windows $(LOG)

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
	rm -rf $(BUILD_DIR)

rebuild: clean release

help:
	@echo "Targets available:"
	@echo "  make                -> compile release version (Linux)"
	@echo "  make debug          -> compile debug version (Linux)"
	@echo "  make windows        -> cross-compile Windows .exe (requires mingw)"
	@echo "  make run            -> compile and run with LOG=$(LOG) THREADS=$(THREADS)"
	@echo "  make run1           -> run with 1 thread"
	@echo "  make run4           -> run with 4 threads"
	@echo "  make run-win        -> cross-compile and run Windows .exe"
	@echo "  make benchmark      -> run 1, 2, 4 and 8 threads"
	@echo "  make clean          -> remove build/ directory"
	@echo "  make rebuild        -> clean and compile again"
	@echo ""
	@echo "Examples:"
	@echo "  make run LOG=access.log THREADS=4"
	@echo "  make benchmark LOG=access_large.log"
	@echo "  make run-win LOG=access.log"
