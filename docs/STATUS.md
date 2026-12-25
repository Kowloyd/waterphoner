# Status

Verified means built and exercised by an automated test on Ubuntu 24.04 x86-64 (GCC 13).

## Phases
| Phase | State | Evidence |
|---|---|---|
| 1 Skeleton, plugin configuration | Verified on Linux | VST3 passes `pluginval` strictness 8 and `waterphone_host_test` |
| 2 Metal rods | Verified | Mode frequencies, nodes, decay times against bar theory |
| 3 Resonator body | Verified | Audible effect, size dependence, decay when fully coupled |
| 4 Bow, strike, rub, pluck | Verified | Each alone and layered |
| 5 Water motion | Verified | Bounded; profiles differ; opposite rods see opposite height |
| 6 Inharmonic spectrum | Verified | Each control tested |
| 7 Resonance interaction | Verified | Energy spreads in 3 network modes, never grows; feedback bounded at 44.1-192 kHz |
| 8 Experimental synthesis | Verified | Grains, morph, feedback, instability change the sound and stay bounded |
| 9 Voices and MIDI | Verified | Allocation, legato, unison, sustain, chord hold, bend, MPE, sample-exact notes |
| 10 Arpeggiator, sequencer | Verified | Sample-exact steps, all modes, swing, ratchet, probability, host loop, MIDI clock |
| 11 Modulation | Verified | Ten LFO waves; all 31 destinations audible |
| 12 Effects | Verified | Each effect tested; freeze and infinite hold are steady |
| 13 Presets | Verified | 200, correct category counts, all audible, level-matched, exact save/load |
| 14 GUI | Verified on Linux | Every page opened and photographed; 50-150 % zoom |
| 15 Cross-platform builds | **Linux and Windows x64** | Windows: compiled with Visual Studio 2022 on GitHub Actions; engine, VST3 host and interface tests pass there. macOS has not been compiled |

Also run: AddressSanitizer + UBSan (clean), a Clang 18 build of the core tests, no heap use in the audio callback.

## Not verified
- **macOS, AU, Logic Pro.** Needs a Mac.
- **Windows in a real DAW**, and CPU use on Windows. Only the automated tests have run there.
- **Session restore** was tested in a VST3 host, not in Logic.
- **Listening.** Tuning and levels were set from measurements and spectra. Nobody has judged the presets by ear, or compared them with a real waterphone.
- **Real MIDI and MPE controllers.** Tested with generated events.
- **Standalone audio on Linux.** Built here without ALSA headers, so it has not played through a device.

## Differences from the specification
- Material density, stiffness, inharmonicity, frequency stability and partial distribution apply to the whole rod collection. Length, thickness, damping, intensity and position are also editable per rod.
- Processing is single precision; double precision is used for clocks and phases only. It was not needed for pitch: A4 is within 0.1 % at every rate tested.
- SIMD comes from loops written for compiler vectorisation in groups of 8 or 16, not from hand-written intrinsics.
- LFO stereo phase affects level modulation only.
- Voice, performance and modulation-envelope controls share the MODULATION page, to keep the ten pages requested.
