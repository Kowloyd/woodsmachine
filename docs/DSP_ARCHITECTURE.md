# DSP architecture

```
MIDI / host -> Synth -> voice manager -> 16 x Voice ---------------------------+
                |  sequencer                | B Air -> A Physical -> D Exp -> C Spectral
                |  global modulation        | envelope, pan, filter, sends     |
                +-> alignment delay -> dry bus + FX rack -> DC block -> knee -> main
                                   \-> four optional engine buses
```

| Class | File | Role |
|---|---|---|
| `Synth` | Synth.h | Whole instrument, only entry point for a host: `prepare`, `setParam`, `process` |
| `Voice` | Voice.h | Four engine instances, routing, envelopes, matrix, MPE state |
| `PhysicalEngine`, `AirEngine`, `SpectralEngine`, `ExperimentalEngine` | same names | Engines A to D, each with `prepare / reset / setControls / render` |
| `ModMatrix`, `Envelope`, `lfoWave` | Modulation.h | Modulation |
| `Sequencer` | Sequencer.h | Steps, Euclid, Generative Wind |
| `EffectsRack`, `FxUnit` | Effects.h | Eight effects behind one interface |
| `ParamTable` | Params.h, ParamList.inl | Single registry of all parameters |
| `RtExchange` | RtExchange.h | Lock-free hand-over of pattern, LFO curves and tuning table |

All audio is 64-bit. The host's float buffers are converted only at the wrapper.

## Time structure

A host block is cut at every MIDI event and sequencer event, so both are sample-accurate, and again into control ticks of 16, 32 or 64 samples
(quality High, Standard, Eco at 48 kHz, scaled with the sample rate, at most 128). Modulation is evaluated once per tick; levels are interpolated inside it.

## Engine routing

| Mode | Behaviour |
|---|---|
| Parallel | All engines are heard; A, B and D also feed C through the input sends |
| Serial | B excites the bore of A, A excites the resonators of D, D feeds C. Only the last active engine is heard |
| Split | Two chains: A into C, and B into D |
| Hybrid | Parallel, plus B into A and A into D at reduced level |
| Feedback | Hybrid, plus the end of the chain returned to A, C and D |

Cross-modulation amounts (A>D FM, D>A breath, B>A breath, A>B AM) work in every mode at audio rate. Paths that run against the processing order are delayed by 128 samples.
Feedback passes a DC blocker, a tone low-pass and a saturator, with a gain of at most 0.95.

To add an engine or a routing, extend `Voice::render`; the engine interfaces do not change.

## Voices

Stealing is deterministic: released voices first (quietest), then the chosen priority. A stolen voice's last output value decays over a few milliseconds under the new note, which removes the click.
Mono, Legato and Unison keep the air column vibrating and return to the last held key.

## Latency

Only the spectral path has latency: the FFT size. With Latency Compensation on, the other engines are delayed by the same amount and the host is told; with it off, they respond at once and C sounds late. Oversampled effects add about 2 (2x) or 3 (4x) samples, which are not reported.

## Real-time safety

- Every buffer is allocated in `prepare`. A test replaces `operator new` and fails on any allocation during `process`.
- No locks, files or system calls on the audio thread. Loops are bounded.
- Denormals are flushed; engine outputs and feedback writes are checked for NaN and Inf.
- The output knee starts at 0.8 and cannot exceed full scale.
- FFT frames of simultaneous voices are staggered to spread the load.

## CPU

One core of the build machine (a shared cloud CPU), 48 kHz, 16 voices, Clang:

| Load | Share of real time |
|---|---|
| A Physical | 11 % |
| B Air | 6 % |
| C Spectral, fed by A | 21 % |
| D with all eight generators and multiphonics | 30 % |
| All eight effects | 3 % |
| Everything, Standard | 59 % |
| Everything, High with 4x effects | 99 % |
| Everything, Standard, 96 kHz | 119 % |

Run `wwx_bench` on your own machine for relevant numbers. At 96 kHz and above, use Eco, fewer voices or fewer generators.
