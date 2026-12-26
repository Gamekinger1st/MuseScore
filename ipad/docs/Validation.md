# Validation and evidence

## Reading the results

The automated tests cover a small, original notation exercise and generated ensemble scores. A pass only establishes the properties listed here. See [known losses](Status.md) before trying a desktop file. Only original test scores were used. There was no physical iPad or signing identity available.

## iPad simulator

[GitHub Actions run](https://github.com/Gamekinger1st/MuseScore/actions/runs/51917593051) · [tested source](https://github.com/Gamekinger1st/MuseScore/commit/d5c0c55230b7e6199c0d7f2ce0756ac051b9477e) · [build instructions](Distribution.md)

Both simulator jobs compiled, installed and launched successfully on December 26, 2026. [Job times and check messages](evidence/actions.txt) were retrieved through the GitHub API. The build log, screenshot, PDF, source revision and simulator bundle are in the time-limited GitHub artifacts. Sign in to GitHub to download them. Earlier development runs had build failures, including a linker search path problem fixed by using CMake's product directories.

| Simulated device | Toolchain | Result | Permanent captures | GitHub download |
| --- | --- | --- | --- | --- |
| iPad mini (A20 Pro) · 27.2 | Xcode 27.1, Apple silicon | Passed | [Screenshot](evidence/27-ipad.png) · [PDF](evidence/27-preview.pdf) | [Simulator and log](https://github.com/Gamekinger1st/MuseScore/actions/runs/51917593051/artifacts/17900627437) |
| iPad Pro 13-inch (M5) · 26.5 | Xcode 26.6, Intel | Passed | [Screenshot](evidence/26-ipad.png) · [PDF](evidence/26-preview.pdf) | [Simulator and log](https://github.com/Gamekinger1st/MuseScore/actions/runs/51917593051/artifacts/17900901933) |

A [one-time archive job](https://github.com/Gamekinger1st/MuseScore/actions/runs/51953510622) verified the artifact SHA-256 digests before copying the PNGs and PDFs into the branch. It has been removed. Visual inspection of the two screenshots showed the first chord and tools. The smaller screen shows only part of the horizontal palette. Both A3 PDFs have 32 pages for this 8-measure score, with two measures and at most four staves on each page. Both files have the expected measure and staff ranges in every page header. Checks on the first, percussion and final pages of the 27.2 PDF showed the chord, percussion clefs and ending measures. Some long instrument names are truncated.

Each simulator job generates an Xcode project, compiles the app, boots an available iPad, installs the app and launches it with a unique test identifier. The [view controller](../app/main.mm) must appear and report that Bravura loaded, Studio's pitch, duration and MSCZ APIs worked, a 30-staff marching draft was created and the first staff mapped a test point to middle C. A two-note chord must survive an in-memory MSCZ round trip and the generated PDF must have a PDF header. The [script](../scripts/simulator.sh) checks for a fresh success marker. These checks don't simulate touch events, play through audio hardware, use a Files provider or evaluate the screenshot.

## Unsigned device build

[Run #2](https://github.com/Gamekinger1st/MuseScore/actions/runs/51954787457) · [Source and build configuration](https://github.com/Gamekinger1st/MuseScore/tree/68a2da610981ff9827a9b0493700cf964dfec27c) · [Check results](evidence/device.txt) · [Unsigned development ZIP](https://github.com/Gamekinger1st/MuseScore/actions/runs/51954787457/artifacts/17915620115)

The first device job timed out in GitHub's Xcode 27 runner queue. No compiler ran for that job. The replacement used Xcode 26.6 and the iPhoneOS 26.5 SDK on a standard Intel Mac to cross-compile an ARM64 debug build, minimum OS 17.0. Its app and core sources match the successful simulator build. The runner verified the Mach-O platform and architecture, bundle identifier, iPad device family, supported platform, Bravura, instrument catalog, notices, licenses and ZIP integrity. No device signatures or provisioning profiles were supplied. A successful archive check establishes packaging only. Physical installation, launch, Pencil and audio remain unverified.

GitHub reports 1,612,124 bytes for the outer ZIP, expiring December 29, 2026 at 13:41 UTC. Its SHA-256 for attempt 1 is `f7aa5e17b64ea00761485e49388227925fcddeecec59b30ab342a4f7a484b115`. Extracting it yields `Quillstand-device-unsigned.ipa`, `source.txt`, `platform.txt` and `device.log`. See [signing and reruns](Distribution.md).

## Portable editor

Follow the [build instructions](../README.md) to run [the C++ checks](../checks/main.cpp). The suite passed on Linux x86-64 with GCC 14.2, CMake 3.31.6 and Ninja. The Linux job also passed on GitHub Actions.

- The test starts with a solo, a 30-staff marching band and a 26-staff orchestra. It exercises note, chord and rest edits, note overlap rejection, voice separation, undo and redo, instrument changes, copy and paste across staves, tempo, meter, adding measures and rejecting edits outside the score.
- For 65 measures in each ensemble it writes MSCZ, MSCX, MusicXML and MXL and reopens each with the editor. It checks title, counts, tempo, measure length, chromatic transposition, note onsets, durations and pitch lists by voice and staff. A separate check verifies a marching snare mapping. Most bars are intentionally empty.
- The test checks selected MIDI events on reopen, rejects some malformed MIDI, ZIP and XML inputs and renders audio buffers to verify nonzero output, a loop boundary and mute. It also tests stereo WAV export, hard left panning, cancellation and stream failure. It does not measure audible quality.

## Exchange with desktop Studio

[Console log with paths shortened](evidence/studio-roundtrip.txt) · [First page of the desktop PDF](evidence/desktop-page.png) · [Test script](../scripts/desktop-check.sh)

The unmodified Linux Studio 4.7.8 executable opened the solo in MSCZ, MSCX, MusicXML and MXL, then saved each as MSCZ. It also resaved the marching MSCZ and exported the solo MSCZ to MusicXML. The editor reopened all six outputs. Staves, bar counts, bar lengths, tempo, pitch lists, onset times and durations by voice matched. The MIDI test checked the imported pitch counts in Studio's output. The script also checked ZIP integrity, the desktop PDF header and, using Python’s wave reader, stereo PCM at 44.1 kHz, 16 bits per sample and two seconds in length. The linked page was rendered by desktop Studio. The UIKit results are linked separately above.

To reproduce on Linux x86-64 after building the portable target, use a fresh working directory for the [official release](https://github.com/musescore/MuseScore/releases/tag/v4.7.8). Start from the repository root.

```bash
set -eu
desktop=$(mktemp -d)
(
  cd "$desktop"
  curl -fLsS -o Studio.AppImage https://github.com/musescore/MuseScore/releases/download/v4.7.8/MuseScore-Studio-4.7.8.261202124-x86_64.AppImage
  echo 'afd44bd4917225b6ec6e7030ed2e9085250ac5f33e5ff617d7f9cdab7b4d5979  Studio.AppImage' | sha256sum -c -
  chmod +x Studio.AppImage
  ./Studio.AppImage --appimage-extract
)
bash ipad/scripts/desktop-check.sh "$desktop/squashfs-root/AppRun" "$PWD/build-core"
```

The script needs Python 3 and the host libraries required by the AppImage, including OpenGL, JACK, NSS, PipeWire and systemd on the test host. It prints the output directory containing the desktop files.

## Full ensemble examples

| Original exercise | Desktop Studio preview | Comparison after Linux and Windows resaves |
| --- | --- | --- |
| [Field check](examples/field.mscz) | [30 staves](examples/field.pdf) | 4 measures, 116 BPM, note pitches and timing matched |
| [Orchestra check](examples/orchestra.mscz) | [26 staves](examples/orchestra.pdf) | 4 measures, 116 BPM, note pitches and timing matched |

[Exercise source](examples/ensembles.cpp) · [Linux results](examples/desktop-check.txt) · [Windows results](evidence/windows.txt)

These include an entry for each part. The first desktop PDFs clipped lower staves on A4. The MSCX writer now scales staff spacing for ensembles over 16 staves, and the marching template uses the bass clef for the single synth staff. Both revised examples fit on one page each. Dense or much larger scores may still require manual formatting.

The [Windows exchange workflow](../../.github/workflows/ipad-windows.yml) passed [both jobs](https://github.com/Gamekinger1st/MuseScore/actions/runs/51954033568). On a standard Windows Server 2025 runner, it downloaded the official 4.7.8 x86-64 MSI, checked its published SHA-256 and extracted it in temporary storage. Windows Studio opened both original MSCZ files and wrote fresh MSCZ files. The Linux build of the same editor core used in the simulator then compared every note in the Windows results with the original drafts by staff, measure, voice, onset, duration and pitch. The checks also compared counts, bar length and tempo. These tests do not check visual identity, instrument sound, all markings or interaction on a personal PC.

To repeat manually on Windows, open a downloaded copy with Studio, toggle concert pitch, inspect the percussion and transposing parts, then save as a new MSCZ. To run the same note comparison in WSL, replace the last argument with the path to that saved copy.

```bash
build-core/checks --compare ipad/docs/examples/field.mscz /mnt/c/path/to/returned.mscz
```

## Load and memory checks

[Linux measurements](evidence/linux-stress.txt) · [Load test source](evidence/stress.cpp) · [Sanitizer output](evidence/sanitizers.txt)

A single Linux debug run saved a 30-staff, 128-measure score in 106 ms and reopened it in 135 ms. It retained all 30,720 events by count. Peak process RSS was about 44 MiB. The repetitive notes compress well and the test excludes UIKit, layout and disk writes. These figures give a baseline for the portable model only. The harness also times a four-bar ensemble copy followed by 1,000 edits with undo, scheduling, and generating ten seconds of stereo samples in memory.

The editor tests completed without reported AddressSanitizer or UndefinedBehaviorSanitizer errors. Only the editor and test sources were instrumented. The upstream static libraries were reused from the regular Linux build. To repeat these diagnostics from the repo root with Bash and GCC, run

```bash
set -eu
build="${BUILD_DIR:-$PWD/build-core}"
lib=("$build"/musicxml/libiex_musicxml.a "$build"/engraving/libengraving.a
     "$build"/draw/libmuse_draw.a "$build"/global/libmuse_global.a -lz -ldl)
catalog="$PWD/share/instruments/instruments.xml"
g++ -std=c++17 -Iipad/core ipad/docs/evidence/stress.cpp "$build/libquill.a" "${lib[@]}" -o "$build/stress"
"$build/stress" "$catalog"

g++ -std=c++17 -O0 -g0 -fno-omit-frame-pointer -fsanitize=address,undefined \
  -DENGRAVING_NO_ACCESSIBILITY -DENGRAVING_NO_API -DENGRAVING_NO_INTERACTIVE \
  -DENGRAVING_NO_INTERNAL -DNO_QT_SUPPORT -DQT_QML_DEBUG -Ithirdparty/dtl \
  -Iipad/core -I"$build" -Isrc -Isrc/engraving -Isrc/framework -Isrc/framework/global \
  ipad/checks/main.cpp ipad/core/*.cpp "${lib[@]}" -o "$build/sanitized"
(cd "$build" && UBSAN_OPTIONS=halt_on_error=1 ./sanitized "$catalog")
```
