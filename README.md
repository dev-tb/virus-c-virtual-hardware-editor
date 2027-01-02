# Virus C - Virtual Hardware Editor

An open source VST3 editor and librarian for the **Access Virus C** hardware synthesizer.
It makes no sound itself: it controls the synth over MIDI and can return its audio into your DAW.

![Osc / Filter page](docs/screenshot.png)

## Download

**[Download the latest VST3 for Windows (64-bit)](https://github.com/dev-tb/virus-c-virtual-hardware-editor/releases/latest)**: take the `-vst3.zip` file under *Assets*.

1. Close your DAW and unzip the file.
2. Copy the whole `Virus C - Virtual Hardware Editor.vst3` folder to `C:\Program Files\Common Files\VST3`.
3. Start your DAW, rescan plugins, and add the plugin to an instrument track.

### macOS on Apple Silicon

For the arm64 VST3 targeting macOS 11 or later, use the **Build VST3 on macOS (arm64)** workflow artifact.
Quit the DAW, extract the package, open Terminal in the folder containing the VST3 and run
`/bin/bash ./setup-macos.sh`. Use `--check` to verify the installed copy. Rescan VST3 instruments.

**If it will not load**, a change after signing can break the bundle seal. The workflow signs
after writing the manifest. macOS may still block a downloaded build because its ad hoc
signature provides no Developer ID or notarization. Use a native VST3 host and follow the
[setup, local signing and Gatekeeper guide](docs/macOS.md). This build contains no Intel slice or AU.

## Features

- All Virus C Single parameters, automatable from the host, two-way synced with the front panel
- Oscillators, dual filters, envelopes, 3 LFOs, 6-slot mod matrix, effects, arpeggiator, vocoder/input
- Sound browser for banks A-H: read from the synth automatically, search, filter by category, import/export `.syx` and `.mid`
- Arpeggiator, LFOs and delay can follow the DAW tempo (63-190 BPM)
- The full sound is saved in the DAW project. When the project opens, it goes to the temporary edit buffer of the synth:
  stored presets are not touched, but unsaved edits on the synth are lost. To keep the sound that is on the synth instead,
  set *On project load* to *Read sound from Virus* in HARDWARE / CONFIG
- Notes, pitch bend and controllers from the host track are forwarded to the synth
- Drag a modulation source (LFOs, envelopes, velocity, mod wheel, ...) from above the keyboard onto a knob, then drag
  the amount. The plugin picks the right connection or matrix slot. Right-click a knob to see everything that moves it
- Modulated knobs show how far the LFOs, envelopes, velocity and mod matrix move them (an indication, not measured)
- While you play, a dot on each modulated knob and the filter curve follow the envelopes and LFOs. The synth does not
  report these, so speeds and depths are estimates; notes of its internal arpeggiator are only seen if it sends them over MIDI
- The two soft knobs of the synth are on every page: turn them, or click the display below to choose what they control in this sound
- Thirteen color themes; make your own in HARDWARE / CONFIG > Color theme, and share them as `.VCtheme` files
- Resizable vector interface

## Screenshots

| Easy / Overview | LFOs and mod matrix |
| --- | --- |
| [![Easy / Overview](docs/easy.png)](docs/easy.png) | [![LFOs and mod matrix](docs/lfo-matrix.png)](docs/lfo-matrix.png) |
| Effects | Sound browser |
| [![Effects](docs/effects.png)](docs/effects.png) | [![Sound browser](docs/browser.png)](docs/browser.png) |
| Dragging LFO 1 onto the cutoff | Theme editor |
| [![Dragging LFO 1 onto the cutoff](docs/drag-modulation.png)](docs/drag-modulation.png) | [![Theme editor](docs/theme-editor.png)](docs/theme-editor.png) |

Six of the thirteen built-in themes:

| Neon Magenta | Nocturne Violet |
| --- | --- |
| [![Neon Magenta](docs/themes/neon-magenta.png)](docs/themes/neon-magenta.png) | [![Nocturne Violet](docs/themes/nocturne-violet.png)](docs/themes/nocturne-violet.png) |
| Brass | Acid Phosphor |
| [![Brass](docs/themes/brass.png)](docs/themes/brass.png) | [![Acid Phosphor](docs/themes/acid-phosphor.png)](docs/themes/acid-phosphor.png) |
| Studio Slate | Dont use at night |
| [![Studio Slate](docs/themes/studio-slate.png)](docs/themes/studio-slate.png) | [![Dont use at night](docs/themes/dont-use-at-night.png)](docs/themes/dont-use-at-night.png) |

## Status

This is an early version, tested on Windows only. Export your RAM banks before you write sounds to the synth.

- The live modulation display needs more work: speeds, depths and LFO shapes are estimates and can differ from what you hear.
- The Windows builds are not code-signed, so Windows may show a warning.

## Getting started

1. Connect MIDI IN **and** MIDI OUT of the Virus to your interface.
2. Open **HARDWARE / CONFIG** and pick both ports. A MIDI port usually belongs to one program at a
   time, so disable the same port in the DAW.
3. The status line reads *HARDWARE LINKED* once the synth answers. New instances start with the ports you chose last.
4. The first time, all sounds are read from the synth (about two minutes) and kept in a local library.
   Press *Read from Virus* in the BROWSER to read them again.
5. Optional: route the audio of the Virus into the plugin input.

Nothing happens? The MIDI MONITOR in HARDWARE / CONFIG shows every message that leaves or arrives. *Copy MIDI log* puts
the last 400 messages and your settings on the clipboard, for a bug report.

If knob movements on the synth do not show up, set its parameter output to SysEx or Controller in the MIDI menu.

## Building

Requires CMake 3.22+ and a C++20 compiler (developed with Visual Studio 2026 on Windows).
JUCE 9 is downloaded automatically when `libs/JUCE` does not exist.

```
cmake -S . -B build
cmake --build build --config Release --target VirusCEditor_VST3 VirusCEditorTests
```

The plugin ends up in `build/VirusCEditor_artefacts/Release/VST3`. `VirusCEditorTests <folder>` runs the
protocol tests and renders every page to PNG.

## Source layout

| File | Purpose |
| --- | --- |
| `Params` | Table of every synth parameter: number, range, default, value names |
| `Sysex` | Building and parsing Virus SysEx messages |
| `MidiEngine` | Hardware ports, pacing to MIDI speed, note priority |
| `Processor` | Plugin, synchronisation, project state |
| `PatchLibrary` | Banks on disk, file import and export |
| `Modulation` | Works out which parameters are modulated and how far, and finds a place for new connections |
| `ModDrag` | Dragging sources onto knobs, and the panel with amounts |
| `Motion` | Follows envelopes and LFOs of the notes being played |
| `Theme`, `Controls`, `Pages`, `ThemePage`, `Editor` | Interface |

## Credits and licence

This project is licensed under the [GNU AGPL v3](LICENSE). It uses [JUCE](https://juce.com) (AGPLv3) and the
[Inter](https://rsms.me/inter/) typeface ([SIL OFL](Resources/Inter-LICENSE.txt)). Parameter numbers and
value names were checked against the documentation in [gearmulator](https://github.com/dsp56300/gearmulator).

The Access logo (`images/access-logo.png`, `Resources/access-emblem.png`) and the "Access" and "Virus"
trademarks are the property of their owners (Access Music / Kemper Digital GmbH). They are **not** covered by the AGPL licence of this project.
This is an independent project, not affiliated with or endorsed by Access Music or Kemper Digital.

## Say thanks

This project is free and open source. If you enjoy it and want to say thanks, follow me on Instagram:
[@tnrgdj](https://www.instagram.com/tnrgdj)
