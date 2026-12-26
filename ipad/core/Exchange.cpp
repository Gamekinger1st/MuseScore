// SPDX-License-Identifier: GPL-3.0-only
#include "Score.h"
#include "thirdparty/pugixml/pugixml.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace quill
{
using namespace std;
using Node = pugi::xml_node;
namespace
{
void require(bool ok, const char *message = "Unsupported notation in this draft editor")
{
    if (!ok)
        throw invalid_argument(message);
}
template <typename T> Node put(Node parent, const char *key, T value)
{
    Node node = parent.append_child(key);
    node.text().set(value);
    return node;
}
string serialize(pugi::xml_document &doc)
{
    ostringstream result;
    doc.save(result, "", pugi::format_raw);
    return result.str();
}
const char *type(int ticks)
{
    switch (ticks) {
    case 1920:
        return "whole";
    case 960:
        return "half";
    case 480:
        return "quarter";
    case 240:
        return "eighth";
    case 120:
        return "16th";
    default:
        throw invalid_argument("Unsupported duration");
    }
}
int base(int length)
{
    for (int n = 1920; n >= grid; n /= 2)
        if (length == n || length == n + n / 2)
            return n;
    throw invalid_argument("Use a standard or single-dotted note");
}

// Silence is implicit in the editor, explicit in both exchange formats.
template <class F> void timeline(const Voice &voice, int total, F emit)
{
    int cursor = 0;
    auto gap = [&](int until) {
        while (cursor < until) {
            int n = 1920;
            while (n > grid && (n > until - cursor || cursor % n))
                n /= 2;
            emit(n, vector<int>{});
            cursor += n;
        }
    };
    for (const auto &note : voice) {
        gap(note.tick);
        emit(note.length, note.pitches);
        cursor += note.length;
    }
    gap(total);
}
int lastVoice(const Bar &bar)
{
    int i = 3;
    while (i && bar[i].empty())
        --i;
    return i;
}
void setMeter(Score &score, int beats, int unit)
{
    require(beats >= 1 && beats <= 12 && (unit == 4 || unit == 8),
            "Only simple quarter or eighth meters are supported");
    score.beats = beats;
    score.unit = unit;
}
void setTempo(Score &s, double bpm)
{
    require(bpm >= 30 && bpm <= 300.01, "Unsupported tempo");
    s.bpm = int(round(bpm));
}
void addBar(Staff &st)
{
    require(st.measures.size() < 1024, "Too many measures");
    st.measures.emplace_back();
}
void addStaff(Score &s, Instrument instrument)
{
    require(s.staves.size() < 96, "Too many staves");
    s.staves.push_back({std::move(instrument), {}});
}
void readStudio(Node doc, Score &s)
{
    require(string(doc.attribute("version").value()).rfind("4.", 0) == 0, "Choose a MuseScore 4 file");
    auto root = doc.child("Score");
    require(root.child("Division").text().as_int(480) == 480);
    for (auto meta : root.children("metaTag"))
        if (string(meta.attribute("name").value()) == "workTitle")
            s.title = meta.child_value();
    for (auto part : root.children("Part")) {
        auto inst = part.child("Instrument");
        for (auto staff : part.children("Staff")) {
            Instrument x;
            x.name = part.child_value("trackName");
            if (x.name.empty())
                x.name = inst.child_value("longName");
            x.id = inst.attribute("id").value();
            x.program = inst.child("Channel").child("program").attribute("value").as_int();
            x.chromatic = inst.child("transposeChromatic").text().as_int();
            x.diatonic = inst.child("transposeDiatonic").text().as_int();
            x.clef = staff.child("defaultClef").text().as_string(inst.child("clef").text().as_string("G"));
            for (auto drum : inst.children("Drum")) {
                int key = drum.attribute("pitch").as_int(-1);
                require(key >= 0 && key < 128);
                x.drums[key] = {drum.child_value("name"), clamp(drum.child("line").text().as_int(4), -4, 12),
                                drum.child("head").text().as_string("normal")};
            }
            addStaff(s, x);
        }
    }
    int idx = 0;
    for (auto node : root.children("Staff")) {
        auto &staff = s.staves.at(idx++);
        for (auto measure : node.children("Measure")) {
            require(!measure.attribute("len") && !measure.child("multiMeasureRest"));
            addBar(staff);
            int v = 0;
            for (auto voice : measure.children("voice")) {
                auto &notes = staff.measures.back().at(v++);
                int tick = 0;
                for (auto el : voice.children()) {
                    string tag = el.name();
                    if (tag == "TimeSig") {
                        require(staff.measures.size() == 1);
                        setMeter(s, el.child("sigN").text().as_int(), el.child("sigD").text().as_int());
                    } else if (tag == "Tempo") {
                        require(staff.measures.size() == 1 && !tick);
                        setTempo(s, el.child("tempo").text().as_double() * 60);
                    } else if (tag == "Clef") {
                        require(staff.measures.size() == 1 && !tick);
                        staff.instrument.clef = el.child("concertClefType").text().as_string("G");
                    } else if (tag == "Chord" || tag == "Rest") {
                        require(!el.child("grace") && !el.child("Tuplet"));
                        string name = el.child_value("durationType");
                        int dots = el.child("dots").text().as_int();
                        require(dots == 0 || dots == 1);
                        int length = name == "measure" ? s.ticks() : xmlTicks(name, dots);
                        require(length > 0 && length % grid == 0 && tick + length <= s.ticks());
                        if (tag == "Chord") {
                            vector<int> pitches;
                            for (auto n : el.children("Note"))
                                pitches.push_back(n.child("pitch").text().as_int(-1));
                            sort(pitches.begin(), pitches.end());
                            notes.push_back({tick, length, pitches});
                        }
                        tick += length;
                    } else
                        require(tag != "location" && tag != "Tuplet" && tag != "tick" &&
                                tag != "MeasureRepeat");
                }
            }
        }
    }
}
void readMusicXML(Node doc, Score &s)
{
    s.title = doc.child("work").child_value("work-title");
    map<string, Instrument> parts;
    for (auto part : doc.child("part-list").children("score-part")) {
        Instrument x;
        x.name = part.child_value("part-name");
        x.program = part.child("midi-instrument").child("midi-program").text().as_int(1) - 1;
        parts[part.attribute("id").value()] = x;
    }
    for (auto node : doc.children("part")) {
        addStaff(s, parts.at(node.attribute("id").value()));
        auto &st = s.staves.back();
        int divisions = 1;
        for (auto measure : node.children("measure")) {
            addBar(st);
            int tick = 0;
            for (auto el : measure.children()) {
                string tag = el.name();
                if (tag == "attributes") {
                    require(el.child("staves").text().as_int(1) == 1,
                            "Split multi-staff MusicXML parts first");
                    divisions = el.child("divisions").text().as_int(divisions);
                    require(divisions > 0 && divisions <= 100000);
                    if (auto time = el.child("time")) {
                        require(st.measures.size() == 1);
                        setMeter(s, time.child("beats").text().as_int(),
                                 time.child("beat-type").text().as_int());
                    }
                    if (auto clef = el.child("clef"))
                        st.instrument.clef = clef.child_value("sign");
                    if (auto tr = el.child("transpose")) {
                        require(st.measures.size() == 1 && !tr.child("octave-change"));
                        st.instrument.chromatic = tr.child("chromatic").text().as_int();
                        st.instrument.diatonic = tr.child("diatonic").text().as_int();
                        require(st.instrument.chromatic >= -36 && st.instrument.chromatic <= 36);
                    }
                } else if (tag == "direction" || tag == "sound") {
                    auto sound = tag == "direction" ? el.child("sound") : el;
                    if (sound.attribute("tempo")) {
                        require(st.measures.size() == 1 && !tick);
                        setTempo(s, sound.attribute("tempo").as_double());
                    }
                } else if (tag == "backup" || tag == "forward" || tag == "note") {
                    long long duration = el.child("duration").text().as_int() * 480LL;
                    require(duration > 0 && duration % divisions == 0 && duration / divisions <= s.ticks());
                    int length = int(duration / divisions);
                    if (tag == "backup")
                        tick -= length;
                    else if (tag == "forward")
                        tick += length;
                    else {
                        auto &notes = st.measures.back().at(el.child("voice").text().as_int(1) - 1LL);
                        bool chord = bool(el.child("chord"));
                        if (!el.child("rest")) {
                            auto p = el.child("pitch");
                            string step = p.child_value("step");
                            auto index = string("CDEFGAB").find(step);
                            int octave = p.child("octave").text().as_int(-2);
                            double alter = p.child("alter").text().as_double();
                            require(step.size() == 1 && index < 7 && octave >= -1 && octave <= 9 &&
                                    alter >= -2 && alter <= 2 && alter == floor(alter) &&
                                    !el.child("time-modification"));
                            int pitch = naturalPitch((octave - 4) * 7 + int(index)) + int(alter) +
                                        st.instrument.chromatic;
                            base(length);
                            if (chord) {
                                require(!notes.empty() && notes.back().tick + length == tick &&
                                        notes.back().length == length);
                                auto &keys = notes.back().pitches;
                                require(keys.size() < 32);
                                keys.insert(lower_bound(keys.begin(), keys.end(), pitch), pitch);
                            } else
                                notes.push_back({tick, length, {pitch}});
                        }
                        if (!chord)
                            tick += length;
                    }
                    require(tick >= 0 && tick <= s.ticks());
                }
            }
        }
    }
}
} // namespace

Score readMidi(const string &input);
Score Score::open(const string &bytes)
{
    require(!bytes.empty() && bytes.size() <= 16 * 1024 * 1024, "Empty score or file over 16 MiB");
    if (bytes.rfind("MThd", 0) == 0)
        return readMidi(bytes);
    const string xml = bytes.rfind("PK", 0) == 0 ? unpack(bytes) : bytes;
    pugi::xml_document doc;
    require(bool(doc.load_buffer(xml.data(), xml.size())), "Cannot parse score XML");
    Score result;
    if (auto node = doc.child("museScore"))
        readStudio(node, result);
    else if (auto node = doc.child("score-partwise"))
        readMusicXML(node, result);
    else
        throw invalid_argument("Choose MSCZ, MSCX, MusicXML, MXL or MIDI");
    result.validate();
    return result;
}

string Score::mscx() const
{
    validate();
    pugi::xml_document doc;
    auto mu = doc.append_child("museScore");
    mu.append_attribute("version") = "4.70";
    auto root = mu.append_child("Score");
    put(root, "Division", quarter);
    // Studio also reads an inline Style in 4.x. Budget about 9 staff spaces
    // per part so full marching and orchestral systems fit on an A4 page.
    if (staves.size() > 16)
        put(root.append_child("Style"), "spatium", 28.5 / staves.size());
    put(root, "metaTag", title.c_str()).append_attribute("name") = "workTitle";
    int id = 0;
    for (const auto &st : staves) {
        auto &x = st.instrument;
        auto part = root.append_child("Part");
        part.append_attribute("id") = id + 1;
        auto staff = part.append_child("Staff");
        staff.append_attribute("id") = ++id;
        auto kind = staff.append_child("StaffType");
        kind.append_attribute("group") = x.drums.empty() ? "pitched" : "percussion";
        put(kind, "name", x.drums.empty() ? "stdNormal" : "perc5Line");
        put(staff, "defaultClef", x.clef.c_str());
        put(part, "trackName", x.name.c_str());
        auto inst = part.append_child("Instrument");
        if (!x.id.empty())
            inst.append_attribute("id") = x.id.c_str();
        put(inst, "longName", x.name.c_str());
        put(inst, "trackName", x.name.c_str());
        put(inst, "transposeDiatonic", x.diatonic);
        put(inst, "transposeChromatic", x.chromatic);
        if (!x.drums.empty())
            put(inst, "useDrumset", 1);
        for (auto &[pitch, drum] : x.drums) {
            auto d = inst.append_child("Drum");
            d.append_attribute("pitch") = pitch;
            put(d, "head", drum.head.c_str());
            put(d, "line", drum.line);
            put(d, "voice", 0);
            put(d, "name", drum.name.c_str());
        }
        put(inst, "clef", x.clef.c_str());
        inst.append_child("Channel").append_child("program").append_attribute("value") = x.program;
    }
    id = 0;
    for (const auto &st : staves) {
        auto staff = root.append_child("Staff");
        staff.append_attribute("id") = ++id;
        int i = 0;
        for (const auto &bar : st.measures) {
            auto m = staff.append_child("Measure");
            for (int v = 0; v <= lastVoice(bar); ++v) {
                auto voice = m.append_child("voice");
                if (!i && !v) {
                    auto t = voice.append_child("TimeSig");
                    put(t, "sigN", beats);
                    put(t, "sigD", unit);
                    if (id == 1) {
                        auto tempo = voice.append_child("Tempo");
                        put(tempo, "tempo", bpm / 60.0);
                        put(tempo, "text", ("Quarter = " + to_string(bpm)).c_str());
                    }
                }
                if (bar[v].empty()) {
                    if (!v) {
                        auto rest = voice.append_child("Rest");
                        put(rest, "durationType", "measure");
                        put(rest, "duration", (to_string(beats) + "/" + to_string(unit)).c_str());
                    }
                    continue;
                }
                timeline(bar[v], ticks(), [&](int length, const vector<int> &keys) {
                    auto el = voice.append_child(keys.empty() ? "Rest" : "Chord");
                    if (length != base(length))
                        put(el, "dots", 1);
                    put(el, "durationType", type(base(length)));
                    for (int p : keys) {
                        auto n = el.append_child("Note");
                        put(n, "pitch", p);
                        put(n, "tpc", spelling(p));
                        if (st.instrument.chromatic)
                            put(n, "tpc2", spelling(displayedPitch(st.instrument, p, false)));
                    }
                });
            }
            ++i;
        }
    }
    return serialize(doc);
}

string Score::musicXML() const
{
    validate();
    pugi::xml_document doc;
    auto root = doc.append_child("score-partwise");
    root.append_attribute("version") = "4.0";
    put(root.append_child("work"), "work-title", title.c_str());
    auto list = root.append_child("part-list");
    int id = 0;
    for (const auto &st : staves) {
        auto &x = st.instrument;
        auto label = "P" + to_string(++id);
        auto part = list.append_child("score-part");
        part.append_attribute("id") = label.c_str();
        put(part, "part-name", x.name.c_str());
        auto inst = part.append_child("score-instrument");
        inst.append_attribute("id") = (label + "-I1").c_str();
        put(inst, "instrument-name", x.name.c_str());
        auto midi = part.append_child("midi-instrument");
        midi.append_attribute("id") = (label + "-I1").c_str();
        put(midi, "midi-program", x.program + 1);
        auto body = root.append_child("part");
        body.append_attribute("id") = label.c_str();
        int i = 0;
        for (const auto &bar : st.measures) {
            auto m = body.append_child("measure");
            m.append_attribute("number") = ++i;
            if (i == 1) {
                auto a = m.append_child("attributes");
                put(a, "divisions", quarter);
                auto t = a.append_child("time");
                put(t, "beats", beats);
                put(t, "beat-type", unit);
                auto c = a.append_child("clef");
                put(c, "sign", x.clef == "PERC" ? "percussion" : x.clef == "C3" ? "C" : x.clef.c_str());
                put(c, "line", x.clef == "F" ? 4 : x.clef == "G" ? 2 : 3);
                if (x.chromatic) {
                    auto tr = a.append_child("transpose");
                    put(tr, "diatonic", x.diatonic);
                    put(tr, "chromatic", x.chromatic);
                }
                if (id == 1)
                    m.append_child("sound").append_attribute("tempo") = bpm;
            }
            for (int v = 0; v <= lastVoice(bar); ++v) {
                if (v)
                    put(m.append_child("backup"), "duration", ticks());
                timeline(bar[v], ticks(), [&](int length, const vector<int> &keys) {
                    auto write = [&](int pitch, bool chord) {
                        auto n = m.append_child("note");
                        if (chord)
                            n.append_child("chord");
                        if (pitch < 0)
                            n.append_child("rest");
                        else {
                            int written = pitch - x.chromatic;
                            require(written >= 0 && written <= 127, "Cannot represent transposed pitch");
                            int step = staffStep(written);
                            int offset = (step % 7 + 7) % 7;
                            auto p = n.append_child("pitch");
                            put(p, "step", string(1, "CDEFGAB"[offset]).c_str());
                            if (written != naturalPitch(step))
                                put(p, "alter", written - naturalPitch(step));
                            put(p, "octave", 4 + (step - offset) / 7);
                        }
                        put(n, "duration", length);
                        put(n, "voice", v + 1);
                        put(n, "type", type(base(length)));
                        if (length != base(length))
                            n.append_child("dot");
                    };
                    if (keys.empty())
                        write(-1, false);
                    else
                        for (size_t j = 0; j < keys.size(); ++j)
                            write(keys[j], j > 0);
                });
            }
        }
    }
    return serialize(doc);
}
} // namespace quill
