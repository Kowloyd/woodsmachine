#include "wwx/Fft.h"
namespace wwx
{
RealFft::RealFft (int size) : n (size), h (size / 2), tw (static_cast<size_t> (size)), rtw (static_cast<size_t> (size + 2)), rev (static_cast<size_t> (h))
{
    for (int i = 0; i < h; ++i)
    {
        tw[size_t (2 * i)] = std::cos (kTwoPi * i / h); tw[size_t (2 * i + 1)] = -std::sin (kTwoPi * i / h);
        int r = 0; for (int b = 1, v = i; b < h; b <<= 1, v >>= 1) r = (r << 1) | (v & 1);
        rev[size_t (i)] = r;
    }
    for (int i = 0; i <= h; ++i) { rtw[size_t (2 * i)] = std::cos (kTwoPi * i / n); rtw[size_t (2 * i + 1)] = -std::sin (kTwoPi * i / n); }
}

void RealFft::complex (double* d) const noexcept
{
    for (int i = 0; i < h; ++i) { const int r = rev[size_t (i)]; if (r > i) { std::swap (d[2 * i], d[2 * r]); std::swap (d[2 * i + 1], d[2 * r + 1]); } }
    for (int i = 0; i < h; i += 2)
    {
        double* a = d + 2 * i; const double r = a[2], m = a[3];
        a[2] = a[0] - r; a[3] = a[1] - m; a[0] += r; a[1] += m;
    }
    for (int len = 4; len <= h; len <<= 1)
    {
        const int half = len / 2, step = h / len;
        for (int i = 0; i < h; i += len)
        {
            double* a = d + 2 * i; double* b = a + 2 * half; const double* t = tw.data();
            for (int j = 0; j < half; ++j, a += 2, b += 2, t += 2 * step)
            {
                const double r = b[0] * t[0] - b[1] * t[1], m = b[0] * t[1] + b[1] * t[0];
                b[0] = a[0] - r; b[1] = a[1] - m; a[0] += r; a[1] += m;
            }
        }
    }
}

void RealFft::forward (const double* in, double* re, double* im, double* w) const noexcept
{
    std::memcpy (w, in, sizeof (double) * size_t (n));
    complex (w);
    re[0] = w[0] + w[1]; im[0] = 0; re[h] = w[0] - w[1]; im[h] = 0;
    for (int k = 1; k < h; ++k)
    {
        const double ar = w[2 * k], ai = w[2 * k + 1], br = w[2 * (h - k)], bi = -w[2 * (h - k) + 1];
        const double er = 0.5 * (ar + br), ei = 0.5 * (ai + bi), dr = 0.5 * (ar - br), di = 0.5 * (ai - bi);
        const double c = rtw[size_t (2 * k)], s = rtw[size_t (2 * k + 1)]; // odd part = -i*d
        re[k] = er + di * c + dr * s; im[k] = ei + di * s - dr * c;
    }
}

void RealFft::inverse (const double* re, const double* im, double* out, double* w) const noexcept
{
    // Conjugate trick: the inverse complex FFT is conj(FFT(conj(x)))/h.
    for (int k = 0; k < h; ++k)
    {
        const double ar = re[k], ai = k == 0 ? 0.0 : im[k], br = re[h - k], bi = k == 0 ? 0.0 : -im[h - k];
        const double er = 0.5 * (ar + br), ei = 0.5 * (ai + bi), dr = 0.5 * (ar - br), di = 0.5 * (ai - bi);
        const double c = rtw[size_t (2 * k)], s = -rtw[size_t (2 * k + 1)];
        const double orr = dr * c - di * s, oi = dr * s + di * c;
        w[2 * k] = er - oi; w[2 * k + 1] = -(ei + orr);
    }
    complex (w);
    const double g = 1.0 / h;
    for (int i = 0; i < h; ++i) { out[2 * i] = w[2 * i] * g; out[2 * i + 1] = -w[2 * i + 1] * g; }
}
}
