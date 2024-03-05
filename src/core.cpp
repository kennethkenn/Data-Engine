#include "core.h"
#include "assembly.h"

#include <algorithm>
#include <chrono>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <pthread.h>
#include <sched.h>
#endif

namespace
{
std::uint64_t now_ns()
{
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

std::uint64_t now_tsc()
{
    // Serialize before reading TSC to reduce out-of-order effects.
    hpde_lfence();
    return hpde_rdtsc();
}

double percentile(std::vector<double> values, double pct)
{
    if (values.empty())
    {
        return 0.0;
    }

    std::size_t idx = static_cast<std::size_t>((pct / 100.0) * (values.size() - 1));
    std::nth_element(values.begin(), values.begin() + idx, values.end());
    return values[idx];
}
} // namespace

CoreEngine::CoreEngine(Config config) : config_(config), allocator_(config.latency_capacity * sizeof(double))
{
    if (config_.worker_count == 0)
    {
        config_.worker_count = 1;
    }
    // Pre-allocate latency storage to avoid heap traffic in hot paths.
    latency_capacity_ = config_.latency_capacity;
    latencies_us_ = static_cast<double *>(allocator_.allocate(latency_capacity_ * sizeof(double)));
    if (latencies_us_)
    {
        for (std::size_t i = 0; i < latency_capacity_; ++i)
        {
            latencies_us_[i] = 0.0;
        }
    }
    else
    {
        latency_capacity_ = 0;
    }
}

void CoreEngine::start()
{
    if (running_.exchange(true))
    {
        return;
    }

    // Calibrate TSC frequency for cycle->time conversion.
    {
        auto chrono_start = std::chrono::steady_clock::now();
        std::uint64_t tsc_start = now_tsc();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::uint64_t tsc_end = now_tsc();
        auto chrono_end = std::chrono::steady_clock::now();
        double seconds = std::chrono::duration<double>(chrono_end - chrono_start).count();
        if (seconds > 0.0)
        {
            tsc_hz_ = static_cast<double>(tsc_end - tsc_start) / seconds;
        }
    }

    workers_.reserve(config_.worker_count);
    for (std::size_t i = 0; i < config_.worker_count; ++i)
    {
        auto worker = std::make_unique<Worker>();
        worker->thread = std::thread(&CoreEngine::worker_loop, this, worker.get());

#if defined(_WIN32)
        DWORD_PTR mask = (static_cast<DWORD_PTR>(1) << i);
        SetThreadAffinityMask(worker->thread.native_handle(), mask);
#elif defined(__linux__)
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(static_cast<int>(i), &cpuset);
        pthread_setaffinity_np(worker->thread.native_handle(), sizeof(cpu_set_t), &cpuset);
#endif

        workers_.push_back(std::move(worker));
    }
}

void CoreEngine::stop()
{
    if (!running_.exchange(false))
    {
        return;
    }

    for (auto &worker : workers_)
    {
        if (worker->thread.joinable())
        {
            worker->thread.join();
        }
    }
}

bool CoreEngine::submit(std::uint64_t sequence)
{
    WorkItem item;
    item.sequence = sequence;
    item.enqueue_ns = now_ns();
    item.enqueue_tsc = now_tsc();

    // Distribute work across worker queues.
    std::size_t index = submit_cursor_.fetch_add(1, std::memory_order_relaxed);
    Worker *worker = workers_.empty() ? nullptr : workers_[index % workers_.size()].get();
    if (!worker || !worker->queue.push(item))
    {
        dropped_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }

    submitted_.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void CoreEngine::submit_blocking(std::uint64_t sequence)
{
    WorkItem item;
    item.sequence = sequence;
    item.enqueue_ns = now_ns();
    item.enqueue_tsc = now_tsc();

    // Spin until the item is accepted without counting drops.
    for (;;)
    {
        std::size_t index = submit_cursor_.fetch_add(1, std::memory_order_relaxed);
        Worker *worker = workers_.empty() ? nullptr : workers_[index % workers_.size()].get();
        if (worker && worker->queue.push(item))
        {
            submitted_.fetch_add(1, std::memory_order_relaxed);
            return;
        }

        std::this_thread::yield();
    }
}

CoreEngine::Metrics CoreEngine::metrics() const
{
    Metrics result;
    result.submitted = submitted_.load(std::memory_order_relaxed);
    result.processed = processed_.load(std::memory_order_relaxed);
    result.dropped = dropped_.load(std::memory_order_relaxed);

    std::vector<double> snapshot;
    std::size_t count = latency_index_.load(std::memory_order_relaxed);
    if (count > latency_capacity_)
    {
        count = latency_capacity_;
    }
    if (count > 0 && latencies_us_)
    {
        snapshot.assign(latencies_us_, latencies_us_ + count);
    }

    if (snapshot.empty())
    {
        return result;
    }

    double sum = 0.0;
    double max_v = snapshot[0];
    for (double v : snapshot)
    {
        sum += v;
        if (v > max_v)
        {
            max_v = v;
        }
    }

    result.avg_us = sum / static_cast<double>(snapshot.size());
    result.p50_us = percentile(snapshot, 50.0);
    result.p99_us = percentile(snapshot, 99.0);
    result.p999_us = percentile(snapshot, 99.9);
    result.max_us = max_v;
    return result;
}

void CoreEngine::worker_loop(Worker *worker)
{
    for (;;)
    {
        WorkItem item;
        if (!worker->queue.pop(item))
        {
            if (!running_.load(std::memory_order_relaxed))
            {
                break;
            }

            std::this_thread::yield();
            continue;
        }

        // Simulated work payload for benchmarking.
        volatile std::uint64_t sink = item.sequence;
        for (std::size_t i = 0; i < config_.work_iterations; ++i)
        {
            sink = (sink * 1315423911u) ^ (sink + i);
        }

        (void)sink;
        double micros = 0.0;
        if (tsc_hz_ > 0.0)
        {
            std::uint64_t done_tsc = now_tsc();
            micros = (static_cast<double>(done_tsc - item.enqueue_tsc) / tsc_hz_) * 1e6;
        }
        else
        {
            std::uint64_t done_ns = now_ns();
            micros = static_cast<double>(done_ns - item.enqueue_ns) / 1000.0;
        }
        record_latency(micros);
        processed_.fetch_add(1, std::memory_order_relaxed);
    }
}

void CoreEngine::record_latency(double micros)
{
    std::size_t index = latency_index_.fetch_add(1, std::memory_order_relaxed);
    // Best-effort recording without synchronization on the hot path.
    if (latencies_us_ && index < latency_capacity_)
    {
        latencies_us_[index] = micros;
    }
}
