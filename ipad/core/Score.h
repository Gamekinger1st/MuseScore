// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Bridge.h"
#include <array>
#include <map>
#include <string>
#include <vector>

namespace quill
{
constexpr int quarter = 480;
constexpr int grid = quarter / 4;
struct Drum {
    std::string name;
    int line = 4;
    std::string head = "normal";
};
struct Instrument {
    std::string id, name, clef = "G";
    int program = 0, chromatic = 0, diatonic = 0;
    std::map<int, Drum> drums;
};
using Catalog = std::map<std::string, Instrument>;
Catalog instruments(const std::string &xml);
enum class Ensemble { Solo, Marching, Orchestra };
struct Note {
    int tick, length;
    std::vector<int> pitches; // sounding MIDI pitches, low to high
};
using Voice = std::vector<Note>;
using Bar = std::array<Voice, 4>;
struct Staff {
    Instrument instrument;
    std::vector<Bar> measures;
};
struct Position {
    int staff = 0, measure = 0, voice = 0, tick = 0;
};
struct Score {
    std::string title = "Untitled";
    int bpm = 112, beats = 4, unit = 4;
    std::vector<Staff> staves;
    int ticks() const { return beats * (quarter * 4 / unit); }
    int bars() const { return static_cast<int>(staves.at(0).measures.size()); }
    const Voice &at(Position pos) const;
    static Score create(const Catalog &, Ensemble, int bars = 8);
    static Score open(const std::string &bytes);
    void validate() const;
    std::string mscx() const;
    std::string musicXML() const;
    std::string midi() const;
    std::string mscz() const { return compressScore(mscx()); }
};

using Passage = std::vector<std::vector<Bar>>;
class Editor
{
  public:
    explicit Editor(Score score);
    const Score &score() const { return current; }
    void write(Position pos, int length, int pitch, bool chord = false); // -1 inserts silence
    void paste(Position pos, const Bar &bar);
    Passage copy(Position, int staffCount, int measureCount) const;
    void replace(Position, const Passage &);
    void meter(int beats, int unit);
    void tempo(int bpm);
    void rename(const std::string &title);
    void instrument(int staff, const Instrument &x);
    void addMeasure();
    bool undo();
    bool redo();
    bool canUndo() const { return !past.empty(); }
    bool canRedo() const { return !future.empty(); }

  private:
    struct Change {
        enum Kind { Replace, Tempo, Resize, Name, Part, Range, Meter } kind;
        Position pos;
        Bar bar;
        int value;
        Instrument part{};
        std::string title{};
        Passage passage{};
    };
    void apply(Change &change);
    void edit(Change change);
    Score current;
    std::vector<Change> past, future;
};
int naturalPitch(int step);
int displayedPitch(const Instrument &, int pitch, bool concert);
} // namespace quill
