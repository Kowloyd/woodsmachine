# Physical modeling

The models are physically inspired, not exact simulations. This page says what is modelled and what is approximated.

## Families

| Family | Bore | Exciter | Consequence |
|---|---|---|---|
| Flutes | Open cylinder, loop of one period | Air jet | All harmonics; overblows at the octave |
| Clarinets | Closed cylinder, inverted loop of half a period | Single reed | Odd harmonics dominate; overblows at the twelfth |
| Oboes, bassoons | Cone | Double reed | All harmonics, narrow opening, strong formants |
| Saxophones | Cone, wider | Single reed | All harmonics, softer closing |

Within a family every instrument has its own radius, blowing ratio, reed resonance, reflection curve, tone-hole cut-off, noise, speaking time and three body formants (`Instruments.cpp`). These values follow typical published dimensions and were adjusted by measurement for stable tone.

## Bore

Digital waveguide with third-order Lagrange delay. Losses are a one-pole low-pass (walls and radiation) and a 6 Hz DC blocker. Their exact phase delay is subtracted from the loop length, so tuning does not depend on the sample rate.

- **Length** changes the sounding pitch. **Diameter** changes losses, body and the end correction (0.61 x radius). **Taper** moves the blowing ratio of cones and adds even harmonics to cylinders.
- **Tone holes**: one shunt scattering junction, `r = -g / (2 + g)`, applied to both travelling waves. A full hole network is approximated by this junction plus the lattice cut-off filter.
- **Cone**: the equivalent cylindrical loop with a blowing-point ratio (Scavone's formulation). The ratios used (0.37 to 0.44) are larger than geometric truncation because smaller values lock onto upper registers with this loss model.

## Exciters

- **Single reed**: reflection table `offset + slope * dp`, driven partly through a second-order reed resonance. Blowing pressure is scaled by the closing pressure, so stiffness and opening do not silence the note.
- **Double reed**: the same with an extra `dp * |dp|` term for the Bernoulli loss in the narrow channel.
- **Air jet**: delay of about half a period into a saturating flow curve. Jet Velocity shortens the delay and favours the octave; Jet Position shifts the curve and adds even harmonics.

## Natural tone

A plain waveguide has the right harmonics but the wrong balance. Two stages after the bore correct this (*Natural Tone*, 100 % by default):

1. a waveform curve that grows with breath, so soft notes are round and loud notes bright;
2. seven fixed resonance bands per instrument, the acoustic "body" of the radiated sound, and a level table that evens out the registers.

The values in `Instruments.cpp` were fitted offline to `targetDb()`, a source-filter description of each instrument (slope above the tone-hole cut-off, weak fundamental below the main formant of double reeds, formant bumps, missing even harmonics of clarinets). These targets describe typical orchestral spectra **from general acoustics literature, not measurements of particular recordings**.

Weighted distance to the target, 12 harmonics over the range, before and after: flutes 4-7 to 3-4 dB, clarinets 17-18 to 2.4-7.5 dB, double reeds 11-16 to 5-7 dB, saxophones about 11 to 2.5-3.4 dB. The largest remaining errors are in the two contrabass instruments.

## Human feel

*Human Feel* adds slow drift of breath and pitch (a few cents), a slight approach from below, attack and colour differences between notes, breath noise that pulses with the tone, and a short disturbance at slurred finger changes. Vibrato moves pitch as well as pressure, most on saxophones. At 0 % every note is identical and straight.

## From realism to experiment

*Wild* (`pWild`) is one control across the whole range. As it rises it loosens intonation, lets reed, jet and bore wander, adds noise and fades the natural-tone stage. Above 40 % the air column splits into a second, inharmonic one. Assign it to the mod wheel or aftertouch to move there while playing.

## Player intonation

Real players correct pitch by ear. The model measures the period of its own output and trims the bore within 1.5 semitones. With Human Feel at 0 the 16 instruments measure within about 2.5 cents of the target after the attack; lower the control for a raw, unstable instrument. Tracking pauses for multiphonics, growl, glissando and partially open holes.

## Articulations

Sustain plus 22: Legato, Staccato, Marcato, Tongued Attack, Soft Attack, Flutter Tongue, Double Tongue, Growl, Multiphonics, Overblowing, Harmonic Register, Key Clicks, Breath Attack, Pitch Glissando, Fortepiano, Tremolo, Sforzando, Crescendo, Decrescendo, Swell, Gliss From Note, Chromatic Run. They act on breath pressure, noise, register or bore length, not on the finished sound.

- **Multiphonics** add a second, inharmonically tuned column driven by the same breath. The two modulate each other and create combination tones.
- **Fortepiano**: a full attack, a fall to *Fp Level* within *Fp Drop Time*, then an optional *Fp Crescendo* over *Fp Swell Time*. Breath stays just above the speaking threshold; loudness and brightness carry the rest, so the pitch holds in piano.
- **Sforzando**: a shorter, sharper accent that settles at a normal level. *Articulation Amount* sets its strength. Both accents last longer on low notes, which need more time to speak.
- **Tremolo**: alternates between the played note and *Tremolo Interval* (+-12 semitones) on one breath. *Tremolo Rate* counts full alternations per second; with Sync on, *Tremolo Note Value* is the length of each note.
- **Crescendo, Decrescendo, Swell**: one held note moves between *Soft Level* and full over *Cresc Time*; Swell goes up and back (messa di voce). Loudness, brightness and breath change together. *Amount* sets the top. A soft level of 0 % fades to nothing.
- **Pitch Glissando** slides into the note, **Gliss From Note** holds it for *Gliss Delay* and then slides away, **Chromatic Run** arrives through every semitone like fast fingers. *Gliss Range* sets direction and distance, *Gliss Time* the duration.
- These act on engine A only. Accents and the tremolo start again with each tongued note, not on slurred notes in Mono or Legato mode.
- **Overblowing** flips the register when breath passes a threshold, with hysteresis. Registers are set as divisions of the column (3, 5, 7 for clarinets; 2, 3, 4 otherwise), not by simulating a register key.
- **Keyswitches** (off by default): MIDI notes 12 to 34 select the 23 articulations in menu order; with keyswitches on, those low keys do not sound.
