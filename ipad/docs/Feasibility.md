# Can Studio run natively on an iPad?

The practical starting point is Studio's C++ library build, a small Objective-C++ host and Apple's UI and audio frameworks. This branch tests that design. The whole desktop application would need extensive platform work.

## Source decision

GitHub's latest non-prerelease at inspection was [v4.7.8](https://github.com/musescore/MuseScore/releases/tag/v4.7.8), commit `f40e076428f6d549a05bb20cba7ac155c449a057`. Its [root build](../../CMakeLists.txt) uses C++17, CMake 3.26+ on Apple and a bundled framework. [The inspected main revision](https://github.com/musescore/MuseScore/blob/ecad6616301e7d31c7fecf120b1e018ee06b4256/CMakeLists.txt) moved to C++20, AppleClang 21, CMake 3.31 on Apple and a separate `muse` submodule. Starting from the stable tag limits simultaneous framework and file-format migrations. Review release fixes before rebasing and repeat the exchange tests on each upgrade.

## Dependency decisions

| Upstream area | Fit and work required |
| --- | --- |
| [Qt-free build](../../tools/check_build_without_qt/CMakeLists.txt) | Demonstrates static builds of global, draw, engraving and MusicXML modules. Its sample injects a zero-metric font stub. It doesn't supply a usable renderer. Our [build](../CMakeLists.txt) uses its module switches and drops Guitar Pro. |
| [Engraving](../../src/engraving) | Reuse TDuration, Fraction and pitch spelling directly. The library builds with the DOM and layout code. The UI currently projects a small voice model onto a continuous staff. It doesn't yet use the full MasterScore, desktop layout, interaction or undo stack. |
| [Storage](../../src/engraving/infrastructure) | MscWriter packages new MSCZ files. An in-memory self-test uses MscReader. Externally supplied ZIPs use bounded zlib inflate and CRC checks. The editor reads and writes a subset of Studio XML using upstream pugixml. The native versioned readers and writers live in [rw](../../src/engraving/rw/README.md). |
| [MusicXML](../../src/importexport/musicxml) | Reuse MusicXmlSupport for duration calculations. Full import/export depends on a live score and configuration services. The initial adapter handles simple partwise XML. Compile MusicXML outside unity batches to avoid a translation-unit overload conflict. |
| [Project](../../src/project/inotationproject.h) and [notation](../../src/notation/inotation.h) | Useful future boundaries for loading, parts, painting, undo and MIDI. They expose Qt types. Don't leak those types across the UIKit boundary. |
| [Platform detection](../../buildscripts/cmake/GetPlatformInfo.cmake) | Host Darwin selects macOS. The desktop build also sets a macOS deployment target and global internals pull in AppKit. Detect iOS separately and omit those internals, AppKit helpers, Quick Look and desktop packaging. |
| Fonts, images, draw | Bundle unmodified Bravura and instrument definitions. UIKit draws the current preview. QRC resources are unavailable in this mode, so its two CMake resource warnings are expected. Full layout needs registered font, engraving configuration, image and resource providers with real metrics. |
| Audio, MIDI and plugins | AVAudioEngine consumes a bounded C++ oscillator mixer. Consider CoreMIDI for hardware input and a licensed local sound bank later. Exclude VST, MuseSampler, proprietary sounds, downloaded soundfonts, plugins and desktop drivers. |
| App shell, dock windows, update, crash reporting, cloud | Keep out of the target. UIKit provides the scene, document picker, share sheet, menus and gestures. No server, account, analytics or network access required during editing. |

## Qt and web alternatives

[SetupQt6](../../buildscripts/cmake/SetupQt6.cmake) requires Qt 6.8+, Core5Compat, Quick, Widgets, QuickWidgets, QML, SVG, ShaderTools and other components. Non-Wasm builds also request NetworkAuth and PrintSupport. Qt supports iOS. A future Qt path needs matching host tools and target kits, Xcode SDKs, qt-cmake or the Qt toolchain, simulator and device slices, static plugin imports, application resources and a review of each linked module's license. Prototype a QtCore/Gui-only utility target before attempting desktop QML. Remove desktop process, printing, window and filesystem assumptions first. This branch uses no Qt runtime. See [Qt for iOS](https://doc.qt.io/qt-6/ios.html) and [Qt licensing](https://doc.qt.io/qt-6/licensing.html).

The experimental [Wasm workflow](../../.github/workflows/build_wasm.yml) uses Qt 6.10.2 single-thread Wasm, Emscripten and [a JS bridge](../../src/web/appjs/webapi.cpp). The [APP-WEB preset](../../SetupConfigure.cmake) retains notation, palettes, project and playback, but turns off MIDI, MusicXML import/export, printing, audio export and several other modules. A PWA could simplify Windows development and avoid signing. It would need file persistence, service-worker updates, offline resources, safe recovery after tab suspension and tests of iPad browser memory, audio and MIDI restrictions. It would not solve score compatibility by itself. No switch to the web target has been made.

## Path to desktop fidelity

Use a platform module to satisfy `IEngravingConfiguration`, `IEngravingFontsProvider`, `IFontProvider`, image, file and resource services. The score constructor requests Leland immediately. Supply actual font metrics, SMuFL metadata and fallback policy before constructing a score. Initialize styles, staff types and instrument templates. Bring up a single nonempty MasterScore with MscLoader and MscSaver, retain archive sidecars, then compare desktop PNG/PDF or draw commands. Implement a Core Graphics paint provider and cache visible systems. Route edits into native score commands and undo. Retire the limited interchange model only after complex desktop documents survive round trips, including parts, percussion maps and expression markings.
