// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Score.h"
#include <cstdint>
namespace quill
{
struct Mix {
    float level = 0.7f, pan = 0;
    bool mute = false, solo = false;
};
// Immutable event schedule and a fixed voice pool. Render runs on the audio thread.
class Playback
{
  public:
    Playback(const Score &, const std::vector<Mix> &, bool click, int startBar = 0, bool loop = false);
    void render(float *left, float *right, int frames);
    static constexpr int rate = 44100;
    int64_t frameCount() const { return end; }

  private:
    struct Tone {
        int64_t start, length;
        double step;
        float gainL, gainR, partial;
        bool drum;
    };
    std::vector<Tone> tones;
    std::array<const Tone *, 128> active{};
    int64_t end = 0, now = 0;
    size_t next = 0, replace = 0;
    bool repeat;
};
} // namespace quill
