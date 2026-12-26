// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include <string>
namespace quill
{
struct Score;
struct Position;
// Providing a locator keeps the laid-out Studio project alive for navigation.
// Points use PDF coordinates (72 per inch, origin at lower left).
using PageLocator = std::function<bool(std::size_t, double, double, Position &)>;
// Serialize initialization, printing and hit tests. Studio has process-global state.
void initializeStudio(const std::string &resourceDirectory);
std::string printScore(const Score &score, PageLocator *locator = nullptr);
} // namespace quill
