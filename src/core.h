#ifndef CORE_H
#define CORE_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "lock_free_queue.h"
#include "custom_allocator.h"

class CoreEngine
{
public:
    struct Config
    {
        std::size_t worker_count = 1;
        std::size_t work_iterations = 64;
        std::size_t latency_capacity = 200000;
    };

    struct Metrics
    {
        std::size_t submitted = 0;
        std::size_t processed = 0;
        std::size_t dropped = 0;
        double avg_us = 0.0;
        double p50_us = 0.0;
        double p99_us = 0.0;
        double p999_us = 0.0;
        double max_us = 0.0;
    };

    explicit CoreEngine(Config config = {});
    void start();
    void stop();
    bool submit(std::uint64_t sequence);
    void submit_blocking(std::uint64_t sequence);
    Metrics metrics() const;

private:
    struct Worker;
    static constexpr std::size_t kQueueSize = 1024;

    struct WorkItem
    {
        std::uint64_t sequence = 0;
        std::uint64_t enqueue_ns = 0;
        std::uint64_t enqueue_tsc = 0;
    };

    void worker_loop(Worker *worker);
    void record_latency(double micros);

    Config config_;
    std::atomic<bool> running_{false};
    struct Worker
    {
        std::thread thread;
        LockFreeQueue<WorkItem, kQueueSize> queue;
    };

    std::vector<std::unique_ptr<Worker>> workers_;
    std::atomic<std::size_t> submit_cursor_{0};

    CustomAllocator allocator_;
    double *latencies_us_ = nullptr;
    std::size_t latency_capacity_ = 0;
    std::atomic<std::size_t> latency_index_{0};
    std::atomic<std::size_t> submitted_{0};
    std::atomic<std::size_t> processed_{0};
    std::atomic<std::size_t> dropped_{0};
    double tsc_hz_ = 0.0;
};

#endif // CORE_H
