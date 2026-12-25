# Architecture

## 1. DSP architecture
Everything below `Source/Plugin` and `Source/GUI` is plain C++20 with no JUCE include. `wp::Engine` takes a flat array of 632 parameter values, timestamped events and a transport, and writes stereo audio.

Two rates: audio rate for friction, impacts, modes, coupling and feedback; control rate (16-64 samples at 48 kHz, set by the quality mode) for modulation, water and modal coefficients. Control ticks, MIDI events and sequencer steps split the block, so timing does not depend on the host's block size.

## 2. Signal flow
```
MIDI / host clock / MIDI clock
   -> chord hold -> arpeggiator / sequencer -> voice allocation (16)
        per voice:
          LFOs, envelopes, matrix, expression, step lanes -> effective parameters -> spectral morph
          bow | strike | rub | pluck  -> force per rod
                 v
          16 rods x up to 10 modes  <-> rod network
                 ^v                 <-> body: 1 cavity + 11 plate modes
          water (slosh, turbulence, chaos) -> frequency, damping, gain, coupling
          resonance feedback: output -> delay -> filter -> bounded curve -> selected rods
   -> grain cloud -> drive -> filter/EQ -> shifter/modulated feedback -> delay -> three spaces
   -> freeze -> spatializer -> width -> DC block -> limiter (0.98)
```
Four effect orders are available (Serial, Space First, Parallel Space, Drive Last).

## 3. Classes
| Area | Main types |
|---|---|
| `Core` | `Engine`, `Event`, `Transport`, `Telemetry` (lock-free data for the GUI) |
| `Parameters` | `ParameterList.h` is the single table behind engine, automation, presets, randomizer and GUI |
| `VoiceManager` | `Voice` |
| `DSP` | `RodBank`, `ResonatorBody`, `BowModel`, `PulseBank` (strike + pluck), `RubModel`, `WaterMotion`, `InharmonicSpectrum`, `ResonanceNetwork`, `applyMorph` |
| `Effects` | `EffectsChain`, `Fdn` (three voicings), `SpectralFreeze`, `FreqShifter`, `ResonanceDelay`, `GrainCloud`... |
| `Presets` | factory bank, text serialiser, `randomiseMusically`, `autoLevel` |
| `Plugin`, `GUI` | `WaterphoneProcessor`, `PresetManager`, `WaterphoneEditor`, ten pages |

## 4. Rods
Clamped-free Euler-Bernoulli bars: `f = (bL)^2 / (2 pi L^2) * (d/4) * sqrt(E/rho)`, with mode ratios 1 : 6.27 : 17.5 : 34.4 and a Timoshenko-style lowering for thick, short rods. The note sets the first rod; other rods follow from the layout (`f ~ d / L^2`). *Keep Pitch* off lets length, thickness, density and stiffness move the pitch as they physically would.

A 0.3 m, 3 mm steel rod really has its fundamental near 23 Hz. For playability the note is mapped to mode 1, so the instrument is a scaled waterphone.

Each mode is a damped complex rotation. Its radius is always below 1, so changing frequency at any speed cannot make it unstable. Forces are projected on each mode by the bar's mode shape at the contact point, so bowing at a node really silences that mode.

Material, density, stiffness, HF damping, partial distribution and stability are set for the whole collection; length, thickness, damping, intensity and position can also be set per rod.

## 5. Body
Mode 0 is a Helmholtz cavity whose volume shrinks as water is added. The others are clamped circular-plate modes from diameter and thickness, lowered by water load. Coupling runs both ways.

## 6. Water
The first sloshing mode of a round basin, reduced to two damped oscillators driven by rocking, rotation and gusts. Rod *r* sees `x cos(a) + y sin(a)` at its own angle, plus its own turbulence and, in two profiles, a Lorenz component. Height changes frequency, damping, level, spectrum and coupling. **This is a reduced-order approximation, not a fluid solver.**

## 7. Excitation
- **Bow**: friction `2n / (1 + n^2)` of relative speed at the contact point. The falling part of the curve feeds energy to the rod. Force is bounded.
- **Strike**: raised-cosine contact pulses, seven patterns, with a body thump.
- **Rub**: random slips plus band-limited friction noise with an irregular envelope.
- **Pluck**: slow load and fast release.

## 8. Stability
1. Rod-rod and rod-body coupling are symmetric springs applied as kick-then-rotate, which conserves energy. Stiffness is limited relative to the lowest rod frequency. (Tests caught two real energy leaks here during development.)
2. Everything that can add energy passes through `x / (1 + |x|)`.
3. A governor adds damping when a voice's modal energy exceeds its limit.
4. Reverb feedback matrices are lossless, all loops have gain below 1, and the output limiter ends at 0.98.
5. Non-finite states reset the voice.

## 9. CPU
16 bowed voices, 16 rods each, 48 kHz, one core of a 2.6 GHz Xeon, reverb on:

| Mode | Modes per rod | Rods | Baseline build | AVX2 build |
|---|---|---|---|---|
| ECO | 4 | 8 | 15 % | 10 % |
| NORMAL | 6 | 16 | 32 % | 22 % |
| HIGH | 8 | 16 + 2x drive oversampling | 35 % | 24 % |
| ULTRA | 10 | 16, 2x control rate + oversampling | 48 % | 34 % |

One voice in NORMAL: 3 %. Idle: 0.2 %. Mode groups that have decayed, or lie above the audible limit, are skipped; finished voices are freed.

NORMAL to HIGH costs little because rods are processed in groups of 16 and much of the work per voice is shared.

## 10. Build
One CMake project: `waterphone_core` (static library), the JUCE plugin, tests and tools. macOS builds universal binaries. CI covers macOS, Windows and Linux.

## 11. Tests
- `waterphone_tests`: 136 checks on physics, stability, timing, effects, presets and heap use in the audio callback.
- `waterphone_ui_test`: opens the real editor, visits every page, and exercises presets, undo, A/B, randomizer and MIDI learn.
- `waterphone_host_test`: loads the built VST3 as a DAW does.
- `waterphone_render`: WAV files for listening and analysis.
