// SPDX-License-Identifier: GPL-3.0-only
#import "Sheet.h"
#include <algorithm>
#include <cmath>
using namespace quill;
namespace
{
constexpr CGFloat margin = 180, row = 158, top = 98;
CGFloat widthOf(const Score &s)
{
    return std::max(338., s.ticks() / 120. * 23.);
}
int bottomStep(const Instrument &x)
{
    if (x.clef == "F")
        return -10;
    if (x.clef == "C3")
        return -4;
    return 2;
}
void fill(CGRect r, UIColor *color, CGFloat radius = 0)
{
    [color setFill];
    if (radius)
        [[UIBezierPath bezierPathWithRoundedRect:r cornerRadius:radius] fill];
    else
        UIRectFill(r);
}
void label(NSString *str, CGFloat x, CGFloat y, CGFloat size, UIColor *color, CGFloat width = 180,
           UIFontWeight weight = UIFontWeightMedium)
{
    UIFont *font = [UIFont systemFontOfSize:size weight:weight];
    NSMutableParagraphStyle *style = [NSMutableParagraphStyle new];
    style.lineBreakMode = NSLineBreakByTruncatingTail;
    [str drawInRect:CGRectMake(x, y, width, size * 1.55)
        withAttributes:@{
            NSFontAttributeName : font,
            NSForegroundColorAttributeName : color,
            NSParagraphStyleAttributeName : style
        }];
}
void symbol(unichar code, CGFloat x, CGFloat y, UIColor *ink)
{
    UIFont *font = [UIFont fontWithName:@"Bravura" size:48];
    if (!font)
        return;
    NSString *glyph = [NSString stringWithCharacters:&code length:1];
    [glyph drawAtPoint:CGPointMake(x, y - font.ascender)
        withAttributes:@{NSFontAttributeName : font, NSForegroundColorAttributeName : ink}];
}
CGFloat position(const Score &s, int bar, int tick)
{
    return margin + widthOf(s) * bar + 26 + (widthOf(s) - 42) * tick / s.ticks();
}
} // namespace
NSString *textOf(const std::string &text)
{
    return [NSString stringWithUTF8String:text.c_str()] ?: @"";
}
UIColor *accent()
{
    return [UIColor colorWithRed:0.04 green:0.52 blue:0.48 alpha:1];
}

@implementation Sheet
- (CGSize)paperSize
{
    auto &s = editor->score();
    return CGSizeMake(margin + s.bars() * widthOf(s) + 36, top + s.staves.size() * row + 40);
}
- (CGPoint)cursorPoint
{
    return CGPointMake(position(editor->score(), cursor.measure, cursor.tick),
                       top + (cursor.staff + 0.5) * row);
}
- (int)selectPoint:(CGPoint)at duration:(int)duration
{
    auto &s = editor->score();
    auto scroll = self.scroll;
    CGFloat x = (at.x + scroll.contentOffset.x) / scroll.zoomScale;
    CGFloat y = (at.y + scroll.contentOffset.y) / scroll.zoomScale;
    if (y < top || y >= top + s.staves.size() * row || x < margin || x >= margin + s.bars() * widthOf(s))
        return -1;
    cursor.staff = int((y - top) / row);
    cursor.measure = int((x - margin) / widthOf(s));
    int snap = std::min(duration, quarter);
    cursor.tick = std::clamp(
        int(round((x - margin - cursor.measure * widthOf(s) - 26) / (widthOf(s) - 42) * s.ticks() / snap)) *
            snap,
        0, std::max(0, s.ticks() - duration));
    auto &xinst = s.staves[cursor.staff].instrument;
    CGFloat bottom = top + row * cursor.staff + 104;
    int step = int(round((bottom - y) / 6));
    if (!xinst.drums.empty()) {
        auto cost = [&](const auto &pair) {
            return 10 * std::abs(8 - pair.second.line - step) + (pair.second.head != "normal") * 2 +
                   (pair.second.name == "Buzz");
        };
        return std::min_element(xinst.drums.begin(), xinst.drums.end(),
                                [&](auto &a, auto &b) { return cost(a) < cost(b); })
            ->first;
    }
    return std::clamp(naturalPitch(step + bottomStep(xinst)) + (concert ? 0 : xinst.chromatic), 0, 127);
}
- (void)drawRect:(CGRect)rect
{
    if (!editor)
        return;
    CGContextRef c = UIGraphicsGetCurrentContext();
    auto scroll = self.scroll;
    CGFloat zoom = scroll.zoomScale;
    CGPoint off = scroll.contentOffset;
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, -off.x, -off.y);
    CGContextScaleCTM(c, zoom, zoom);
    [self drawPaper:CGRectMake(off.x / zoom, off.y / zoom, self.bounds.size.width / zoom,
                               self.bounds.size.height / zoom)
           printing:NO];
    CGContextRestoreGState(c);
}
- (void)drawPaper:(CGRect)visible printing:(BOOL)printing
{
    const auto &s = editor->score();
    UIColor *ink = printing ? UIColor.blackColor : UIColor.labelColor;
    UIColor *muted = printing ? UIColor.darkGrayColor : UIColor.secondaryLabelColor;
    UIColor *rule = [ink colorWithAlphaComponent:0.55];
    UIFont *font = [UIFont fontWithName:@"Georgia-Bold" size:28] ?: [UIFont boldSystemFontOfSize:28];
    [textOf(s.title) drawInRect:CGRectMake(32, 28, 560, 42)
                 withAttributes:@{NSFontAttributeName : font, NSForegroundColorAttributeName : ink}];
    label([NSString stringWithFormat:@"♩ = %d     ·     %zu parts     ·     %d measures", s.bpm,
                                     s.staves.size(), s.bars()],
          34, 69, 14, muted, 460);
    const CGFloat w = widthOf(s);
    const int b0 = std::max(0, int((visible.origin.x - margin) / w));
    const int b1 = std::min(s.bars(), int(ceil((CGRectGetMaxX(visible) - margin) / w)));
    for (int i = std::max(0, int((visible.origin.y - top) / row));
         i < int(s.staves.size()) && top + i * row < CGRectGetMaxY(visible); ++i) {
        auto &staff = s.staves[i];
        auto &x = staff.instrument;
        CGFloat y = top + i * row, bottom = y + 104;
        const bool selected = !printing && i == cursor.staff;
        label(textOf(x.name), 16, bottom - 34, 13, selected ? accent() : muted, 91, UIFontWeightSemibold);
        for (int j = 0; j < 5; j++)
            fill(CGRectMake(110, bottom - 12 * j, margin + w * s.bars() - 110, 1), rule);
        symbol(x.clef == "F"      ? 0xE062
               : x.clef == "C3"   ? 0xE05C
               : x.clef == "PERC" ? 0xE069
                                  : 0xE050,
               114,
               bottom - (x.clef == "F"                        ? 36
                         : x.clef == "C3" || x.clef == "PERC" ? 24
                                                              : 12),
               ink);
        label([NSString stringWithFormat:@"%d", s.beats], 151, bottom - 51, 21, ink, 28, UIFontWeightBold);
        label([NSString stringWithFormat:@"%d", s.unit], 151, bottom - 27, 21, ink, 28, UIFontWeightBold);
        for (int b = b0; b < b1; ++b) {
            CGFloat left = margin + b * w;
            if (selected && b == cursor.measure) {
                fill(CGRectMake(left + 2, y + 16, w - 4, row - 24), [accent() colorWithAlphaComponent:0.08],
                     12);
                fill(CGRectMake([self cursorPoint].x - 2, bottom - 65, 3, 84), accent());
            }
            fill(CGRectMake(left, bottom - 48, 1, 49), rule);
            fill(CGRectMake(left + w, bottom - 48, b == s.bars() - 1 ? 4 : 1, 49), rule);
            label([NSString stringWithFormat:@"%d", b + 1], left + 8, bottom - 82, 12, muted);
            auto &bar = staff.measures[b];
            if (std::all_of(bar.begin(), bar.end(), [](const auto &v) { return v.empty(); }))
                symbol(0xE4E3, left + w / 2 - 7, bottom - 36, ink);
            for (int v = 0; v < 4; ++v) {
                UIColor *color = printing || v == 0 ? ink
                                 : v == 1           ? UIColor.systemBlueColor
                                 : v == 2           ? UIColor.systemPurpleColor
                                                    : UIColor.systemOrangeColor;
                int previous = 0;
                auto rests = [&](int until) {
                    while (previous < until) {
                        int t = 1920;
                        while (t > grid && (t > until - previous || previous % t))
                            t /= 2;
                        symbol(t == 1920  ? 0xE4E3
                               : t == 960 ? 0xE4E4
                               : t == 480 ? 0xE4E5
                               : t == 240 ? 0xE4E6
                                          : 0xE4E7,
                               position(s, b, previous) - 6, bottom - (v % 2 ? 12 : 24), color);
                        previous += t;
                    }
                };
                for (auto &n : bar[v]) {
                    rests(n.tick);
                    CGFloat cx = position(s, b, n.tick) + v * 2;
                    for (int pitch : n.pitches) {
                        int p = displayedPitch(x, pitch, concert);
                        int step = staffStep(p), line = step - bottomStep(x);
                        if (!x.drums.empty()) {
                            auto d = x.drums.find(pitch);
                            line = d == x.drums.end() ? 4 : 8 - d->second.line;
                        }
                        CGFloat cy = bottom - 6 * line;
                        for (int j = -2; j >= line; j -= 2)
                            fill(CGRectMake(cx - 11, bottom - 6 * j, 23, 1.5), color);
                        for (int j = 10; j <= line; j += 2)
                            fill(CGRectMake(cx - 11, bottom - 6 * j, 23, 1.5), color);
                        if (x.drums.empty() && naturalPitch(step) != p)
                            symbol(naturalPitch(step) < p ? 0xE262 : 0xE260, cx - 21, cy, color);
                        bool cross = x.drums.count(pitch) && x.drums.at(pitch).head == "cross";
                        symbol(cross              ? 0xE0A9
                               : n.length >= 1920 ? 0xE0A2
                               : n.length >= 960  ? 0xE0A3
                                                  : 0xE0A4,
                               cx - 7, cy, color);
                        if (n.length == 720 || n.length == 1440 || n.length == 360)
                            symbol(0xE1E7, cx + 12, cy - 4, color);
                        if (n.length < 1920) {
                            bool up = v % 2 == 0;
                            fill(CGRectMake(cx + (up ? 6 : -7), cy - (up ? 40 : 0), 1.5, 40), color);
                            if (n.length < 480)
                                symbol((n.length >= 240 ? 0xE240 : 0xE242) + (up ? 0 : 1), cx + (up ? 6 : -7),
                                       cy + (up ? -40 : 40), color);
                        }
                    }
                    previous = n.tick + n.length;
                }
                if (!bar[v].empty())
                    rests(s.ticks());
            }
        }
    }
    if (!printing && playTick >= 0) {
        auto x = position(s, int(playTick) / s.ticks(), int(playTick) % s.ticks());
        fill(CGRectMake(x, top, 3, row * s.staves.size()), UIColor.systemOrangeColor);
    }
}
- (NSData *)pdf
{
    // Split the continuous score into printable systems with repeating staff names.
    CGRect page = CGRectMake(0, 0, 1190, 842);
    UIGraphicsPDFRenderer *renderer = [[UIGraphicsPDFRenderer alloc] initWithBounds:page];
    return [renderer PDFDataWithActions:^(UIGraphicsPDFRendererContext *ctx) {
      auto &s = self->editor->score();
      CGFloat w = widthOf(s);
      int count = std::max(1, int((page.size.width - 220) / w));
      for (int b = 0; b < s.bars(); b += count)
          for (int i = 0; i < int(s.staves.size()); i += 4) {
              [ctx beginPage];
              auto c = ctx.CGContext;
              label(textOf(s.title), 28, 18, 24, UIColor.blackColor, 680, UIFontWeightBold);
              label([NSString stringWithFormat:@"Measure %d  ·  Parts %d–%d  ·  %d BPM", b + 1, i + 1,
                                               std::min(i + 4, int(s.staves.size())), s.bpm],
                    730, 28, 15, UIColor.darkGrayColor, 440);
              for (int side = 0; side < 2; side++) {
                  CGContextSaveGState(c);
                  CGContextClipToRect(
                      c, CGRectMake(side ? margin : 0, top, side ? count * w + 4 : margin, 4 * row));
                  CGContextTranslateCTM(c, side ? -b * w : 0, -i * row);
                  [self drawPaper:CGRectMake(margin + b * w, top + i * row, count * w, 4 * row) printing:YES];
                  CGContextRestoreGState(c);
              }
          }
    }];
}
@end
