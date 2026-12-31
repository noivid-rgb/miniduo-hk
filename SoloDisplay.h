// 副螢幕：接收 Mac 上 OpenDisplay 的畫面。連線核心是 LegacyDisplay（MIT，授權在 LegacyDisplay/LICENSE），沒有改；這裡只有畫面和觸控
#import "LegacyDisplay/LDStreamReceiver.h"
#import <sys/sysctl.h>
#import <signal.h>

// LegacyDisplay 在背景停住時還佔著 9000 埠，Mac 會連到它；開副螢幕前先關掉
static BOOL SMQuitOldDisplay(void) {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0 }; size_t n = 0; BOOL hit = NO;
    if (sysctl(mib, 3, NULL, &n, NULL, 0)) return NO;
    n += 20 * sizeof(struct kinfo_proc); struct kinfo_proc *p = malloc(n);
    if (p && !sysctl(mib, 3, p, &n, NULL, 0)) for (size_t i = 0; i < n / sizeof(*p); i++) if (!strcmp(p[i].kp_proc.p_comm, "LegacyDisplay")) hit |= !kill(p[i].kp_proc.p_pid, SIGKILL);
    free(p); return hit;
}

@interface SMVideoView : UIView
@end
@implementation SMVideoView
+ (Class)layerClass { return AVSampleBufferDisplayLayer.class; }
@end

@interface SMDisplayVC : SMPageVC <LDStreamReceiverDelegate>
@end
@implementation SMDisplayVC {
    SMVideoView *_video; LDStreamReceiver *_rx; CALayer *_cursor; UILabel *_status, *_stats, *_hint; SMRoundBtn *_out;
    CGSize _size, _cursorSize; CGPoint _cursorAt; BOOL _cursorOn, _many, _left, _stuck, _awake; UITouch *_finger; NSUInteger _shown;
}
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeAll; }   // Mac 的 Dock 和選單列在邊緣
- (void)viewDidLoad {
    [super viewDidLoad];
    UIView *b = [self box:CGRectMake(262, 234, 380, 300)];
    UIImageView *iv = [[UIImageView alloc] initWithImage:SMSym(@"display", 64, [UIColor whiteColor])]; iv.contentMode = UIViewContentModeCenter; iv.frame = CGRectMake(0, 40, 380, 96); [b addSubview:iv];
    _status = SMLabel(22, UIFontWeightSemibold, 1); _status.textAlignment = NSTextAlignmentCenter; _status.numberOfLines = 2; _status.frame = CGRectMake(24, 146, 332, 56); _status.text = @"準備中"; [b addSubview:_status];
    UILabel *how = SMLabel(15, UIFontWeightRegular, 0.7); how.numberOfLines = 0; how.textAlignment = NSTextAlignmentCenter; how.frame = CGRectMake(24, 206, 332, 60); how.text = @"在 Mac 上打開 OpenDisplay，\n再接上 USB 線，或連同一個 Wi‑Fi"; [b addSubview:how];

    _video = [[SMVideoView alloc] initWithFrame:self.view.bounds]; _video.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _video.backgroundColor = [UIColor blackColor]; _video.multipleTouchEnabled = YES; _video.hidden = YES; [self.view addSubview:_video];
    _cursor = [CALayer layer]; _cursor.hidden = YES; _cursor.zPosition = 10; id no = [NSNull null]; _cursor.actions = @{ @"position": no, @"bounds": no, @"contents": no, @"hidden": no, @"anchorPoint": no }; [_video.layer addSublayer:_cursor];
    _stats = SMLabel(13, UIFontWeightRegular, 1); _stats.font = [UIFont monospacedDigitSystemFontOfSize:13 weight:UIFontWeightRegular]; _stats.backgroundColor = [UIColor colorWithWhite:0 alpha:0.6]; _stats.frame = CGRectMake(12, 12, 340, 24); _stats.hidden = YES; [_video addSubview:_stats];
    UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(scroll:)]; pan.minimumNumberOfTouches = pan.maximumNumberOfTouches = 2; pan.cancelsTouchesInView = NO; [_video addGestureRecognizer:pan];
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(toggleStats)]; tap.numberOfTouchesRequired = 3; tap.cancelsTouchesInView = NO; [_video addGestureRecognizer:tap];

    _hint = SMLabel(15, UIFontWeightMedium, 1); _hint.text = @"四指點一下，叫出返回鍵"; _hint.textAlignment = NSTextAlignmentCenter; _hint.backgroundColor = [UIColor colorWithWhite:0.05 alpha:0.7]; _hint.frame = CGRectMake(kRailX - 27 - 12 - 220, 143, 220, 40); _hint.layer.cornerRadius = 20; _hint.clipsToBounds = YES;
    _out = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"返回主畫面" target:self action:@selector(leave)]; _out.idle = [UIColor colorWithWhite:0.05 alpha:0.7]; _out.frame = CGRectMake(kRailX - 27, 136, 54, 54);
    for (UIView *x in @[_hint, _out]) { x.alpha = 0; [self.view addSubview:x]; }

    _awake = [UIApplication sharedApplication].idleTimerDisabled; [UIApplication sharedApplication].idleTimerDisabled = YES;
    NSNotificationCenter *c = [NSNotificationCenter defaultCenter];
    [c addObserver:self selector:@selector(back) name:UIApplicationDidBecomeActiveNotification object:nil]; [c addObserver:self selector:@selector(away) name:UIApplicationDidEnterBackgroundNotification object:nil];
    [c addObserver:self selector:@selector(locking) name:UIApplicationProtectedDataWillBecomeUnavailable object:nil]; [c addObserver:self selector:@selector(quitting) name:UIApplicationWillTerminateNotification object:nil];

    BOOL old = SMQuitOldDisplay();
    _rx = [[LDStreamReceiver alloc] initWithDisplayLayer:(AVSampleBufferDisplayLayer *)_video.layer]; _rx.delegate = self;
    CGSize n = [UIScreen mainScreen].nativeBounds.size; [_rx setPanelPixelsWide:MAX(n.width, n.height) high:MIN(n.width, n.height) scale:[UIScreen mainScreen].scale];
    LDStreamReceiver *rx = _rx; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)((old ? 0.5 : 0) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (!self->_left) [rx start]; });
}
- (void)leave { [self close]; [super leave]; }
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; if (self.isBeingDismissed || !self.presentingViewController) [self close]; }
- (void)close {
    if (_left) return;
    _left = YES; _rx.delegate = nil; [[NSNotificationCenter defaultCenter] removeObserver:self]; [UIApplication sharedApplication].idleTimerDisabled = _awake;
    LDStreamReceiver *rx = _rx; dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ [rx shutDownWaitingUpTo:1.0]; });   // 跟 Mac 說再見，不卡畫面
}
- (void)back { [_rx resume]; }
- (void)away { [_rx pause]; }
- (void)locking { [_rx enterSleep]; }
- (void)quitting { [_rx shutDownWaitingUpTo:1.0]; }

// ---- 返回鍵 ----
- (void)showOut:(BOOL)hint {
    NSUInteger n = ++_shown;
    [UIView animateWithDuration:0.2 animations:^{ self->_out.alpha = 1; self->_hint.alpha = hint; }];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 4 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (n == self->_shown) [self hideOut]; });
}
- (void)hideOut { _shown++; [UIView animateWithDuration:0.3 animations:^{ self->_out.alpha = self->_hint.alpha = 0; }]; }

// ---- 觸控：一指是滑鼠，兩指捲動，四指叫出返回鍵 ----
- (CGRect)rect { return _size.width > 0 && _size.height > 0 ? AVMakeRectWithAspectRatioInsideRect(_size, _video.bounds) : _video.bounds; }
- (NSUInteger)down:(UIEvent *)e { NSUInteger n = 0; for (UITouch *t in [e touchesForView:_video]) if (t.phase != UITouchPhaseEnded && t.phase != UITouchPhaseCancelled) n++; return n; }
- (void)send:(UITouch *)t phase:(NSString *)p {
    CGRect r = [self rect]; CGPoint a = [t locationInView:_video];
    [_rx sendTouchPhase:p x:MIN(MAX((a.x - r.origin.x) / r.size.width, 0), 1) y:MIN(MAX((a.y - r.origin.y) / r.size.height, 0), 1)];
}
- (void)touchesBegan:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e {
    if (_video.hidden) return;
    NSUInteger n = [self down:e];
    if (n > 1) { if (_finger) [self send:_finger phase:@"cancelled"]; _finger = nil; _many = YES; if (n >= 4) [self showOut:NO]; }
    else if (!_finger && !_many) { _finger = t.anyObject; [self send:_finger phase:@"began"]; }
}
- (void)touchesMoved:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { if (_finger && [t containsObject:_finger]) [self send:_finger phase:@"moved"]; }
- (void)done:(NSSet<UITouch *> *)t event:(UIEvent *)e phase:(NSString *)p { if (_finger && [t containsObject:_finger]) { [self send:_finger phase:p]; _finger = nil; } if (![self down:e]) _many = NO; }
- (void)touchesEnded:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { [self done:t event:e phase:@"ended"]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { [self done:t event:e phase:@"cancelled"]; }
- (void)scroll:(UIPanGestureRecognizer *)g {
    if (g.state != UIGestureRecognizerStateChanged) return;
    CGPoint d = [g translationInView:_video]; [g setTranslation:CGPointZero inView:_video]; CGFloat k = _size.width > 0 ? _size.width / [self rect].size.width : 2;
    [_rx sendScrollDx:d.x * k dy:d.y * k];
}
- (void)toggleStats { _stats.hidden = !_stats.hidden; }

// ---- 連線狀態 ----
- (void)receiver:(LDStreamReceiver *)r statusDidChange:(NSString *)s {
    if (_stuck) return;
    NSString *t = @{ @"Waiting for your Mac": @"等 Mac 連線", @"Couldn't open port 9000": @"連線埠被佔用，返回再開一次", @"Listener failed, retrying": @"連線埠忙碌，重試中", @"Asleep: reconnects when unlocked": @"睡眠中，解鎖後再連" }[s];
    _status.text = t ?: [s hasPrefix:@"The Mac chose"] ? @"Mac 傳來的格式，這台 iPad 播不了" : s;
}
- (void)receiver:(LDStreamReceiver *)r connectedDidChange:(BOOL)on {
    if (on && _stuck) return;
    if (on && _video.hidden) [self showOut:YES];
    if (!on) { [self hideOut]; _cursor.hidden = YES; _stats.text = nil; _finger = nil; _many = NO; }
    _video.hidden = !on;
}
- (void)receiver:(LDStreamReceiver *)r updateRequired:(NSString *)m { _stuck = YES; _video.hidden = YES; [self hideOut]; _status.text = @"Mac 的 OpenDisplay 版本不合"; }
- (void)receiver:(LDStreamReceiver *)r videoSizeDidChange:(CGSize)s { _size = s; [self placeCursor]; }
- (void)receiver:(LDStreamReceiver *)r statsDidUpdate:(NSString *)s { _stats.text = [NSString stringWithFormat:@" %@", s]; }
- (void)receiver:(LDStreamReceiver *)r cursorMovedTo:(CGPoint)p visible:(BOOL)v { _cursorAt = p; _cursorOn = v; _cursor.hidden = !v || !_cursor.contents; [self placeCursor]; }
- (void)receiver:(LDStreamReceiver *)r cursorImage:(UIImage *)i anchor:(CGPoint)a size:(CGSize)s { _cursor.contents = (__bridge id)i.CGImage; _cursor.anchorPoint = a; _cursorSize = s; _cursor.hidden = !_cursorOn; [self placeCursor]; }
- (void)placeCursor {
    CGRect r = [self rect]; if (_cursorSize.width <= 0) return;
    _cursor.bounds = CGRectMake(0, 0, _cursorSize.width * r.size.width, _cursorSize.height * r.size.height); _cursor.position = CGPointMake(r.origin.x + _cursorAt.x * r.size.width, r.origin.y + _cursorAt.y * r.size.height);
}
@end
