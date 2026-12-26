// SPDX-License-Identifier: GPL-3.0-only
#include "Score.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace quill;
using namespace std;
#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition))                                                                                    \
            throw runtime_error(#condition);                                                                 \
    } while (false)

int main(int argc, char **argv)
try {
    CHECK(argc == 2);
    CHECK(engineCheck());
    CHECK(xmlTicks("quarter", 1) == 720);
    CHECK(unpack(compressMusicXML("<example/>")) == "<example/>");
    CHECK(unpack(compressScore("<example/>")) == "<example/>");
    cout << "MuseScore pitch, duration and archive checks passed\n";
    ifstream file(argv[1]);
    auto catalog = instruments({istreambuf_iterator<char>(file), {}});
    CHECK(catalog.size() > 300);
    for (auto kind : {Ensemble::Solo, Ensemble::Marching, Ensemble::Orchestra}) {
        Editor editor(Score::create(catalog, kind, 64));
        editor.write({}, quarter, 60);
        editor.write({}, quarter, 64, true);
        CHECK(editor.score().at({}).at(0).pitches.size() == 2);
        CHECK(editor.undo() && editor.score().at({}).at(0).pitches.size() == 1);
        CHECK(editor.redo() && editor.score().at({}).at(0).pitches.size() == 2);
        cout << editor.score().title << " · " << editor.score().staves.size() << " staves\n";
    }
} catch (const exception &e) {
    cerr << e.what() << '\n';
    return 1;
}
