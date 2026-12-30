# Can Studio run natively on an iPad?

The practical starting point is Studio's C++ library build, a small Objective-C++ host and Apple's UI and audio frameworks. This branch tests that design. The whole desktop application would need extensive platform work.

## Source decision

GitHub's latest non-prerelease at inspection was [v4.7.8](https://github.com/musescore/MuseScore/releases/tag/v4.7.8), commit `f40e076428f6d549a05bb20cba7ac155c449a057`. Its [root build](../../CMakeLists.txt) uses C++17, CMake 3.26+ on Apple and a bundled framework. [The inspected main revision](https://github.com/musescore/MuseScore/blob/ecad6616301e7d31c7fecf120b1e018ee06b4256/CMakeLists.txt) moved to C++20, AppleClang 21, CMake 3.31 on Apple and a separate `muse` submodule. Starting from the stable tag limits simultaneous framework and file-format migrations. Review release fixes before rebasing and repeat the exchange tests on each upgrade.

## Dependency decisions

| Upstream area | Fit and work required |
| --- | --- |
| [Qt-free build](../../tools/check_build_without_qt/CMakeLists.txt) | Demonstrates static builds of global, draw, engraving and MusicXML modules. Its sample injects a zero-metric font stub. It doesn't supply a usable renderer. Our [build](../CMakeLists.txt) uses its module switches, leaves out Guitar Pro and adds real [FreeType metrics](../studio/Fonts.h). |
| [Engraving](../../src/engraving) | The core reuses TDuration, Fraction and pitch spelling. [Pages](../studio/Studio.cpp) runs Studio's EngravingProject, MasterScore, layout, score painting and position lookup. The continuous touch editor still has its own voice model, renderer and undo stack. |
| [Storage](../../src/engraving/infrastructure) | MscWriter packages new MSCZ files. MscReader loads the editor's own in-memory MSCZ into the page renderer and runs in a startup self-test. Externally supplied ZIPs use bounded zlib inflate and CRC checks. The editor reads and writes a subset of Studio XML using upstream pugixml. The native versioned readers and writers live in [rw](../../src/engraving/rw/README.md). |
| [MusicXML](../../src/importexport/musicxml) | Reuse MusicXmlSupport for duration calculations. Full import/export depends on a live score and configuration services. The initial adapter handles simple partwise XML. Compile MusicXML outside unity batches to avoid a translation-unit overload conflict. |
| [Project](../../src/project/inotationproject.h) and [notation](../../src/notation/inotation.h) | Useful future boundaries for loading, parts, painting, undo and MIDI. They expose Qt types. Don't leak those types across the UIKit boundary. |
| [Platform detection](../../buildscripts/cmake/GetPlatformInfo.cmake) | Host Darwin selects macOS. The desktop build also sets a macOS deployment target and global internals pull in AppKit. Detect iOS separately and omit those internals, AppKit helpers, Quick Look and desktop packaging. |
| Fonts, images, draw | The app bundles Leland, Bravura, Edwin, SMuFL metadata, chord definitions and instrument data. A [read-only adapter](../studio/Platform.h) resolves selected Qt resource names directly from the app bundle. The two CMake QRC warnings are expected. There is no general image provider. The [vector painter](../studio/Pdf.cpp) emits glyph outlines and geometric paths for PDFKit. |
| Audio, MIDI and plugins | AVAudioEngine consumes a bounded C++ oscillator mixer. Consider CoreMIDI for hardware input and a licensed local sound bank later. Exclude VST, MuseSampler, proprietary sounds, downloaded soundfonts, plugins and desktop drivers. |
| App shell, dock windows, update, crash reporting, cloud | Keep out of the target. UIKit provides the scene, document picker, share sheet, menus and gestures. No server, account, analytics or network access required during editing. |

## Qt and web alternatives

[SetupQt6](../../buildscripts/cmake/SetupQt6.cmake) requires Qt 6.8+, Core5Compat, Quick, Widgets, QuickWidgets, QML, SVG, ShaderTools and other components. Non-Wasm builds also request NetworkAuth and PrintSupport. Qt supports iOS. A future Qt path needs matching host tools and target kits, Xcode SDKs, qt-cmake or the Qt toolchain, simulator and device slices, static plugin imports, application resources and a review of each linked module's license. Prototype a QtCore/Gui-only utility target before attempting desktop QML. Remove desktop process, printing, window and filesystem assumptions first. This branch uses no Qt runtime. See [Qt for iOS](https://doc.qt.io/qt-6/ios.html) and [Qt licensing](https://doc.qt.io/qt-6/licensing.html).

The experimental [Wasm workflow](../../.github/workflows/build_wasm.yml) uses Qt 6.10.2 single-thread Wasm, Emscripten and [a JS bridge](../../src/web/appjs/webapi.cpp). The [APP-WEB preset](../../SetupConfigure.cmake) retains notation, palettes, project and playback, but turns off MIDI, MusicXML import/export, printing, audio export and several other modules. A PWA could simplify Windows development and avoid signing. It would need file persistence, service-worker updates, offline resources, safe recovery after tab suspension and tests of iPad browser memory, audio and MIDI restrictions. It would not solve score compatibility by itself. No switch to the web target has been made.

## How the port draws a page

1. Freeze a copy of the touch editor’s score and serialize it with the existing MSCZ writer. Run one layout at a time on a serial queue. Only this generated archive goes through the page reader.
2. Register immutable printing preferences, bundled resources, FreeType and Studio’s engraving font provider. The provider accepts its native path type directly, eliminating one conversion to a Qt string. Initialize SMuFL, styles, staff types and the engraving module before creating a project.
3. Use Studio's configured default style as the desktop project does. Call `loadMscz` and `setupMasterScore` to read, check and lay out the score. Studio determines system breaks, staff spacing, beaming, percussion symbols and note placement.
4. Call `IScoreRenderer::paintScore` for each page with printing enabled. The PDF backend implements `IPaintProvider`, converts FreeType outlines to paths and compresses each page with zlib. PDFKit handles scrolling and magnification. Sharing uses the same PDF bytes.
5. Keep the project alive while previewing. For **Jump to bar**, PDFKit converts a touch to PDF points. The adapter converts to Studio’s 1,200 dpi canvas and calls `Score::pos2measure` for staff, measure and segment. The touch editor restores its active voice at the matching location. Closing the preview releases the project.

## Remaining work for desktop fidelity

A Studio page reflects the simplified draft. It cannot recover markings already omitted on import. The next step is to retain the original MasterScore, resources, parts, layout and project sidecars through opening and saving. Route editor changes through Studio commands and native undo, test untouched elements after Windows round trips, and draw only visible systems for interactive editing. Verify complex text shaping, expression marks and percussion maps on real scores before retiring the current import warning.
