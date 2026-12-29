# Sequencer

Each of 32 steps has on/off, note (+-24), velocity, gate (up to 2 steps), probability, ratchet (1-8), four lane values and one parameter lock. Drag in the grid; double-click or Alt-click resets a cell.

- **Run mode**: *Held Keys* runs while a key is down and transposes to it (C4 = MIDI 60 = as written). *Transport* follows the host, the internal clock or MIDI clock; keys then play normally on top.
- **Lanes** have their own lengths (polyrhythm) and are modulation sources.
- **Euclidean** mode replaces the on/off row. **Swing** delays every second step.
- **Lock**: right row of the grid. The parameter takes the locked value while the step is active.
- **Scale** other than Chromatic also quantizes written notes.

Events are placed to within one sample at any block size. Random decisions are hashes of step number and seed, so a pattern repeats exactly and locating in the host gives the same notes again.

## Generative Wind

The seed creates a "gene" (pitch, rhythm, velocity, lanes) for every step. On each pass some genes mutate.

| Control | Effect |
|---|---|
| Density, Complexity | How many steps sound; low complexity favours strong beats, high allows ratchets |
| Randomness | From a smooth melodic arch to independent pitches |
| Evolution, Repetition | Share of genes that mutate per pass, and how strongly that is held back |
| Variation | Size of a mutation |

Evolution returns to its start after 64 passes, which keeps any position computable without playing up to it.
