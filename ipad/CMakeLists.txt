# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.26)
project(Quillstand LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(MU_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(MUSE_FRAMEWORK_PATH "${MU_ROOT}")
set(THIRDPARTY_DIR "${MU_ROOT}/thirdparty")
list(PREPEND CMAKE_MODULE_PATH "${MU_ROOT}/buildscripts" "${MU_ROOT}/buildscripts/cmake" "${MU_ROOT}/src/framework/cmake")

# Based on tools/check_build_without_qt. A Darwin host does not imply a macOS target.
if(IOS)
    set(PLATFORM_DETECTED ON)
    set(OS_IS_IOS ON)
    if(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
        set(ARCH_IS_X86_64 ON)
    else()
        set(ARCH_IS_AARCH64 ON)
    endif()
else()
    include(GetPlatformInfo)
endif()
include(SetupBuildEnvironment)
option(MUSE_COMPILE_USE_UNITY "Batch upstream sources" ON)
set(MUSE_QT_SUPPORT OFF)
include("${MU_ROOT}/src/framework/cmake/MuseSetupConfiguration.cmake")
include_directories("${MU_ROOT}/thirdparty/dtl")
set(GLOBAL_NO_INTERNAL ON)
set(DRAW_NO_INTERNAL ON)
set(ENGRAVING_NO_INTERNAL ON)
set(ENGRAVING_NO_ACCESSIBILITY ON)
set(MUSICXML_NO_INTERNAL ON)
add_subdirectory("${MU_ROOT}/src/framework/global" global)
add_subdirectory("${MU_ROOT}/src/framework/draw" draw)
add_subdirectory("${MU_ROOT}/src/engraving" engraving)
add_subdirectory("${MU_ROOT}/src/importexport/musicxml" musicxml)
# The export unit defines a local operator<< that hides the logger overload in unity builds.
set_target_properties(iex_musicxml PROPERTIES UNITY_BUILD OFF)

# Use the exact music font and layout code shipped with the base revision.
add_subdirectory("${MU_ROOT}/src/framework/draw/thirdparty/freetype" freetype)
set(studioFonts "${MU_ROOT}/fonts")
set(studioAssets
    "${studioFonts}/leland/Leland.otf" "${studioFonts}/leland/LelandText.otf"
    "${studioFonts}/leland/leland_metadata.json" "${studioFonts}/smufl/glyphnames.json"
    "${studioFonts}/bravura/Bravura.otf" "${studioFonts}/bravura/BravuraText.otf"
    "${studioFonts}/bravura/bravura_metadata.json"
    "${studioFonts}/edwin/Edwin-Roman.otf" "${studioFonts}/edwin/Edwin-Bold.otf"
    "${studioFonts}/edwin/Edwin-Italic.otf" "${studioFonts}/edwin/Edwin-BdIta.otf"
    "${studioFonts}/fonts_figuredbass.xml" "${studioFonts}/fonts_tablature.xml"
    "${MU_ROOT}/src/engraving/data/chords/chords_std.xml"
    "${MU_ROOT}/src/engraving/data/chords/chords.xml"
    "${MU_ROOT}/src/engraving/data/chords/stdchords.xml")
foreach(font leland edwin)
    configure_file("${studioFonts}/${font}/LICENSE.txt" "${PROJECT_BINARY_DIR}/${font}-LICENSE.txt" COPYONLY)
    list(APPEND studioAssets "${PROJECT_BINARY_DIR}/${font}-LICENSE.txt")
endforeach()

add_library(quill STATIC
    "${MU_ROOT}/src/engraving/internal/engravingfontsprovider.cpp"
    "${MU_ROOT}/src/engraving/internal/engravingfont.cpp"
    studio/Studio.cpp studio/Pdf.cpp core/Bridge.cpp core/Archive.cpp core/Score.cpp core/Exchange.cpp core/Playback.cpp core/MidiReader.cpp)
target_include_directories(quill PUBLIC core studio PRIVATE
    "${MU_ROOT}/src/engraving/infrastructure" "${MU_ROOT}"
    "${PROJECT_BINARY_DIR}" "${MU_ROOT}/src" "${MU_ROOT}/src/engraving"
    "${MU_ROOT}/src/framework" "${MU_ROOT}/src/framework/global")
target_link_libraries(quill PRIVATE iex_musicxml engraving muse::draw muse::global freetype)

if(IOS)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 17)
    set(assets "${CMAKE_CURRENT_SOURCE_DIR}/app/Notices.txt" ${studioAssets} "${MU_ROOT}/fonts/bravura/LICENSE.txt"
        "${MU_ROOT}/share/instruments/instruments.xml"
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/examples/field.mscz"
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/examples/orchestra.mscz")
    configure_file("${MU_ROOT}/LICENSE.txt" "${CMAKE_CURRENT_BINARY_DIR}/GPL.txt" COPYONLY)
    list(APPEND assets "${CMAKE_CURRENT_BINARY_DIR}/GPL.txt")
    set_source_files_properties(${assets} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    add_executable(Quillstand MACOSX_BUNDLE app/main.mm app/Sheet.mm app/Sheet.h ${assets})
    target_link_libraries(Quillstand PRIVATE quill "-framework UIKit" "-framework Foundation"
        "-framework PDFKit" "-framework QuartzCore" "-framework CoreGraphics" "-framework AVFoundation" "-framework UniformTypeIdentifiers")
    set_target_properties(Quillstand PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/app/Info.plist"
        XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "2"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.quillstand.editor"
        XCODE_GENERATE_SCHEME TRUE)
else()
    enable_testing()
    foreach(asset IN LISTS studioAssets)
        get_filename_component(fileName "${asset}" NAME)
        configure_file("${asset}" "${PROJECT_BINARY_DIR}/resources/${fileName}" COPYONLY)
    endforeach()
    add_executable(printchecks checks/print.cpp)
    target_link_libraries(printchecks PRIVATE quill)
    add_test(NAME studio-pages COMMAND printchecks "${PROJECT_BINARY_DIR}/resources"
        "${MU_ROOT}/share/instruments/instruments.xml"
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/examples/field.mscz"
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/examples/orchestra.mscz")
    add_executable(checks checks/main.cpp)
    target_link_libraries(checks PRIVATE quill)
    add_test(NAME editor COMMAND checks "${MU_ROOT}/share/instruments/instruments.xml")
endif()
