# WATERPHONE

A polyphonic MIDI synthesizer that models a waterphone: metal rods on a steel bowl of moving water. All sound is computed; there are no samples.

VST3, AU (macOS) and standalone. C++20, JUCE 8, CMake 3.22+.

| Document | Content |
|---|---|
| `docs/ARCHITECTURE.md` | DSP design, signal flow, classes, stability, CPU, tests |
| `docs/STATUS.md` | What has been verified, how, and what has not |
| `docs/PRESETS.md` | The 200 factory presets |

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

JUCE 8.0.4 is downloaded automatically. To use a local copy add `-DWATERPHONE_JUCE_DIR=/path/to/JUCE`. Results are in `build/Waterphone_artefacts/Release`.

**macOS** - Xcode 14 or newer. Builds a universal binary (Apple Silicon + Intel).
**Windows** - Visual Studio 2022 with "Desktop development with C++"; add `-A x64`.
**Linux** - GCC 11+ or Clang 14+ and:
```
sudo apt install build-essential cmake git pkg-config libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
```
Without `libasound2-dev` the standalone app still builds but has no sound output.

Options: `-DWATERPHONE_AVX2=ON` (x86-64, about a third less CPU, needs a 2013+ processor; not for universal macOS builds), `-DWATERPHONE_BUILD_PLUGIN=OFF` (engine and tests only, no JUCE).

No Mac or Windows PC at hand? Push this folder to GitHub: `.github/workflows/build.yml` currently builds and tests Windows x64 only and attaches the plugin to the run; macOS and Linux jobs can be added to it.

## Install

| | VST3 | AU |
|---|---|---|
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Windows | `C:\Program Files\Common Files\VST3` | |
| Linux | `~/.vst3` | |

Copy the whole `Waterphone.vst3` / `Waterphone.component` folder and rescan in your DAW. Plugins you distribute on macOS must be signed and notarised with your own Apple Developer ID.

User presets are stored in `Waterphone/Presets` inside `~/Library/Application Support` (macOS), `%APPDATA%` (Windows) or `~/.config` (Linux).

## Playing

- **Right-click any control**: MIDI learn, lock, reset. Locked controls are left alone by the randomizer and by preset changes.
- Mod wheel, aftertouch and MPE slide are assigned under MODULATION > Performance.
- Bowed sounds react during the note: map aftertouch to Bow Pressure.
- Sequencer and arpeggiator together: the sequencer sets the rhythm and step values, the arpeggiator picks the notes.
- Steps: drag to draw, Alt-click to reset.
- LFO *Stereo* offsets the right channel when the LFO drives Rod Resonance.

## Command-line tools

```
waterphone_render out_dir                              demo set: every excitation alone and combined, plus presets
waterphone_render out.wav "Sunken Bells" 48 12 96000   one preset: note, seconds, sample rate
waterphone_level Source/Presets/FactoryTrims.inc       re-measure preset levels after a DSP change
```

## Licensing

JUCE 8 is dual-licensed: AGPLv3 or a commercial JUCE licence. A closed-source release needs the commercial one. "Waterphone Audio", `Wtph` and `Wph1` in `CMakeLists.txt` are placeholders: change them before the first public release, because hosts identify the plugin by them.
