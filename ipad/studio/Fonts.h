// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "draw/ifontprovider.h"
#include "engraving/dom/mscore.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <cmath>
#include <map>
#include <stdexcept>

namespace quill::studio
{
using namespace muse::draw;
using namespace muse;
class Fonts final : public IFontProvider
{
    FT_Library library = nullptr;
    std::map<std::string, FT_Face> faces;
    static bool isText(const Font &f)
    {
        // Studio TextBase assigns Unknown to ordinary text fragments.
        return f.type() == Font::Type::Text || f.type() == Font::Type::Unknown;
    }
    void release()
    {
        for (const auto &entry : faces)
            FT_Done_Face(entry.second);
        if (library)
            FT_Done_FreeType(library);
    }

  public:
    explicit Fonts(const std::string &dir)
    {
        if (FT_Init_FreeType(&library))
            throw std::runtime_error("FreeType unavailable");
        auto load = [&](const char *family, const char *file) {
            FT_Face face = nullptr;
            if (FT_New_Face(library, (dir + "/" + file).c_str(), 0, &face))
                throw std::runtime_error(std::string("Missing font ") + file);
            faces.emplace(family, face);
        };
        try {
            load("Leland", "Leland.otf");
            load("Leland Text", "LelandText.otf");
            load("Bravura", "Bravura.otf");
            load("Bravura Text", "BravuraText.otf");
            load("Roman", "Edwin-Roman.otf");
            load("Bold", "Edwin-Bold.otf");
            load("Italic", "Edwin-Italic.otf");
            load("BdIta", "Edwin-BdIta.otf");
        } catch (...) {
            release();
            throw;
        }
    }
    ~Fonts() override { release(); }
    Fonts(const Fonts &) = delete;
    Fonts &operator=(const Fonts &) = delete;

    int addSymbolFont(const String &name, const io::path_t &) override
    {
        return faces.count(name.toStdString()) ? 0 : -1;
    }
    FT_Face face(const Font &f) const
    {
        auto name = f.family().id().toStdString();
        if (name == "ScoreFont")
            name = "Leland Text";
        auto i = faces.find(name);
        if (i != faces.end())
            return i->second;
        return faces.at(f.bold() ? (f.italic() ? "BdIta" : "Bold") : (f.italic() ? "Italic" : "Roman"));
    }
    double scale(const Font &f) const
    {
        double em = f.pixelSize() > 0 ? f.pixelSize() : f.pointSizeF() * mu::engraving::DPI / 72.;
        // The desktop print device rounds the text size to whole pixels at
        // 1200 dpi. Keep music symbols at their exact vector scale.
        if (isText(f))
            em = std::max(1., std::round(em));
        return em / face(f)->units_per_EM;
    }
    // Match common Latin ligatures in Edwin part names in both layout and paint.
    // This isn't general OpenType shaping or a bidirectional text implementation.
    std::u32string glyphs(const Font &f, const String &s) const
    {
        auto text = s.toStdU32String();
        if (!isText(f) || text.find(U'f') == text.npos)
            return text;
        struct Ligature {
            const char32_t *letters;
            size_t length;
            char32_t glyph;
        };
        static constexpr Ligature ligatures[] = {{U"ffi", 3, U'\ufb03'},
                                                 {U"ffl", 3, U'\ufb04'},
                                                 {U"ff", 2, U'\ufb00'},
                                                 {U"fi", 2, U'\ufb01'},
                                                 {U"fl", 2, U'\ufb02'}};
        auto ft = face(f);
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] != U'f')
                continue;
            for (auto entry : ligatures) {
                if (text.compare(i, entry.length, entry.letters) == 0 && FT_Get_Char_Index(ft, entry.glyph)) {
                    text.replace(i, entry.length, 1, entry.glyph);
                    break;
                }
            }
        }
        return text;
    }
    FT_GlyphSlot loadGlyph(const Font &f, char32_t c) const
    {
        FT_Face ft = face(f);
        if (FT_Load_Char(ft, c, FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP))
            throw std::runtime_error("Unable to load glyph");
        return ft->glyph;
    }
    double lineSpacing(const Font &f) const override { return face(f)->height * scale(f); }
    double xHeight(const Font &f) const override { return boundingRect(f, U'x').height(); }
    double capHeight(const Font &f) const override { return boundingRect(f, U'H').height(); }
    double height(const Font &f) const override { return ascent(f) + descent(f); }
    double ascent(const Font &f) const override { return face(f)->ascender * scale(f); }
    double descent(const Font &f) const override { return -face(f)->descender * scale(f); }
    bool inFont(const Font &f, char32_t c) const override
    {
        return c && FT_Get_Char_Index(face(f), c) && boundingRect(f, c).isValid();
    }
    double horizontalAdvance(const Font &f, char32_t c) const override
    {
        return loadGlyph(f, c)->advance.x * scale(f);
    }
    double horizontalAdvance(const Font &f, const String &s) const override
    {
        double x = 0;
        for (auto c : glyphs(f, s))
            x += horizontalAdvance(f, c);
        return x;
    }
    RectF boundingRect(const Font &f, char32_t c) const override
    {
        auto m = loadGlyph(f, c)->metrics;
        auto k = scale(f);
        return {m.horiBearingX * k, -m.horiBearingY * k, m.width * k, m.height * k};
    }
    RectF tightBoundingRect(const Font &f, const String &s) const override
    {
        RectF r;
        double x = 0;
        for (auto c : glyphs(f, s)) {
            r.unite(boundingRect(f, c).translated(PointF(x, 0)));
            x += horizontalAdvance(f, c);
        }
        if (isText(f) && r.isValid()) {
            auto left = std::floor(r.left()), top = std::floor(r.top());
            return {left, top, std::ceil(r.right()) - left, std::ceil(r.bottom()) - top};
        }
        return r;
    }
    RectF boundingRect(const Font &f, const String &s) const override
    {
        if (s.empty())
            return {};
        return {0, -ascent(f), horizontalAdvance(f, s), height(f)};
    }
};
} // namespace quill::studio
