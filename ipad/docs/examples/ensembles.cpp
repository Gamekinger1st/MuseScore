// SPDX-License-Identifier: GPL-3.0-only
// Original four-bar exercise for checking section entrances and instrument exchange.
#include "Score.h"
#include <fstream>
#include <stdexcept>
using namespace quill;
using namespace std;

static void makeExercise(const Catalog &catalog, Ensemble ensemble, const string &name)
{
    Editor edit(Score::create(catalog, ensemble, 4));
    edit.rename(name);
    edit.tempo(116);
    auto note = [&](int staff, int bar, int eighth, int duration, int key) {
        edit.write({staff, bar, 0, 240 * eighth}, 240 * duration, key);
    };
    // Sounding pitches in D Dorian. Exchange the upper line between sections.
    const int lead[][4] = {{74, 81, 76, 77}, {79, 74, 71, 76}, {72, 79, 81, 76}, {77, 76, 74, 74}};
    const int bass[] = {38, 43, 36, 38};
    const int harmony[][3] = {{65, 69, 64}, {67, 71, 62}, {64, 67, 69}, {65, 69, 62}};
    for (int m = 0; m < 4; ++m) {
        auto line = [&](int staff, int offset) {
            note(staff, m, 0, 2, lead[m][0] + offset);
            note(staff, m, 2, 1, lead[m][1] + offset);
            note(staff, m, 3, 1, lead[m][2] + offset);
            note(staff, m, 4, m == 3 ? 4 : 2, lead[m][3] + offset);
        };
        auto support = [&](int first, int last, int offset) {
            for (int i = first; i <= last; ++i) {
                int p = harmony[m][(i - first) % 3] + offset;
                if (m == 3)
                    note(i, m, 0, 8, p);
                else {
                    note(i, m, 2, 2, p);
                    note(i, m, 5, 1, p);
                }
            }
        };
        auto lower = [&](int staff, int offset) {
            note(staff, m, 0, m == 3 ? 8 : 3, bass[m] + offset);
            if (m != 3)
                note(staff, m, 4, 2, bass[m] + offset + 7);
        };
        if (ensemble == Ensemble::Marching) {
            if (m % 2 == 0 || m == 3) {
                line(0, 0);
                line(1, 0);
                support(2, 4, 0);
            }
            support(5, 7, -12);
            if (m % 2 == 1) {
                line(8, -12);
                support(9, 10, 0);
            }
            support(11, 12, -12);
            support(13, 15, -12);
            lower(16, 0);
            lower(17, 0);
            note(18, m, 0, 2, 50);
            if (m != 3) {
                note(18, m, 3, 1, 53);
                note(18, m, 4, 2, 50);
                note(19, m, 6, 1, 60);
                note(19, m, 7, 1, 48);
                note(20, m, 4, 2, 61);
            }
            note(20, m, 0, 2, 90);
            if (m == 0 || m == 3)
                note(21, m, 0, 2, 72);
            lower(22, 0);
            note(23, m, 0, 2, lead[m][0] + 12);
            line(24, 0);
            support(25, 26, 0);
            support(27, 28, -12);
            lower(29, 0);
        } else {
            if (m == 0 || m == 3) {
                line(0, 0);
                support(1, 3, 0);
            }
            support(4, 5, 0);
            lower(6, 12);
            lower(7, 0);
            if (m >= 1)
                support(8, 11, -12);
            if (m >= 2) {
                line(12, -12);
                support(13, 14, 0);
                support(15, 17, -12);
                lower(18, 0);
            }
            lower(19, 0);
            note(20, m, 0, 2, lead[m][0] + 12);
            line(21, 0);
            support(22, 23, 0);
            lower(24, 12);
            lower(25, 0);
        }
    }
    ofstream out(name + ".mscz", ios::binary);
    out << edit.score().mscz();
    out.close();
    if (!out)
        throw runtime_error("Could not save exercise");
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    ifstream file(argv[1]);
    auto catalog = instruments({istreambuf_iterator<char>(file), {}});
    makeExercise(catalog, Ensemble::Marching, "Field check");
    makeExercise(catalog, Ensemble::Orchestra, "Orchestra check");
}
