// SPDX-License-Identifier: GPL-3.0-only
#import <UIKit/UIKit.h>
#include "Score.h"
#include <memory>

NSString *textOf(const std::string &text);
UIColor *accent();

// One viewport-sized backing store, independent of page count and zoom.
@interface Sheet : UIView {
  @public
    std::unique_ptr<quill::Editor> editor;
    quill::Position cursor;
    bool concert;
    double playTick;
}
@property(nonatomic, weak) UIScrollView *scroll;
- (CGSize)paperSize;
- (CGPoint)cursorPoint;
- (int)selectPoint:(CGPoint)at duration:(int)duration;
- (void)drawPaper:(CGRect)visible printing:(BOOL)printing;
- (NSData *)pdf;
@end
