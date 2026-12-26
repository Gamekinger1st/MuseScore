// SPDX-License-Identifier: GPL-3.0-only
#import "Sheet.h"
#import <PDFKit/PDFKit.h>
#import <QuartzCore/QuartzCore.h>
#import <AVFoundation/AVFoundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "Playback.h"
#include "Studio.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <fstream>
#include <cstring>
#include <stdexcept>
using namespace quill;
using namespace std;

static NSData *dataOf(const string &s)
{
    return [NSData dataWithBytes:s.data() length:s.size()];
}
static string bytesOf(NSData *d)
{
    return d.length ? string((const char *)d.bytes, d.length) : string();
}
static Score example(NSString *name)
{
    auto url = [NSBundle.mainBundle URLForResource:name withExtension:@"mscz"];
    if (!url)
        throw runtime_error("Missing bundled exercise");
    return Score::open(bytesOf([NSData dataWithContentsOfURL:url]));
}
static NSURL *documents()
{
    return [NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask]
        .firstObject;
}
static UIButton *button(NSString *label, NSString *image, id target, SEL action)
{
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    if (image)
        [b setImage:[UIImage systemImageNamed:image] forState:UIControlStateNormal];
    else
        [b setTitle:label forState:UIControlStateNormal];
    b.accessibilityLabel = label;
    b.tintColor = UIColor.labelColor;
    b.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightSemibold];
    b.pointerInteractionEnabled = YES;
    b.layer.cornerRadius = 10;
    b.contentEdgeInsets = UIEdgeInsetsMake(0, 10, 0, 10);
    [b.widthAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
    if (action)
        [b addTarget:target action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}
static void mark(UIButton *b, bool on)
{
    b.backgroundColor = on ? [accent() colorWithAlphaComponent:0.17] : UIColor.clearColor;
    b.tintColor = on ? accent() : UIColor.labelColor;
}
@interface Workspace : UIViewController <UIScrollViewDelegate, UIDocumentPickerDelegate> {
    Sheet *sheet;
    UIScrollView *scroll, *tools;
    UIStackView *header, *palette, *piano;
    UIView *paper;
    UILabel *title, *status;
    UIButton *undo, *redo, *duration, *voice, *chord, *rest, *tempo, *drums, *keys, *play, *loop, *click,
        *pitchMode, *entry;
    Catalog catalog;
    optional<Passage> clipboard;
    vector<Mix> mix;
    int denominator, octave;
    bool stackChord, silence, repeat, metro, writing, expanded, dirty;
    NSURL *draft;
    NSData *pageData;
    PageLocator locateOnPage;
    dispatch_queue_t engravingQueue;
    UITapGestureRecognizer *pageTap;
    bool ranSmoke;
    AVAudioEngine *engine;
    CADisplayLink *display;
    double startTime;
    int startBar;
}
@end
@implementation Workspace
- (BOOL)canBecomeFirstResponder
{
    return YES;
}
- (void)alert:(NSString *)message
{
    UIAlertController *a = [UIAlertController alertControllerWithTitle:@"Quillstand"
                                                               message:message
                                                        preferredStyle:UIAlertControllerStyleAlert];
    [a addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
    [self presentViewController:a animated:YES completion:nil];
}
- (UIAction *)item:(NSString *)name perform:(void (^)(Workspace *))action
{
    __weak Workspace *owner = self;
    return [UIAction actionWithTitle:name
                               image:nil
                          identifier:nil
                             handler:^(UIAction *sender) {
                               Workspace *page = owner;
                               if (page)
                                   action(page);
                             }];
}
- (void)viewDidLoad
{
    [super viewDidLoad];
    engravingQueue = dispatch_queue_create("org.quillstand.engraving", DISPATCH_QUEUE_SERIAL);
    self.view.backgroundColor = UIColor.secondarySystemBackgroundColor;
    self.view.tintColor = accent();
    denominator = 4;
    writing = true;
    header = [UIStackView new];
    header.spacing = 4;
    [self.view addSubview:header];
    UIButton *files = button(@"Scores", @"folder", nil, NULL);
    files.showsMenuAsPrimaryAction = YES;
    files.menu = [UIMenu menuWithTitle:@"Scores"
                              children:@[
                                  [self item:@"Open a copy…"
                                      perform:^(Workspace *w) {
                                        [w open];
                                      }],
                                  [self item:@"New solo"
                                      perform:^(Workspace *w) {
                                        [w create:Ensemble::Solo];
                                      }],
                                  [self item:@"New marching band · 30"
                                      perform:^(Workspace *w) {
                                        [w create:Ensemble::Marching];
                                      }],
                                  [self item:@"New orchestra · 26"
                                      perform:^(Workspace *w) {
                                        [w create:Ensemble::Orchestra];
                                      }],
                                  [self item:@"Try marching example"
                                      perform:^(Workspace *w) {
                                        [w openExample:@"field"];
                                      }],
                                  [self item:@"Try orchestra example"
                                      perform:^(Workspace *w) {
                                        [w openExample:@"orchestra"];
                                      }],
                                  [self item:@"About & licenses"
                                      perform:^(Workspace *w) {
                                        [w about];
                                      }]
                              ]];
    title = [UILabel new];
    title.font = [UIFont boldSystemFontOfSize:19];
    title.adjustsFontSizeToFitWidth = YES;
    title.minimumScaleFactor = 0.7;
    [title setContentCompressionResistancePriority:UILayoutPriorityDefaultLow
                                           forAxis:UILayoutConstraintAxisHorizontal];
    title.userInteractionEnabled = YES;
    [title addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self
                                                                        action:@selector(rename)]];
    play = button(@"Play", @"play.fill", self, @selector(togglePlay));
    UIButton *share = button(@"Export", @"square.and.arrow.up", nil, NULL);
    NSMutableArray *choices = [NSMutableArray new];
    for (NSString *ext in @[ @"mscz", @"mscx", @"musicxml", @"mxl", @"mid", @"wav", @"pdf" ]) {
        [choices addObject:[self item:ext.uppercaseString
                               perform:^(Workspace *w) {
                                 [w exportType:ext source:w->header];
                               }]];
    }
    share.showsMenuAsPrimaryAction = YES;
    share.menu = [UIMenu menuWithTitle:@"Export a copy" children:choices];
    tempo = button(@"112 BPM", nil, self, @selector(changeTempo));
    for (UIView *v in @[
             files, title, tempo, play, button(@"Pages", @"book", self, @selector(pages)), share,
             button(@"Focus", @"arrow.up.left.and.arrow.down.right", self, @selector(focus))
         ])
        [header addArrangedSubview:v];
    scroll = [UIScrollView new];
    scroll.delegate = self;
    scroll.minimumZoomScale = 0.35;
    scroll.maximumZoomScale = 3.5;
    scroll.backgroundColor = UIColor.systemBackgroundColor;
    scroll.layer.cornerRadius = 18;
    scroll.clipsToBounds = YES;
    scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    paper = [UIView new];
    [scroll addSubview:paper];
    [self.view addSubview:scroll];
    sheet = [Sheet new];
    sheet.scroll = scroll;
    sheet.userInteractionEnabled = NO;
    sheet.backgroundColor = UIColor.clearColor;
    sheet.clipsToBounds = YES;
    sheet.contentMode = UIViewContentModeRedraw;
    [self.view addSubview:sheet];
    [scroll addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tap:)]];
    [scroll addGestureRecognizer:[[UILongPressGestureRecognizer alloc] initWithTarget:self
                                                                               action:@selector(context:)]];
    tools = [UIScrollView new];
    tools.showsHorizontalScrollIndicator = NO;
    palette = [UIStackView new];
    palette.spacing = 6;
    undo = button(@"Undo", @"arrow.uturn.backward", self, @selector(back));
    redo = button(@"Redo", @"arrow.uturn.forward", self, @selector(forward));
    entry = button(@"Write", @"pencil.tip", self, @selector(toggleWrite));
    duration = button(@"1/4", nil, nil, NULL);
    NSMutableArray *lengths = [NSMutableArray new];
    for (NSNumber *n in @[ @1, @2, @4, @8, @16 ]) {
        [lengths addObject:[self item:[NSString stringWithFormat:@"1 / %@", n]
                               perform:^(Workspace *w) {
                                 w->denominator = n.intValue;
                                 [w refresh];
                               }]];
    }
    duration.menu = [UIMenu menuWithTitle:@"Note value" children:lengths];
    duration.showsMenuAsPrimaryAction = YES;
    voice = button(@"V1", nil, self, @selector(nextVoice));
    chord = button(@"Chord", nil, self, @selector(toggleChord));
    rest = button(@"Rest", nil, self, @selector(toggleRest));
    drums = button(@"Drums", nil, nil, NULL);
    drums.showsMenuAsPrimaryAction = YES;
    keys = button(@"Piano", @"pianokeys", self, @selector(keyboard));
    loop = button(@"Loop measure", @"repeat.1", self, @selector(toggleLoop));
    click = button(@"Metronome", @"metronome", self, @selector(toggleClick));
    pitchMode = button(@"Concert", nil, self, @selector(concertPitch));
    UIButton *meter = button(@"Meter", nil, nil, NULL);
    meter.showsMenuAsPrimaryAction = YES;
    NSMutableArray *meters = [NSMutableArray new];
    for (NSString *signature in @[ @"2/4", @"3/4", @"4/4", @"5/4", @"3/8", @"6/8", @"9/8", @"12/8" ]) {
        [meters addObject:[self item:signature
                              perform:^(Workspace *page) {
                                NSArray<NSString *> *parts = [signature componentsSeparatedByString:@"/"];
                                try {
                                    page->sheet->editor->meter(parts[0].intValue, parts[1].intValue);
                                    page->sheet->cursor.tick = 0;
                                    [page changed];
                                } catch (const exception &) {
                                    [page alert:@"This meter would cut off notes. Shorten them first."];
                                }
                              }]];
    }
    meter.menu = [UIMenu menuWithTitle:@"Time signature for all measures" children:meters];
    for (UIButton *b in @[
             undo, redo, entry, duration, voice, chord, rest, drums, keys,
             button(@"Add measure", @"plus.rectangle", self, @selector(addBar)), pitchMode, meter, loop,
             click, button(@"Mixer", @"slider.horizontal.3", self, @selector(mixer)),
             button(@"Instrument", nil, self, @selector(instrumentMenu))
         ])
        [palette addArrangedSubview:b];
    [tools addSubview:palette];
    [self.view addSubview:tools];
    status = [UILabel new];
    status.font = [UIFont monospacedDigitSystemFontOfSize:13 weight:UIFontWeightMedium];
    status.textColor = UIColor.secondaryLabelColor;
    status.adjustsFontSizeToFitWidth = YES;
    [self.view addSubview:status];
    piano = [UIStackView new];
    piano.spacing = 2;
    piano.distribution = UIStackViewDistributionFillEqually;
    piano.hidden = YES;
    NSArray<NSString *> *labels =
        @[ @"C", @"C♯", @"D", @"D♯", @"E", @"F", @"F♯", @"G", @"G♯", @"A", @"A♯", @"B", @"C" ];
    for (int i = -1; i <= 13; ++i) {
        NSString *name = i == -1 ? @"−" : i == 13 ? @"+" : labels[i];
        UIButton *key = [UIButton buttonWithType:UIButtonTypeSystem];
        key.tag = i;
        [key setTitle:name forState:UIControlStateNormal];
        bool black = [name containsString:@"♯"];
        key.backgroundColor = black ? UIColor.blackColor : UIColor.whiteColor;
        key.tintColor = black ? UIColor.whiteColor : UIColor.blackColor;
        key.layer.cornerRadius = 6;
        [key addTarget:self action:@selector(key:) forControlEvents:UIControlEventTouchDown];
        [piano addArrangedSubview:key];
    }
    [self.view addSubview:piano];
    NSURL *path = [NSBundle.mainBundle URLForResource:@"instruments" withExtension:@"xml"];
    try {
        catalog = instruments(bytesOf([NSData dataWithContentsOfURL:path]));
        [self loadScore:Score::create(catalog, Ensemble::Solo)];
    } catch (const exception &e) {
        title.text = textOf(e.what());
        self.view.userInteractionEnabled = NO;
        return;
    }
    if (![NSProcessInfo.processInfo.arguments containsObject:@"-Smoke"]) {
        NSString *saved = [NSUserDefaults.standardUserDefaults stringForKey:@"draft"];
        if (saved) {
            auto url = [documents() URLByAppendingPathComponent:saved.lastPathComponent];
            try {
                [self loadScore:Score::open(bytesOf([NSData dataWithContentsOfURL:url]))];
                draft = url;
                status.text = @"Recovered the last local score";
            } catch (const exception &) {
                status.text = @"Last draft unavailable · Open another copy in Files";
            }
        }
    }
    [NSNotificationCenter.defaultCenter addObserver:self
                                           selector:@selector(background:)
                                               name:UIApplicationWillResignActiveNotification
                                             object:nil];
}
- (void)viewDidAppear:(BOOL)animated
{
    [super viewDidAppear:animated];
    [self becomeFirstResponder];
    NSArray<NSString *> *args = NSProcessInfo.processInfo.arguments;
    NSUInteger flag = [args indexOfObject:@"-Smoke"];
    if (ranSmoke || flag == NSNotFound || flag + 1 >= args.count || !sheet->editor)
        return;
    try {
        ranSmoke = true;
        if (!engineCheck() || ![UIFont fontWithName:@"Bravura" size:48])
            throw runtime_error("Studio self-test or Bravura failed");
        [self loadScore:Score::create(catalog, Ensemble::Marching)];
        // Hit-test the first staff at middle C, then exercise an actual PDF render.
        int tapped = [sheet selectPoint:CGPointMake(206, 214) duration:quarter];
        if (tapped != 60 || sheet->cursor.staff || sheet->cursor.measure || sheet->cursor.tick)
            throw runtime_error("First note hit-test failed");
        sheet->editor->write(sheet->cursor, quarter, tapped);
        sheet->editor->write({}, quarter, 64, true);
        if (Score::open(sheet->editor->score().mscz()).at({}).at(0).pitches.size() != 2)
            throw runtime_error("Chord did not reopen");
        [self loadScore:example(@"field")];
        NSString *file =
            [NSTemporaryDirectory() stringByAppendingPathComponent:args[flag + 1].lastPathComponent];
        [self renderPagesForExport:nil smokeFile:file];
    } catch (const exception &e) {
        NSLog(@"Smoke failed: %@", textOf(e.what()));
    }
}
- (void)viewDidLayoutSubviews
{
    [super viewDidLayoutSubviews];
    CGRect f = UIEdgeInsetsInsetRect(self.view.bounds, self.view.safeAreaInsets);
    f = CGRectInset(f, 12, 4);
    CGFloat w = f.size.width, x = f.origin.x, y = f.origin.y;
    header.frame = CGRectMake(x, y, w, 46);
    tools.frame = CGRectMake(x, y + 50, w, 46);
    CGFloat toolWidth = [palette systemLayoutSizeFittingSize:UILayoutFittingCompressedSize].width;
    palette.frame = CGRectMake(0, 0, toolWidth, 44);
    tools.contentSize = palette.bounds.size;
    CGFloat bottom = CGRectGetMaxY(f);
    if (!piano.hidden) {
        bottom -= 90;
        piano.frame = CGRectMake(x, bottom + 4, w, 84);
    }
    status.frame = CGRectMake(x + 8, bottom - 28, w - 16, 26);
    CGFloat top = expanded ? y + 52 : y + 102;
    sheet.frame = scroll.frame = CGRectMake(x, top, w, max(1., bottom - top - 30));
    [sheet setNeedsDisplay];
}
- (UIView *)viewForZoomingInScrollView:(UIScrollView *)view
{
    return view == scroll ? paper : nil;
}
- (void)scrollViewDidScroll:(UIScrollView *)view
{
    [sheet setNeedsDisplay];
}
- (void)scrollViewDidZoom:(UIScrollView *)view
{
    [sheet setNeedsDisplay];
}
- (void)refresh
{
    auto &s = sheet->editor->score();
    auto &p = sheet->cursor;
    p.measure = min(p.measure, s.bars() - 1);
    p.tick = min(p.tick, s.ticks() - grid);
    CGSize size = sheet.paperSize;
    if (!CGSizeEqualToSize(paper.bounds.size, size)) {
        CGFloat zoom = scroll.zoomScale;
        scroll.zoomScale = 1;
        paper.frame = CGRectMake(0, 0, size.width, size.height);
        scroll.contentSize = size;
        scroll.zoomScale = zoom;
    }
    title.text = textOf(s.title);
    [tempo setTitle:[NSString stringWithFormat:@"%d BPM", s.bpm] forState:UIControlStateNormal];
    [duration setTitle:[NSString stringWithFormat:@"1/%d", denominator] forState:UIControlStateNormal];
    [voice setTitle:[NSString stringWithFormat:@"V%d", p.voice + 1] forState:UIControlStateNormal];
    undo.enabled = sheet->editor->canUndo();
    redo.enabled = sheet->editor->canRedo();
    mark(entry, writing);
    mark(chord, stackChord);
    mark(rest, silence);
    mark(loop, repeat);
    mark(click, metro);
    mark(pitchMode, sheet->concert);
    mark(keys, !piano.hidden);
    auto &drumset = s.staves[p.staff].instrument.drums;
    drums.hidden = drumset.empty();
    if (!drumset.empty()) {
        NSMutableArray *options = [NSMutableArray new];
        for (const auto &drum : drumset) {
            int pitch = drum.first;
            [options addObject:[self item:textOf(drum.second.name)
                                   perform:^(Workspace *w) {
                                     w->silence = false;
                                     [w write:pitch advance:YES];
                                   }]];
        }
        drums.menu = [UIMenu menuWithTitle:@"Percussion sounds" children:options];
    }
    mark(play, engine != nil);
    NSString *mode = writing ? @"Tap to write" : @"Tap to select";
    status.text =
        [NSString stringWithFormat:@"%@   ·   %@   ·   Bar %d / %d   ·   Voice %d   ·   C%d   ·   %@", mode,
                                   textOf(s.staves[p.staff].instrument.name), p.measure + 1, s.bars(),
                                   p.voice + 1, 4 + octave,
                                   dirty   ? @"Saving…"
                                   : draft ? @"Saved locally"
                                           : @"New score"];
    [sheet setNeedsDisplay];
    [self.view setNeedsLayout];
}
- (void)loadScore:(Score)score
{
    auto editor = make_unique<Editor>(std::move(score));
    [self stop];
    sheet->editor = std::move(editor);
    sheet->cursor = {};
    sheet->playTick = -1;
    mix.assign(sheet->editor->score().staves.size(), Mix{});
    clipboard.reset();
    draft = nil;
    dirty = false;
    scroll.zoomScale = 1;
    scroll.contentOffset = CGPointZero;
    [self refresh];
}
- (void)changed
{
    [self stop];
    dirty = true;
    [self refresh];
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(save) object:nil];
    [self performSelector:@selector(save) withObject:nil afterDelay:0.55];
}
- (void)save
{
    if (!dirty)
        return;
    try {
        auto bytes = sheet->editor->score().mscz();
        if (!draft)
            draft =
                [documents() URLByAppendingPathComponent:[NSString stringWithFormat:@"Sketch-%@.mscz",
                                                                                    NSUUID.UUID.UUIDString]];
        NSError *error = nil;
        if (![dataOf(bytes) writeToURL:draft options:NSDataWritingAtomic error:&error]) {
            [self alert:error.localizedDescription];
            return;
        }
        [NSUserDefaults.standardUserDefaults setObject:draft.lastPathComponent forKey:@"draft"];
        dirty = false;
        [self refresh];
    } catch (const exception &e) {
        [self alert:textOf(e.what())];
    }
}
- (void)background:(NSNotification *)note
{
    [self stop];
    [self save];
}
- (void)focus
{
    expanded = !expanded;
    tools.hidden = expanded;
    [self.view setNeedsLayout];
}
- (void)toggleWrite
{
    writing = !writing;
    [self refresh];
}
- (void)toggleLoop
{
    [self stop];
    repeat = !repeat;
    [self refresh];
}
- (void)toggleClick
{
    [self stop];
    metro = !metro;
    [self refresh];
}
- (void)toggleChord
{
    stackChord = !stackChord;
    silence = false;
    [self refresh];
}
- (void)toggleRest
{
    silence = !silence;
    stackChord = false;
    [self refresh];
}
- (void)nextVoice
{
    sheet->cursor.voice = (sheet->cursor.voice + 1) % 4;
    [self refresh];
}
- (void)concertPitch
{
    sheet->concert = !sheet->concert;
    [self refresh];
}
- (void)keyboard
{
    piano.hidden = !piano.hidden;
    [self refresh];
}
- (void)back
{
    if (sheet->editor->undo())
        [self changed];
}
- (void)forward
{
    if (sheet->editor->redo())
        [self changed];
}
- (void)addBar
{
    try {
        sheet->editor->addMeasure();
        sheet->cursor.measure = sheet->editor->score().bars() - 1;
        sheet->cursor.tick = 0;
        [self changed];
        [self reveal];
    } catch (const exception &e) {
        [self alert:textOf(e.what())];
    }
}
- (void)reveal
{
    CGPoint pt = sheet.cursorPoint;
    [scroll
        scrollRectToVisible:CGRectMake(pt.x * scroll.zoomScale - 50, pt.y * scroll.zoomScale - 60, 100, 120)
                   animated:NO];
}
- (void)write:(int)pitch advance:(BOOL)advance
{
    try {
        auto &p = sheet->cursor;
        int len = durationTicks(denominator);
        sheet->editor->write(p, len, silence ? -1 : pitch, stackChord);
        if (advance && !stackChord) {
            auto &s = sheet->editor->score();
            if (p.tick + len < s.ticks())
                p.tick += len;
            else if (p.measure + 1 < s.bars()) {
                ++p.measure;
                p.tick = 0;
            }
            [self reveal];
        }
        [self changed];
    } catch (const exception &e) {
        status.text = textOf(e.what());
    }
}
- (void)tap:(UITapGestureRecognizer *)gesture
{
    int pitch = [sheet selectPoint:[gesture locationInView:sheet] duration:durationTicks(denominator)];
    if (pitch < 0)
        return;
    if (writing)
        [self write:pitch advance:NO];
    else
        [self refresh];
}
- (void)key:(UIButton *)key
{
    if (key.tag == -1 || key.tag == 13) {
        octave = clamp(octave + (key.tag < 0 ? -1 : 1), -3, 3);
        [self refresh];
        return;
    }
    auto &x = sheet->editor->score().staves[sheet->cursor.staff].instrument;
    [self write:60 + octave * 12 + int(key.tag) + (sheet->concert ? 0 : x.chromatic) advance:YES];
}
- (void)context:(UILongPressGestureRecognizer *)gesture
{
    if (gesture.state != UIGestureRecognizerStateBegan)
        return;
    auto point = [gesture locationInView:sheet];
    if ([sheet selectPoint:point duration:durationTicks(denominator)] < 0)
        return;
    [self refresh];
    UIAlertController *a = [UIAlertController alertControllerWithTitle:@"Measure"
                                                               message:nil
                                                        preferredStyle:UIAlertControllerStyleActionSheet];
    [a addAction:[UIAlertAction actionWithTitle:@"Copy measure"
                                          style:UIAlertActionStyleDefault
                                        handler:^(UIAlertAction *action) {
                                          self->clipboard =
                                              self->sheet->editor->copy(self->sheet->cursor, 1, 1);
                                        }]];
    if (sheet->cursor.measure + 4 <= sheet->editor->score().bars()) {
        [a addAction:[UIAlertAction actionWithTitle:@"Copy 4 measures · all parts"
                                              style:UIAlertActionStyleDefault
                                            handler:^(UIAlertAction *action) {
                                              auto &editor = *self->sheet->editor;
                                              self->clipboard =
                                                  editor.copy({0, self->sheet->cursor.measure},
                                                              int(editor.score().staves.size()), 4);
                                            }]];
    }
    if (clipboard) {
        [a addAction:[UIAlertAction
                         actionWithTitle:clipboard->front().size() == 1 ? @"Paste measure"
                                                                        : @"Paste 4 measures · all parts"
                                   style:UIAlertActionStyleDefault
                                 handler:^(UIAlertAction *action) {
                                   auto pos = self->sheet->cursor;
                                   if (self->clipboard->size() > 1)
                                       pos.staff = 0;
                                   try {
                                       self->sheet->editor->replace(pos, *self->clipboard);
                                       [self changed];
                                   } catch (const exception &e) {
                                       [self alert:textOf(e.what())];
                                   }
                                 }]];
    }
    [a addAction:[UIAlertAction actionWithTitle:@"Clear measure"
                                          style:UIAlertActionStyleDestructive
                                        handler:^(UIAlertAction *action) {
                                          self->sheet->editor->paste(self->sheet->cursor, {});
                                          [self changed];
                                        }]];
    [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    a.popoverPresentationController.sourceView = sheet;
    a.popoverPresentationController.sourceRect = CGRectMake(point.x, point.y, 1, 1);
    [self presentViewController:a animated:YES completion:nil];
}
- (void)prompt:(NSString *)name value:(NSString *)initial apply:(void (^)(NSString *))apply
{
    auto a = [UIAlertController alertControllerWithTitle:name
                                                 message:nil
                                          preferredStyle:UIAlertControllerStyleAlert];
    [a addTextFieldWithConfigurationHandler:^(UITextField *f) {
      f.text = initial;
      f.clearButtonMode = UITextFieldViewModeAlways;
    }];
    __weak UIAlertController *dialog = a;
    [a addAction:[UIAlertAction actionWithTitle:@"Apply"
                                          style:UIAlertActionStyleDefault
                                        handler:^(UIAlertAction *action) {
                                          NSString *value = dialog.textFields.firstObject.text;
                                          if (value.length)
                                              apply(value);
                                        }]];
    [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:a animated:YES completion:nil];
}
- (void)rename
{
    [self prompt:@"Score title"
           value:title.text
           apply:^(NSString *name) {
             self->sheet->editor->rename(name.UTF8String);
             [self changed];
           }];
}
- (void)changeTempo
{
    [self prompt:@"Quarter notes per minute · 30–300"
           value:[NSString stringWithFormat:@"%d", sheet->editor->score().bpm]
           apply:^(NSString *value) {
             try {
                 self->sheet->editor->tempo(value.intValue);
                 [self changed];
             } catch (const exception &e) {
                 [self alert:textOf(e.what())];
             }
           }];
}
- (void)instrumentMenu
{
    [self prompt:@"Find an instrument by name"
           value:@""
           apply:^(NSString *query) {
             auto a = [UIAlertController
                 alertControllerWithTitle:@"Replace selected instrument"
                                  message:@"Keeps sounding pitches. Each instrument uses one staff."
                           preferredStyle:UIAlertControllerStyleActionSheet];
             for (auto &pair : self->catalog) {
                 NSString *name = textOf(pair.second.name);
                 if (![name localizedCaseInsensitiveContainsString:query])
                     continue;
                 auto instrument = pair.second;
                 [a addAction:[UIAlertAction actionWithTitle:name
                                                       style:UIAlertActionStyleDefault
                                                     handler:^(UIAlertAction *action) {
                                                       self->sheet->editor->instrument(
                                                           self->sheet->cursor.staff, instrument);
                                                       [self changed];
                                                     }]];
             }
             if (!a.actions.count) {
                 [self alert:@"No matching instrument"];
                 return;
             }
             [a addAction:[UIAlertAction actionWithTitle:@"Cancel"
                                                   style:UIAlertActionStyleCancel
                                                 handler:nil]];
             a.popoverPresentationController.sourceView = self->tools;
             a.popoverPresentationController.sourceRect = self->tools.bounds;
             [self presentViewController:a animated:YES completion:nil];
           }];
}
- (void)mixer
{
    [self stop];
    [self refresh];
    int i = sheet->cursor.staff;
    auto &m = mix[i];
    auto a =
        [UIAlertController alertControllerWithTitle:textOf(sheet->editor->score().staves[i].instrument.name)
                                            message:@"Session mixer · Level 0–100, pan −100 to 100"
                                     preferredStyle:UIAlertControllerStyleAlert];
    [a addTextFieldWithConfigurationHandler:^(UITextField *field) {
      field.text = [NSString stringWithFormat:@"%.0f", m.level * 100];
    }];
    [a addTextFieldWithConfigurationHandler:^(UITextField *field) {
      field.text = [NSString stringWithFormat:@"%.0f", m.pan * 100];
    }];
    __weak UIAlertController *dialog = a;
    [a addAction:[UIAlertAction
                     actionWithTitle:@"Apply"
                               style:UIAlertActionStyleDefault
                             handler:^(UIAlertAction *action) {
                               auto &state = self->mix[i];
                               state.level = clamp(dialog.textFields[0].text.floatValue / 100, 0.f, 1.f);
                               state.pan = clamp(dialog.textFields[1].text.floatValue / 100, -1.f, 1.f);
                             }]];
    [a addAction:[UIAlertAction actionWithTitle:m.mute ? @"Unmute" : @"Mute"
                                          style:UIAlertActionStyleDefault
                                        handler:^(UIAlertAction *action) {
                                          self->mix[i].mute = !self->mix[i].mute;
                                        }]];
    [a addAction:[UIAlertAction actionWithTitle:m.solo ? @"Clear solo" : @"Solo"
                                          style:UIAlertActionStyleDefault
                                        handler:^(UIAlertAction *action) {
                                          self->mix[i].solo = !self->mix[i].solo;
                                        }]];
    [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:a animated:YES completion:nil];
}
- (void)stop
{
    [display invalidate];
    display = nil;
    [engine stop];
    engine = nil;
    sheet->playTick = -1;
    [sheet setNeedsDisplay];
    [play setImage:[UIImage systemImageNamed:@"play.fill"] forState:UIControlStateNormal];
}
- (void)togglePlay
{
    if (engine) {
        [self stop];
        [self refresh];
        return;
    }
    startBar = sheet->cursor.measure;
    auto sequencer = make_shared<Playback>(sheet->editor->score(), mix, metro, startBar, repeat);
    auto format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:Playback::rate channels:2];
    auto source = [[AVAudioSourceNode alloc]
        initWithFormat:format
           renderBlock:^OSStatus(BOOL *silent, const AudioTimeStamp *time, AVAudioFrameCount frames,
                                 AudioBufferList *buffers) {
             if (buffers->mNumberBuffers != 2)
                 return (OSStatus)-50;
             sequencer->render((float *)buffers->mBuffers[0].mData, (float *)buffers->mBuffers[1].mData,
                               frames);
             *silent = NO;
             return noErr;
           }];
    engine = [AVAudioEngine new];
    [engine attachNode:source];
    [engine connect:source to:engine.mainMixerNode format:format];
    NSError *error = nil;
    if (![AVAudioSession.sharedInstance setCategory:AVAudioSessionCategoryPlayback error:&error] ||
        ![engine startAndReturnError:&error]) {
        [self stop];
        [self alert:error.localizedDescription];
        return;
    }
    startTime = CACurrentMediaTime();
    display = [CADisplayLink displayLinkWithTarget:self selector:@selector(progress:)];
    display.preferredFramesPerSecond = 30;
    [display addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    [play setImage:[UIImage systemImageNamed:@"stop.fill"] forState:UIControlStateNormal];
    [self refresh];
}
- (void)progress:(CADisplayLink *)link
{
    auto &score = sheet->editor->score();
    double tick = max(0., link.timestamp - startTime) * score.bpm * quarter / 60;
    sheet->playTick = startBar * score.ticks() + (repeat ? fmod(tick, score.ticks()) : tick);
    if (sheet->playTick >= score.bars() * score.ticks()) {
        [self stop];
        [self refresh];
        return;
    }
    int bar = int(sheet->playTick) / score.ticks();
    if (bar != sheet->cursor.measure) {
        sheet->cursor.measure = bar;
        sheet->cursor.tick = 0;
        [self reveal];
    }
    [sheet setNeedsDisplay];
}
- (void)create:(Ensemble)ensemble
{
    [self save];
    if (dirty)
        return;
    try {
        [self loadScore:Score::create(catalog, ensemble)];
        [self changed];
    } catch (const exception &e) {
        [self alert:textOf(e.what())];
    }
}
- (void)openExample:(NSString *)name
{
    [self save];
    if (dirty)
        return;
    try {
        [self loadScore:example(name)];
        [self changed];
    } catch (const exception &e) {
        [self alert:textOf(e.what())];
    }
}
- (void)open
{
    [self save];
    if (dirty)
        return;
    [self stop];
    [self refresh];
    auto picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeData ]
                                                                              asCopy:YES];
    picker.delegate = self;
    [self presentViewController:picker animated:YES completion:nil];
}
- (void)documentPicker:(UIDocumentPickerViewController *)picker
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
    NSURL *url = urls.firstObject;
    NSNumber *size = nil;
    if (![url getResourceValue:&size forKey:NSURLFileSizeKey error:nil] ||
        size.longLongValue > 16 * 1024 * 1024) {
        [self alert:@"Choose a score up to 16 MiB"];
        return;
    }
    try {
        auto score = make_shared<Score>(Score::open(bytesOf([NSData dataWithContentsOfURL:url])));
        auto a = [UIAlertController
            alertControllerWithTitle:@"Open a simplified copy?"
                             message:
                                 @"This editor keeps basic notes and timing. Layout, markings, attached "
                                 @"files, drum maps and unsupported notation may be lost. Keep your original."
                      preferredStyle:UIAlertControllerStyleAlert];
        [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
        [a addAction:[UIAlertAction actionWithTitle:@"Open copy"
                                              style:UIAlertActionStyleDefault
                                            handler:^(UIAlertAction *action) {
                                              [self loadScore:*score];
                                              [self changed];
                                            }]];
        [self presentViewController:a animated:YES completion:nil];
    } catch (const exception &e) {
        [self alert:textOf(e.what())];
    }
}
- (void)shareURL:(NSURL *)url source:(UIView *)sender
{
    auto share = [[UIActivityViewController alloc] initWithActivityItems:@[ url ] applicationActivities:nil];
    share.popoverPresentationController.sourceView = sender;
    share.popoverPresentationController.sourceRect = sender.bounds;
    share.completionWithItemsHandler =
        ^(UIActivityType type, BOOL completed, NSArray *items, NSError *error) {
          [NSFileManager.defaultManager removeItemAtURL:url error:nil];
        };
    [self presentViewController:share animated:YES completion:nil];
}
- (void)exportWave:(UIView *)sender
{
    // Snapshot score and mix on the main thread. Stream PCM to disk off the UI thread.
    auto score = make_shared<Score>(sheet->editor->score());
    auto levels = make_shared<vector<Mix>>(mix);
    auto cancel = make_shared<atomic_bool>(false);
    NSURL *url = [NSURL
        fileURLWithPath:[NSTemporaryDirectory()
                            stringByAppendingPathComponent:[NSUUID.UUID.UUIDString
                                                               stringByAppendingPathExtension:@"wav"]]];
    auto dialog =
        [UIAlertController alertControllerWithTitle:@"Exporting stereo WAV…"
                                            message:@"Rendering the full score with your current mix."
                                     preferredStyle:UIAlertControllerStyleAlert];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Cancel"
                                               style:UIAlertActionStyleCancel
                                             handler:^(UIAlertAction *action) {
                                               cancel->store(true);
                                             }]];
    [self presentViewController:dialog
                       animated:YES
                     completion:^{
                       dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                         NSString *failure = nil;
                         try {
                             ofstream output(url.fileSystemRepresentation, ios::binary);
                             if (!output)
                                 throw runtime_error("Cannot create temporary audio file");
                             writeWave(output, *score, *levels, *cancel);
                             output.close();
                             if (!output)
                                 throw runtime_error("Audio export failed. Check available storage.");
                         } catch (const exception &e) {
                             failure = textOf(e.what());
                         }
                         dispatch_async(dispatch_get_main_queue(), ^{
                           if (failure || cancel->load())
                               [NSFileManager.defaultManager removeItemAtURL:url error:nil];
                           if (cancel->load())
                               return;
                           [dialog dismissViewControllerAnimated:YES
                                                      completion:^{
                                                        if (failure)
                                                            [self alert:failure];
                                                        else
                                                            [self shareURL:url source:sender];
                                                      }];
                         });
                       });
                     }];
}
- (void)releasePages
{
    pageData = nil;
    locateOnPage = {};
    pageTap = nil;
}
- (void)closePages
{
    [self dismissViewControllerAnimated:YES completion:nil];
    [self releasePages];
}
- (void)toggleJump:(UIBarButtonItem *)sender
{
    pageTap.enabled = !pageTap.enabled;
    sender.title = pageTap.enabled ? @"Cancel" : @"Jump to bar";
    UINavigationController *panel = (UINavigationController *)self.presentedViewController;
    panel.topViewController.navigationItem.prompt = pageTap.enabled ? @"Tap a staff to edit that bar" : nil;
}
- (void)jumpToBar:(UITapGestureRecognizer *)gesture
{
    PDFView *viewer = (PDFView *)gesture.view;
    CGPoint point = [gesture locationInView:viewer];
    PDFPage *page = [viewer pageForPoint:point nearest:NO];
    if (!page || !locateOnPage)
        return;
    CGPoint p = [viewer convertPoint:point toPage:page];
    Position selected;
    if (!locateOnPage([viewer.document indexForPage:page], p.x, p.y, selected))
        return;
    selected.voice = sheet->cursor.voice;
    sheet->cursor = selected;
    [self closePages];
    [self refresh];
    [self reveal];
}
- (void)sharePages:(UIBarButtonItem *)sender
{
    NSURL *url =
        [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Quillstand.pdf"]];
    NSError *error = nil;
    if (![pageData writeToURL:url options:NSDataWritingAtomic error:&error]) {
        [self dismissViewControllerAnimated:YES
                                 completion:^{
                                   [self alert:error.localizedDescription];
                                 }];
        [self releasePages];
        return;
    }
    auto share = [[UIActivityViewController alloc] initWithActivityItems:@[ url ] applicationActivities:nil];
    share.popoverPresentationController.barButtonItem = sender;
    share.completionWithItemsHandler =
        ^(UIActivityType type, BOOL completed, NSArray *items, NSError *error) {
          [NSFileManager.defaultManager removeItemAtURL:url error:nil];
        };
    [self.presentedViewController presentViewController:share animated:YES completion:nil];
}
- (void)showPages:(PDFDocument *)document
             data:(NSData *)pdf
         animated:(BOOL)animated
       completion:(void (^)(void))completion
{
    pageData = pdf;
    UIViewController *page = [UIViewController new];
    page.title = textOf(sheet->editor->score().title);
    page.navigationItem.leftBarButtonItem =
        [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemDone
                                                      target:self
                                                      action:@selector(closePages)];
    page.navigationItem.rightBarButtonItems = @[
        [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemAction
                                                      target:self
                                                      action:@selector(sharePages:)],
        [[UIBarButtonItem alloc] initWithTitle:@"Jump to bar"
                                         style:UIBarButtonItemStylePlain
                                        target:self
                                        action:@selector(toggleJump:)]
    ];
    PDFView *viewer = [PDFView new];
    pageTap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(jumpToBar:)];
    pageTap.enabled = NO;
    [viewer addGestureRecognizer:pageTap];
    viewer.displayMode = kPDFDisplaySinglePageContinuous;
    viewer.document = document;
    viewer.autoScales = YES;
    page.view = viewer;
    page.edgesForExtendedLayout = UIRectEdgeNone;
    UINavigationController *panel = [[UINavigationController alloc] initWithRootViewController:page];
    panel.modalPresentationStyle = UIModalPresentationFullScreen;
    [self presentViewController:panel animated:animated completion:completion];
}
- (void)pages
{
    [self renderPagesForExport:nil smokeFile:nil];
}
- (void)finishPages:(NSData *)pdf source:(UIView *)source smokeFile:(NSString *)file
{
    if (source) {
        [self exportData:pdf type:@"pdf" source:source];
        return;
    }
    PDFDocument *document = [[PDFDocument alloc] initWithData:pdf];
    if (!document.pageCount) {
        [self releasePages];
        [self alert:@"Could not read the finished score pages"];
        return;
    }
    if (!file) {
        [self showPages:document data:pdf animated:YES completion:nil];
        return;
    }
    Position target;
    if (document.pageCount != 1 || sheet->editor->score().staves.size() != 30 || !locateOnPage ||
        !locateOnPage(0, 498, 67, target) || target.staff != 29 || target.measure != 3 ||
        ![pdf writeToFile:[file stringByAppendingPathExtension:@"pdf"] atomically:YES]) {
        NSLog(@"Smoke failed: Studio page check");
        return;
    }
    [self showPages:document
               data:pdf
           animated:NO
         completion:^{
           [@"ready" writeToFile:file atomically:YES encoding:NSUTF8StringEncoding error:nil];
         }];
}
- (void)renderPagesForExport:(UIView *)source smokeFile:(NSString *)file
{
    [self stop];
    [self save];
    if (dirty || self.presentedViewController)
        return;
    // The modal prevents edits while engraving. Only immutable C++ data crosses
    // to the worker. The completed layout is handed back for page hit testing.
    auto copy = make_shared<Score>(sheet->editor->score());
    auto locator = make_shared<PageLocator>();
    auto dialog = [UIAlertController
        alertControllerWithTitle:@"Preparing score pages…"
                         message:[NSString stringWithFormat:@"%zu staves · %d measures", copy->staves.size(),
                                                            copy->bars()]
                  preferredStyle:UIAlertControllerStyleAlert];
    [self presentViewController:dialog
                       animated:!file
                     completion:^{
                       dispatch_async(self->engravingQueue, ^{
                         NSData *pdf = nil;
                         NSString *failure = nil;
                         try {
                             initializeStudio(NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
                             pdf = dataOf(printScore(*copy, source ? nullptr : locator.get()));
                         } catch (const exception &e) {
                             failure = textOf(e.what());
                         }
                         dispatch_async(dispatch_get_main_queue(), ^{
                           [dialog dismissViewControllerAnimated:!file
                                                      completion:^{
                                                        if (failure) {
                                                            if (file)
                                                                NSLog(@"Smoke failed: %@", failure);
                                                            [self alert:failure];
                                                            return;
                                                        }
                                                        self->locateOnPage = std::move(*locator);
                                                        [self finishPages:pdf source:source smokeFile:file];
                                                      }];
                         });
                       });
                     }];
}
- (void)exportType:(NSString *)ext source:(UIView *)sender
{
    try {
        if ([ext isEqualToString:@"wav"]) {
            [self exportWave:sender];
            return;
        }
        if ([ext isEqualToString:@"pdf"]) {
            [self renderPagesForExport:sender smokeFile:nil];
            return;
        }
        auto &s = sheet->editor->score();
        NSData *data;
        if ([ext isEqualToString:@"mscz"])
            data = dataOf(s.mscz());
        else if ([ext isEqualToString:@"mscx"])
            data = dataOf(s.mscx());
        else if ([ext isEqualToString:@"mid"])
            data = dataOf(s.midi());
        else if ([ext isEqualToString:@"mxl"])
            data = dataOf(compressMusicXML(s.musicXML()));
        else
            data = dataOf(s.musicXML());
        [self exportData:data type:ext source:sender];
    } catch (const exception &e) {
        [self alert:textOf(e.what())];
    }
}
- (void)exportData:(NSData *)data type:(NSString *)ext source:(UIView *)sender
{
    NSURL *url =
        [NSURL fileURLWithPath:[NSTemporaryDirectory()
                                   stringByAppendingPathComponent:[@"Quillstand"
                                                                      stringByAppendingPathExtension:ext]]];
    NSError *error = nil;
    if (![data writeToURL:url options:NSDataWritingAtomic error:&error]) {
        [self alert:error.localizedDescription];
        return;
    }
    [self shareURL:url source:sender];
}
- (void)about
{
    auto info = [UIAlertController
        alertControllerWithTitle:@"Quillstand · 0.1"
                         message:@"Unofficial, experimental iPad editor based on MuseScore Studio 4.7.8. © "
                                 @"MuseScore Limited and contributors. GPL v3 only. Bravura © Steinberg "
                                 @"Media Technologies, SIL OFL 1.1."
                  preferredStyle:UIAlertControllerStyleAlert];
    for (NSString *name in @[ @"GPL", @"LICENSE", @"leland-LICENSE", @"edwin-LICENSE", @"Notices" ]) {
        [info addAction:[UIAlertAction
                            actionWithTitle:name
                                      style:UIAlertActionStyleDefault
                                    handler:^(UIAlertAction *action) {
                                      auto file = [NSBundle.mainBundle URLForResource:name
                                                                        withExtension:@"txt"];
                                      if (file)
                                          [self alert:[NSString stringWithContentsOfURL:file
                                                                               encoding:NSUTF8StringEncoding
                                                                                  error:nil]];
                                    }]];
    }
    [info addAction:[UIAlertAction actionWithTitle:@"Close" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:info animated:YES completion:nil];
}
- (NSArray<UIKeyCommand *> *)keyCommands
{
    return @[
        [UIKeyCommand keyCommandWithInput:@"z" modifierFlags:UIKeyModifierCommand action:@selector(back)],
        [UIKeyCommand keyCommandWithInput:@"z"
                            modifierFlags:UIKeyModifierCommand | UIKeyModifierShift
                                   action:@selector(forward)],
        [UIKeyCommand keyCommandWithInput:@"s" modifierFlags:UIKeyModifierCommand action:@selector(save)],
        [UIKeyCommand keyCommandWithInput:@"o" modifierFlags:UIKeyModifierCommand action:@selector(open)],
        [UIKeyCommand keyCommandWithInput:@" " modifierFlags:0 action:@selector(togglePlay)]
    ];
}
@end

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end
@implementation SceneDelegate
- (void)scene:(UIScene *)scene
    willConnectToSession:(UISceneSession *)session
                 options:(UISceneConnectionOptions *)options
{
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.rootViewController = [Workspace new];
    [self.window makeKeyAndVisible];
}
@end
@interface Delegate : UIResponder <UIApplicationDelegate>
@end
@implementation Delegate
- (UISceneConfiguration *)application:(UIApplication *)application
    configurationForConnectingSceneSession:(UISceneSession *)session
                                   options:(UISceneConnectionOptions *)options
{
    UISceneConfiguration *config = [[UISceneConfiguration alloc] initWithName:@"Editor"
                                                                  sessionRole:session.role];
    config.delegateClass = SceneDelegate.class;
    return config;
}
@end
int main(int argc, char **argv)
{
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(Delegate.class));
    }
}
