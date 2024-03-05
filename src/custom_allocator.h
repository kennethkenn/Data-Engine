#ifndef CUSTOM_ALLOCATOR_H
#define CUSTOM_ALLOCATOR_H

#include <atomic>
#include <cstddef>
#include <cstdint>

class CustomAllocator
{
public:
    explicit CustomAllocator(std::size_t pool_size_bytes = 1 << 20);
    ~CustomAllocator();

    void *allocate(std::size_t size);
    void deallocate(void *ptr);

private:
    std::uint8_t *pool_ = nullptr;
    std::size_t pool_size_ = 0;
    std::atomic<std::size_t> offset_{0};
};

#endif // CUSTOM_ALLOCATOR_H
