// SPDX-License-Identifier: GPL-3.0-only
#include "Score.h"
#include <algorithm>
#include <deque>
#include <stdexcept>
#include <string_view>
#include <tuple>

namespace quill
{
namespace
{
using namespace std;
void ensure(bool ok)
{
    if (!ok)
        throw invalid_argument("Unsupported or incomplete MIDI. Use type 0 or 1, constant meter and tempo.");
}
struct Reader {
    string_view rest;
    string_view take(size_t size)
    {
        ensure(rest.size() >= size);
        auto result = rest.substr(0, size);
        rest.remove_prefix(size);
        return result;
    }
    int byte() { return static_cast<unsigned char>(take(1)[0]); }
    int data()
    {
        int b = byte();
        ensure(b < 128);
        return b;
    }
    unsigned big(int length)
    {
        unsigned value = 0;
        while (length--)
            value = value * 256 + byte();
        return value;
    }
    unsigned variable()
    {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            int b = byte();
            value = value * 128 + (b & 127);
            if (b < 128)
                return value;
        }
        throw invalid_argument("MIDI delta too long");
    }
};
struct Track {
    map<pair<int, int>, vector<int>> chords;
    map<int, deque<int>> starts;
    int program = 0;
    string name;
};
} // namespace

Score readMidi(const std::string &input)
{
    using namespace std;
    Reader r{input};
    ensure(r.take(4) == "MThd");
    Reader header{r.take(r.big(4))};
    auto format = header.big(2), count = header.big(2), ppq = header.big(2);
    ensure(format <= 1 && count > 0 && count <= 128 && (format || count == 1) && ppq && ppq < 32768);
    Score s;
    s.bpm = 120;
    map<pair<int, int>, Track> parts;
    int last = 0;
    size_t noteCount = 0;
    for (unsigned track = 0; track < count; ++track) {
        ensure(r.take(4) == "MTrk");
        Reader in{r.take(r.big(4))};
        string name;
        unsigned long long clock = 0;
        int running = 0;
        bool ended = false;
        while (!in.rest.empty()) {
            clock += in.variable();
            ensure(clock <= 1024ULL * 12 * ppq);
            int tick = int((clock * 4 + ppq / 2) / ppq) * grid;
            last = max(last, tick);
            ensure(!in.rest.empty());
            int status = static_cast<unsigned char>(in.rest.front());
            if (status >= 128) {
                in.byte();
                running = status < 240 ? status : 0;
            } else {
                ensure(running != 0);
                status = running;
            }
            if (status == 0xff) {
                int tag = in.byte();
                Reader event{in.take(in.variable())};
                if (tag == 0x2f) {
                    ended = true;
                    break;
                }
                if (tag == 3) {
                    // Legacy track names have no defined encoding. Keep printable ASCII only.
                    for (unsigned char c : event.rest)
                        if (c >= 32 && c < 127 && name.size() < 100)
                            name += char(c);
                } else if (tag == 0x51) {
                    auto us = event.big(3);
                    ensure(us && !clock);
                    s.bpm = int((60000000ULL + us / 2) / us);
                } else if (tag == 0x58) {
                    ensure(!clock);
                    s.beats = event.byte();
                    int power = event.byte();
                    ensure(s.beats > 0 && s.beats <= 12 && (power == 2 || power == 3));
                    s.unit = 1 << power;
                }
                continue;
            }
            if (status == 0xf0 || status == 0xf7) {
                in.take(in.variable());
                continue;
            }
            ensure(status < 0xf0);
            int channel = status & 15, kind = status >> 4;
            int a = in.data(), b = (kind == 12 || kind == 13) ? 0 : in.data();
            auto &part = parts[{track, channel}];
            if (kind == 12)
                part.program = a;
            if (kind == 9 && b) {
                ensure(++noteCount <= 100000);
                part.name = name;
                part.starts[a].push_back(tick);
            } else if (kind == 8 || kind == 9) {
                auto &starts = part.starts[a];
                if (starts.empty())
                    continue;
                int start = starts.front();
                starts.pop_front();
                int duration = max(grid, tick - start);
                auto &keys = part.chords[{start, duration}];
                ensure(keys.size() < 32);
                keys.push_back(a);
                last = max(last, start + duration);
            }
        }
        ensure(ended);
    }
    int bars = (last + s.ticks() - 1) / s.ticks();
    ensure(bars > 0 && bars <= 1024);
    for (auto &[key, track] : parts) {
        for (auto &[pitch, active] : track.starts)
            ensure(active.empty());
        if (track.chords.empty())
            continue;
        ensure(s.staves.size() < 96 && (s.staves.size() + 1) * bars <= 32768);
        Instrument x;
        x.name = track.name.empty() ? "Track " + to_string(key.first + 1) : track.name;
        x.program = track.program;
        if (key.second == 9)
            x.clef = "PERC";
        Staff staff{x, vector<Bar>(bars)};
        for (auto &[range, keys] : track.chords) {
            auto [tick, length] = range;
            sort(keys.begin(), keys.end());
            int measure = tick / s.ticks(), pos = tick % s.ticks();
            ensure(pos + length <= s.ticks());
            auto &bar = staff.measures.at(measure);
            auto it = find_if(bar.begin(), bar.end(), [pos](const Voice &v) {
                return v.empty() || v.back().tick + v.back().length <= pos;
            });
            ensure(it != bar.end());
            it->push_back({pos, length, keys});
            if (key.second == 9)
                for (int pitch : keys)
                    staff.instrument.drums[pitch] = {"Drum " + to_string(pitch)};
        }
        s.staves.push_back(std::move(staff));
    }
    s.validate();
    return s;
}
} // namespace quill
