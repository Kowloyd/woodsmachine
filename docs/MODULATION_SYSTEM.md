# Modulation

32 slots, each with source, destination, amount, polarity, curve, smoothing and on/off. Any right-click on a knob offers "Modulate with".

- **Sources (32)**: LFO 1-4 and their phase-offset "R" outputs, Env 1-4, Random 1-2, S&H 1-2, Sequencer lanes 1-4, Velocity, Aftertouch, MPE Pressure / Slide / Pitch, Breath CC2, Mod Wheel, Expression, CC A, CC B, Audio Follower, Key Track.
- **Destinations (254)**: every continuous engine, voice, effect and sequencer parameter. The list is in PARAMETERS.md.
- **Polarity**: Unipolar 0..1, Bipolar -1..1, Inverted 1..0. **Curve**: linear, exponential, logarithmic, S, stepped (8 levels).

Amounts add up in the normalised range of the destination (logarithmic for times and frequencies) and are clamped to its limits. Smoothing is a one-pole with 1 to 400 ms; engines smooth again where a jump would click.

Voice destinations are evaluated per voice. Global destinations (effects, sequencer, master) follow the newest voice; with no voice sounding, the LFOs keep running from the global phase.

LFO waveforms are stateless functions of phase, so random shapes repeat exactly for the same note seed. "Custom" is a 32-point curve drawn with the mouse and stored in the preset.

Envelopes: attack, hold, decay, sustain, release, three curves, velocity sensitivity, loop (attack to decay) and tempo sync, which snaps each time to the nearest division. Envelope 1 is the amplifier.
