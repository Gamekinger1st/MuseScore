// SPDX-License-Identifier: GPL-3.0-only
#include "Score.h"
#include "thirdparty/pugixml/pugixml.hpp"
#include <algorithm>
#include <stdexcept>

namespace quill
{
using namespace std;
Catalog instruments(const string &xml)
{
    pugi::xml_document doc;
    if (!doc.load_buffer(xml.data(), xml.size()))
        throw runtime_error("Missing instrument library");
    Catalog result;
    for (auto group : doc.child("museScore").children("InstrumentGroup")) {
        for (auto node : group.children("Instrument")) {
            Instrument x;
            x.id = node.attribute("id").value();
            x.name = node.child_value("trackName");
            if (x.name.empty())
                x.name = node.child_value("longName");
            if (x.name.empty() || x.id.empty())
                continue;
            x.program = node.child("Channel").child("program").attribute("value").as_int();
            x.chromatic = node.child("transposeChromatic").text().as_int();
            x.diatonic = node.child("transposeDiatonic").text().as_int();
            if (node.child("clef"))
                x.clef = node.child_value("clef");
            for (auto drum : node.children("Drum")) {
                x.drums[drum.attribute("pitch").as_int()] = drum.child_value("name");
            }
            result[x.id] = x;
        }
    }
    return result;
}

Score Score::create(const Catalog &catalog, Ensemble ensemble, int count)
{
    Score result;
    if (count < 1 || count > 1024)
        throw invalid_argument("Invalid measure count");
    auto add = [&](const string &id, int copies = 1) {
        for (int i = 0; i < copies; ++i) {
            Instrument x = catalog.at(id);
            if (copies > 1)
                x.name += " " + to_string(i + 1);
            result.staves.push_back({x, vector<Bar>(count)});
        }
    };
    if (ensemble == Ensemble::Marching) {
        result.title = "Field ensemble";
        add("flute", 2);
        add("bb-clarinet", 3);
        add("alto-saxophone", 2);
        add("tenor-saxophone");
        add("bb-trumpet", 3);
        add("mellophone", 2);
        add("trombone", 3);
        add("bb-sousaphone", 2);
        add("marching-snare");
        add("marching-tenor-drums");
        add("marching-bass-drums");
        add("marching-cymbals");
        add("timpani");
        add("glockenspiel");
        add("xylophone");
        add("vibraphone", 2);
        add("marimba-single", 2);
        add("bass-synthesizer");
    } else if (ensemble == Ensemble::Orchestra) {
        result.title = "Full orchestra";
        add("flute", 2);
        add("oboe", 2);
        add("bb-clarinet", 2);
        add("bassoon", 2);
        add("horn", 4);
        add("bb-trumpet", 3);
        add("trombone", 3);
        add("tuba");
        add("timpani");
        add("glockenspiel");
        add("violin", 2);
        add("viola");
        add("violoncello");
        add("contrabass");
    } else {
        add("violin");
    }
    result.validate();
    return result;
}

static void validateVoice(const Voice &voice, int ticks)
{
    int cursor = 0;
    for (const auto &note : voice) {
        if (note.tick < cursor || note.tick % grid || note.length <= 0 || note.length % grid ||
            note.length > ticks || note.tick > ticks - note.length || note.pitches.empty() ||
            note.pitches.size() > 32 || note.pitches.front() < 0 || note.pitches.back() > 127 ||
            !is_sorted(note.pitches.begin(), note.pitches.end()) ||
            adjacent_find(note.pitches.begin(), note.pitches.end()) != note.pitches.end())
            throw invalid_argument("Invalid or overlapping chord");
        cursor = note.tick + note.length;
    }
}

void Score::validate() const
{
    if (staves.empty() || staves.size() > 96 || beats < 1 || beats > 12 || (unit != 4 && unit != 8) ||
        bpm < 30 || bpm > 300 || bars() < 1 || bars() > 1024 || staves.size() * bars() > 32768)
        throw invalid_argument("Unsupported score dimensions, meter or tempo");
    for (const auto &staff : staves) {
        const auto &x = staff.instrument;
        if (int(staff.measures.size()) != bars() || x.program < 0 || x.program > 127 || x.chromatic < -36 ||
            x.chromatic > 36 || x.diatonic < -21 || x.diatonic > 21)
            throw invalid_argument("Invalid staff or instrument");
        for (const auto &measure : staff.measures)
            for (const auto &voice : measure)
                validateVoice(voice, ticks());
    }
}

const Voice &Score::at(Position pos) const
{
    return staves.at(pos.staff).measures.at(pos.measure).at(pos.voice);
}

int naturalPitch(int step)
{
    constexpr int scale[] = {0, 2, 4, 5, 7, 9, 11};
    int offset = (step % 7 + 7) % 7;
    return 60 + ((step - offset) / 7) * 12 + scale[offset];
}
int displayedPitch(const Instrument &x, int pitch, bool concert)
{
    return clamp(pitch - (concert ? 0 : x.chromatic), 0, 127);
}

Editor::Editor(Score score) : current(std::move(score))
{
    current.validate();
}

void Editor::write(Position pos, int length, int pitch, bool chord)
{
    if (pitch < -1 || pitch > 127 || pos.tick < 0 || pos.tick % grid || length < grid || length % grid ||
        length > current.ticks() || pos.tick > current.ticks() - length)
        throw invalid_argument("Choose a shorter value or start earlier in the measure");
    auto bar = current.staves.at(pos.staff).measures.at(pos.measure);
    auto &voice = bar.at(pos.voice);
    auto it = lower_bound(voice.begin(), voice.end(), pos.tick,
                          [](const Note &n, int tick) { return n.tick < tick; });
    if (it != voice.end() && it->tick == pos.tick && chord && pitch >= 0) {
        auto &keys = it->pitches;
        auto p = lower_bound(keys.begin(), keys.end(), pitch);
        if (p != keys.end() && *p == pitch) {
            keys.erase(p);
            if (keys.empty())
                voice.erase(it);
        } else
            keys.insert(p, pitch);
    } else {
        if (it != voice.end() && it->tick == pos.tick)
            it = voice.erase(it);
        if ((it != voice.end() && it->tick < pos.tick + length) ||
            (it != voice.begin() && prev(it)->tick + prev(it)->length > pos.tick))
            throw invalid_argument("This value overlaps another note in the same voice");
        if (pitch >= 0)
            voice.insert(it, {pos.tick, length, {pitch}});
    }
    paste(pos, bar);
}

void Editor::paste(Position pos, const Bar &bar)
{
    for (const auto &v : bar)
        validateVoice(v, current.ticks());
    edit({Change::Replace, pos, bar, 0});
}
void Editor::tempo(int bpm)
{
    if (bpm < 30 || bpm > 300)
        throw invalid_argument("Use 30–300 BPM");
    if (current.bpm != bpm)
        edit({Change::Tempo, {}, {}, bpm});
}
void Editor::addMeasure()
{
    if (current.bars() >= 1024 || (current.bars() + 1) * current.staves.size() > 32768)
        throw invalid_argument("Score limit reached");
    edit({Change::Resize, {}, {}, current.bars() + 1});
}
void Editor::rename(const string &title)
{
    edit({Change::Name, {}, {}, 0, {}, title});
}
void Editor::instrument(int staff, const Instrument &x)
{
    edit({Change::Part, {staff}, {}, 0, x});
}
void Editor::apply(Change &change)
{
    switch (change.kind) {
    case Change::Part:
        swap(change.part, current.staves.at(change.pos.staff).instrument);
        break;
    case Change::Name:
        swap(change.title, current.title);
        break;
    case Change::Replace:
        swap(change.bar, current.staves.at(change.pos.staff).measures.at(change.pos.measure));
        break;
    case Change::Tempo:
        swap(current.bpm, change.value);
        break;
    case Change::Resize: {
        int old = current.bars();
        for (auto &s : current.staves)
            s.measures.resize(change.value);
        change.value = old;
        break;
    }
    }
}
void Editor::edit(Change change)
{
    apply(change);
    if (past.size() == 256)
        past.erase(past.begin());
    past.push_back(std::move(change));
    future.clear();
}
bool Editor::undo()
{
    if (past.empty())
        return false;
    apply(past.back());
    future.push_back(std::move(past.back()));
    past.pop_back();
    return true;
}
bool Editor::redo()
{
    if (future.empty())
        return false;
    apply(future.back());
    past.push_back(std::move(future.back()));
    future.pop_back();
    return true;
}
} // namespace quill
