// The only file in the DSP core with CPU-specific code: flush-to-zero during audio processing.
#pragma once
#include <cstdint>
#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
 #define WWX_FTZ_X86 1
#elif defined(__aarch64__)
 #define WWX_FTZ_ARM 1
#endif
namespace wwx
{
class ScopedNoDenormals
{
public:
#if WWX_FTZ_X86
    ScopedNoDenormals() noexcept : old (_mm_getcsr()) { _mm_setcsr (old | 0x8040u); }
    ~ScopedNoDenormals() { _mm_setcsr (old); }
private:
    unsigned old;
#elif WWX_FTZ_ARM
    ScopedNoDenormals() noexcept { asm volatile ("mrs %0, fpcr" : "=r"(old)); const std::uint64_t n = old | (1ull << 24); asm volatile ("msr fpcr, %0" : : "r"(n)); }
    ~ScopedNoDenormals() { asm volatile ("msr fpcr, %0" : : "r"(old)); }
private:
    std::uint64_t old = 0;
#else
    ScopedNoDenormals() noexcept {}
#endif
public:
    ScopedNoDenormals (const ScopedNoDenormals&) = delete;
    ScopedNoDenormals& operator= (const ScopedNoDenormals&) = delete;
};
}
