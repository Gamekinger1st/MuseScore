// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>
namespace quill
{
struct Score;
// Use on the main thread. Upstream engraving has process-global state.
void initializeStudio(const std::string &resourceDirectory);
std::string printScore(const Score &score);
} // namespace quill
