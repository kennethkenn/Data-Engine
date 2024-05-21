#ifndef HPDE_ASSEMBLY_H
#define HPDE_ASSEMBLY_H

#include <cstdint>

extern "C"
{
    void hpde_lfence();
    void hpde_sfence();
    void hpde_mfence();
    std::uint64_t hpde_rdtsc();
    int hpde_cmpxchg64(std::uint64_t *address, std::uint64_t expected, std::uint64_t desired);
}

#endif // HPDE_ASSEMBLY_H
