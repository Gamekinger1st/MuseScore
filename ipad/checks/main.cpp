// SPDX-License-Identifier: GPL-3.0-only
#include "Playback.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <sstream>
using namespace quill;
using namespace std;
#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition))                                                                                    \
            throw runtime_error(#condition);                                                                 \
    } while (false)
template <class F> void reject(F action)
{
    try {
        action();
    } catch (const exception &) {
        return;
    }
    throw runtime_error("Should have rejected invalid input");
}
void putFile(string name, const string &data)
{
    ofstream out("test." + name, ios::binary);
    out << data;
    CHECK(out.good());
}
int main(int argc, char **argv)
try {
    if (argc == 4 && string(argv[1]) == "--compare") {
        auto read = [](const char *file) {
            ifstream stream(file, ios::binary);
            CHECK(stream.good());
            return Score::open({istreambuf_iterator<char>(stream), {}});
        };
        auto a = read(argv[2]), b = read(argv[3]);
        CHECK(a.staves.size() == b.staves.size() && a.bars() == b.bars());
        CHECK(a.ticks() == b.ticks() && a.bpm == b.bpm);
        for (size_t i = 0; i < a.staves.size(); ++i) {
            for (int m = 0; m < a.bars(); ++m)
                for (int v = 0; v < 4; ++v) {
                    Position p{int(i), m, v};
                    auto &x = a.at(p);
                    auto &y = b.at(p);
                    CHECK(x.size() == y.size());
                    for (size_t n = 0; n < x.size(); ++n) {
                        CHECK(x[n].tick == y[n].tick && x[n].length == y[n].length);
                        CHECK(x[n].pitches == y[n].pitches);
                    }
                }
        }
        cout << "Reopened " << argv[3] << " · " << b.staves.size() << " staves, " << b.bars() << " bars, "
             << b.bpm << " BPM, notes and timing match\n";
        return 0;
    }
    CHECK(argc == 2);
    CHECK(engineCheck());
    CHECK(xmlTicks("quarter", 1) == 720);
    CHECK(naturalPitch(-1) == 59 && naturalPitch(-7) == 48);
    CHECK(unpack(compressMusicXML("<example/>")) == "<example/>");
    CHECK(unpack(compressScore("<example/>")) == "<example/>");
    cout << "MuseScore pitch, duration and archive checks passed\n";
    ifstream file(argv[1]);
    auto catalog = instruments({istreambuf_iterator<char>(file), {}});
    CHECK(catalog.size() > 300);
    CHECK(catalog.at("mellophone").chromatic == -7);
    CHECK(catalog.at("marching-snare").drums.size() > 3);
    // Exercise complete audio export, pan, cancellation and a failed output stream.
    auto sample = Score::create(catalog, Ensemble::Solo, 1);
    sample.bpm = 120;
    sample.staves[0].measures[0][0].push_back({0, quarter, {64}});
    ostringstream wav;
    atomic_bool cancel{true};
    CHECK(!writeWave(wav, sample, {}, cancel) && wav.str().empty());
    cancel = false;
    CHECK(writeWave(wav, sample, {{1, -1, false, false}}, cancel));
    auto sound = wav.str();
    CHECK(sound.size() == 44 + 2 * Playback::rate * 4);
    CHECK(sound.substr(0, 4) == "RIFF" && sound.substr(8, 8) == "WAVEfmt " && sound.substr(36, 4) == "data");
    bool audible = false;
    for (size_t offset = 44; offset < sound.size(); offset += 4) {
        audible |= sound[offset] || sound[offset + 1];
        CHECK(sound[offset + 2] == 0 && sound[offset + 3] == 0);
    }
    CHECK(audible);
    putFile("wav", sound);
    wav.setstate(ios::failbit);
    reject([&] { writeWave(wav, sample, {}, cancel); });
    cout << "Stereo WAV, panning, cancellation and write error passed\n";
    for (auto kind : {Ensemble::Solo, Ensemble::Marching, Ensemble::Orchestra}) {
        auto score = Score::create(catalog, kind, 64);
        score.title = "Field & strings <study>";
        Editor editor(score);
        editor.rename("Sketch");
        CHECK(editor.score().title == "Sketch" && editor.undo());
        editor.instrument(0, catalog.at("mellophone"));
        CHECK(editor.score().staves[0].instrument.id == "mellophone" && editor.undo());
        CHECK(editor.score().title == score.title);
        editor.write({}, quarter, 60);
        editor.write({}, quarter, 64, true);
        CHECK(editor.score().at({}).at(0).pitches.size() == 2);
        CHECK(editor.undo() && editor.score().at({}).at(0).pitches.size() == 1);
        CHECK(editor.redo() && editor.score().at({}).at(0).pitches.size() == 2);
        reject([&] { editor.write({0, 0, 0, 120}, 240, 63); });
        reject([&] { editor.write({0, 0, 0, 1800}, 480, 63); });
        reject([&] { editor.write({}, 480, 128); });
        editor.meter(6, 8);
        CHECK(editor.score().ticks() == 1440 && editor.undo());
        auto section = editor.copy({}, int(score.staves.size()), 4);
        editor.replace({0, 8}, section);
        CHECK(editor.score().at({0, 8})[0].pitches.size() == 2);
        reject([&] { editor.replace({0, 63}, section); });
        CHECK(editor.undo() && editor.score().at({0, 8}).empty());
        editor.write({0, 0, 1, 240}, 720, 55);
        editor.write({0, 0, 3, 960}, 240, 73);
        editor.paste({0, 2}, editor.score().staves[0].measures[0]);
        editor.write({0, 2, 0, 0}, 480, -1);
        CHECK(editor.score().at({0, 2}).empty());
        CHECK(editor.undo());
        editor.tempo(125);
        CHECK(!editor.canRedo());
        editor.addMeasure();
        CHECK(editor.undo() && editor.score().bars() == 64);
        CHECK(editor.redo() && editor.score().bars() == 65);
        const auto &s = editor.score();
        editor.write({int(s.staves.size() - 1), 64, 0, 480}, 240, 54);
        auto mx = s.musicXML();
        for (const string &bytes : {s.mscx(), s.mscz(), mx, compressMusicXML(mx)}) {
            auto copy = Score::open(bytes);
            CHECK(copy.title == s.title && copy.bars() == s.bars() && copy.staves.size() == s.staves.size());
            CHECK(copy.bpm == 125 && copy.ticks() == 1920);
            for (size_t j = 0; j < s.staves.size(); ++j) {
                CHECK(copy.staves[j].instrument.chromatic == s.staves[j].instrument.chromatic);
                for (int b = 0; b < s.bars(); b++)
                    for (int v = 0; v < 4; v++) {
                        Position pos{int(j), b, v};
                        auto &a = copy.at(pos);
                        auto &original = s.at(pos);
                        CHECK(a.size() == original.size());
                        for (size_t n = 0; n < a.size(); ++n) {
                            CHECK(a[n].tick == original[n].tick && a[n].length == original[n].length);
                            CHECK(a[n].pitches == original[n].pitches);
                        }
                    }
            }
        }
        cout << s.staves.size() << " staves x " << s.bars() << " bars · MSCX, MSCZ, MusicXML, MXL passed\n";
        if (kind == Ensemble::Marching) {
            auto xml = s.mscx();
            auto sizeTag = xml.find("<spatium>");
            CHECK(sizeTag != string::npos && abs(stod(xml.substr(sizeTag + 9)) - 0.95) < 1e-6);
            CHECK(s.staves.back().instrument.clef == "F");
            editor.write({11, 1, 0, 0}, quarter, 65);
            editor.write({16, 1, 0, 0}, quarter, 41);
            editor.write({18, 2, 0, 0}, quarter, 50);
            auto drum = Score::open(s.mscz()).staves[18].instrument.drums.at(53);
            CHECK(drum.name == "Rim Click" && drum.line == -1 && drum.head == "cross");
            putFile("marching.mscz", s.mscz());
        }
        if (kind != Ensemble::Solo)
            continue;
        putFile("mscx", s.mscx());
        putFile("mscz", s.mscz());
        putFile("musicxml", mx);
        putFile("mxl", compressMusicXML(mx));
        putFile("mid", s.midi());
        auto midi = Score::open(s.midi());
        CHECK(midi.bars() == s.bars() && midi.bpm == s.bpm && midi.at({})[0].pitches == s.at({})[0].pitches);
        CHECK(midi.at({0, 0, 1})[0].tick == 240 && midi.at({0, 0, 1})[0].length == 720);
        CHECK(midi.at({0, 64})[0].pitches[0] == 54);
        reject([&] { Score::open(s.midi().substr(0, 38)); });
        reject([&] { Score::open("MThd"); });
        cout << "MIDI file import and truncated input passed\n";
        Playback audio(s, {}, false, 0, true);
        vector<float> left(audio.frameCount() + 1024), right(left.size());
        audio.render(left.data(), right.data(), int(left.size()));
        CHECK(*max_element(left.begin(), left.end()) > 0.03f);
        CHECK(equal(left.begin(), left.begin() + 1024, left.begin() + audio.frameCount()));
        Playback muted(s, {{1, 0, true, false}}, false);
        muted.render(left.data(), right.data(), 512);
        CHECK(all_of(left.begin(), left.begin() + 512, [](float n) { return n == 0; }));
        auto zip = s.mscz();
        zip[50] ^= 0x0f;
        reject([&] { Score::open(zip); });
        reject([&] { Score::open(zip.substr(0, 40)); });
        reject([&] { Score::open("<score/>"); });
        reject([&] { Score::open("<museScore version='4.70'><Score/></museScore>"); });
    }
    cout << "Playback loop, mute, undo/redo, copy, invalid input passed\n";
} catch (const exception &e) {
    cerr << e.what() << '\n';
    return 1;
}
