#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Pass the extracted Studio AppImage AppRun and CMake build directory.
set -euo pipefail
studio=$1
build=$2
test -x "$studio"
test -x "$build/checks"
export MU_QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORM=offscreen
ctest --test-dir "$build" -V --no-tests=error
out=$(mktemp -d "$build/desktop.XXXXXXXX")
echo "Round-trip evidence in $out"
for ext in mscz mscx musicxml mxl; do
    "$studio" -o "$out/$ext.mscz" "$build/test.$ext"
    "$build/checks" --compare "$build/test.mscz" "$out/$ext.mscz"
done
"$studio" -o "$out/marching.mscz" "$build/test.marching.mscz"
"$build/checks" --compare "$build/test.marching.mscz" "$out/marching.mscz"
"$studio" -o "$out/desktop.musicxml" "$build/test.mscz"
"$build/checks" --compare "$build/test.mscz" "$out/desktop.musicxml"
"$studio" -o "$out/midi.mscz" "$build/test.mid"
"$studio" -o "$out/desktop.pdf" "$build/test.mscz"
python3 - "$out" "$build" <<'PY'
import sys
import wave
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZipFile

out, build = map(Path, sys.argv[1:])
for file in (build / 'test.mscz', build / 'test.mxl'):
    with ZipFile(file) as z:
        assert z.testzip() is None
        root = ET.fromstring(z.read('META-INF/container.xml')).find('.//rootfile').get('full-path')
        tree = ET.fromstring(z.read(root))
        assert len(tree.findall('.//Measure') + tree.findall('.//measure')) == 65
with ZipFile(out/'midi.mscz') as z:
    root = next(f for f in z.namelist() if f.endswith('.mscx') and '/' not in f)
    pitches = ET.fromstring(z.read(root)).findall('.//Note/pitch')
    assert sorted(int(p.text) for p in pitches) == sorted([60,64,55,73]*2+[54])
assert (out/'desktop.pdf').read_bytes().startswith(b'%PDF-')
with wave.open(str(build/'test.wav'), 'rb') as audio:
    assert audio.getnchannels() == 2 and audio.getsampwidth() == 2
    assert audio.getframerate() == 44100 and audio.getnframes() == 88200
    assert len(audio.readframes(88200)) == 88200 * 4
print('Verified archive CRCs, score manifests, MIDI pitch counts, stereo WAV and Studio PDF signature')
PY
