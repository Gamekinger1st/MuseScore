// SPDX-License-Identifier: GPL-3.0-only
#include "Playback.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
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
    for (auto kind : {Ensemble::Solo, Ensemble::Marching, Ensemble::Orchestra}) {
        auto score = Score::create(catalog, kind, 64);
        score.title = "Field & strings <study>";
        Editor editor(score);
        editor.write({}, quarter, 60);
        editor.write({}, quarter, 64, true);
        CHECK(editor.score().at({}).at(0).pitches.size() == 2);
        CHECK(editor.undo() && editor.score().at({}).at(0).pitches.size() == 1);
        CHECK(editor.redo() && editor.score().at({}).at(0).pitches.size() == 2);
        reject([&] { editor.write({0, 0, 0, 120}, 240, 63); });
        reject([&] { editor.write({0, 0, 0, 1800}, 480, 63); });
        reject([&] { editor.write({}, 480, 128); });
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
        if (kind != Ensemble::Solo)
            continue;
        putFile("mscx", s.mscx());
        putFile("mscz", s.mscz());
        putFile("musicxml", mx);
        putFile("mxl", compressMusicXML(mx));
        putFile("mid", s.midi());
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
