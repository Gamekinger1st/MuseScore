# Quillstand for iPad

An experimental, independent native editor based on **MuseScore Studio 4.7.8**. This is the `ipad/native` development branch. It uses native UIKit with a limited score model and rendering preview. It cannot preserve complete Studio projects. The desktop project remains at the repository root. See the [feasibility report](docs/Feasibility.md), [simulator and installation guide](docs/Distribution.md), [roadmap and known issues](docs/Status.md) and [test evidence](docs/Validation.md).

**Work on copies.** This version projects a subset of notation into an editable score. Opening a file creates a new draft. Exporting a copy can drop layout, parts, expressions and unsupported notation. Keep the original project and check exports on desktop before relying on them.

## Device build

[Download unsigned iPad build #2](https://github.com/Gamekinger1st/MuseScore/actions/runs/51954787457/artifacts/17915620115) · [Build log](https://github.com/Gamekinger1st/MuseScore/actions/runs/51954787457) · [Windows and signing guide](docs/Distribution.md)

The ARM64 device package passed the automated bundle checks. Sign in to GitHub for the ZIP, which expires December 29, 2026 at 13:41 UTC. The IPA inside needs signing and provisioning. Installation and playback on physical hardware have not been tested. See [validation](docs/Validation.md) for the source revision, archive checksum and tested platforms.

## Verified simulator builds

[Both simulator jobs passed](https://github.com/Gamekinger1st/MuseScore/actions/runs/51917593051). The captures show the launch test on a 30-part draft. The iPad mini's tool strip scrolls horizontally to reach the mixer and instrument controls. The device build requires signing before it can run on an iPad.

| iPad mini · 27.2 | 13-inch iPad Pro · 26.5 |
| --- | --- |
| [![Quillstand with a two-note chord on the first flute staff](docs/evidence/27-ipad.png)](docs/evidence/27-ipad.png) | [![Quillstand with the full tool strip on the larger iPad](docs/evidence/26-ipad.png)](docs/evidence/26-ipad.png) |

## Try two scores on Windows

Open [Field check](docs/examples/field.mscz) or [Orchestra check](docs/examples/orchestra.mscz) in desktop Studio. Use the download button on the file page. Compare against the [marching](docs/examples/field.pdf) and [orchestral](docs/examples/orchestra.pdf) PDFs. These original four-bar tests use every staff in each preset. The Windows and Linux Studio comparisons and their limits are [documented here](docs/Validation.md).

## Editing

- The folder opens a copy from Files or starts a solo, 30-staff field ensemble or 26-staff orchestra. Tap the title to rename. Drafts autosave locally as separate MSCZ files. The sharing menu exports MSCZ, MSCX, MusicXML, MXL, MIDI, stereo WAV or a PDF preview. WAV renders the full score with the current session mix, without the loop or metronome. It uses about 10 MiB of temporary space per minute.
- Choose a note value, then tap a staff with a finger or Pencil. The pencil button switches between writing and selecting. **V1** cycles through four voices. **Chord** toggles the tapped pitch at that onset. **Rest** clears an onset. Sustained notes cannot overlap other notes in the same voice.
- Swipe to move, pinch to zoom, and long-press a measure to clear, copy or paste it. Copy four measures across all parts when at least four bars remain. The focus button hides the editing tools. Scroll the tools horizontally for more controls.
- The keyboard button opens chromatic entry with octave buttons. On a drum staff, **Drums** lists mapped sounds. Search **Instrument** to replace the selected part from the Studio catalog. **Concert** toggles the pitch display. **Meter** applies to the whole score and rejects changes that cut off notes.
- Set BPM in the header. Play starts at the active measure. Enable the metronome or single-measure loop before playback. **Mixer** changes the selected staff's session level, pan, mute or solo. Use Space for playback and Command-O, Command-S, Command-Z or Shift-Command-Z for open, save, undo and redo.

## Develop on Windows

Use WSL2 for the tested Linux-style build. Install Git, a recent GCC with C++17, the zlib development headers, CMake 3.26+ and Ninja. The reference host used GCC 14.2, CMake 3.31.6 and Ninja 1.11.1. No Qt installation is needed for this target. From a clean directory run

```bash
git clone --depth 1 --branch ipad/native --single-branch https://github.com/Gamekinger1st/MuseScore.git
cd MuseScore
cmake -S ipad -B build-core -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS_DEBUG="-O0 -g0"
cmake --build build-core --parallel 3
ctest --test-dir build-core -V --no-tests=error
```

Use fewer jobs if RAM is tight. This builds the C++ libraries and test executable. Apple's SDK and a Mac are required for the interface. For the hosted build, see [GitHub Actions](https://github.com/Gamekinger1st/MuseScore/actions?query=branch%3Aipad%2Fnative). No device deployment, developer enrollment or App Store release is automated.

## License

GPL-3.0-only. [Studio license](../LICENSE.txt) · [Third-party notices](app/Notices.txt) · [Bravura license](../fonts/bravura/LICENSE.txt). Quillstand has no affiliation with or endorsement by MuseScore. No MuseSounds or proprietary services are included in the iPad target.
