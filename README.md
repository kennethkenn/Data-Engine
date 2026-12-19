# High-Performance Data Engine (HPDE)

The High-Performance Data Engine (HPDE) is a low-latency, multi-threaded data processing system designed to interface directly with low-level hardware. It is built around lock-free concurrency, deterministic memory behavior, and minimal OS interference, with a focus on measuring tail latency (p99 / p99.9) as well as averages.

![HPDE latency benchmark](benchmark/image.png)

> Benchmark run with the included harness (`./hpde_benchmark --iterations 200000 --work 128 --workers 2 --no_drop`): roughly 750 µs average, 700 µs p50, 2.75 ms p99 and 3.18 ms p99.9 end-to-end per operation. Re-run on your own hardware for exact figures.

## Build Instructions

### Prerequisites

- C++20 compatible compiler (`clang++` preferred, or `g++`)
- CMake (version 3.16 or later)

### Steps

1. Clone the repository:

   ```bash
   git clone <repository-url>
   cd Data\ Engine
   ```

2. Create a build directory and navigate to it:

   ```bash
   mkdir build && cd build
   ```

3. Configure the project with CMake:

   ```bash
   cmake -S .. -B . -DCMAKE_BUILD_TYPE=Release
   ```

4. Build the project:

   ```bash
   cmake --build . --config Release
   ```

5. Run the benchmark:

   ```bash
   ./hpde_benchmark --iterations 200000 --work 128 --workers 2 --no_drop
   ```

## Project Structure

```
Data Engine/
|-- src/
|   |-- core.cpp
|   |-- core.h
|   |-- lock_free_queue.h
|   |-- custom_allocator.cpp
|   |-- custom_allocator.h
|   |-- assembly.S
|   |-- assembly.h
|   |-- assembly.asm
|   `-- benchmark.cpp
|-- python/
|   `-- run_benchmark.py
|-- CMakeLists.txt
`-- README.md
```

## Features

- **C++ Core Engine**:
  - Lock-free data structures
  - Custom memory allocator with preallocated pool
  - Fixed worker pool with per-worker queues
  - CPU affinity for worker threads (Windows/Linux)
- **x86-64 Assembly**:
  - Memory barriers (`lfence`, `sfence`, `mfence`)
  - Atomic primitive (`cmpxchg`)
  - Timestamp counter (`rdtsc`)
- **Python Control Layer**:
  - Benchmark orchestration script
  - Configuration via CLI flags

## Performance Goals

- Low, predictable end-to-end latency (tracked via avg, p50, p99 and p99.9)
- Lock-free concurrency
- Deterministic memory behavior
- Minimal OS interference

See the benchmark section above for measured numbers from the included harness.

## Testing & Validation

- Use microbenchmarks pinned to isolated cores.
- Measure p50, p99, and p99.9 latencies.
- Use hardware counters to track cache misses and false sharing.

## Benchmark CLI

```
hpde_benchmark [--iterations N] [--duration_ms N] [--work N] [--warmup N] [--workers N] [--no_drop] [--csv]
```

Outputs latency statistics (avg, p50, p99, p99.9, max) plus submitted/processed/dropped counts and ops/sec.
Use `--csv` for header + single-row CSV output.

## Deployment Guidelines

- Disable hyper-threading (if latency sensitive).
- Disable CPU power-saving states.
- Lock memory (`mlockall`).
- Run with real-time scheduling if permitted.
