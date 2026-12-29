# Spectral engine

Each voice has its own STFT: Hann windows, FFT 512 to 4096, overlap 4x or 8x (8x is forced at High quality, 4x at Eco). Latency equals the FFT size.

Order of processing in one frame:

1. **Analysis**: magnitude and true frequency per bin (phase vocoder).
2. **Time**: a 64-frame history. Stretch slows the read head, which jumps forward when the history ends; Position reads the past.
3. **Blur and Freeze**: one leaky integrator. Freeze closes its input completely, and only after 0.18 s so a note can speak first. **Feedback** adds the previous output here, with gain compensation.
4. **Smear, Gate, Partial Extraction** (strongest 48 down to 1 peaks).
5. **Morph** (below).
6. **Remap**: formant shift through a smoothed envelope, harmonic and inharmonic resynthesis, pitch, frequency warp.
7. **Resynthesis** with identity phase locking around peaks where the transformation allows it.

With every control neutral the original transform is used unchanged. The output then matches the input to about 1e-15 apart from latency.

## Morphing

Source and target can be the live input, any of the 16 instruments, "Experimental Resonator" or "Abstract". Up to 64 partials are interpolated: amplitudes logarithmically, frequency ratios linearly, onset times per partial. Instrument spectra come from the same table as the physical models and move with pitch, because their formants stay fixed in Hz. With live input the breath and attack residue fades out as the position rises.

## Limits

Engine C is mono per voice (panned afterwards). Stretch works inside the 64-frame window (0.34 s at FFT 1024 and 48 kHz) and repeats material on long notes.
