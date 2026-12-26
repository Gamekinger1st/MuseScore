// SPDX-License-Identifier: GPL-3.0-only
#include "Score.h"
#include "Studio.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <sys/resource.h>

using namespace quill;
using namespace std;

// Linux diagnostic. The repeated pitches make this easy to reproduce and compress.
int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    ifstream file(argv[1]);
    auto catalog = instruments({istreambuf_iterator<char>(file), {}});
    initializeStudio(argv[2]);
    for (int n : {4, 32, 128, 4}) {
        auto score = Score::create(catalog, Ensemble::Marching, n);
        for (auto &staff : score.staves)
            for (auto &bar : staff.measures)
                for (int k = 0; k < 8; ++k)
                    bar[0].push_back(
                        {240 * k,
                         240,
                         {staff.instrument.drums.empty() ? 60 : staff.instrument.drums.begin()->first}});
        PageLocator locate;
        auto t = chrono::steady_clock::now();
        auto pdf = printScore(score, &locate);
        auto seconds = chrono::duration<double>(chrono::steady_clock::now() - t);
        string label = "/Type /Pages /Count ";
        int pages = stoi(pdf.substr(pdf.find(label) + label.size(), 6));
        rusage mem{};
        getrusage(RUSAGE_SELF, &mem);
        cout << "30 staves x " << n << " bars, " << 240 * n << " notes, " << pages << " PDF pages, "
             << pdf.size() << " bytes, " << seconds.count() << " s, peak RSS " << mem.ru_maxrss << " KiB"
             << endl;
    }
}
