CC = gcc
CFLAGS = -std=c17 -Wall -Wextra -Wpedantic -O2 -pthread
CPPFLAGS = -Isrc -D_DEFAULT_SOURCE

TARGET = allocator_test
BENCHMARK = benchmark 

ALLOCATOR = src/allocator.c 
HEADER = src/allocator.h 
MAIN = src/main.c 
BENCHMARK_SRC = benchmarks/benchmark.c 

.PHONY: all run bench clean

all: $(TARGET) $(BENCHMARK)

$(TARGET): $(ALLOCATOR) $(MAIN) $(HEADER)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ALLOCATOR) $(MAIN) -o $(TARGET)

$(BENCHMARK): $(ALLOCATOR) $(BENCHMARK_SRC) $(HEADER)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ALLOCATOR) $(BENCHMARK_SRC) -o $(BENCHMARK)

run: $(TARGET)
	./$(TARGET)

bench: $(BENCHMARK)
	./$(BENCHMARK)

clean: 
	rm -f $(TARGET) $(BENCHMARK)
