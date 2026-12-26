// SPDX-License-Identifier: GPL-3.0-only
#include "Playback.h"
#include <fstream>
#include <chrono>
#include <iostream>
#include <sys/resource.h>
using namespace quill;
using namespace std;
using Clock = chrono::steady_clock;
int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    ifstream file(argv[1]);
    auto catalog = instruments({istreambuf_iterator<char>(file), {}});
    auto score = Score::create(catalog, Ensemble::Marching, 128);
    for (auto &staff : score.staves)
        for (auto &bar : staff.measures)
            for (int i = 0; i < 8; ++i)
                bar[0].push_back(
                    {240 * i,
                     240,
                     {staff.instrument.drums.empty() ? 60 : staff.instrument.drums.begin()->first}});
    score.validate();
    auto t0 = Clock::now();
    auto archive = score.mscz();
    auto t1 = Clock::now();
    Editor reopened(Score::open(archive));
    auto t2 = Clock::now();
    auto passage = reopened.copy({}, 30, 4);
    for (int i = 0; i < 1000; i++) {
        reopened.write({i % 30, i % 128, 0, 0}, 240, 61);
        reopened.undo();
    }
    auto t3 = Clock::now();
    Playback player(reopened.score(), {}, true);
    auto t4 = Clock::now();
    float left[441], right[441];
    for (int i = 0; i < 1000; ++i)
        player.render(left, right, 441);
    auto t5 = Clock::now();
    size_t count = 0;
    for (auto &staff : reopened.score().staves)
        for (auto &bar : staff.measures)
            count += bar[0].size();
    if (count != 30720)
        return 1;
    rusage mem{};
    getrusage(RUSAGE_SELF, &mem);
    auto ms = [](auto a, auto b) { return chrono::duration<double, milli>(b - a).count(); };
    cout << "30 staves x 128 measures x 8 notes = " << count << " notes verified\n"
         << "MSCZ " << archive.size() << " bytes\n"
         << "Save " << ms(t0, t1) << " ms\nOpen " << ms(t1, t2) << " ms\n1000 note edits with undo "
         << ms(t2, t3) << " ms\nSchedule " << ms(t3, t4) << " ms\nRender 10 s of stereo PCM " << ms(t4, t5)
         << " ms\nPeak RSS " << mem.ru_maxrss << " KiB\n";
}
