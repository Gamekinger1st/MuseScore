// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>

namespace quill
{
int durationTicks(int denominator);
int spelling(int pitch);
int staffStep(int pitch);
std::string compressScore(const std::string &xml);
std::string compressMusicXML(const std::string &xml);
std::string unpack(const std::string &bytes);
std::string readOwnArchive(const std::string &bytes);
int xmlTicks(const std::string &type, int dots);
bool engineCheck();
} // namespace quill
