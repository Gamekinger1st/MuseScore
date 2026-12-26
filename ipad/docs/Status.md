# Roadmap, changelog and known issues

## Milestones

| Phase | Progress | Exit requirement |
| --- | --- | --- |
| 1. Feasibility | Source, build and dependency audit complete | Recheck before any upstream rebase. |
| 2. Compilation | [Verified simulator launches on 27.2 and 26.5](Validation.md), Linux core, Windows and Linux Studio exchange passed | Repeat across SDK updates and after app changes. |
| 3. Notation | Basic score subset and tested exchange functions | Integrate full MasterScore layout, native undo and preserving archive edits. |
| 4. Interface | UIKit launch, staff coordinate mapping and PDF generation verified. Additional controls in source | Exercise each control, rotation, Stage Manager, VoiceOver and Pencil on real hardware. |
| 5. Advanced features | Drum templates, multiple voices, transposition preview, synthetic playback | Verify real-time latency and improve percussion, notation, mixer, hardware MIDI and sound quality. |
| 6. Deployment | [Unsigned ARM64 IPA compiled and checked](Validation.md). Installation pending | Device profiling, user-approved provisioning, licensing review and user-score regression corpus. |

## Changelog · 0.1 development · December 26, 2026

- Branched from Studio v4.7.8. Built the global, draw, engraving and MusicXML libraries without Qt. Added the missing C++ memory include at two score-reader entry points.
- Added a bounded C++ draft editor, 256 editing steps, one-step ensemble paste, Studio instrument presets and compressed and uncompressed file exchange. Added a simulator-only build workflow and Linux regression checks.
- Added a scalable score viewport, touch and chromatic entry, drum choices, session mixing and atomic local draft writes. Draft recovery points to the last saved document. There is no revision history.
- Added streaming stereo WAV export with cancellation. Adjusted large ensemble spacing and the bass synth clef after inspecting the desktop PDFs. Added a score hit-test and PDF check on simulator launch.
- Verified two iPad simulator launches, Windows Studio round trips and the ARM64 package. The [device build](Distribution.md) is unsigned.

## Known issues

- The limited score model stores sounding MIDI pitches, a sixteenth grid, four voices, one tempo and one meter. Rests are represented as space. Unsupported material may be rejected or simplified. This includes key and clef changes, tuplets, ties, slurs, articulations, lyrics, ornaments, dynamics, chord symbols, rehearsal marks, multiple movements, linked parts, custom fonts and style data. Enharmonic spelling can change. No preservation guarantee applies to desktop projects.
- The preview uses a continuous staff with simplified accidentals, stems, spacing, collisions, clefs and percussion. PDFs divide the preview into four-staff sections. Truncated part names can obscure which player is selected. The bottom status line shows the selected instrument. There is no desktop-quality page layout or beam grouping. Adding and reordering arbitrary staves, configurable palettes, drag and drop, resizable inspectors and specialized Pencil gestures are pending.
- New scores use templates. Replacing instruments keeps sounding pitches and uses a single staff even for piano. Percussion mapping is partial. MusicXML is partwise, one staff per part, with pitched-note export. MIDI import accepts simple type 0/1 PPQ tracks and quantizes to sixteenths. It cannot reconstruct ties across bars, arbitrary note lengths, sustain, channel automation or program changes. Export reuses MIDI channels for large ensembles.
- Imports are limited to 16 MiB of input and main XML, 2,048 ZIP entries, 96 staves, 1,024 measures and 32,768 staff measures. Only the main document is read. Linked assets, styles, layout and audio are not copied. Avoid untrusted files pending further parser testing. Large files can stall the main thread during parsing, PDF generation or autosave.
- Basic oscillators and decaying drum tones are intended for timing checks. The mixer is session-only, the cursor is wall-clock based and the renderer caps polyphony at 128 tones. The WAV exporter uses the same sounds. Audio sharing, external MIDI input, interruption handling and audio-device latency need further work.
- Document picker access to iCloud Drive depends on the user's Files providers. No custom cloud synchronization, coordinated external edits or multi-scene document management. The last fraction of a second of changes can be lost on abrupt termination. Do not move or edit the current draft in Files while the editor is open.
- Simulator validation cannot verify touch ergonomics, audio hardware, power usage, memory pressure or physical installation. Windows coverage is limited to the two four-bar MSCZ examples on a hosted runner. No user-supplied scores have been tested.

## Next tests

Start with an expendable copy of a real project. Compare pitch, voice, timing, ties, transposition, parts and layout before and after opening on Windows. Use Instruments on an iPad to measure peak memory and frame latency during pinch/scroll on a dense 30+ staff score. Test save failure, file-provider cancellation, termination, interrupted playback, split view, pointer and keyboard navigation and large document recovery. Keep personal files outside this public fork.
