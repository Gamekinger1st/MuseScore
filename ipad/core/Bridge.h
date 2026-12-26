// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>

namespace quill {
int durationTicks(int denominator);
int spelling(int pitch);
int staffStep(int pitch);
std::string compressScore(const std::string& xml);
std::string readOwnArchive(const std::string& bytes);
bool engineCheck();
}
