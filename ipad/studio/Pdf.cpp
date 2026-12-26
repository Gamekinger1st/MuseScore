// SPDX-License-Identifier: GPL-3.0-only
#include "Pdf.h"
#include <zlib.h>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <locale>
#include <stdexcept>
#include <vector>
namespace quill::studio
{
namespace
{
using namespace std;
constexpr double dotsPerPoint = mu::engraving::DPI / 72.0;
struct State {
    Font font;
    Pen pen;
    Brush brush;
    Transform matrix;
    bool clipped = false;
    string clip;
};
// Convert OpenType outlines in font units to PDF cubic paths. Using the same
// FreeType face for layout and output keeps symbols portable across devices.
struct Outline {
    ostringstream &output;
    FT_Vector last{};
    bool open = false;
    static int move(const FT_Vector *to, void *user)
    {
        auto &o = *static_cast<Outline *>(user);
        if (o.open)
            o.output << "h ";
        o.open = true;
        o.output << to->x << " " << to->y << " m ";
        o.last = *to;
        return 0;
    }
    static int line(const FT_Vector *to, void *user)
    {
        auto &o = *static_cast<Outline *>(user);
        o.output << to->x << " " << to->y << " l ";
        o.last = *to;
        return 0;
    }
    static int cubic(const FT_Vector *a, const FT_Vector *b, const FT_Vector *to, void *user)
    {
        auto &o = *static_cast<Outline *>(user);
        o.output << a->x << " " << a->y << " " << b->x << " " << b->y << " " << to->x << " " << to->y
                 << " c ";
        o.last = *to;
        return 0;
    }
    static int conic(const FT_Vector *a, const FT_Vector *to, void *user)
    {
        auto &o = *static_cast<Outline *>(user);
        o.output << (o.last.x + 2 * a->x) / 3. << " " << (o.last.y + 2 * a->y) / 3. << " "
                 << (to->x + 2 * a->x) / 3. << " " << (to->y + 2 * a->y) / 3. << " " << to->x << " " << to->y
                 << " c ";
        o.last = *to;
        return 0;
    }
};
class PdfPage final : public IPaintProvider
{
    const Fonts &faces;
    ostringstream stream;
    State state;
    vector<State> history;
    bool active = false;
    static void transformCommand(ostream &out, const Transform &m)
    {
        out << m.m11() << " " << m.m12() << " " << m.m21() << " " << m.m22() << " " << m.dx() << " " << m.dy()
            << " cm\n";
    }
    void start()
    {
        if (stream.tellp() > 32 * 1024 * 1024)
            throw runtime_error("Print page is too complex");
        stream << "q ";
        if (state.clipped)
            stream << state.clip;
        transformCommand(stream, state.matrix);
    }
    void color(const Color &c, bool stroke)
    {
        stream << c.red() / 255. << " " << c.green() / 255. << " " << c.blue() / 255.
               << (stroke ? " RG " : " rg ");
    }
    void paint(bool oddEven, bool allowFill = true)
    {
        bool stroke = pen().style() != PenStyle::NoPen && pen().color().alpha();
        bool fill = allowFill && brush().style() != BrushStyle::NoBrush && brush().color().alpha();
        if (stroke) {
            color(pen().color(), true);
            auto cap = pen().capStyle();
            auto join = pen().joinStyle();
            stream << pen().widthF() << " w "
                   << (cap == PenCapStyle::FlatCap    ? 0
                       : cap == PenCapStyle::RoundCap ? 1
                                                      : 2)
                   << " J "
                   << (join == PenJoinStyle::MiterJoin   ? 0
                       : join == PenJoinStyle::RoundJoin ? 1
                                                         : 2)
                   << " j ";
            auto dash = pen().dashPattern();
            if (!dash.empty()) {
                stream << "[";
                for (double d : dash)
                    stream << d * std::max(1., pen().widthF()) << " ";
                stream << "] 0 d ";
            }
        }
        if (fill)
            color(brush().color(), false);
        stream << (stroke ? (fill ? "B" : "S") : (fill ? "f" : "n"));
        if (fill && oddEven)
            stream << "*";
        stream << " Q\n";
    }
    void clip(const RectF &background, const vector<RectF> &holes)
    {
        ostringstream command;
        command.imbue(locale::classic());
        command << fixed << setprecision(4);
        auto add = [&](RectF r) {
            auto box = state.matrix.map(r);
            command << box.x() << " " << box.y() << " " << box.width() << " " << box.height() << " re ";
        };
        add(background);
        for (auto r : holes)
            add(r);
        command << "W* n ";
        state.clip = command.str();
        state.clipped = true;
    }
    void text(const Font &f, const PointF &pos, const String &str)
    {
        static const FT_Outline_Funcs funcs{
            Outline::move, Outline::line, Outline::conic, Outline::cubic, 0, 0};
        start();
        color(pen().color(), false);
        double x = pos.x(), k = faces.scale(f);
        for (auto c : str.toStdU32String()) {
            auto glyph = faces.loadGlyph(f, c);
            if (glyph->outline.n_points) {
                stream << "q " << k << " 0 0 " << -k << " " << x << " " << pos.y() << " cm ";
                Outline outline{stream};
                if (FT_Outline_Decompose(&glyph->outline, &funcs, &outline))
                    throw runtime_error("Cannot draw font outline");
                stream << "h f Q\n";
            }
            x += glyph->advance.x * k;
        }
        stream << "Q\n";
    }

  public:
    PdfPage(const Fonts &fonts, double height) : faces(fonts)
    {
        stream.imbue(locale::classic());
        stream << fixed << setprecision(6);
        stream << 1 / dotsPerPoint << " 0 0 " << -1 / dotsPerPoint << " 0 " << height << " cm\n";
    }
    bool isActive() const override { return active; }
    void beginTarget(const string &) override { active = true; }
    void beforeEndTargetHook(Painter *) override {}
    bool endTarget(bool) override
    {
        active = false;
        return true;
    }
    void beginObject(const string &) override {}
    void endObject() override {}
    void setAntialiasing(bool) override {}
    void setCompositionMode(CompositionMode) override {}
    void setWindow(const RectF &) override {}
    void setViewport(const RectF &) override {}
    void setFont(const Font &v) override { state.font = v; }
    const Font &font() const override { return state.font; }
    void setPen(const Pen &v) override { state.pen = v; }
    void setNoPen() override { state.pen.setStyle(PenStyle::NoPen); }
    const Pen &pen() const override { return state.pen; }
    void setBrush(const Brush &v) override { state.brush = v; }
    const Brush &brush() const override { return state.brush; }
    void save() override { history.push_back(state); }
    void restore() override
    {
        if (history.empty())
            throw runtime_error("Unbalanced drawing state");
        state = std::move(history.back());
        history.pop_back();
    }
    double deviceLogicalDpi() const override { return mu::engraving::DPI; }
    void setTransform(const Transform &m) override { state.matrix = m; }
    const Transform &transform() const override { return state.matrix; }
    void drawPath(const PainterPath &path) override
    {
        start();
        for (size_t i = 0; i < path.elementCount(); ++i) {
            auto a = path.elementAt(i);
            stream << a.x << " " << a.y << " ";
            if (a.isMoveTo())
                stream << "m ";
            else if (a.isLineTo())
                stream << "l ";
            else if (a.isCurveTo() && i + 2 < path.elementCount()) {
                auto b = path.elementAt(++i);
                auto c = path.elementAt(++i);
                stream << b.x << " " << b.y << " " << c.x << " " << c.y << " c ";
            } else
                throw runtime_error("Incomplete curve");
        }
        paint(path.fillRule() == PainterPath::FillRule::OddEvenFill);
    }
    void drawPolygon(const PointF *points, size_t count, PolygonMode mode) override
    {
        if (!count)
            return;
        start();
        for (size_t i = 0; i < count; ++i)
            stream << points[i].x() << " " << points[i].y() << (i ? " l " : " m ");
        if (mode != PolygonMode::Polyline)
            stream << "h ";
        paint(mode == PolygonMode::OddEven, mode != PolygonMode::Polyline);
    }
    void drawText(const PointF &point, const String &s) override { text(font(), point, s); }
    void drawText(const RectF &r, int flags, const String &s) override
    {
        double x = r.x(), y = r.y() + faces.ascent(font());
        auto dx = r.width() - faces.horizontalAdvance(font(), s), dy = r.height() - faces.height(font());
        if (flags & AlignRight)
            x += dx;
        else if (flags & AlignHCenter)
            x += dx / 2;
        if (flags & AlignBottom)
            y += dy;
        else if (flags & AlignVCenter)
            y += dy / 2;
        text(font(), PointF(x, y), s);
    }
    void drawTextWorkaround(const Font &f, const PointF &point, const String &s) override
    {
        text(f, point, s);
    }
    void drawSymbol(const PointF &point, char32_t c) override
    {
        text(font(), point, String::fromUcs4(&c, 1));
    }
    void drawPixmap(const PointF &, const Pixmap &) override
    {
        throw runtime_error("Print cannot include bitmap images");
    }
    void drawTiledPixmap(const RectF &, const Pixmap &, const PointF &) override
    {
        throw runtime_error("Print cannot include tiled images");
    }
    bool hasClipping() const override { return state.clipped; }
    void setClipRect(const RectF &rect) override { clip(rect, {}); }
    void setMask(const RectF &background, const vector<RectF> &mask) override { clip(background, mask); }
    void setClipping(bool enabled) override { state.clipped = enabled; }
    string data() const
    {
        string raw = stream.str();
        if (raw.size() < 120)
            throw runtime_error("Empty Studio page");
        uLongf size = compressBound(raw.size());
        string z(size, 0);
        if (compress2(reinterpret_cast<Bytef *>(z.data()), &size, reinterpret_cast<const Bytef *>(raw.data()),
                      raw.size(), Z_BEST_SPEED) != Z_OK)
            throw runtime_error("PDF compression failed");
        z.resize(size);
        return z;
    }
};
} // namespace
std::string vectorPdf(const Fonts &fonts, SizeF inches, size_t pageCount,
                      const std::function<void(size_t, const IPaintProviderPtr &)> &paint)
{
    if (!pageCount || pageCount > 1024 || !(inches.width() > 0 && inches.height() > 0))
        throw runtime_error("Unsupported score page count or dimensions");
    ostringstream out;
    out.imbue(locale::classic());
    out << fixed << setprecision(4) << "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
    vector<streamoff> offsets;
    auto object = [&]() {
        offsets.push_back(out.tellp());
        out << offsets.size() << " 0 obj\n";
    };
    object();
    out << "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
    object();
    out << "<< /Type /Pages /Count " << pageCount << " /Kids [";
    for (size_t i = 0; i < pageCount; ++i)
        out << 3 + i * 2 << " 0 R ";
    out << "] >>\nendobj\n";
    for (size_t i = 0; i < pageCount; ++i) {
        auto page = make_shared<PdfPage>(fonts, inches.height() * 72);
        paint(i, page);
        auto data = page->data();
        object();
        out << "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " << inches.width() * 72 << " "
            << inches.height() * 72 << "] /Resources << >> /Contents " << 4 + i * 2 << " 0 R >>\nendobj\n";
        object();
        out << "<< /Length " << data.size() << " /Filter /FlateDecode >>\nstream\n"
            << data << "\nendstream\nendobj\n";
        if (out.tellp() > 64 * 1024 * 1024)
            throw runtime_error("PDF exceeds 64 MiB");
    }
    auto xref = out.tellp();
    out << "xref\n0 " << offsets.size() + 1 << "\n0000000000 65535 f \n";
    for (auto offset : offsets)
        out << setw(10) << setfill('0') << offset << " 00000 n \n";
    out << "trailer\n<< /Size " << offsets.size() + 1 << " /Root 1 0 R >>\nstartxref\n"
        << xref << "\n%%EOF\n";
    return out.str();
}
} // namespace quill::studio
