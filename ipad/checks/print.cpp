// SPDX-License-Identifier: GPL-3.0-only
#include "Score.h"
#include "Studio.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace std;
using namespace quill;
static string readFile(const char *path)
{
    ifstream file(path, ios::binary);
    if (!file)
        throw runtime_error(string("Missing file ") + path);
    return {istreambuf_iterator<char>(file), {}};
}
static void render(const Score &score, const string &filename, bool singlePage = true)
{
    const auto pdf = printScore(score);
    const string label = "/Type /Pages /Count ";
    auto position = pdf.find(label);
    if (pdf.substr(0, 5) != "%PDF-" || position == string::npos || pdf.find("%%EOF") == string::npos)
        throw runtime_error("Incomplete PDF");
    int pages = stoi(pdf.substr(position + label.size(), 6));
    cout << score.title << " (" << score.staves.size() << " staves, " << score.bars() << " measures) printed "
         << pages << " pages, " << pdf.size() << " bytes" << endl;
    if (pages < 1 || (pages == 1) != singlePage || pdf.size() < size_t(pages) * 1000)
        throw runtime_error("Unexpected page count or content size");
    ofstream out(filename, ios::binary);
    out << pdf;
    out.close();
    if (!out)
        throw runtime_error("Could not save PDF");
}
int main(int argc, char **argv)
try {
    if (argc != 5)
        return 2;
    auto catalog = instruments(readFile(argv[2]));
    initializeStudio(argv[1]);
    Editor editor(Score::create(catalog, Ensemble::Marching));
    editor.write({}, quarter, 60);
    editor.write({}, quarter, 64, true);
    render(editor.score(), "chord.pdf");
    initializeStudio(argv[1]);
    render(Score::open(readFile(argv[3])), "field.pdf");
    render(Score::open(readFile(argv[4])), "orchestra.pdf");
    render(Score::create(catalog, Ensemble::Marching, 64), "long.pdf", false);
    editor.undo();
    render(editor.score(), "after-undo.pdf");
} catch (const exception &e) {
    cerr << e.what() << endl;
    return 1;
}
