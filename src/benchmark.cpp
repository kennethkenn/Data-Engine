#include "core.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <string>
#include <thread>

namespace
{
    struct Args
    {
        std::size_t iterations = 100000;
        std::size_t duration_ms = 0;
        std::size_t work_iterations = 64;
        std::size_t warmup = 1000;
        std::size_t workers = 1;
        bool no_drop = false;
        bool csv = false;
    };

    bool parse_size(const char *value, std::size_t &out)
    {
        if (!value)
        {
            return false;
        }

        char *end = nullptr;
        unsigned long long parsed = std::strtoull(value, &end, 10);
        if (end == value || *end != '\0')
        {
            return false;
        }

        out = static_cast<std::size_t>(parsed);
        return true;
    }

Args parse_args(int argc, char **argv)
{
    Args args;
    for (int i = 1; i < argc; ++i)
    {
            std::string arg = argv[i];
            if (arg == "--iterations" && i + 1 < argc)
            {
                parse_size(argv[++i], args.iterations);
            }
            else if (arg == "--duration_ms" && i + 1 < argc)
            {
                parse_size(argv[++i], args.duration_ms);
            }
            else if (arg == "--work" && i + 1 < argc)
            {
                parse_size(argv[++i], args.work_iterations);
            }
            else if (arg == "--warmup" && i + 1 < argc)
            {
                parse_size(argv[++i], args.warmup);
            }
            else if (arg == "--workers" && i + 1 < argc)
            {
                parse_size(argv[++i], args.workers);
            }
            else if (arg == "--no_drop")
            {
                args.no_drop = true;
            }
            else if (arg == "--csv")
            {
                args.csv = true;
            }
        else if (arg == "--help")
        {
            // Keep help text simple for CLI usage.
            std::cout << "Usage: hpde_benchmark [--iterations N] [--duration_ms N] "
                         "[--work N] [--warmup N] [--workers N] [--no_drop] [--csv]\n";
            std::exit(0);
        }
        }
        return args;
    }
} // namespace

int main(int argc, char **argv)
{
    Args args = parse_args(argc, argv);
    CoreEngine engine(CoreEngine::Config{args.workers, args.work_iterations});

    engine.start();

    // Warmup to stabilize caches and scheduling before measuring.
    for (std::size_t i = 0; i < args.warmup; ++i)
    {
        engine.submit(i);
    }

    std::cout << "Running benchmarks..." << std::endl;

    std::size_t submitted = 0;
    auto start = std::chrono::steady_clock::now();
    if (args.duration_ms > 0)
    {
        // Duration-based mode: submit until the time budget is exhausted.
        auto end_time = start + std::chrono::milliseconds(args.duration_ms);
        while (std::chrono::steady_clock::now() < end_time)
        {
            if (args.no_drop)
            {
                engine.submit_blocking(submitted);
                ++submitted;
            }
            else if (engine.submit(submitted))
            {
                ++submitted;
            }
            else
            {
                std::this_thread::yield();
            }
        }
    }
    else
    {
        // Iteration-based mode: submit a fixed number of items.
        while (submitted < args.iterations)
        {
            if (args.no_drop)
            {
                engine.submit_blocking(submitted);
                ++submitted;
            }
            else if (engine.submit(submitted))
            {
                ++submitted;
            }
            else
            {
                std::this_thread::yield();
            }
        }
    }

    engine.stop();

    CoreEngine::Metrics stats = engine.metrics();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - start)
                       .count();

    // Throughput computed from processed count over wall time.
    double elapsed_s = static_cast<double>(elapsed) / 1000.0;
    double ops = elapsed_s > 0.0 ? static_cast<double>(stats.processed) / elapsed_s : 0.0;

    if (args.csv)
    {
        std::ofstream ofile = std::ofstream("stats.csv");

        ofile << "elapsed_ms,submitted,processed,dropped,ops_per_sec,avg_us,p50_us,p99_us,p999_us,max_us\n";
        ofile << elapsed << "," << stats.submitted << "," << stats.processed << "," << stats.dropped << ","
              << ops << "," << stats.avg_us << "," << stats.p50_us << "," << stats.p99_us << ","
              << stats.p999_us << "," << stats.max_us << "\n";
        ofile.close();
    }
    else
    {
        std::cout << "Elapsed(ms): " << elapsed << "\n";
        std::cout << "Submitted:   " << stats.submitted << "\n";
        std::cout << "Processed:   " << stats.processed << "\n";
        std::cout << "Dropped:     " << stats.dropped << "\n";
        std::cout << "Ops/sec:     " << ops << "\n";
        std::cout << "Avg us:      " << stats.avg_us << "\n";
        std::cout << "P50 us:      " << stats.p50_us << "\n";
        std::cout << "P99 us:      " << stats.p99_us << "\n";
        std::cout << "P99.9 us:    " << stats.p999_us << "\n";
        std::cout << "Max us:      " << stats.max_us << "\n";
    }

    return 0;
}
