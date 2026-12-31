// 控制中心（由 miniDuo.m 引入，排在 SoloLibrary.h 後面）
// 版面照 iPhone Duo 展開時的樣子：只佔右半邊，左頁照常；控制項是玻璃，浮在模糊的主畫面上
#define SEL_(x) NSSelectorFromString(@x)

// ---- 系統開關：都實測過切得動（iPad mini 2，iOS 12.5.8，Chimera 越獄） ----
static void SMFramework(NSString *n) { dlopen([NSString stringWithFormat:@"/System/Library/PrivateFrameworks/%@.framework/%@", n, n].UTF8String, RTLD_NOW); }
static void SMSysLoad(void) {   // 藍牙要先叫起來，過一下才讀得到狀態
    static dispatch_once_t o; dispatch_once(&o, ^{ for (NSString *n in @[@"AppSupport", @"BluetoothManager", @"MobileWiFi", @"DoNotDisturb", @"Celestial"]) SMFramework(n); });
}
static BOOL SMAsk(id o, SEL s) { return [o respondsToSelector:s] && ((BOOL (*)(id, SEL))objc_msgSend)(o, s); }
static void SMSet(id o, SEL s, BOOL v) { if ([o respondsToSelector:s]) ((void (*)(id, SEL, BOOL))objc_msgSend)(o, s, v); }
static id SMGet(id o, SEL s) { return [o respondsToSelector:s] ? ((id (*)(id, SEL))objc_msgSend)(o, s) : nil; }
static BOOL SMAirplane(void) { return SMAsk([[NSClassFromString(@"RadiosPreferences") alloc] init], SEL_("airplaneMode")); }
static void SMSetAirplane(BOOL v) { id r = [[NSClassFromString(@"RadiosPreferences") alloc] init]; SMSet(r, SEL_("setAirplaneMode:"), v); if ([r respondsToSelector:SEL_("synchronize")]) ((void (*)(id, SEL))objc_msgSend)(r, SEL_("synchronize")); }
static id SMBT(void) { return SMGet(NSClassFromString(@"BluetoothManager"), SEL_("sharedInstance")); }
static BOOL SMBluetooth(void) { return SMAsk(SMBT(), SEL_("powered")); }
static void SMSetBluetooth(BOOL v) { SMSet(SMBT(), SEL_("setPowered:"), v); SMSet(SMBT(), SEL_("setEnabled:"), v); }
static NSString *SMBTName(void) { id a = SMGet(SMBT(), SEL_("connectedDevices")); if (![a isKindOfClass:[NSArray class]] || ![a count]) return nil; id n = SMGet([a firstObject], SEL_("name")); return [n isKindOfClass:[NSString class]] ? n : nil; }
static void *SMWifiClient(void) { static void *m; if (!m) { void *(*f)(CFAllocatorRef, int) = dlsym(RTLD_DEFAULT, "WiFiManagerClientCreate"); if (f) m = f(NULL, 0); } return m; }
static BOOL SMWifi(NSString **name) {
    void *m = SMWifiClient(); CFArrayRef (*cd)(void *) = dlsym(RTLD_DEFAULT, "WiFiManagerClientCopyDevices"); int (*pw)(void *) = dlsym(RTLD_DEFAULT, "WiFiDeviceClientGetPower"); if (!m || !cd || !pw) return NO;
    CFArrayRef a = cd(m); if (!a) return NO; BOOL on = NO;
    if (CFArrayGetCount(a)) {
        void *d = (void *)CFArrayGetValueAtIndex(a, 0); on = pw(d) != 0;
        CFTypeRef (*cn)(void *) = dlsym(RTLD_DEFAULT, "WiFiDeviceClientCopyCurrentNetwork"); CFStringRef (*ss)(CFTypeRef) = dlsym(RTLD_DEFAULT, "WiFiNetworkGetSSID");
        CFTypeRef n = on && name && cn && ss ? cn(d) : NULL; if (n) { CFStringRef s = ss(n); if (s) *name = [(__bridge NSString *)s copy]; CFRelease(n); }
    }
    CFRelease(a); return on;
}
static void SMSetWifi(BOOL v) { void (*sp)(void *, CFStringRef, CFTypeRef) = dlsym(RTLD_DEFAULT, "WiFiManagerClientSetProperty"); if (SMWifiClient() && sp) sp(SMWifiClient(), CFSTR("AllowEnable"), v ? kCFBooleanTrue : kCFBooleanFalse); }
// 勿擾：用系統控制中心同一個身分，兩邊開關才會一致
static id SMDNDService(NSString *cls) { Class c = NSClassFromString(cls); SEL s = SEL_("serviceForClientIdentifier:"); return [c respondsToSelector:s] ? ((id (*)(id, SEL, id))objc_msgSend)(c, s, @"com.apple.donotdisturb.control-center.module") : nil; }
static BOOL SMDND(void) {
    id s = SMDNDService(@"DNDStateService"); SEL q = SEL_("queryCurrentStateWithError:"); if (![s respondsToSelector:q]) return NO;
    return SMAsk(((id (*)(id, SEL, NSError **))objc_msgSend)(s, q, NULL), SEL_("isActive"));
}
static void SMSetDND(BOOL v) {
    id s = SMDNDService(@"DNDModeAssertionService"), d = [NSClassFromString(@"DNDModeAssertionDetails") alloc];
    SEL off = SEL_("invalidateActiveModeAssertionWithError:"), on = SEL_("takeModeAssertionWithDetails:error:"), mk = SEL_("initWithIdentifier:modeIdentifier:lifetime:userRequested:syncSuppressionOptions:");
    if (!v) { if ([s respondsToSelector:off]) ((BOOL (*)(id, SEL, NSError **))objc_msgSend)(s, off, NULL); return; }
    if (![d respondsToSelector:mk] || ![s respondsToSelector:on]) return;
    d = ((id (*)(id, SEL, id, id, id, BOOL, NSUInteger))objc_msgSend)(d, mk, @"com.apple.donotdisturb.control-center.module", @"com.apple.donotdisturb.mode.default", nil, YES, 0);
    if (d) ((id (*)(id, SEL, id, NSError **))objc_msgSend)(s, on, d, NULL);
}
static id SMAudio(void) { return SMGet(NSClassFromString(@"AVSystemController"), SEL_("sharedAVSystemController")); }
static CGFloat SMVolume(void) { float v = 0; id a = SMAudio(); SEL s = SEL_("getVolume:forCategory:"); if ([a respondsToSelector:s]) ((BOOL (*)(id, SEL, float *, id))objc_msgSend)(a, s, &v, @"Audio/Video"); return v; }
static void SMSetVolume(CGFloat v) { id a = SMAudio(); SEL s = SEL_("setVolumeTo:forCategory:"); if ([a respondsToSelector:s]) ((BOOL (*)(id, SEL, float, id))objc_msgSend)(a, s, (float)v, @"Audio/Video"); }

// ---- 滑桿：直的是亮度、音量；橫的是家裡音量 ----
@interface SMLevel : UIControl
@property (nonatomic, assign) CGFloat value;   // 0–1
@property (nonatomic, assign) BOOL flat;       // 橫的
- (instancetype)initWithFrame:(CGRect)f sound:(BOOL)v name:(NSString *)n;   // sound：喇叭，符號跟著音量變；不是就太陽
@end
@implementation SMLevel { UIView *_fill; UIImageView *_on, *_off; BOOL _sound; NSString *_sym; CGFloat _v0; CGPoint _p0; }
- (instancetype)initWithFrame:(CGRect)f sound:(BOOL)v name:(NSString *)n {
    if ((self = [super initWithFrame:f])) {
        self.clipsToBounds = YES; self.layer.cornerRadius = MIN(f.size.width, f.size.height) / 2; self.isAccessibilityElement = YES; self.accessibilityLabel = n; _sound = v;
        _off = [[UIImageView alloc] init]; [self addSubview:_off]; _fill = [[UIView alloc] init]; _fill.backgroundColor = WHITE(0.97); _fill.clipsToBounds = YES; _fill.userInteractionEnabled = NO; [self addSubview:_fill]; _on = [[UIImageView alloc] init]; [_fill addSubview:_on];
    }
    return self;
}
- (void)setValue:(CGFloat)v { _value = MAX(0, MIN(1, v)); self.accessibilityValue = [NSString stringWithFormat:@"%d%%", (int)lround(_value * 100)]; [self setNeedsLayout]; }
- (void)layoutSubviews {   // 白色蓋到的地方圖示是彩色，沒蓋到的是白色
    [super layoutSubviews]; CGFloat w = self.bounds.size.width, h = self.bounds.size.height, z = 44;
    NSString *n = !_sound ? @"sun.max.fill" : _value < 0.005 ? @"speaker.slash.fill" : _value < 0.34 ? @"speaker.wave.1.fill" : _value < 0.67 ? @"speaker.wave.2.fill" : @"speaker.wave.3.fill";
    if (![n isEqual:_sym]) { _sym = n; _off.image = SMSym(n, z, WHITE(0.92)); _on.image = SMSym(n, z, _sound ? RGB(24, 180, 230) : RGB(255, 196, 0)); }
    _fill.frame = _flat ? CGRectMake(0, 0, w * _value, h) : CGRectMake(0, h * (1 - _value), w, h * _value);
    CGRect f = _flat ? CGRectMake(h / 2 + 4 - z / 2, (h - z) / 2, z, z) : CGRectMake((w - z) / 2, h - 38 - z / 2, z, z); _off.frame = f; _on.frame = CGRectOffset(f, -_fill.frame.origin.x, -_fill.frame.origin.y);
}
- (BOOL)beginTrackingWithTouch:(UITouch *)t withEvent:(UIEvent *)e { _v0 = _value; _p0 = [t locationInView:self]; return YES; }   // 跟原廠一樣：從現在的位置推，不會跳
- (BOOL)continueTrackingWithTouch:(UITouch *)t withEvent:(UIEvent *)e {
    CGPoint p = [t locationInView:self]; self.value = _v0 + (_flat ? (p.x - _p0.x) / self.bounds.size.width : (_p0.y - p.y) / self.bounds.size.height);
    [self sendActionsForControlEvents:UIControlEventValueChanged]; return YES;
}
@end

// ---- 右緣上面的電池環 ----
@interface SMBattRing : UIView
@end
@implementation SMBattRing
- (void)drawRect:(CGRect)r {
    CGFloat lv = MAX(0, [UIDevice currentDevice].batteryLevel); CGPoint c = CGPointMake(r.size.width / 2, r.size.height / 2); CGFloat a = M_PI * 0.75, s = M_PI * 1.5;
    BOOL ch = [UIDevice currentDevice].batteryState == UIDeviceBatteryStateCharging || [UIDevice currentDevice].batteryState == UIDeviceBatteryStateFull;
    for (int i = 0; i < 2; i++) { UIBezierPath *p = [UIBezierPath bezierPathWithArcCenter:c radius:19 startAngle:a endAngle:a + s * (i ? MAX(0.02, lv) : 1) clockwise:YES]; p.lineWidth = 3.4; p.lineCapStyle = kCGLineCapRound; [(i ? ch ? RGB(48, 209, 88) : lv <= 0.2 ? RGB(255, 69, 58) : [UIColor whiteColor] : WHITE(0.30)) setStroke]; [p stroke]; }
    SMDrawGlyph(SMGlyphBattery, CGRectMake(c.x - 10, c.y - 10, 20, 20), [UIColor whiteColor]);
}
@end

// ---- 掃碼 ----
@interface SMScanVC : UIViewController <AVCaptureMetadataOutputObjectsDelegate>
@end
@implementation SMScanVC { AVCaptureSession *_s; AVCaptureVideoPreviewLayer *_l; NSString *_got; SMRoundBtn *_go; UILabel *_tip; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (void)viewDidLoad {
    [super viewDidLoad]; self.view.backgroundColor = [UIColor blackColor]; CGSize z = CGSizeMake(1024, 768);
    UIView *box = [[UIView alloc] initWithFrame:CGRectMake(z.width / 2 - 150, z.height / 2 - 150, 300, 300)]; box.layer.borderWidth = 4; box.layer.borderColor = WHITE(0.9).CGColor; SMRound(box.layer, 36); [self.view addSubview:box];
    _tip = SMLabel(17, UIFontWeightSemibold, 1); _tip.text = @"把 QR Code 放進框裡"; _tip.textAlignment = NSTextAlignmentCenter; _tip.numberOfLines = 2; _tip.frame = CGRectMake(162, 560, 700, 50); [self.view addSubview:_tip];
    SMRoundBtn *x = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"返回主畫面" target:self action:@selector(leave)]; x.idle = WHITE(0.24); x.frame = CGRectMake(kRailX - 27, 136, 54, 54); [self.view addSubview:x];
    _go = [SMRoundBtn glyph:SMGlyphNone scale:0 name:@"打開" target:self action:@selector(open)]; _go.word = @"打開"; _go.idle = RGB(10, 132, 255); _go.frame = CGRectMake(442, 624, 140, 48); _go.hidden = YES; [self.view addSubview:_go];
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL ok) { dispatch_async(dispatch_get_main_queue(), ^{ if (ok) [self start]; else self->_tip.text = @"沒有相機權限，到「設定 › 隱私權 › 相機」打開"; }); }];
}
- (void)start {
    AVCaptureDevice *d = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo]; AVCaptureDeviceInput *i = d ? [AVCaptureDeviceInput deviceInputWithDevice:d error:nil] : nil; _s = [[AVCaptureSession alloc] init];
    if (!i || ![_s canAddInput:i]) { _tip.text = @"相機現在不能用"; return; }
    [_s addInput:i]; AVCaptureMetadataOutput *o = [[AVCaptureMetadataOutput alloc] init]; [_s addOutput:o]; [o setMetadataObjectsDelegate:self queue:dispatch_get_main_queue()]; if ([o.availableMetadataObjectTypes containsObject:AVMetadataObjectTypeQRCode]) o.metadataObjectTypes = @[AVMetadataObjectTypeQRCode];
    _l = [AVCaptureVideoPreviewLayer layerWithSession:_s]; _l.videoGravity = AVLayerVideoGravityResizeAspectFill; _l.frame = self.view.bounds; [self.view.layer insertSublayer:_l atIndex:0]; [self turn];
    AVCaptureSession *s = _s; dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ [s startRunning]; });
}
- (void)turn { _l.connection.videoOrientation = [UIApplication sharedApplication].statusBarOrientation == UIInterfaceOrientationLandscapeLeft ? AVCaptureVideoOrientationLandscapeLeft : AVCaptureVideoOrientationLandscapeRight; }
- (void)viewDidLayoutSubviews { [super viewDidLayoutSubviews]; _l.frame = self.view.bounds; [self turn]; }
- (void)captureOutput:(AVCaptureOutput *)o didOutputMetadataObjects:(NSArray<AVMetadataObject *> *)a fromConnection:(AVCaptureConnection *)c {
    AVMetadataMachineReadableCodeObject *m = [a.firstObject isKindOfClass:[AVMetadataMachineReadableCodeObject class]] ? (AVMetadataMachineReadableCodeObject *)a.firstObject : nil; NSString *t = m.stringValue; if (!t.length || [t isEqual:_got]) return;
    _got = t; _tip.text = t; BOOL web = [t.lowercaseString hasPrefix:@"http://"] || [t.lowercaseString hasPrefix:@"https://"]; _go.word = web ? @"打開" : @"拷貝"; _go.accessibilityLabel = _go.word; _go.hidden = NO;   // 先給他看內容，按了才開
}
- (void)open {
    if ([_go.word isEqual:@"拷貝"]) { [UIPasteboard generalPasteboard].string = _got; _tip.text = @"已拷貝"; return; }
    NSURL *u = [NSURL URLWithString:_got]; if (u) [[UIApplication sharedApplication] openURL:u options:@{} completionHandler:nil]; [self leave];
}
- (void)leave { AVCaptureSession *s = _s; dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ [s stopRunning]; }); [self dismissViewControllerAnimated:YES completion:nil]; }
@end

// ---- 控制中心 ----
@interface SMControl : UIView <UIGestureRecognizerDelegate>
@property (nonatomic, readonly) BOOL open;
@property (nonatomic, copy) void (^act)(NSString *);        // prev／play／next／lamp／scan／clock／camera／power／awake
@property (nonatomic, copy) void (^home)(NSInteger);        // 家裡音量，放手才送
@property (nonatomic, copy) void (^say)(NSString *);
@property (nonatomic, copy) void (^sync)(void);             // 打開時、每秒，請主畫面更新下面這些
@property (nonatomic, assign) BOOL linked;
@property (nonatomic, assign) NSInteger homeVol;
@property (nonatomic, copy) NSString *why;                     // 沒連上時的說明
- (void)song:(NSString *)t artist:(NSString *)a source:(NSString *)s cover:(UIImage *)i playing:(BOOL)p;
- (void)begin:(UIView *)root hide:(NSArray<UIView *> *)hide wall:(UIImage *)wall;   // 拍下主畫面做底，準備打開；hide 是要換掉的時間和狀態環
- (void)to:(CGFloat)p;                                         // 0 關、1 開，跟著手指
- (void)finish:(BOOL)open;
- (void)look;
- (void)page:(NSInteger)i;
- (void)warm;
@end
@implementation SMControl {
    UIImageView *_back; UIView *_body, *_rail; NSArray<UIView *> *_pages; NSMutableArray<SMGlass *> *_glass; NSArray<SMRoundBtn *> *_tab; NSInteger _at; CGFloat _p, _mute; NSTimer *_timer;
    SMRoundBtn *_air, *_wifi, *_bt, *_awake, *_quiet, *_focus, *_play, *_play2; SMLevel *_bright, *_vol, *_home2; UIImageView *_cover, *_cover2; UILabel *_song, *_artist, *_song2, *_artist2, *_src2, *_pct, *_net; SMBattRing *_batt; NSArray<UIView *> *_hide;
    NSArray<SMRoundBtn *> *_rowBtn; NSArray<UILabel *> *_rowState; NSMutableSet<NSString *> *_wait; UIImageView *_moon; UILabel *_fname, *_fstate; NSInteger _lit;
}
static const CGFloat kCX = 552, kCY = 92, kCell = 76, kGap = 14, kStep = 90;   // 4 欄的起點、格子、間距
static CGRect SMSlot(int c, int r, int w, int h) { return CGRectMake(kCX + c * kStep, kCY + r * kStep, w * kStep - kGap, h * kStep - kGap); }
- (SMGlass *)glass:(CGRect)f radius:(CGFloat)r on:(UIView *)v { SMGlass *g = [[SMGlass alloc] initWithRadius:r tint:WHITE(0.10)]; g.lit = YES; g.plain = r >= 38; g.frame = f; [v addSubview:g]; [_glass addObject:g]; return g; }
- (SMRoundBtn *)btn:(SMGlyph)g name:(NSString *)n act:(SEL)a frame:(CGRect)f on:(UIView *)v color:(UIColor *)c { SMRoundBtn *b = [SMRoundBtn glyph:g scale:0.57 name:n target:self action:a]; b.idle = [UIColor clearColor];
    b.sym = @{ @(SMGlyphAir): @"airplane", @(SMGlyphWifi): @"wifi", @(SMGlyphBT): @"bluetooth", @(SMGlyphPrev): @"backward.fill", @(SMGlyphPlay): @"play.fill", @(SMGlyphNext): @"forward.fill", @(SMGlyphAwake): @"eye.fill", @(SMGlyphMute): @"bell.fill", @(SMGlyphLamp): @"lamp.desk.fill", @(SMGlyphQR): @"qrcode.viewfinder", @(SMGlyphTimer): @"clock", @(SMGlyphCamera): @"camera.fill", @(SMGlyphPanel): @"display", @(SMGlyphHeart): @"heart.fill", @(SMGlyphNote): @"music.note", @(SMGlyphSignal): @"antenna.radiowaves.left.and.right" }[@(g)]; b.onColor = c; b.frame = f; [v addSubview:b]; return b; }
- (SMRoundBtn *)round:(SMGlyph)g name:(NSString *)n act:(SEL)a col:(int)c row:(int)r on:(UIView *)v color:(UIColor *)k { SMGlass *q = [self glass:SMSlot(c, r, 1, 1) radius:38 on:v]; return [self btn:g name:n act:a frame:q.bounds on:q color:k]; }
- (UILabel *)text:(CGFloat)z weight:(UIFontWeight)w alpha:(CGFloat)a frame:(CGRect)f on:(UIView *)v { UILabel *l = SMLabel(z, w, a); l.frame = f; [v addSubview:l]; return l; }
- (AVRoutePickerView *)route:(CGRect)f on:(UIView *)v { AVRoutePickerView *a = [[AVRoutePickerView alloc] initWithFrame:f]; a.tintColor = [UIColor whiteColor]; a.activeTintColor = RGB(100, 210, 255); a.accessibilityLabel = @"AirPlay，選 iPad 的播放喇叭"; [v addSubview:a]; return a; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        SMSysLoad(); _glass = [NSMutableArray array]; self.hidden = YES; UIColor *blue = RGB(10, 132, 255);
        _back = [[UIImageView alloc] initWithFrame:self.bounds]; [self addSubview:_back];
        _body = [[UIView alloc] initWithFrame:self.bounds]; _body.layer.anchorPoint = CGPointMake(0.9, 0.05); _body.frame = self.bounds; [self addSubview:_body];
        _rail = [[UIView alloc] initWithFrame:self.bounds]; [self addSubview:_rail];
        UIView *a = [[UIView alloc] initWithFrame:self.bounds], *b = [[UIView alloc] initWithFrame:self.bounds], *c = [[UIView alloc] initWithFrame:self.bounds]; _pages = @[a, b, c]; for (UIView *v in _pages) [_body addSubview:v];
        SMRoundBtn *pw = [SMRoundBtn glyph:SMGlyphPower scale:0.56 name:@"電源選單" target:self action:@selector(power)]; pw.sym = @"power"; pw.scale = 0.72; pw.idle = WHITE(0.24); pw.frame = CGRectMake(860, 38, 36, 36); [_body addSubview:pw];

        // 第一頁
        SMGlass *n = [self glass:SMSlot(0, 0, 2, 2) radius:34 on:a];
        _air = [self btn:SMGlyphAir name:@"飛航模式" act:@selector(air) frame:CGRectMake(14, 14, 64, 64) on:n color:RGB(255, 149, 0)]; _air.idle = WHITE(0.22);
        UIView *ap = [[UIView alloc] initWithFrame:CGRectMake(88, 14, 64, 64)]; ap.backgroundColor = WHITE(0.22); ap.layer.cornerRadius = 32; [n addSubview:ap]; [self route:CGRectMake(12, 12, 40, 40) on:ap];
        _wifi = [self btn:SMGlyphWifi name:@"Wi-Fi" act:@selector(net) frame:CGRectMake(14, 88, 64, 64) on:n color:blue]; _wifi.idle = WHITE(0.22);
        _bt = [self btn:SMGlyphBT name:@"藍牙" act:@selector(tooth) frame:CGRectMake(88, 88, 64, 64) on:n color:blue]; _bt.idle = WHITE(0.22);
        SMGlass *m = [self glass:SMSlot(2, 0, 2, 2) radius:34 on:a];
        _cover = [[UIImageView alloc] initWithFrame:CGRectMake(16, 16, 46, 46)]; _cover.contentMode = UIViewContentModeScaleAspectFill; _cover.clipsToBounds = YES; SMRound(_cover.layer, 9); [m addSubview:_cover]; UIView *mr = [[UIView alloc] initWithFrame:CGRectMake(114, 14, 38, 38)]; mr.backgroundColor = WHITE(0.16); mr.layer.cornerRadius = 19; [m addSubview:mr]; [self route:CGRectMake(5, 5, 28, 28) on:mr];
        _song = [self text:15 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(16, 68, 136, 19) on:m]; _artist = [self text:13 weight:UIFontWeightMedium alpha:0.7 frame:CGRectMake(16, 87, 136, 17) on:m];
        [self btn:SMGlyphPrev name:@"上一首" act:@selector(prev) frame:CGRectMake(10, 110, 46, 46) on:m color:nil].scale = 0.72; _play = [self btn:SMGlyphPlay name:@"播放／暫停" act:@selector(play) frame:CGRectMake(57, 107, 52, 52) on:m color:nil]; _play.scale = 0.85; [self btn:SMGlyphNext name:@"下一首" act:@selector(next) frame:CGRectMake(110, 110, 46, 46) on:m color:nil].scale = 0.72;
        _awake = [self round:SMGlyphAwake name:@"螢幕常亮" act:@selector(awake) col:0 row:2 on:a color:WHITE(0.97)]; _awake.onInk = RGB(255, 149, 0);
        _quiet = [self round:SMGlyphMute name:@"iPad 靜音" act:@selector(quiet) col:1 row:2 on:a color:WHITE(0.97)]; _quiet.onInk = RGB(255, 59, 48);
        SMGlass *g1 = [self glass:SMSlot(2, 2, 1, 2) radius:38 on:a], *g2 = [self glass:SMSlot(3, 2, 1, 2) radius:38 on:a];
        _bright = [[SMLevel alloc] initWithFrame:g1.bounds sound:NO name:@"iPad 亮度"]; [_bright addTarget:self action:@selector(brighten) forControlEvents:UIControlEventValueChanged]; [g1 addSubview:_bright];
        _vol = [[SMLevel alloc] initWithFrame:g2.bounds sound:YES name:@"iPad 音量"]; [_vol addTarget:self action:@selector(louder) forControlEvents:UIControlEventValueChanged]; [g2 addSubview:_vol];
        SMGlass *fo = [self glass:SMSlot(0, 3, 2, 1) radius:38 on:a]; _focus = [self btn:SMGlyphNone name:@"勿擾模式" act:@selector(focus) frame:fo.bounds on:fo color:[UIColor clearColor]];
        _moon = [[UIImageView alloc] initWithFrame:CGRectMake(12, 12, 52, 52)]; _moon.layer.cornerRadius = 26; _moon.contentMode = UIViewContentModeCenter; [_focus addSubview:_moon]; _fname = [self text:15 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(74, 0, 86, 76) on:_focus]; _fname.text = @"勿擾模式"; _fstate = [self text:13 weight:UIFontWeightMedium alpha:0.75 frame:CGRectMake(74, 39, 86, 17) on:_focus]; _fstate.text = @"開啟"; [self moon];
        [self round:SMGlyphLamp name:@"檯燈" act:@selector(lamp) col:0 row:4 on:a color:nil]; [self round:SMGlyphQR name:@"掃描 QR Code" act:@selector(scan) col:1 row:4 on:a color:nil];
        [self round:SMGlyphTimer name:@"時鐘" act:@selector(clock) col:2 row:4 on:a color:nil]; [self round:SMGlyphCamera name:@"相機" act:@selector(camera) col:3 row:4 on:a color:nil];

        // 第二頁：正在播放
        SMGlass *w = [self glass:SMSlot(0, 0, 4, 4) radius:34 on:b];
        _cover2 = [[UIImageView alloc] initWithFrame:CGRectMake(22, 22, 104, 104)]; _cover2.contentMode = UIViewContentModeScaleAspectFill; _cover2.clipsToBounds = YES; SMRound(_cover2.layer, 16); [w addSubview:_cover2]; [self route:CGRectMake(290, 18, 40, 40) on:w];
        _src2 = [self text:12 weight:UIFontWeightBold alpha:0.65 frame:CGRectMake(142, 32, 144, 16) on:w]; _song2 = [self text:20 weight:UIFontWeightBold alpha:1 frame:CGRectMake(142, 54, 186, 26) on:w]; _artist2 = [self text:16 weight:UIFontWeightMedium alpha:0.7 frame:CGRectMake(142, 82, 186, 21) on:w];
        [self btn:SMGlyphPrev name:@"上一首" act:@selector(prev) frame:CGRectMake(46, 158, 72, 72) on:w color:nil]; _play2 = [self btn:SMGlyphPlay name:@"播放／暫停" act:@selector(play) frame:CGRectMake(133, 154, 80, 80) on:w color:nil]; [self btn:SMGlyphNext name:@"下一首" act:@selector(next) frame:CGRectMake(228, 158, 72, 72) on:w color:nil];
        _home2 = [[SMLevel alloc] initWithFrame:CGRectMake(22, 268, 302, 54) sound:YES name:@"家裡音量"]; _home2.flat = YES; _home2.backgroundColor = WHITE(0.16);
        [_home2 addTarget:self action:@selector(homeDrag) forControlEvents:UIControlEventValueChanged]; [_home2 addTarget:self action:@selector(homeSend) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside]; [w addSubview:_home2];
        UILabel *hl = [self text:12 weight:UIFontWeightMedium alpha:0.7 frame:CGRectMake(24, 248, 200, 16) on:w]; hl.text = @"家裡音量";

        // 第三頁：連線
        NSArray *rows = @[@[@(SMGlyphAir), @"飛航模式", @"air", RGB(255, 159, 10)], @[@(SMGlyphWifi), @"Wi-Fi", @"net", blue], @[@(SMGlyphBT), @"藍牙", @"tooth", blue], @[@(SMGlyphPanel), @"桌上面板", @"", RGB(48, 209, 88)]]; NSMutableArray *rb = [NSMutableArray array], *rs = [NSMutableArray array];
        for (int i = 0; i < 4; i++) {
            SMGlass *g = [self glass:SMSlot(0, i, 4, 1) radius:38 on:c]; BOOL tap = [rows[i][2] length] > 0; SMRoundBtn *k = [self btn:[rows[i][0] integerValue] name:rows[i][1] act:tap ? NSSelectorFromString(rows[i][2]) : @selector(noop) frame:CGRectMake(10, 10, 56, 56) on:g color:rows[i][3]]; k.idle = WHITE(0.22); k.userInteractionEnabled = tap; [rb addObject:k];
            [self text:17 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(82, 17, 240, 22) on:g].text = rows[i][1]; [rs addObject:[self text:14 weight:UIFontWeightMedium alpha:0.7 frame:CGRectMake(82, 40, 240, 19) on:g]];
        }
        _rowBtn = rb; _rowState = rs;

        // 右緣
        _batt = [[SMBattRing alloc] initWithFrame:CGRectMake(kRailX - 24, 34, 48, 48)]; _batt.backgroundColor = [UIColor clearColor]; [_rail addSubview:_batt];
        _pct = [self text:14 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(kRailX - 40, 80, 80, 18) on:_rail]; _pct.textAlignment = NSTextAlignmentCenter;
        UIImageView *wf = [[UIImageView alloc] initWithImage:SMSym(@"wifi", 34, [UIColor whiteColor])]; wf.center = CGPointMake(kRailX, 126); [_rail addSubview:wf];
        _net = [self text:12 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(kRailX - 42, 140, 84, 17) on:_rail]; _net.textAlignment = NSTextAlignmentCenter;
        NSMutableArray *tb = [NSMutableArray array]; NSArray *tn = @[@"常用", @"正在播放", @"連線"]; const SMGlyph tg[] = {SMGlyphHeart, SMGlyphNote, SMGlyphSignal};
        for (int i = 0; i < 3; i++) { SMRoundBtn *t = [self btn:tg[i] name:tn[i] act:@selector(tab:) frame:CGRectMake(kRailX - 23, 588 + i * 56, 46, 46) on:_rail color:WHITE(0.30)]; t.tag = i; t.onInk = [UIColor whiteColor]; t.scale = 0.66; [tb addObject:t]; } _tab = tb;

        UITapGestureRecognizer *tp = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(shut)]; tp.delegate = self; [self addGestureRecognizer:tp];
        UIPanGestureRecognizer *pn = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(up:)]; pn.delegate = self; [self addGestureRecognizer:pn]; [self page:0];
    }
    return self;
}
#ifdef SM_SHOT
- (void)fake { _focus.on = NO; [self moon]; _quiet.on = NO; _quiet.sym = @"bell.fill"; _vol.value = 0.55; _bright.value = 0.7; _air.on = YES; _awake.on = NO; [self layoutIfNeeded]; }   // 只改畫面，不動系統
#endif
- (void)noop {}
- (void)moon {   // 開：白圓紫月，兩行字；關：玻璃圓白月，一行字
    BOOL o = _focus.on; if (_lit == o + 1) return; _lit = o + 1;
    _moon.backgroundColor = o ? WHITE(0.97) : WHITE(0.22); _moon.image = SMSym(@"moon.fill", 38, o ? RGB(94, 92, 230) : [UIColor whiteColor]); _fstate.hidden = !o; _fname.frame = o ? CGRectMake(74, 20, 86, 19) : CGRectMake(74, 0, 86, 76); _focus.accessibilityValue = o ? @"開啟" : @"關閉";
}
- (void)tab:(UIView *)v { [self page:v.tag]; }
- (void)page:(NSInteger)i { _at = i; for (int k = 0; k < 3; k++) { _tab[k].on = k == i; _tab[k].alpha = 1; _pages[k].userInteractionEnabled = k == i; } [UIView animateWithDuration:0.22 animations:^{ for (int k = 0; k < 3; k++) { self->_pages[k].alpha = k == i; self->_pages[k].transform = CGAffineTransformMakeTranslation(0, k == i ? 0 : k > i ? 40 : -40); } }]; }

// ---- 開關 ----
static UIImage *SMVivid(UIImage *src, CGFloat r) {   // 模糊、加飽和、把亮部壓下來：顏色透得出來，白色小工具上的白字也看得清楚
    static CIContext *cx; if (!cx) cx = [CIContext contextWithOptions:@{ kCIContextWorkingColorSpace: [NSNull null], kCIContextUseSoftwareRenderer: @YES }]; CIImage *in = [CIImage imageWithCGImage:src.CGImage]; if (!in) return src;
    CIImage *o = [[[in imageByClampingToExtent] imageByApplyingFilter:@"CIGaussianBlur" withInputParameters:@{ kCIInputRadiusKey: @(r) }] imageByApplyingFilter:@"CIColorControls" withInputParameters:@{ kCIInputSaturationKey: @1.3 }];
    CIVector *k = [CIVector vectorWithX:0.02 Y:1 Z:-0.45 W:0]; o = [o imageByApplyingFilter:@"CIColorPolynomial" withInputParameters:@{ @"inputRedCoefficients": k, @"inputGreenCoefficients": k, @"inputBlueCoefficients": k }];   // 暗部不動，白色壓到 57%
    CGImageRef cg = [cx createCGImage:o fromRect:in.extent]; if (!cg) return src; UIImage *u = [UIImage imageWithCGImage:cg]; CGImageRelease(cg); return u;
}
- (void)warm { UIGraphicsBeginImageContextWithOptions(CGSizeMake(64, 48), YES, 1); UIImage *i = UIGraphicsGetImageFromCurrentImageContext(); UIGraphicsEndImageContext(); (void)SMVivid(i, 4); [self look]; }   // 第一次用會慢，先跑一遍
- (void)begin:(UIView *)root hide:(NSArray<UIView *> *)hide wall:(UIImage *)wall {
    if (_open || !self.hidden) return;
    _hide = hide; CGSize z = CGSizeMake(256, 192); CGRect all = CGRectMake(0, 0, z.width, z.height);
    UIGraphicsBeginImageContextWithOptions(z, YES, 1); CGContextRef x = UIGraphicsGetCurrentContext(); [root drawViewHierarchyInRect:all afterScreenUpdates:NO];
    CGContextSaveGState(x); CGContextClipToRect(x, CGRectMake(228, 0, 28, 31)); [wall drawInRect:all]; CGContextRestoreGState(x);   // 時間和狀態環不要變成一團糊在後面
    UIImage *s = UIGraphicsGetImageFromCurrentImageContext(); UIGraphicsEndImageContext();
    UIImage *soft = SMVivid(s, 2.7), *more = SMVivid(s, 1.6);   // 玻璃裡比外面清楚一點，看得到底下的顏色
    UIGraphicsBeginImageContextWithOptions(z, NO, 1); x = UIGraphicsGetCurrentContext(); [soft drawInRect:all];
    CGContextSetBlendMode(x, kCGBlendModeDestinationIn); CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB(); const CGFloat k[] = {0, 0, 0, 0, 0, 0, 0, 1}, at[] = {0, 1}; CGGradientRef g = CGGradientCreateWithColorComponents(cs, k, at, 2);
    CGContextDrawLinearGradient(x, g, CGPointMake(108, 0), CGPointMake(124, 0), kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation); CGGradientRelease(g); CGColorSpaceRelease(cs); _back.image = UIGraphicsGetImageFromCurrentImageContext(); UIGraphicsEndImageContext();   // 左頁不變，在兩頁中間的空隙轉成模糊，不切到小工具
    _body.transform = CGAffineTransformIdentity; for (SMGlass *q in _glass) [q setWallpaper:more rect:q.frame of:self.bounds.size];
    self.hidden = NO; [self page:0]; [self look]; [self to:0];
}
- (void)to:(CGFloat)p {
    _p = MAX(0, MIN(1, p)); self.backgroundColor = [UIColor colorWithWhite:0 alpha:0.06 * _p]; for (UIView *v in _hide) v.alpha = 1 - _p; _back.alpha = _p; _rail.alpha = _p; _body.alpha = MIN(1, _p * 1.4);
    CGFloat s = 0.86 + 0.14 * _p + (p > 1 ? MIN(0.03, (p - 1) * 0.05) : 0); _body.transform = CGAffineTransformScale(CGAffineTransformMakeTranslation(0, -60 * (1 - _p)), s, s);
}
- (void)finish:(BOOL)on {
    if (self.hidden) return;
    _open = on; self.userInteractionEnabled = on; [_timer invalidate]; _timer = on ? [NSTimer scheduledTimerWithTimeInterval:1 target:self selector:@selector(look) userInfo:nil repeats:YES] : nil;
    [UIView animateWithDuration:on ? 0.42 : 0.26 delay:0 usingSpringWithDamping:on ? 0.82 : 1 initialSpringVelocity:0 options:UIViewAnimationOptionAllowUserInteraction | UIViewAnimationOptionBeginFromCurrentState animations:^{ [self to:on]; } completion:^(BOOL f) { if (!self->_open && !on) { self.hidden = YES; self->_back.image = nil; } }];
}
- (void)shut { [self finish:NO]; }
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)t { return [g isKindOfClass:[UITapGestureRecognizer class]] ? t.view == self || t.view == _back || t.view == _body || t.view == _rail || [_pages containsObject:t.view] : ![t.view isKindOfClass:[SMLevel class]]; }
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g { if (![g isKindOfClass:[UIPanGestureRecognizer class]]) return YES; CGPoint v = [(UIPanGestureRecognizer *)g velocityInView:self]; return v.y < 0 && fabs(v.y) > fabs(v.x); }
- (void)up:(UIPanGestureRecognizer *)g {
    CGFloat d = 1 + [g translationInView:self].y / 320;
    if (g.state == UIGestureRecognizerStateChanged) [self to:d]; else if (g.state == UIGestureRecognizerStateEnded) [self finish:!([g velocityInView:self].y < -300 || d < 0.6)]; else if (g.state == UIGestureRecognizerStateCancelled) [self finish:YES];
}

// ---- 狀態 ----
- (void)look {
    if (_sync) _sync();
    NSString *n = nil; BOOL w = SMWifi(&n), a = SMAirplane(), b = SMBluetooth(); float v = SMVolume();
    if (![self waiting:_air]) _air.on = _rowBtn[0].on = a; if (![self waiting:_wifi]) _wifi.on = _rowBtn[1].on = w; if (![self waiting:_bt]) _bt.on = _rowBtn[2].on = b; if (![self waiting:_focus]) { _focus.on = SMDND(); [self moon]; }
    _awake.on = [UIApplication sharedApplication].idleTimerDisabled; _quiet.on = v < 0.001; _quiet.sym = _quiet.on ? @"bell.slash.fill" : @"bell.fill"; if (!_vol.tracking) _vol.value = v; if (!_bright.tracking) _bright.value = [UIScreen mainScreen].brightness; if (!_home2.tracking) _home2.value = _homeVol / 100.0;
    _rowBtn[3].on = _linked; _rowState[0].text = a ? @"開啟" : @"關閉"; _rowState[1].text = !w ? @"關閉" : n ?: @"沒有連線"; _rowState[2].text = !b ? @"關閉" : SMBTName() ?: @"開啟，沒有連裝置"; _rowState[3].text = _linked ? @"已連上伺服器" : _why ?: @"連不到伺服器";
    _pct.text = [NSString stringWithFormat:@"%d", (int)lround(MAX(0, [UIDevice currentDevice].batteryLevel) * 100)]; _net.text = a && !w ? @"飛航" : !w ? @"已關閉" : n ?: @"未連線"; [_batt setNeedsDisplay];
}
- (void)song:(NSString *)t artist:(NSString *)a source:(NSString *)s cover:(UIImage *)i playing:(BOOL)p { _song.text = _song2.text = t; _artist.text = _artist2.text = a; _src2.text = s; if (_cover.image != i) _cover.image = _cover2.image = i; _play.sym = _play2.sym = p ? @"pause.fill" : @"play.fill"; }
- (BOOL)waiting:(SMRoundBtn *)b { return [_wait containsObject:b.accessibilityLabel ?: @""]; }   // 每個開關各等各的
- (void)flip:(SMRoundBtn *)b row:(NSInteger)r to:(BOOL)on say:(NSString *)s do:(dispatch_block_t)x {   // 先變色再等系統跟上
    b.on = on; if (b == _focus) [self moon]; if (r >= 0) _rowBtn[r].on = on; NSString *me = b.accessibilityLabel ?: @""; if (!_wait) _wait = [NSMutableSet set]; [_wait addObject:me]; x(); if (_say && s) _say(s); dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self->_wait removeObject:me]; if (self->_open) [self look]; });
}
- (void)air { if ([self waiting:_air]) return; BOOL o = !_air.on; [self flip:_air row:0 to:o say:o ? @"飛航模式：開，家裡的控制會斷線" : @"飛航模式：關" do:^{ SMSetAirplane(o); }]; }
- (void)net { if ([self waiting:_wifi]) return; BOOL o = !_wifi.on; [self flip:_wifi row:1 to:o say:o ? @"Wi-Fi：開" : @"Wi-Fi：關，家裡的控制會斷線" do:^{ SMSetWifi(o); }]; }
- (void)tooth { if ([self waiting:_bt]) return; BOOL o = !_bt.on; [self flip:_bt row:2 to:o say:o ? @"藍牙：開" : @"藍牙：關" do:^{ SMSetBluetooth(o); }]; }
- (void)focus { if ([self waiting:_focus]) return; BOOL o = !_focus.on; [self flip:_focus row:-1 to:o say:o ? @"勿擾模式：開" : @"勿擾模式：關" do:^{ SMSetDND(o); }]; }
- (void)quiet { CGFloat v = SMVolume(); if (v > 0.001) { _mute = v; SMSetVolume(0); } else SMSetVolume(_mute > 0 ? _mute : 0.4); [self look]; }
- (void)brighten { [UIScreen mainScreen].brightness = _bright.value; }
- (void)louder { SMSetVolume(_vol.value); _quiet.on = _vol.value < 0.001; _quiet.sym = _quiet.on ? @"bell.slash.fill" : @"bell.fill"; }
- (void)homeDrag { _homeVol = lround(_home2.value * 100); }
- (void)homeSend { _homeVol = lround(_home2.value * 100); if (_home) _home(_homeVol); }
- (void)awake { _act(@"awake"); [self look]; }
- (void)prev { _act(@"prev"); }
- (void)play { _act(@"play"); }
- (void)next { _act(@"next"); }
- (void)lamp { _act(@"lamp"); }
- (void)away:(NSString *)s { [self finish:NO]; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ self->_act(s); }); }
- (void)scan { [self away:@"scan"]; }
- (void)clock { [self away:@"clock"]; }
- (void)camera { [self away:@"camera"]; }
- (void)power { [self away:@"power"]; }
@end
