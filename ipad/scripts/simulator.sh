#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/../.."
build=${BUILD_DIR:-"$PWD/build-ipad"}
mkdir -p "$build"
mode=${1:-all}
case "$mode" in
    all|build|launch) ;;
    *) echo "Usage: $0 [all|build|launch]" >&2; exit 2 ;;
esac
if [[ $mode != launch ]]; then
    xcodebuild -version
    cmake --version
    xcrun --sdk iphonesimulator --show-sdk-version
    cmake -S ipad -B "$build" -G Xcode \
      -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
      -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
      -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO
    xcodebuild -project "$build/Quillstand.xcodeproj" -scheme Quillstand \
      -configuration Debug -sdk iphonesimulator -destination 'generic/platform=iOS Simulator' \
      -jobs 3 -derivedDataPath "$build/DerivedData" \
      CODE_SIGNING_ALLOWED=NO ONLY_ACTIVE_ARCH=NO ARCHS="$(uname -m)" build | tee "$build/xcodebuild.log"
fi
app="$build/Debug-iphonesimulator/Quillstand.app"
if [[ ! -x "$app/Quillstand" ]]; then
    echo "error: missing simulator product $app"
    exit 1
fi
if [[ $mode == build ]]; then exit 0; fi
# Pick a simulated iPad from the installed runtimes supported by this Xcode.
device=$(xcrun simctl list -j devices available | python3 -c '
import json,sys
devices = json.load(sys.stdin)["devices"]
for runtime in sorted(devices, reverse=True):
    if ".iOS-" in runtime:
        for device in devices[runtime]:
            if device["name"].startswith("iPad"):
                print("::notice::Simulator",runtime, device["name"],file=sys.stderr)
                print(device["udid"])
                sys.exit(0)
sys.exit("No installed iPad simulator")')
echo "Simulator $device"
xcrun simctl bootstatus "$device" -b
id=org.quillstand.editor
echo "Installing $app on $device"
xcrun simctl install "$device" "$app"
container=$(xcrun simctl get_app_container "$device" "$id" data)
# A unique marker prevents an earlier successful launch from passing this run.
marker="ready-$(uuidgen)"
echo "Launching $id"
xcrun simctl launch --terminate-running-process "$device" "$id" -Smoke "$marker"
for attempt in {1..40}; do
    if [[ -s "$container/tmp/$marker" ]]; then break; fi
    sleep 1
done
sleep 1
echo "Capturing the simulator screen"
xcrun simctl io "$device" screenshot "$build/ipad.png"
if ! grep -qx ready "$container/tmp/$marker"; then
    echo "error: app launch check did not finish on $device"
    xcrun simctl spawn "$device" log show --last 1m --style compact --predicate 'process == "Quillstand"' | tail -50
    exit 1
fi
cp "$container/tmp/$marker.pdf" "$build/preview.pdf"
grep -aFq '/Type /Pages /Count 1 ' "$build/preview.pdf"
echo "::notice::iPad launched. Bravura, pitch, hit-test, MSCZ chord, Studio engraving, final staff and bar hit-test, 30 staves on one page and PDFKit preview passed. Screenshot and PDF sizes in bytes $(wc -c < "$build/ipad.png") / $(wc -c < "$build/preview.pdf")."
if [[ -n "${GITHUB_SHA:-}" ]]; then
    printf 'Corresponding source and build scripts\nhttps://github.com/%s/tree/%s\n' "$GITHUB_REPOSITORY" "$GITHUB_SHA" > "$build/source.txt"
    ditto -c -k --keepParent "$app" "$build/Quillstand-simulator.zip"
fi
