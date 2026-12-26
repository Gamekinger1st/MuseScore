// SPDX-License-Identifier: GPL-3.0-only
#include "Playback.h"
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <tuple>
#include <ostream>

namespace quill
{
using namespace std;
namespace
{
struct Event {
    int tick;
    int duration;
    int pitch;
};
vector<Event> events(const Staff &st, int ticks)
{
    vector<Event> result;
    int start = 0;
    for (const auto &bar : st.measures) {
        for (const auto &voice : bar)
            for (const auto &n : voice)
                for (int pitch : n.pitches)
                    result.push_back({start + n.tick, n.length, pitch});
        start += ticks;
    }
    return result;
}
string bigEndian(int n, int count)
{
    string bytes;
    while (count--)
        bytes += char((n >> (8 * count)) & 255);
    return bytes;
}
string variable(int value)
{
    string bytes(1, char(value & 127));
    while ((value >>= 7))
        bytes.insert(bytes.begin(), char((value & 127) | 128));
    return bytes;
}
string track(string body, int silence)
{
    body += variable(silence) + string("\xff\x2f\0", 3);
    return "MTrk" + bigEndian(int(body.size()), 4) + body;
}
} // namespace
string Score::midi() const
{
    validate();
    string out =
        string("MThd\0\0\0\6\0\1", 10) + bigEndian(int(staves.size() + 1), 2) + bigEndian(quarter, 2);
    string header = string("\0\xff\x51\3", 4) + bigEndian(60000000 / bpm, 3);
    header += string("\0\xff\x58\4", 4) + char(beats) + char(unit == 4 ? 2 : 3) + char(24) + char(8);
    out += track(header, bars() * ticks());
    int next = 0;
    for (auto &st : staves) {
        auto &x = st.instrument;
        int channel = 9;
        if (x.drums.empty()) {
            channel = next++ % 15;
            if (channel >= 9)
                ++channel;
        }
        string body = string("\0\xff\3", 3) + variable(int(x.name.size())) + x.name;
        if (channel != 9)
            body += string{char(0), char(0xc0 | channel), char(x.program)};
        vector<tuple<int, int, int>> changes;
        for (auto e : events(st, ticks())) {
            changes.emplace_back(e.tick, 90, e.pitch);
            changes.emplace_back(e.tick + e.duration, 0, e.pitch);
        }
        sort(changes.begin(), changes.end());
        int last = 0;
        for (auto [tick, velocity, pitch] : changes) {
            body += variable(tick - last) + char(0x90 | channel) + char(pitch) + char(velocity);
            last = tick;
        }
        out += track(body, bars() * ticks() - last);
    }
    return out;
}
Playback::Playback(const Score &score, const vector<Mix> &mix, bool click, int startBar, bool loop)
    : repeat(loop)
{
    if (startBar < 0 || startBar >= score.bars())
        throw invalid_argument("Invalid playback range");
    bool solo = any_of(mix.begin(), mix.end(), [](const Mix &m) { return m.solo; });
    double scale = rate * 60.0 / (quarter * score.bpm);
    int start = startBar * score.ticks();
    int stop = (loop ? startBar + 1 : score.bars()) * score.ticks();
    end = llround((stop - start) * scale);
    auto add = [&](Event e, const Mix &m, int program, bool drum) {
        if (e.tick < start || e.tick >= stop)
            return;
        double hz = 440 * exp2((e.pitch - 69) / 12.0);
        double step = 6.283185307179586 * hz / rate;
        tones.push_back({llround((e.tick - start) * scale), llround(e.duration * scale), step,
                         0.13f * m.level * (1 - m.pan), 0.13f * m.level * (1 + m.pan),
                         0.08f + (program % 8) * 0.05f, drum});
    };
    for (size_t i = 0; i < score.staves.size(); ++i) {
        Mix m = i < mix.size() ? mix[i] : Mix{};
        if (m.mute || (solo && !m.solo))
            continue;
        auto &st = score.staves[i];
        for (auto e : events(st, score.ticks()))
            add(e, m, st.instrument.program, !st.instrument.drums.empty());
    }
    if (click)
        for (int t = start; t < stop; t += quarter * 4 / score.unit)
            add({t, 45, t % score.ticks() ? 84 : 96}, Mix{}, 0, false);
    sort(tones.begin(), tones.end(), [](auto &a, auto &b) { return a.start < b.start; });
}
void Playback::render(float *left, float *right, int frames)
{
    for (int i = 0; i < frames; ++i) {
        if (now >= end && repeat) {
            now = 0;
            next = 0;
            active.fill(nullptr);
        }
        while (next < tones.size() && tones[next].start <= now) {
            active[replace++ % active.size()] = &tones[next++];
        }
        float l = 0, r = 0;
        for (auto &tone : active) {
            if (!tone)
                continue;
            auto age = now - tone->start;
            if (age >= tone->length || now >= end) {
                tone = nullptr;
                continue;
            }
            auto phase = age * tone->step;
            double envelope = min({1., age / 150., (tone->length - age) / 400.});
            double sample = sin(phase) + tone->partial * sin(phase * 2);
            if (tone->drum)
                sample = (sin(phase) + sin(phase * 2.71) + sin(phase * 4.34)) * exp(-age / 3000.);
            l += float(sample * envelope * tone->gainL);
            r += float(sample * envelope * tone->gainR);
        }
        left[i] = clamp(l, -1.f, 1.f);
        right[i] = clamp(r, -1.f, 1.f);
        ++now;
    }
}

bool writeWave(ostream &out, const Score &score, const vector<Mix> &mix, const atomic_bool &cancel)
{
    score.validate();
    if (cancel.load())
        return false;
    Playback player(score, mix, false);
    int64_t frames = player.frameCount();
    if (frames > (UINT32_MAX - 36u) / 4u)
        throw invalid_argument("This mix is too long for a WAV file");
    auto little = [&](uint32_t n, int bytes) {
        for (int i = 0; i < bytes; ++i)
            out.put(char((n >> (8 * i)) & 255));
    };
    out.write("RIFF", 4);
    little(36 + frames * 4, 4);
    out.write("WAVEfmt ", 8);
    little(16, 4);
    little(1, 2); // Linear PCM
    little(2, 2);
    little(Playback::rate, 4);
    little(Playback::rate * 4, 4);
    little(4, 2);
    little(16, 2);
    out.write("data", 4);
    little(frames * 4, 4);

    constexpr int block = 2048;
    float left[block], right[block];
    char pcm[block * 4];
    while (frames > 0) {
        if (cancel.load())
            return false;
        int n = int(min<int64_t>(frames, block));
        player.render(left, right, n);
        auto channel = [&](int index, float sample) {
            auto value = uint16_t(lround(sample * 32767));
            pcm[index] = char(value & 255);
            pcm[index + 1] = char(value >> 8);
        };
        for (int i = 0; i < n; ++i) {
            channel(4 * i, left[i]);
            channel(4 * i + 2, right[i]);
        }
        out.write(pcm, n * 4);
        if (!out)
            throw runtime_error("Could not write WAV. Check available storage.");
        frames -= n;
    }
    return true;
}
} // namespace quill
