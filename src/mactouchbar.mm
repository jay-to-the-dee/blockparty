// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
//
// The Touch Bar mirror. Each frame the TouchBarAnalyzer draws the analyzer
// at the size of whichever Touch Bar view is on screen, and the image goes
// straight into that view's layer.
#include "mactouchbar.h"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <sys/sysctl.h>

#include <cstring>
#include <vector>

#include <QImage>
#include <QTimer>
#include <QWidget>

#include "touchbaranalyzer.h"

// Private API, as used by Pock, MTMR and touch-baer. Every call is checked
// with respondsToSelector: or dlsym first.
@interface NSTouchBarItem (BlockpartyPrivate)
+ (void)addSystemTrayItem:(NSTouchBarItem*)item;
+ (void)removeSystemTrayItem:(NSTouchBarItem*)item;
@end

@interface NSTouchBar (BlockpartyPrivate)
+ (void)presentSystemModalTouchBar:(NSTouchBar*)touchBar
          systemTrayItemIdentifier:(NSTouchBarItemIdentifier)identifier;  // 10.14+
+ (void)presentSystemModalFunctionBar:(NSTouchBar*)touchBar
             systemTrayItemIdentifier:(NSTouchBarItemIdentifier)identifier;  // older
+ (void)dismissSystemModalTouchBar:(NSTouchBar*)touchBar;
+ (void)dismissSystemModalFunctionBar:(NSTouchBar*)touchBar;
@end

namespace {
NSTouchBarItemIdentifier const kAnalyzerItem = @"io.github.jay-to-the-dee.blockparty.analyzer";
NSTouchBarItemIdentifier const kStripItem = @"io.github.jay-to-the-dee.blockparty.strip";

using SetPresenceFn = void (*)(NSTouchBarItemIdentifier, BOOL);
using ShowsCloseBoxFn = void (*)(BOOL);

struct Dfr {
  SetPresenceFn set_presence = nullptr;
  ShowsCloseBoxFn shows_close_box = nullptr;
  Dfr() {
    void* h = dlopen("/System/Library/PrivateFrameworks/DFRFoundation.framework/DFRFoundation",
                     RTLD_LAZY);
    if (!h) return;
    set_presence = reinterpret_cast<SetPresenceFn>(
        dlsym(h, "DFRElementSetControlStripPresenceForIdentifier"));
    shows_close_box =
        reinterpret_cast<ShowsCloseBoxFn>(dlsym(h, "DFRSystemModalShowsCloseBoxWhenFrontMost"));
  }
};
const Dfr& dfr() {
  static Dfr d;
  return d;
}
}  // namespace

// Shows the frames it is given; as wide as the Touch Bar allows. The frames
// go in a sublayer that covers only the visible part of the view, so if the
// Touch Bar clips the view, the whole analyzer still shows, nothing cut off.
@interface MAAnalyzerView : NSView
@property(nonatomic, strong) CALayer* imageLayer;
@end

@implementation MAAnalyzerView
- (instancetype)initWithFrame:(NSRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.wantsLayer = YES;
    self.layer.backgroundColor = NSColor.blackColor.CGColor;
    _imageLayer = [CALayer layer];
    _imageLayer.contentsGravity = kCAGravityResize;
    _imageLayer.magnificationFilter = kCAFilterNearest;
    [self.layer addSublayer:_imageLayer];
    self.translatesAutoresizingMaskIntoConstraints = NO;
    [self.widthAnchor constraintLessThanOrEqualToConstant:1085].active = YES;
    NSLayoutConstraint* wide = [self.widthAnchor constraintEqualToConstant:1085];
    wide.priority = NSLayoutPriorityDefaultLow;
    wide.active = YES;
    [self setContentCompressionResistancePriority:NSLayoutPriorityDefaultLow
                                   forOrientation:NSLayoutConstraintOrientationHorizontal];
  }
  return self;
}
- (BOOL)wantsUpdateLayer {
  return YES;
}
- (BOOL)onScreen {
  return self.window != nil && !self.hiddenOrHasHiddenAncestor && self.visibleRect.size.width > 8;
}
@end

@interface MAAction : NSObject
@property(nonatomic, copy) void (^block)(void);
- (void)fire:(id)sender;
@end

@implementation MAAction
- (void)fire:(id)sender {
  if (self.block) self.block();
}
@end

namespace {

NSTouchBar* makeBar(MAAnalyzerView* __strong* view_out) {
  MAAnalyzerView* view = [[MAAnalyzerView alloc] initWithFrame:NSMakeRect(0, 0, 1085, 30)];
  NSCustomTouchBarItem* item = [[NSCustomTouchBarItem alloc] initWithIdentifier:kAnalyzerItem];
  item.view = view;
  NSTouchBar* bar = [[NSTouchBar alloc] init];
  bar.templateItems = [NSSet setWithObject:item];
  bar.defaultItemIdentifiers = @[ kAnalyzerItem ];
  *view_out = view;
  return bar;
}

// A small block analyzer for the Control Strip button.
NSImage* stripImage() {
  return [NSImage imageWithSize:NSMakeSize(19, 16)
                        flipped:NO
                 drawingHandler:^BOOL(NSRect) {
                   const int heights[] = {3, 5, 4, 2, 3};
                   NSColor* body = [NSColor colorWithSRGBRed:0x30 / 255.0
                                                       green:0x8c / 255.0
                                                        blue:0xc6 / 255.0
                                                       alpha:1];
                   NSColor* top = [NSColor colorWithSRGBRed:0x6c / 255.0
                                                      green:0xc4 / 255.0
                                                       blue:1
                                                      alpha:1];
                   for (int c = 0; c < 5; ++c) {
                     for (int r = 0; r < heights[c]; ++r) {
                       [(r == heights[c] - 1 ? top : body) setFill];
                       NSRectFill(NSMakeRect(c * 4, 1 + r * 3, 3, 2));
                     }
                   }
                   return YES;
                 }];
}

}  // namespace

struct MacTouchBar::Impl {
  NSTouchBar* app_bar = nil;
  MAAnalyzerView* app_view = nil;
  NSTouchBar* modal_bar = nil;
  MAAnalyzerView* modal_view = nil;
  NSCustomTouchBarItem* strip_item = nil;
  MAAction* strip_action = nil;
  bool strip_added = false;
};

namespace {
// Whether a process of this name runs, for any user. sysctl lists every
// process with its name (as pgrep does); proc_name() can't read other
// users' processes, such as root's TouchBarServer.
bool processRunning(const char* wanted) {
  int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
  size_t size = 0;
  if (sysctl(mib, 3, nullptr, &size, nullptr, 0) != 0) return false;
  std::vector<kinfo_proc> procs(size / sizeof(kinfo_proc) + 32);
  size = procs.size() * sizeof(kinfo_proc);
  if (sysctl(mib, 3, procs.data(), &size, nullptr, 0) != 0) return false;
  for (size_t i = 0; i < size / sizeof(kinfo_proc); ++i) {
    if (strncmp(procs[i].kp_proc.p_comm, wanted, MAXCOMLEN) == 0) return true;
  }
  return false;
}
}  // namespace

QString MacTouchBar::detectionReport() {
  QString r;
  for (const char* n : {"TouchBarServer", "ControlStrip", "launchd"})
    r += QStringLiteral("%1: %2\n").arg(QLatin1String(n), processRunning(n) ? "running" : "not found");
  r += QStringLiteral("Touch Bar available: %1\n").arg(isAvailable() ? "yes" : "no");
  return r;
}

// Every Mac has the NSTouchBar class, so that alone doesn't tell; macOS runs
// TouchBarServer (and the Control Strip) only on Macs with a Touch Bar.
bool MacTouchBar::isAvailable() {
  static const bool available = [] {
    if (@available(macOS 10.12.2, *))
      return NSClassFromString(@"NSTouchBar") != nil &&
             (processRunning("TouchBarServer") || processRunning("ControlStrip"));
    return false;
  }();
  return available;
}

MacTouchBar::MacTouchBar(TouchBarAnalyzer* analyzer, QWidget* window, QObject* parent)
    : QObject(parent),
      d(new Impl),
      analyzer_(analyzer),
      window_(window),
      frame_timer_(new QTimer(this)),
      house_timer_(new QTimer(this)) {
  connect(frame_timer_, &QTimer::timeout, this, &MacTouchBar::tick);
  connect(house_timer_, &QTimer::timeout, this, &MacTouchBar::housekeeping);
}

MacTouchBar::~MacTouchBar() { setEnabled(false); }

bool MacTouchBar::controlStripButton() const { return d->strip_added; }

void MacTouchBar::setEnabled(bool on) {
  if (on == enabled_ || !isAvailable()) return;
  enabled_ = on;
  if (on) {
    MAAnalyzerView* v = nil;
    d->app_bar = makeBar(&v);
    d->app_view = v;
    d->modal_bar = makeBar(&v);
    d->modal_view = v;
    NSApp.touchBar = d->app_bar;  // the end of the responder chain

    // The Control Strip button for showing it over other apps.
    const Dfr& f = dfr();
    if (f.set_presence && [NSTouchBarItem respondsToSelector:@selector(addSystemTrayItem:)] &&
        ([NSTouchBar respondsToSelector:@selector(presentSystemModalTouchBar:
                                                     systemTrayItemIdentifier:)] ||
         [NSTouchBar respondsToSelector:@selector(presentSystemModalFunctionBar:
                                                     systemTrayItemIdentifier:)])) {
      if (f.shows_close_box) f.shows_close_box(YES);
      d->strip_action = [[MAAction alloc] init];
      Impl* impl = d.get();
      d->strip_action.block = ^{
        NSTouchBar* bar = impl->modal_bar;
        if (impl->modal_view.onScreen) {  // second tap: put the app's bar back
          if ([NSTouchBar respondsToSelector:@selector(dismissSystemModalTouchBar:)])
            [NSTouchBar dismissSystemModalTouchBar:bar];
          else if ([NSTouchBar respondsToSelector:@selector(dismissSystemModalFunctionBar:)])
            [NSTouchBar dismissSystemModalFunctionBar:bar];
        } else if ([NSTouchBar respondsToSelector:@selector(presentSystemModalTouchBar:
                                                               systemTrayItemIdentifier:)]) {
          [NSTouchBar presentSystemModalTouchBar:bar systemTrayItemIdentifier:kStripItem];
        } else {
          [NSTouchBar presentSystemModalFunctionBar:bar systemTrayItemIdentifier:kStripItem];
        }
      };
      d->strip_item = [[NSCustomTouchBarItem alloc] initWithIdentifier:kStripItem];
      NSButton* b = [NSButton buttonWithImage:stripImage()
                                       target:d->strip_action
                                       action:@selector(fire:)];
      d->strip_item.view = b;
      [NSTouchBarItem addSystemTrayItem:d->strip_item];
      f.set_presence(kStripItem, YES);
      d->strip_added = true;
    }
    housekeeping();
    house_timer_->start(1000);
    frame_timer_->start(qRound(1000.0 / analyzer_->framerate()));
  } else {
    frame_timer_->stop();
    house_timer_->stop();
    if (d->strip_added) {
      if ([NSTouchBar respondsToSelector:@selector(dismissSystemModalTouchBar:)])
        [NSTouchBar dismissSystemModalTouchBar:d->modal_bar];
      else if ([NSTouchBar respondsToSelector:@selector(dismissSystemModalFunctionBar:)])
        [NSTouchBar dismissSystemModalFunctionBar:d->modal_bar];
      dfr().set_presence(kStripItem, NO);
      if ([NSTouchBarItem respondsToSelector:@selector(removeSystemTrayItem:)])
        [NSTouchBarItem removeSystemTrayItem:d->strip_item];
      d->strip_added = false;
    }
    if (NSApp.touchBar == d->app_bar) NSApp.touchBar = nil;
    if (window_->testAttribute(Qt::WA_WState_Created)) {
      NSView* view = (__bridge NSView*)reinterpret_cast<void*>(window_->winId());
      if (view.window.touchBar == d->app_bar) view.window.touchBar = nil;
    }
    d.reset(new Impl);
  }
}

void MacTouchBar::housekeeping() {
  // Follow the analyzer type, framerate and colours chosen in the window.
  analyzer_->sync();
  const int interval = qRound(1000.0 / analyzer_->framerate());
  if (frame_timer_->interval() != interval) frame_timer_->setInterval(interval);

  // Right-anchored analyzers go at the right-hand end of the bar.
  NSArray<NSTouchBarItemIdentifier>* ids =
      analyzer_->anchoredRight() ? @[ NSTouchBarItemIdentifierFlexibleSpace, kAnalyzerItem ]
                                 : @[ kAnalyzerItem ];
  for (NSTouchBar* bar in @[ d->app_bar, d->modal_bar ]) {
    if (![bar.defaultItemIdentifiers isEqualToArray:ids]) bar.defaultItemIdentifiers = ids;
  }

  // Qt can replace the window (e.g. when "on top" changes), so keep handing
  // the Touch Bar to whichever NSWindow is current.
  if (window_->isVisible()) {
    NSView* view = (__bridge NSView*)reinterpret_cast<void*>(window_->winId());
    NSWindow* w = view.window;
    if (w && w.touchBar != d->app_bar) w.touchBar = d->app_bar;
  }
  if (NSApp.touchBar != d->app_bar) NSApp.touchBar = d->app_bar;
}

void MacTouchBar::tick() {
  MAAnalyzerView* shown = nil;
  for (MAAnalyzerView* v in @[ d->modal_view ?: [NSNull null], d->app_view ?: [NSNull null] ]) {
    if ([v isKindOfClass:[MAAnalyzerView class]] && v.onScreen) {
      shown = v;
      break;
    }
  }
  if (!shown) return;  // nothing on the Touch Bar: draw nothing

  // Draw at the size of the part that is actually visible.
  const NSRect vr = shown.visibleRect;
  const qreal scale = shown.window.backingScaleFactor > 0 ? shown.window.backingScaleFactor : 2;
  const QImage img =
      analyzer_->frame(QSize(qRound(vr.size.width), qRound(vr.size.height)), scale);
  // Tagged with the Touch Bar's own colour space, Core Animation can use the
  // pixels as they are; tagged sRGB, it colour-converted every frame.
  CGImageRef cg = img.toCGImage();
  if (CGColorSpaceRef space = shown.window.colorSpace.CGColorSpace) {
    if (CGImageRef tagged = CGImageCreateCopyWithColorSpace(cg, space)) {
      CGImageRelease(cg);
      cg = tagged;
    }
  }
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  shown.imageLayer.frame = NSRectToCGRect(vr);
  shown.imageLayer.contentsScale = scale;
  shown.imageLayer.contents = (__bridge id)cg;
  [CATransaction commit];
  CGImageRelease(cg);
}
