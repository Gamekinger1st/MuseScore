// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Fonts.h"
#include "draw/ipaintprovider.h"
#include <functional>
namespace quill::studio
{
// Consume the same paint commands as the desktop printing pipeline.
std::string vectorPdf(const Fonts &fonts, SizeF inches, size_t pageCount,
                      const std::function<void(size_t, const IPaintProviderPtr &)> &paint);
} // namespace quill::studio
