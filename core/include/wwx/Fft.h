#pragma once
#include "Common.h"
namespace wwx
{
/// Real FFT, power-of-two sizes. Immutable after construction, so one plan is shared by all voices;
/// callers supply the workspace.
class RealFft
{
public:
    explicit RealFft (int size);
    int size() const noexcept { return n; }
    /// in[n] -> re/im[n/2+1]. work must hold n doubles.
    void forward (const double* in, double* re, double* im, double* work) const noexcept;
    /// Exact inverse of forward().
    void inverse (const double* re, const double* im, double* out, double* work) const noexcept;
private:
    void complex (double* d) const noexcept;
    int n, h;
    std::vector<double> tw, rtw;
    std::vector<int> rev;
};
}
