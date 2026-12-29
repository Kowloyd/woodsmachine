#include "wwx/Instruments.h"
namespace wwx
{
namespace
{
using E = Excitation; using B = Bore;
// Radii and ranges follow published organological dimensions; cut-offs follow Benade's lattice measurements
// (about 1.5 kHz clarinet, 1.2 kHz oboe, 0.4 kHz bassoon) and are scaled by size inside each family.
const InstrumentSpec specs[16] {
//  name                 excitation     bore               lo   hi  radius  taper  reedHz  Q  offs  slope   hole   noise att  body formants                                             gain
  { "Piccolo",            E::AirJet,     B::Open,           74, 108, .0055, 0,     0,    0,   0,   0,     5200, .30, .5, {{{1800, .3, 1.5}, {3600, .5, 1.5}, {6000, .2, 1.5}}},  0.199 },
  { "Concert Flute",      E::AirJet,     B::Open,           60,  96, .0095, 0,     0,    0,   0,   0,     3000, .34, .8, {{{800, .4, 1.2}, {1700, .3, 1.5}, {3200, .2, 1.5}}},  0.184 },
  { "Alto Flute",         E::AirJet,     B::Open,           55,  91, .0130, 0,     0,    0,   0,   0,     2100, .42, 1., {{{560, .5, 1.2}, {1200, .3, 1.5}, {2300, .2, 1.5}}},  0.178 },
  { "Bass Flute",         E::AirJet,     B::Open,           48,  84, .0160, 0,     0,    0,   0,   0,     1500, .52, 1.3,{{{380, .6, 1.2}, {900, .3, 1.5}, {1800, .2, 1.5}}},  0.170 },
  { "Bb Clarinet",        E::SingleReed, B::ClosedCylinder, 50,  94, .0074, 0,     2400, 3.,  .70, -.32,  1500, .12, .8, {{{1500, .4, 1.2}, {3000, .3, 1.5}, {4500, .1, 2}}},  0.333 },
  { "A Clarinet",         E::SingleReed, B::ClosedCylinder, 49,  93, .0074, 0,     2250, 3.,  .70, -.31,  1380, .13, .85,{{{1350, .5, 1.2}, {2700, .25, 1.5}, {4200, .1, 2}}},  0.317 },
  { "Bass Clarinet",      E::SingleReed, B::ClosedCylinder, 34,  80, .0115, 0,     1600, 2.5, .72, -.30,  850,  .16, 1.2,{{{420, .6, 1.2}, {1100, .4, 1.5}, {2300, .2, 2}}},  0.317 },
  { "Contrabass Clarinet",E::SingleReed, B::ClosedCylinder, 22,  68, .0155, 0,     1000, 2.,  .74, -.28,  520,  .2,  1.7,{{{220, .7, 1.}, {620, .5, 1.5}, {1500, .2, 2}}},  0.351 },
  { "Oboe",               E::DoubleReed, B::Cone,           58,  91, .0042, .37,   3300, 4.,  .62,  .46,  1250, .08, .6, {{{1100, 1.1, 2.2}, {2900, .8, 2.5}, {4800, .2, 2}}},  0.620 },
  { "English Horn",       E::DoubleReed, B::Cone,           52,  81, .0052, .38,   2700, 4.,  .63,  .44,  930,  .09, .7, {{{900, 1.1, 2.}, {2100, .6, 2.3}, {3600, .15, 2}}},  0.582 },
  { "Bassoon",            E::DoubleReed, B::Cone,           34,  75, .0080, .39,   1700, 3.,  .65,  .42,  430,  .12, 1.1,{{{480, 1.3, 1.8}, {1150, .6, 2.}, {2700, .15, 2}}},  0.687 },
  { "Contrabassoon",      E::DoubleReed, B::Cone,           22,  58, .0120, .40,   1100, 2.5, .67,  .40,  290,  .18, 1.6,{{{260, 1.2, 1.6}, {620, .8, 2.}, {1600, .2, 2}}},  0.727 },
  { "Soprano Sax",        E::SingleReed, B::Cone,           56,  88, .0110, .41,   2600, 2.2, .70,  .34,  1500, .12, .7, {{{1300, .7, 1.4}, {2600, .5, 1.6}, {4300, .2, 2}}},  0.630 },
  { "Alto Sax",           E::SingleReed, B::Cone,           49,  81, .0145, .42,   2100, 2.,  .70,  .33,  1050, .14, .8, {{{850, .8, 1.3}, {1800, .5, 1.6}, {3400, .2, 2}}},  0.591 },
  { "Tenor Sax",          E::SingleReed, B::Cone,           44,  76, .0190, .43,   1700, 1.8, .71,  .32,  780,  .18, 1., {{{560, .9, 1.2}, {1350, .5, 1.5}, {2700, .2, 2}}},  0.578 },
  { "Baritone Sax",       E::SingleReed, B::Cone,           36,  69, .0260, .44,   1300, 1.6, .72,  .31,  560,  .2,  1.3,{{{360, 1., 1.2}, {950, .6, 1.5}, {2100, .2, 2}}},  0.584 },
};

const NaturalTone tones[16] {
    { 0.0, { 587, 926, 1459, 2299, 3623, 5711, 9000 }, { -6.2, -2.0, 1.6, 0.1, -4.5, -1.7, 9.0 }, { 0.832, 0.683, 0.571, 0.575, 1.181, 1.197, 1.005 } }, // Piccolo
    { 0.0, { 262, 472, 851, 1534, 2767, 4991, 9000 }, { -10.9, -4.4, -2.1, -4.8, -8.0, 2.4, 9.0 }, { 1.767, 1.282, 1.155, 0.941, 1.503, 2.798, 2.382 } }, // Concert Flute
    { 0.0, { 196, 356, 647, 1176, 2137, 3883, 7056 }, { -15.0, -8.8, -6.3, -8.5, -10.8, -2.5, 9.0 }, { 3.344, 2.000, 2.116, 1.676, 2.991, 4.961, 3.880 } }, // Alto Flute
    { 0.0, { 131, 238, 432, 785, 1426, 2592, 4709 }, { -16.0, -13.5, -9.5, -11.4, -14.6, -11.4, 9.0 }, { 4.980, 2.800, 3.443, 2.322, 3.578, 8.348, 4.961 } }, // Bass Flute
    { -0.8, { 147, 267, 485, 881, 1601, 2909, 5286 }, { -8.6, -5.5, -3.8, -1.2, -0.3, -2.1, 8.1 }, { 1.141, 0.900, 0.799, 0.698, 0.568, 0.424, 0.419 } }, // Bb Clarinet
    { -0.8, { 139, 252, 458, 832, 1511, 2746, 4989 }, { -9.1, -6.5, -4.3, -2.0, -1.3, -2.1, 5.4 }, { 1.400, 1.100, 0.975, 0.862, 0.707, 0.517, 0.564 } }, // A Clarinet
    { -0.8, { 58, 106, 192, 350, 635, 1154, 2098 }, { -16.0, -15.0, -7.7, -9.6, 1.2, -4.2, 2.6 }, { 6.798, 2.456, 1.458, 1.256, 1.231, 0.627, 0.588 } }, // Bass Clarinet
    { -1.2, { 45, 76, 129, 217, 367, 621, 1049 }, { -16.0, -6.0, -4.3, -5.8, 9.4, -4.0, 9.0 }, { 1.058, 1.996, 0.600, 0.282, 0.237, 0.153, 0.104 } }, // Contrabass Clarinet
    { 1.2, { 233, 424, 770, 1398, 2541, 4618, 8391 }, { -16.0, -14.2, -0.7, 4.6, 5.2, 8.9, 9.0 }, { 0.975, 0.848, 0.814, 0.542, 0.490, 0.268, 0.323 } }, // Oboe
    { 1.8, { 165, 299, 544, 989, 1797, 3265, 5933 }, { -16.0, -16.0, -4.7, 6.6, 1.8, 9.0, 9.0 }, { 1.464, 1.032, 1.146, 0.911, 0.619, 0.630, 0.341 } }, // English Horn
    { 1.8, { 58, 106, 192, 350, 635, 1154, 2098 }, { -16.0, -16.0, -15.4, -4.5, 3.9, 2.9, 9.0 }, { 11.338, 3.610, 2.080, 2.112, 1.201, 0.816, 0.646 } }, // Bassoon
    { 2.4, { 45, 76, 129, 217, 367, 621, 1049 }, { -16.0, -16.0, -4.0, -3.3, 12.0, 4.9, 9.0 }, { 6.390, 7.972, 2.122, 0.903, 0.685, 0.512, 0.335 } }, // Contrabassoon
    { 2.4, { 208, 377, 686, 1246, 2264, 4114, 7475 }, { -16.0, -10.4, -3.1, -2.1, -0.2, 3.0, 9.0 }, { 2.540, 2.204, 2.307, 1.779, 1.418, 1.198, 0.791 } }, // Soprano Sax
    { 2.4, { 139, 252, 458, 832, 1511, 2746, 4989 }, { -16.0, -14.4, -6.7, -5.1, -1.8, -0.6, 9.0 }, { 3.378, 2.965, 3.517, 2.652, 2.352, 1.850, 1.303 } }, // Alto Sax
    { 2.4, { 104, 189, 343, 623, 1132, 2057, 3738 }, { -16.0, -14.1, -8.8, -6.0, -1.6, -1.6, 9.0 }, { 3.667, 3.226, 3.924, 2.935, 3.034, 1.980, 1.607 } }, // Tenor Sax
    { 2.4, { 65, 119, 216, 392, 713, 1296, 2355 }, { -16.0, -16.0, -10.9, -7.2, 0.7, -3.4, 9.0 }, { 6.186, 3.106, 3.325, 2.876, 2.962, 1.932, 1.528 } }, // Baritone Sax
};
}

const NaturalTone& naturalTone (int i) noexcept { return tones[std::clamp (i, 0, 15)]; }

double targetDb (int i, double f, int h) noexcept
{
    // Source-filter description: slope above a corner, a weak fundamental below the main formant, and formant bumps.
    auto up = [f] (double corner, double slope) { return -slope * std::max (0.0, std::log2 (f / corner)); };
    auto down = [f] (double corner, double slope) { return -std::min (20.0, slope * std::max (0.0, std::log2 (corner / f))); };
    auto bump = [f] (double hz, double g) { const double x = std::log2 (f / hz) / 0.45; return g * std::exp (-x * x); };
    const double o = std::log2 (double (h));
    if (i == 0) return -4 * o + up (1800, 12);
    if (i < 4) { static constexpr double c[] { 0, 950, 720, 520 }; return -3.5 * o + up (c[i], 11); }
    if (i < 8) { static constexpr double c[] { 1500, 1380, 900, 560 }; const double k = c[i - 4]; return -3 * o + up (k, 11) + down (k * 0.12, 2) - (h % 2 == 0 ? 26 * clamp (1 - f / (k * 2.2), 0, 1) : 0); }
    if (i == 8) return down (900, 6.5) + up (1300, 11) + bump (1100, 2) + bump (2900, 7);
    if (i == 9) return down (780, 6) + up (1050, 12.5) + bump (930, 2) + bump (2200, 5);
    if (i == 10) return down (430, 6) + up (560, 13) + bump (1150, 6);
    if (i == 11) return down (240, 5) + up (350, 11) + bump (650, 5);
    static constexpr double lo[] { 520, 400, 300, 220 }, hi[] { 1350, 980, 720, 520 }; const int k = std::clamp (i, 12, 15) - 12;
    return down (lo[k], 3.5) + up (hi[k], 9) + bump (hi[k] * 2.3, 3) - o;
}

const InstrumentSpec& instrument (int i) noexcept { return specs[std::clamp (i, 0, 15)]; }

double profileRatio (int p, int h) noexcept
{
    if (p < 16) return h;
    if (p == 16) return h * std::sqrt (1.0 + 0.012 * h * h) / std::sqrt (1.012); // stiff-bar like stretching
    return std::pow (h, 1.18 + 0.09 * hashNoise (h, 77));                       // deliberately irregular
}

double profileAmplitude (int p, int h, double f0) noexcept
{
    if (p >= 16)
    {
        const double comb = 0.55 + 0.45 * std::cos (h * (p == 16 ? 1.9 : 2.73));
        return comb * std::pow (h, p == 16 ? -0.7 : -0.45);
    }
    return dbToGain (targetDb (p, f0 * h, h)); // the morph system and the physical models share one spectral description
}

double profileOnset (int p, int h) noexcept
{
    const double base = p < 16 ? 0.012 * specs[p].attack : 0.03;
    return base * (1.0 + 0.35 * (h - 1));
}
}
