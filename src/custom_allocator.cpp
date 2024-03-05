#include "custom_allocator.h"

#include <new>

namespace
{
constexpr std::size_t kAlignment = 64;

std::size_t align_up(std::size_t value, std::size_t alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}
} // namespace

CustomAllocator::CustomAllocator(std::size_t pool_size_bytes)
{
    pool_size_ = align_up(pool_size_bytes, kAlignment);
    // Single pre-allocated pool to keep hot-path allocations deterministic.
    pool_ = static_cast<std::uint8_t *>(
        ::operator new(pool_size_, std::align_val_t{kAlignment}, std::nothrow));
}

CustomAllocator::~CustomAllocator()
{
    if (pool_)
    {
        ::operator delete(pool_, std::align_val_t{kAlignment});
    }
}

void *CustomAllocator::allocate(std::size_t size)
{
    if (!pool_ || size == 0)
    {
        return nullptr;
    }

    // Lock-free bump allocation with cache-line alignment.
    std::size_t aligned = align_up(size, kAlignment);
    std::size_t current = offset_.fetch_add(aligned, std::memory_order_relaxed);
    if (current + aligned > pool_size_)
    {
        return nullptr;
    }

    return pool_ + current;
}

void CustomAllocator::deallocate(void *ptr)
{
    (void)ptr;
}
