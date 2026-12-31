// 小工具：樣式照 iOS 原廠（電池圓環、天氣、行事曆、月曆、提醒事項、照片、時鐘）和「加入小工具」圖庫（由 miniDuo.m 引入）
enum { SMSizeIcon = 0, SMSizeS, SMSizeM, SMSizeL };
static CGSize SMTileSize(int z) { return z == SMSizeL ? CGSizeMake(378, 402) : z == SMSizeM ? CGSizeMake(378, 178) : z == SMSizeS ? CGSizeMake(178, 178) : CGSizeMake(68, 90); }
static EKEventStore *SMStore(void) { static EKEventStore *s; static dispatch_once_t o; dispatch_once(&o, ^{ s = [[EKEventStore alloc] init]; }); return s; }

static NSArray<NSDictionary *> *SMKinds(void) {   // 圖庫的順序；only 是整個畫面只有一個的
    return @[
        @{ @"k": @"batt",  @"n": @"電池",     @"z": @[@1, @2],     @"d": @"查看 iPad 的電量和充電狀態。", @"app": @"icon_charge" },
        @{ @"k": @"wx",    @"n": @"天氣",     @"z": @[@1, @2, @3], @"d": @"查看目前天氣和未來的預報。" },
        @{ @"k": @"cal",   @"n": @"行事曆",   @"z": @[@1, @2, @3], @"d": @"查看接下來的行程。", @"app": @"com.apple.mobilecal" },
        @{ @"k": @"month", @"n": @"月曆",     @"z": @[@1, @3],     @"d": @"查看這個月，大尺寸會畫出行程。", @"app": @"com.apple.mobilecal" },
        @{ @"k": @"todo",  @"n": @"提醒事項", @"z": @[@1, @2],     @"d": @"查看還沒做完的提醒事項。", @"app": @"com.apple.reminders" },
        @{ @"k": @"pic",   @"n": @"照片",     @"z": @[@1, @2, @3], @"d": @"顯示照片圖庫裡的照片。", @"app": @"com.apple.mobileslideshow" },
        @{ @"k": @"inspo", @"n": @"靈感庫",   @"z": @[@1, @2],     @"d": @"輪流顯示你存的靈感，點一下看全部。", @"app": @"draw" },
        @{ @"k": @"usage", @"n": @"用量",     @"z": @[@1, @2],     @"d": @"查看各家 AI 的額度用了多少。", @"app": @"draw" },
        @{ @"k": @"days",  @"n": @"日期倒數", @"z": @[@1, @2],     @"d": @"重要日子還有幾天，點一下可以新增和修改。", @"app": @"draw" },
        @{ @"k": @"dev",   @"n": @"設備狀態", @"z": @[@1, @2],     @"d": @"查看 iPad 和家裡設備的電量、連線。", @"app": @"draw" },
        @{ @"k": @"rain",  @"n": @"降雨與空氣", @"z": @[@1, @2],   @"d": @"查看接下來幾小時會不會下雨，還有空氣品質。", @"app": @"draw" },
        @{ @"k": @"clock", @"n": @"時鐘",     @"z": @[@1],         @"d": @"查看現在的時間。", @"app": @"com.apple.mobiletimer" },
        @{ @"k": @"music", @"n": @"正在播放", @"z": @[@2], @"only": @YES, @"d": @"控制家裡和 iPad 的音樂。", @"app": @"com.apple.Music" },
        @{ @"k": @"today", @"n": @"今日",     @"z": @[@2], @"only": @YES, @"d": @"查看股市指數和新聞標題。", @"app": @"icon_panel" },
        @{ @"k": @"home",  @"n": @"家",       @"z": @[@2], @"only": @YES, @"d": @"切換情境、檯燈和螢幕亮度。", @"app": @"com.apple.Home" } ];
}
static NSDictionary *SMKind(NSString *k) { for (NSDictionary *d in SMKinds()) if ([d[@"k"] isEqual:k]) return d; return nil; }

// ---- 時鐘小工具的錶面：白天白底、晚上深底 ----
@interface SMDial : UIView
- (void)tick;
@end
@implementation SMDial { CAShapeLayer *_h, *_m, *_s; BOOL _day; NSInteger _at; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        self.backgroundColor = [UIColor clearColor]; _at = -1; _day = YES; CGFloat R = f.size.width / 2;
        CGFloat len[] = {0.50, 0.80, 0.86}, wd[] = {4.6, 3.6, 1.4}; CAShapeLayer *l[3];
        for (int i = 0; i < 3; i++) {
            l[i] = [CAShapeLayer layer]; l[i].bounds = self.bounds; l[i].position = CGPointMake(R, R); UIBezierPath *p = [UIBezierPath bezierPathWithRoundedRect:CGRectMake(R - wd[i] / 2, R - R * len[i], wd[i], R * (len[i] + (i == 2 ? 0.18 : 0)) ) cornerRadius:wd[i] / 2];
            l[i].path = p.CGPath; l[i].fillColor = RGB(255, 149, 0).CGColor; [self.layer addSublayer:l[i]];
        }
        _h = l[0]; _m = l[1]; _s = l[2];
        CALayer *c = [CALayer layer]; c.bounds = CGRectMake(0, 0, 7, 7); c.cornerRadius = 3.5; c.position = CGPointMake(R, R); c.backgroundColor = RGB(255, 149, 0).CGColor; [self.layer addSublayer:c];
        [self tick];
    }
    return self;
}
- (void)drawRect:(CGRect)r {
    CGFloat R = self.bounds.size.width / 2; UIColor *ink = _day ? [UIColor blackColor] : [UIColor whiteColor];
    [(_day ? [UIColor whiteColor] : RGB(44, 44, 46)) setFill]; [[UIBezierPath bezierPathWithOvalInRect:self.bounds] fill];
    NSDictionary *a = @{ NSFontAttributeName: [UIFont systemFontOfSize:R * 0.235 weight:UIFontWeightMedium], NSForegroundColorAttributeName: ink }, *b = @{ NSFontAttributeName: [UIFont systemFontOfSize:R * 0.15 weight:UIFontWeightMedium], NSForegroundColorAttributeName: [ink colorWithAlphaComponent:0.55] };
    for (int i = 1; i <= 12; i++) { NSString *n = [NSString stringWithFormat:@"%d", i]; CGSize s = [n sizeWithAttributes:a]; CGFloat g = i * M_PI / 6 - M_PI_2; [n drawAtPoint:CGPointMake(R + cos(g) * R * 0.80 - s.width / 2, R + sin(g) * R * 0.80 - s.height / 2) withAttributes:a]; }
    CGSize s = [@"香港" sizeWithAttributes:b]; [@"香港" drawAtPoint:CGPointMake(R - s.width / 2, R * 0.52) withAttributes:b];
}
- (void)tick {
    NSDateComponents *d = [[NSCalendar currentCalendar] components:NSCalendarUnitHour | NSCalendarUnitMinute | NSCalendarUnitSecond fromDate:[NSDate date]]; BOOL day = d.hour >= 6 && d.hour < 18;
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    if (_at < 0 || day != _day) { _day = day; _at = 0; UIColor *k = day ? [UIColor blackColor] : [UIColor whiteColor]; _h.fillColor = _m.fillColor = k.CGColor; [self setNeedsDisplay]; }
    _h.transform = CATransform3DMakeRotation((d.hour % 12 + d.minute / 60.0) * M_PI / 6, 0, 0, 1); _m.transform = CATransform3DMakeRotation((d.minute + d.second / 60.0) * M_PI / 30, 0, 0, 1); _s.transform = CATransform3DMakeRotation(d.second * M_PI / 30, 0, 0, 1);
    [CATransaction commit];
}
@end

static UIImage *SMBolt(UIColor *c) {   // 充電閃電
    return [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(40, 40)] imageWithActions:^(UIGraphicsImageRendererContext *x) {
        const CGFloat q[][2] = {{23.5, 2}, {8.5, 22.5}, {18.6, 22.5}, {16.2, 38}, {31.5, 16.8}, {21.4, 16.8}}; UIBezierPath *p = [UIBezierPath bezierPath]; for (int i = 0; i < 6; i++) { CGPoint a = CGPointMake(q[i][0], q[i][1]); if (i) [p addLineToPoint:a]; else [p moveToPoint:a]; }
        [p closePath]; p.lineJoinStyle = kCGLineJoinRound; p.lineWidth = 2.4; [c set]; [p fill]; [p stroke]; }];
}
static UIImage *SMKindIcon(NSString *k) {   // 圖庫清單的圖示：靈感庫是疊起來的圖，用量是儀表
    return [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(30, 30)] imageWithActions:^(UIGraphicsImageRendererContext *x) {
        BOOL a = [k isEqual:@"inspo"]; int e = [k isEqual:@"days"] ? 1 : [k isEqual:@"dev"] ? 2 : [k isEqual:@"rain"] ? 3 : 0; NSArray *c = e == 1 ? @[(id)RGB(255, 105, 97).CGColor, (id)RGB(255, 59, 48).CGColor] : e == 2 ? @[(id)RGB(92, 214, 120).CGColor, (id)RGB(40, 176, 78).CGColor] : e == 3 ? @[(id)RGB(90, 170, 240).CGColor, (id)RGB(36, 104, 210).CGColor] : a ? @[(id)RGB(255, 179, 64).CGColor, (id)RGB(255, 112, 67).CGColor] : @[(id)RGB(72, 72, 76).CGColor, (id)RGB(28, 28, 30).CGColor];
        CGColorSpaceRef s = CGColorSpaceCreateDeviceRGB(); CGGradientRef g = CGGradientCreateWithColors(s, (__bridge CFArrayRef)c, NULL); CGContextDrawLinearGradient(x.CGContext, g, CGPointZero, CGPointMake(0, 30), 0); CGGradientRelease(g); CGColorSpaceRelease(s);
        [[UIColor whiteColor] setFill];
        if (e == 1) { [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(6.5, 7.5, 17, 16) cornerRadius:3.5] fill]; [RGB(255, 59, 48) setFill]; UIRectFill(CGRectMake(6.5, 11.6, 17, 1.4)); NSDictionary *f = @{ NSFontAttributeName: [UIFont systemFontOfSize:8.5 weight:UIFontWeightBold], NSForegroundColorAttributeName: RGB(255, 59, 48) }; CGSize z = [@"18" sizeWithAttributes:f]; [@"18" drawAtPoint:CGPointMake(15 - z.width / 2, 18.2 - z.height / 2) withAttributes:f]; return; }
        if (e == 2) { [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(5, 8, 15, 10.5) cornerRadius:2] fill]; [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(3.5, 20, 18, 1.8) cornerRadius:0.9] fill]; [RGB(56, 188, 92) setFill]; [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(17.4, 11, 9.2, 13.4) cornerRadius:2.4] fill]; [[UIColor whiteColor] setFill]; [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(18.6, 12.2, 6.8, 11) cornerRadius:1.6] fill]; return; }
        if (e == 3) { const CGFloat q[][3] = {{11, 6, 1.1}, {20.5, 9.5, 0.72}, {17.5, 17.5, 0.55}}; for (int i = 0; i < 3; i++) { CGFloat r = 4.2 * q[i][2], X = q[i][0], Y = q[i][1]; UIBezierPath *p = [UIBezierPath bezierPath]; [p moveToPoint:CGPointMake(X, Y)]; [p addCurveToPoint:CGPointMake(X, Y + r * 3) controlPoint1:CGPointMake(X + r * 1.5, Y + r * 1.9) controlPoint2:CGPointMake(X + r * 1.1, Y + r * 3)]; [p addCurveToPoint:CGPointMake(X, Y) controlPoint1:CGPointMake(X - r * 1.1, Y + r * 3) controlPoint2:CGPointMake(X - r * 1.5, Y + r * 1.9)]; [p fill]; } return; }
        if (a) { [WHITE(0.55) setFill]; [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(9, 6.5, 12, 4) cornerRadius:1.6] fill]; [[UIColor whiteColor] setFill]; [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(6.5, 10, 17, 13) cornerRadius:3] fill]; return; }
        for (int i = 0; i < 2; i++) { UIBezierPath *p = [UIBezierPath bezierPathWithArcCenter:CGPointMake(15, 16.5) radius:8.2 startAngle:M_PI * 0.8 endAngle:i ? M_PI * 1.6 : M_PI * 2.2 clockwise:YES]; p.lineWidth = 3; p.lineCapStyle = kCGLineCapRound; [i ? RGB(48, 209, 88) : WHITE(0.28) setStroke]; [p stroke]; }
    }];
}
// ---- 小工具本體 ----
@interface SMWidget : SMCard
@property (nonatomic, copy) NSString *kind;
@property (nonatomic, assign) int size;
@property (nonatomic, assign) BOOL dark;   // -1 頁用深色
@property (nonatomic, copy) NSDictionary *wx;
@property (nonatomic, readonly) BOOL shown;   // 照片已經放上去了
@property (nonatomic, copy) void (^tapped)(void);
- (instancetype)initWithKind:(NSString *)k size:(int)z dark:(BOOL)d;
- (void)tick;     // 每秒
- (void)reload;   // 幾分鐘一次，或剛加進來
- (void)askThenReload;
- (void)usage:(NSDictionary *)j code:(NSInteger)c;
- (void)devices:(NSDictionary *)j code:(NSInteger)c;
@end
@implementation SMWidget { SMDial *_dial; UIView *_in; NSInteger _lv; NSString *_pid; CFTimeInterval _at; UILabel *_old; NSDate *_oldAt; }
- (instancetype)initWithKind:(NSString *)k size:(int)z dark:(BOOL)d {
    CGSize s = SMTileSize(z);
    if ((self = [super initWithFrame:CGRectMake(0, 0, s.width, s.height)])) {
        _kind = [k copy]; _size = z; _dark = d; _lv = -1; self.isAccessibilityElement = YES; self.accessibilityLabel = SMKind(k)[@"n"];
        if (d) [self top:RGB(58, 58, 60) bottom:RGB(28, 28, 30)]; else [self top:[UIColor whiteColor] bottom:[UIColor whiteColor]];
        _in = [[UIView alloc] initWithFrame:self.bounds]; _in.userInteractionEnabled = NO; [self addSubview:_in];
        if ([k isEqual:@"clock"]) { [self top:RGB(28, 28, 30) bottom:RGB(18, 18, 20)]; _dial = [[SMDial alloc] initWithFrame:CGRectMake(13, 13, 152, 152)]; [_in addSubview:_dial]; }
        if ([k isEqual:@"pic"] || [k isEqual:@"inspo"]) [self top:RGB(28, 28, 30) bottom:RGB(28, 28, 30)];
        if ([k isEqual:@"wx"]) { NSArray *y = SMWxSky(0, YES); [self top:y[0] bottom:y[1]]; }
        [self addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tap)]];
    }
    return self;
}
- (void)tap { if (_tapped) _tapped(); }
- (UIColor *)ink { return _dark ? [UIColor whiteColor] : [UIColor blackColor]; }
- (UIColor *)sub { return _dark ? WHITE(0.58) : RGB(138, 138, 142); }
- (UIColor *)line { return _dark ? WHITE(0.15) : RGB(224, 224, 230); }
- (UIColor *)red { return _dark ? RGB(255, 69, 58) : RGB(255, 59, 48); }
- (UILabel *)put:(NSString *)t size:(CGFloat)z weight:(UIFontWeight)w color:(UIColor *)c frame:(CGRect)f {
    UILabel *l = SMLabel(z, w, 1); l.text = t; l.textColor = c; l.frame = f; [_in addSubview:l]; return l;
}
- (UIView *)bar:(CGRect)f color:(UIColor *)c { UIView *v = [[UIView alloc] initWithFrame:f]; v.backgroundColor = c; v.layer.cornerRadius = MIN(f.size.width, f.size.height) / 2; [_in addSubview:v]; return v; }
- (void)image:(UIImage *)i at:(CGRect)f { UIImageView *v = [[UIImageView alloc] initWithImage:i]; v.frame = f; [_in addSubview:v]; }
- (void)clear { [_in.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)]; }
- (void)say:(NSString *)t { [self clear]; UILabel *l = [self put:t size:14 weight:UIFontWeightMedium color:[_kind isEqual:@"pic"] || [_kind isEqual:@"inspo"] || [_kind isEqual:@"wx"] ? WHITE(0.75) : [self sub] frame:CGRectInset(_in.bounds, 16, 16)]; l.numberOfLines = 0; l.textAlignment = NSTextAlignmentCenter; }
- (void)mark {   // 天氣 45 分鐘、行程檔一小時沒更新就標時間；拿到新的自己消失
    BOOL wx = [_kind isEqual:@"wx"], rain = [_kind isEqual:@"rain"], cal = [_kind isEqual:@"cal"], mon = [_kind isEqual:@"month"]; if (!wx && !rain && !cal && !mon) return;
    NSDate *d = wx || rain ? (SMWxOld() ? gWxAt : nil) : sFeedAt.timeIntervalSince1970 > 1 && -sFeedAt.timeIntervalSinceNow > 3600 ? sFeedAt : nil;
    if (d == _oldAt || [d isEqual:_oldAt]) return;
    _oldAt = d; if (!d) { _old.hidden = YES; return; }
    if (!_old) {
        BOOL s = _size == SMSizeS, l = _size == SMSizeL; _old = SMLabel(11, UIFontWeightMedium, 1); _old.textColor = wx ? WHITE(0.85) : [self sub]; _old.adjustsFontSizeToFitWidth = YES; _old.minimumScaleFactor = 0.8;
        _old.frame = wx ? (s ? CGRectMake(16, 84, 146, 14) : CGRectMake(182, 76, 180, 14)) : rain ? CGRectMake(16, 75, 146, 14) : cal ? (l ? CGRectMake(200, 15, 160, 15) : CGRectMake(62, 15, 100, 15)) : l ? CGRectMake(180, 22, 184, 15) : CGRectMake(56, 12, 108, 15);
        if ((wx && !s) || cal || mon) _old.textAlignment = NSTextAlignmentRight; [self addSubview:_old];
    }
    _old.hidden = NO; _old.text = SMOldText(d);
}
- (void)tick { [self mark]; if (_dial) [_dial tick]; if ([_kind isEqual:@"batt"]) [self batt]; if ([_kind isEqual:@"dev"] && _at && CACurrentMediaTime() - _at > 60) { _at = CACurrentMediaTime(); [self reload]; } }   // reload 會再叫 tick，要先記時間，不然會一直繞
- (void)setWx:(NSDictionary *)w { _wx = [w copy]; if ([_kind isEqual:@"rain"]) [self rain]; if ([_kind isEqual:@"wx"]) [self weather]; }
- (void)askThenReload {   // 剛加進來才問權限
    __weak SMWidget *w = self; void (^go)(void) = ^{ dispatch_async(dispatch_get_main_queue(), ^{ [w reload]; }); };
    if ([_kind isEqual:@"todo"]) [SMStore() requestAccessToEntityType:EKEntityTypeReminder completion:^(BOOL ok, NSError *e) { go(); }];
    else if (([_kind isEqual:@"cal"] || [_kind isEqual:@"month"]) && !SMFeed()) [SMStore() requestAccessToEntityType:EKEntityTypeEvent completion:^(BOOL ok, NSError *e) { go(); }];
    else if ([_kind isEqual:@"pic"]) [PHPhotoLibrary requestAuthorization:^(PHAuthorizationStatus s) { go(); }];
    else go();
}
- (void)reload {
    _lv = -1; [self tick];
    if ([_kind isEqual:@"wx"]) [self weather];
    else if ([_kind isEqual:@"rain"]) [self rain];
    else if ([_kind isEqual:@"days"]) [self days];
    else if ([_kind isEqual:@"dev"]) { _at = CACurrentMediaTime(); __weak SMWidget *w = self; SMDeskJSON(@"/api/devices", @"devices.json", ^(NSInteger c, NSDictionary *j) { [w devices:j code:c]; }); }
    else if ([_kind isEqual:@"todo"]) [self todo];
    else if ([_kind isEqual:@"pic"]) [self photo];
    else if ([_kind isEqual:@"inspo"]) [self inspo];
    else if ([_kind isEqual:@"usage"]) { __weak SMWidget *w = self; SMDeskJSON(@"/api/usage", @"usage.json", ^(NSInteger c, NSDictionary *j) { [w usage:j code:c]; }); }
    else if ([_kind isEqual:@"cal"] || [_kind isEqual:@"month"]) {
        if (!SMFeed() && !SMEKOK()) { [self say:@"到「設定 › 隱私權 › 行事曆」允許 miniDuo"]; return; }
        [self clear]; if ([_kind isEqual:@"cal"]) { if (_size == SMSizeL) [self agenda]; else [self upNext]; } else if (_size == SMSizeL) [self bigMonth]; else [self smallMonth];
    }
}

// 電池：小的是 2×2 圓環，中的是一排四個加百分比，沒有裝置的格子留灰圈，跟原廠一樣
- (void)ring:(CGPoint)c radius:(CGFloat)r width:(CGFloat)w level:(NSInteger)lv charging:(BOOL)ch {
    UIView *v = [[UIView alloc] initWithFrame:_in.bounds]; [_in addSubview:v];
    UIBezierPath *p = [UIBezierPath bezierPathWithArcCenter:c radius:r startAngle:-M_PI_2 endAngle:M_PI * 1.5 clockwise:YES];
    for (int i = 0; i < (lv < 0 ? 1 : 2); i++) {
        CAShapeLayer *s = [CAShapeLayer layer]; s.path = p.CGPath; s.fillColor = nil; s.lineWidth = w; s.lineCap = kCALineCapRound; s.strokeColor = (i ? (lv <= 20 && !ch ? [self red] : _dark ? RGB(48, 209, 88) : RGB(52, 199, 89)) : _dark ? WHITE(0.15) : RGB(229, 229, 234)).CGColor; s.strokeEnd = i ? MAX(0.01, lv / 100.0) : 1; [v.layer addSublayer:s];
    }
    if (lv < 0) return;
    CGFloat k = r / 28; UIGraphicsImageRenderer *g = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(30 * k, 22 * k)]; UIColor *ink = [self ink];
    [self image:[g imageWithActions:^(UIGraphicsImageRendererContext *x) {   // 橫放的 iPad
        [ink set]; UIBezierPath *b = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(CGRectMake(0, 0, 30 * k, 22 * k), 1.1 * k, 1.1 * k) cornerRadius:3.6 * k]; b.lineWidth = 2.1 * k; [b stroke];
        [[UIBezierPath bezierPathWithOvalInRect:CGRectMake(25.1 * k, 10 * k, 2 * k, 2 * k)] fill];
    }] at:CGRectMake(c.x - 15 * k, c.y - 11 * k, 30 * k, 22 * k)];
    if (!ch) return;
    UIImage *bolt = SMBolt(_dark ? RGB(48, 209, 88) : RGB(52, 199, 89)), *edge = SMBolt(_dark ? RGB(50, 50, 52) : [UIColor whiteColor]);   // 閃電壓在圓環頂端，外圍留一圈底色
    CGFloat z = 17 * k, y = c.y - r - z / 2; for (int i = 0; i < 8; i++) [self image:edge at:CGRectMake(c.x - z / 2 + cos(i * M_PI_4) * 2.2 * k, y + sin(i * M_PI_4) * 2.2 * k, z, z)];
    [self image:bolt at:CGRectMake(c.x - z / 2, y, z, z)];
}
- (void)batt {
    UIDevice *d = [UIDevice currentDevice]; NSInteger lv = lround(MAX(0, d.batteryLevel) * 100); BOOL ch = d.batteryState == UIDeviceBatteryStateCharging || d.batteryState == UIDeviceBatteryStateFull;
    if (_lv == lv * 2 + ch) return;
    _lv = lv * 2 + ch; [self clear]; self.accessibilityLabel = [NSString stringWithFormat:@"電池，iPad %ld%%%@", (long)lv, ch ? @"，充電中" : @""];
    if (_size == SMSizeS) { for (int i = 0; i < 4; i++) [self ring:CGPointMake(50 + (i % 2) * 78, 50 + (i / 2) * 78) radius:28 width:6.5 level:i ? -1 : lv charging:ch]; return; }
    for (int i = 0; i < 4; i++) [self ring:CGPointMake(55 + i * 89.3, 72) radius:32 width:7.5 level:i ? -1 : lv charging:ch];
    [self put:[NSString stringWithFormat:@"%ld%%", (long)lv] size:22 weight:UIFontWeightRegular color:[self ink] frame:CGRectMake(10, 124, 90, 28)].textAlignment = NSTextAlignmentCenter;
}

// 天氣：小＝現在；中＝加六小時；大＝再加五天
- (double)n:(id)a at:(NSUInteger)i { return [a isKindOfClass:[NSArray class]] && i < [a count] && [a[i] isKindOfClass:[NSNumber class]] ? [a[i] doubleValue] : 0; }
- (void)weather {
    NSDictionary *c = _wx[@"current"], *d = _wx[@"daily"], *h = _wx[@"hourly"]; if (![c[@"temperature_2m"] isKindOfClass:[NSNumber class]]) { [self say:gWxBad ? @"天氣讀不到\n會自動再試" : @"讀取天氣"]; return; }
    int code = [c[@"weather_code"] intValue]; BOOL day = [c[@"is_day"] intValue] != 0; NSArray *sky = SMWxSky(code, day); [self clear]; [self top:sky[0] bottom:sky[1]];
    UIColor *w = [UIColor whiteColor]; NSString *hl = [NSString stringWithFormat:@"最高 %ld° 最低 %ld°", lround([self n:d[@"temperature_2m_max"] at:0]), lround([self n:d[@"temperature_2m_min"] at:0])];
    [self put:gCity size:16 weight:UIFontWeightSemibold color:w frame:CGRectMake(16, 14, 150, 20)];
    [self put:[NSString stringWithFormat:@"%ld°", lround([c[@"temperature_2m"] doubleValue])] size:44 weight:UIFontWeightLight color:w frame:CGRectMake(15, 32, 150, 52)];
    if (_size == SMSizeS) {
        [self image:SMWxIcon(code, day, 20) at:CGRectMake(16, 102, 20, 20)];
        [self put:SMWxName(code) size:13 weight:UIFontWeightSemibold color:w frame:CGRectMake(16, 126, 150, 17)]; [self put:hl size:13 weight:UIFontWeightSemibold color:w frame:CGRectMake(16, 144, 152, 17)]; return;
    }
    [self image:SMWxIcon(code, day, 20) at:CGRectMake(342, 14, 20, 20)];
    [self put:SMWxName(code) size:13 weight:UIFontWeightSemibold color:w frame:CGRectMake(182, 40, 180, 17)].textAlignment = NSTextAlignmentRight; [self put:hl size:13 weight:UIFontWeightSemibold color:w frame:CGRectMake(182, 58, 180, 17)].textAlignment = NSTextAlignmentRight;
    NSArray *t = h[@"time"];
    for (int i = 0; i < 6; i++) {
        CGFloat x = 10 + i * 59.6; NSString *q = [t isKindOfClass:[NSArray class]] && i < (int)t.count ? t[i] : @""; int hr = q.length > 12 ? [[q substringWithRange:NSMakeRange(11, 2)] intValue] : 0;
        [self put:i ? [NSString stringWithFormat:@"%@%d時", hr < 12 ? @"上午" : @"下午", hr % 12 ?: 12] : @"現在" size:11.5 weight:UIFontWeightSemibold color:WHITE(0.65) frame:CGRectMake(x, 92, 59.6, 15)].textAlignment = NSTextAlignmentCenter;
        [self image:SMWxIcon((int)[self n:h[@"weather_code"] at:i], [self n:h[@"is_day"] at:i] != 0, 24) at:CGRectMake(x + 17.8, 112, 24, 24)];
        [self put:[NSString stringWithFormat:@"%ld°", lround([self n:h[@"temperature_2m"] at:i])] size:16 weight:UIFontWeightSemibold color:w frame:CGRectMake(x + 2, 142, 59.6, 20)].textAlignment = NSTextAlignmentCenter;
    }
    if (_size != SMSizeL) return;
    double lo = 99, hi = -99; for (int i = 1; i < 6; i++) { lo = MIN(lo, [self n:d[@"temperature_2m_min"] at:i]); hi = MAX(hi, [self n:d[@"temperature_2m_max"] at:i]); }
    NSArray *wd = @[@"週日", @"週一", @"週二", @"週三", @"週四", @"週五", @"週六"]; NSInteger today = [[NSCalendar currentCalendar] component:NSCalendarUnitWeekday fromDate:[NSDate date]] - 1;
    for (int i = 1; i < 6; i++) {
        CGFloat y = 180 + (i - 1) * 43; [self bar:CGRectMake(16, y - 3, 346, 0.5) color:WHITE(0.25)]; double a = [self n:d[@"temperature_2m_min"] at:i], b = [self n:d[@"temperature_2m_max"] at:i], sp = MAX(1, hi - lo);
        [self put:wd[(today + i) % 7] size:16 weight:UIFontWeightSemibold color:w frame:CGRectMake(16, y + 7, 60, 22)]; [self image:SMWxIcon((int)[self n:d[@"weather_code"] at:i], YES, 24) at:CGRectMake(88, y + 6, 24, 24)];
        [self put:[NSString stringWithFormat:@"%ld°", lround(a)] size:16 weight:UIFontWeightSemibold color:WHITE(0.65) frame:CGRectMake(130, y + 7, 44, 22)].textAlignment = NSTextAlignmentRight; [self put:[NSString stringWithFormat:@"%ld°", lround(b)] size:16 weight:UIFontWeightSemibold color:w frame:CGRectMake(318, y + 7, 44, 22)].textAlignment = NSTextAlignmentRight;
        [self bar:CGRectMake(186, y + 16, 128, 4) color:[UIColor colorWithWhite:0 alpha:0.18]]; [self bar:CGRectMake(186 + 128 * (a - lo) / sp, y + 16, MAX(4, 128 * (b - a) / sp), 4) color:RGB(255, 204, 64)];
    }
}

// 行事曆
- (NSDate *)day:(NSDate *)d add:(NSInteger)n { return [[NSCalendar currentCalendar] dateByAddingUnit:NSCalendarUnitDay value:n toDate:d options:0]; }
- (NSString *)fmt:(NSString *)f of:(NSDate *)d { NSDateFormatter *x = [[NSDateFormatter alloc] init]; x.locale = [NSLocale localeWithLocaleIdentifier:@"zh_HK"]; x.dateFormat = f; return [x stringFromDate:d]; }
- (NSArray<SMEv *> *)on:(NSDate *)d {   // 那一天還沒結束的
    NSDate *n = [NSDate date], *a = [[NSCalendar currentCalendar] startOfDayForDate:d]; NSMutableArray *m = [NSMutableArray array];
    for (SMEv *e in SMEvents(SMStore(), a, [self day:a add:1])) if ([e.end compare:n] == NSOrderedDescending) [m addObject:e];
    return m;
}
- (void)row:(SMEv *)e x:(CGFloat)x y:(CGFloat)y w:(CGFloat)w {
    [self bar:CGRectMake(x, y + 1, 4, 30) color:e.color];
    [self put:e.title size:13.5 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(x + 10, y, w - 10, 17)];
    [self put:e.all || [e.end timeIntervalSinceDate:e.start] >= 86400 ? @"整天" : [NSString stringWithFormat:@"%@ – %@", [self fmt:@"HH:mm" of:e.start], [self fmt:@"HH:mm" of:e.end]] size:12 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(x + 10, y + 16, w - 10, 16)];
}
- (void)upNext {   // 左邊今天，中尺寸右邊是之後第一個有行程的日子
    NSDate *now = [NSDate date]; NSArray<SMEv *> *t = [self on:now];
    [self put:[self fmt:@"EEEE" of:now] size:13 weight:UIFontWeightSemibold color:[self red] frame:CGRectMake(16, 14, 146, 17)]; [self put:[self fmt:@"d" of:now] size:36 weight:UIFontWeightRegular color:[self ink] frame:CGRectMake(15, 28, 146, 44)];
    if (!t.count) [self put:@"今天沒有其他行程" size:13 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(16, 84, 150, 18)];
    NSUInteger most = t.count > 2 ? 2 : t.count; for (NSUInteger i = 0; i < most; i++) [self row:t[i] x:16 y:80 + i * 37 w:148];
    if (t.count > 2) [self put:[NSString stringWithFormat:@"還有 %lu 個", (unsigned long)t.count - 2] size:11 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(16, 154, 148, 14)];
    if (_size != SMSizeM) return;
    CGFloat y = 16; NSInteger seen = 0;
    for (NSInteger k = 1; k <= 30 && y < 140; k++) {
        NSDate *d = [self day:now add:k]; NSArray<SMEv *> *e = [self on:d]; if (!e.count) continue;
        if (seen++ && y > 104) break;
        [self put:k == 1 ? [self fmt:@"'明天' M月d日" of:d] : [self fmt:@"EEEE M月d日" of:d] size:12 weight:UIFontWeightSemibold color:[self sub] frame:CGRectMake(196, y, 166, 15)]; y += 19;
        for (SMEv *v in e) { if (y > 134) break; [self row:v x:196 y:y w:166]; y += 36; }
        y += 3;
    }
    if (!seen) [self put:@"三十天內沒有行程" size:13 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(196, 16, 166, 18)];
}
- (void)agenda {
    NSDate *now = [NSDate date]; [self put:[self fmt:@"EEEE" of:now] size:13 weight:UIFontWeightSemibold color:[self red] frame:CGRectMake(18, 14, 200, 17)]; [self put:[self fmt:@"d" of:now] size:36 weight:UIFontWeightRegular color:[self ink] frame:CGRectMake(17, 28, 200, 44)];
    CGFloat y = 82; NSInteger seen = 0;
    for (NSInteger k = 0; k <= 30 && y < 340; k++) {
        NSDate *d = [self day:now add:k]; NSArray<SMEv *> *e = [self on:d]; if (!e.count) continue;
        [self bar:CGRectMake(18, y - 5, 342, 0.5) color:[self line]]; [self put:k == 0 ? @"今天" : k == 1 ? [self fmt:@"'明天' M月d日" of:d] : [self fmt:@"EEEE M月d日" of:d] size:12 weight:UIFontWeightSemibold color:[self sub] frame:CGRectMake(18, y, 342, 15)]; y += 20; seen++;
        for (SMEv *v in e) { if (y > 358) break; [self row:v x:18 y:y w:342]; y += 38; }
        y += 6;
    }
    if (!seen) [self put:@"三十天內沒有行程" size:15 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(18, 86, 340, 20)];
}
- (void)smallMonth {
    NSCalendar *c = [NSCalendar currentCalendar]; NSDate *today = [NSDate date]; NSDate *first = [c dateFromComponents:[c components:NSCalendarUnitYear | NSCalendarUnitMonth fromDate:today]]; NSInteger lead = [c component:NSCalendarUnitWeekday fromDate:first] - 1, n = [c rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:first].length, now = [c component:NSCalendarUnitDay fromDate:today];
    CGFloat x0 = 12, w = 22, rows = (lead + n + 6) / 7, rh = MIN(21, 122 / rows); rows = floor(rows); [self put:[self fmt:@"M月" of:today] size:13 weight:UIFontWeightSemibold color:[self red] frame:CGRectMake(17, 11, 100, 17)];
    NSArray *wd = @[@"日", @"一", @"二", @"三", @"四", @"五", @"六"]; for (int i = 0; i < 7; i++) [self put:wd[i] size:10 weight:UIFontWeightSemibold color:i % 6 ? [self ink] : [self sub] frame:CGRectMake(x0 + i * w, 31, w, 13)].textAlignment = NSTextAlignmentCenter;
    for (NSInteger i = 0; i < n; i++) {
        NSInteger s = i + lead; BOOL t = i + 1 == now; UILabel *l = [self put:[NSString stringWithFormat:@"%ld", (long)i + 1] size:11.5 weight:UIFontWeightSemibold color:t ? [UIColor whiteColor] : s % 7 == 0 || s % 7 == 6 ? [self sub] : [self ink] frame:CGRectMake(x0 + (s % 7) * w + 1.5, 47 + (s / 7) * rh + (rh - 19) / 2, 19, 19)]; l.textAlignment = NSTextAlignmentCenter;
        if (t) { l.backgroundColor = [self red]; l.layer.cornerRadius = 9.5; l.clipsToBounds = YES; }
    }
}
- (void)bigMonth {
    NSCalendar *c = [NSCalendar currentCalendar]; NSDate *today = [c startOfDayForDate:[NSDate date]];
    NSDateComponents *mc = [c components:NSCalendarUnitYear | NSCalendarUnitMonth fromDate:today]; NSInteger mon = mc.month;
    NSDate *first = [c dateFromComponents:mc]; NSInteger lead = [c component:NSCalendarUnitWeekday fromDate:first] - 1, days = [c rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:first].length;
    NSInteger weeks = (lead + days + 6) / 7; NSDate *g0 = [self day:first add:-lead]; const CGFloat x0 = 14, w = 50, top = 78, rh = floor((402 - top - 10) / weeks);
    [self put:[NSString stringWithFormat:@"%ld月", (long)mon] size:22 weight:UIFontWeightBold color:[self ink] frame:CGRectMake(20, 15, 160, 28)];
    NSArray *wd = @[@"日", @"一", @"二", @"三", @"四", @"五", @"六"];
    for (int i = 0; i < 7; i++) [self put:wd[i] size:12 weight:UIFontWeightSemibold color:[self sub] frame:CGRectMake(x0 + i * w, 54, w, 16)].textAlignment = NSTextAlignmentCenter;
    NSArray<SMEv *> *ev = SMEvents(SMStore(), g0, [self day:g0 add:weeks * 7]);
    for (NSInteger r = 0; r < weeks; r++) {
        CGFloat y = top + r * rh; NSDate *a = [self day:g0 add:r * 7], *b = [self day:a add:7]; BOOL cur = [today compare:a] != NSOrderedAscending && [today compare:b] == NSOrderedAscending;
        [self bar:CGRectMake(x0, y - 2, w * 7, 0.5) color:[self line]];
        for (int i = 0; i < 7; i++) {
            NSDate *d = [self day:a add:i]; BOOL now = [d isEqual:today], in = [c component:NSCalendarUnitMonth fromDate:d] == mon;
            UILabel *l = [self put:[NSString stringWithFormat:@"%ld", (long)[c component:NSCalendarUnitDay fromDate:d]] size:15 weight:UIFontWeightSemibold color:now ? (_dark ? [UIColor blackColor] : [UIColor whiteColor]) : i == 0 ? [self red] : i == 6 ? (_dark ? RGB(96, 146, 255) : RGB(0, 122, 255)) : [self ink] frame:CGRectMake(x0 + i * w + 12, y, 26, 26)];
            l.textAlignment = NSTextAlignmentCenter; if (!in) l.alpha = 0.4;
            if (now) { l.backgroundColor = [self ink]; l.layer.cornerRadius = 13; l.clipsToBounds = YES; }
        }
        // 每週把行程排進幾條線：跨日的連成一條；這一週有字，其他週只畫細線
        CGFloat bh = cur ? 14 : 3, bp = cur ? 15 : 5; NSInteger most = cur ? MAX(1, (NSInteger)((rh - 28) / bp)) : 4; NSMutableArray<NSMutableIndexSet *> *lane = [NSMutableArray array];
        for (SMEv *e in ev) {
            NSDate *last = [e.end compare:e.start] == NSOrderedDescending ? [e.end dateByAddingTimeInterval:-1] : e.end;
            if ([e.start compare:b] != NSOrderedAscending || [last compare:a] == NSOrderedAscending) continue;
            NSInteger p = [e.start compare:a] == NSOrderedAscending ? 0 : [c components:NSCalendarUnitDay fromDate:a toDate:e.start options:0].day, q = [last compare:b] != NSOrderedAscending ? 6 : [c components:NSCalendarUnitDay fromDate:a toDate:last options:0].day;
            if (q < p) continue;
            NSRange s = NSMakeRange(p, q - p + 1); NSInteger k = 0; while (k < (NSInteger)lane.count && [lane[k] intersectsIndexesInRange:s]) k++;
            if (k >= most) continue;
            if (k == (NSInteger)lane.count) [lane addObject:[NSMutableIndexSet indexSet]];
            [lane[k] addIndexesInRange:s];
            UILabel *l = [self put:cur ? [@" " stringByAppendingString:e.title ?: @""] : @"" size:10 weight:UIFontWeightSemibold color:[UIColor whiteColor] frame:CGRectMake(x0 + p * w + 1, y + 27 + k * bp, s.length * w - 2, bh)];
            l.backgroundColor = e.color; l.layer.cornerRadius = cur ? 3.5 : 1.5; l.clipsToBounds = YES; l.lineBreakMode = NSLineBreakByClipping; if (s.length > 1) l.textAlignment = NSTextAlignmentCenter;
        }
    }
}

// 提醒事項：左上圓底清單圖示、右上數字，下面是還沒做的
- (void)todo {
    EKAuthorizationStatus s = [EKEventStore authorizationStatusForEntityType:EKEntityTypeReminder];
    if (s != EKAuthorizationStatusAuthorized) { [self say:s == EKAuthorizationStatusNotDetermined ? @"點一下，允許讀提醒事項" : @"到「設定 › 隱私權 › 提醒事項」允許 miniDuo"]; return; }
    __weak SMWidget *me = self;
    [SMStore() fetchRemindersMatchingPredicate:[SMStore() predicateForIncompleteRemindersWithDueDateStarting:nil ending:nil calendars:nil] completion:^(NSArray<EKReminder *> *r) {
        NSMutableArray *t = [NSMutableArray array]; for (EKReminder *x in r) [t addObject:x.title ?: @""];
        dispatch_async(dispatch_get_main_queue(), ^{ [me drawTodo:t]; });
    }];
}
- (void)drawTodo:(NSArray<NSString *> *)t {
    [self clear]; UIColor *o = RGB(255, 149, 0); BOOL m = _size == SMSizeM; UIView *c = [self bar:CGRectMake(16, 15, 32, 32) color:o]; c.layer.cornerRadius = 16;
    for (int i = 0; i < 3; i++) { [self bar:CGRectMake(24, 23.5 + i * 6.5, 3, 3) color:[UIColor whiteColor]]; [self bar:CGRectMake(29.5, 24 + i * 6.5, 11, 2) color:[UIColor whiteColor]]; }
    UILabel *n = [self put:[NSString stringWithFormat:@"%lu", (unsigned long)t.count] size:28 weight:UIFontWeightBold color:[self ink] frame:m ? CGRectMake(16, 112, 110, 32) : CGRectMake(70, 14, 92, 34)]; if (!m) n.textAlignment = NSTextAlignmentRight;
    [self put:@"提醒事項" size:15 weight:UIFontWeightBold color:o frame:m ? CGRectMake(16, 144, 110, 20) : CGRectMake(16, 56, 146, 20)];
    CGFloat x = m ? 136 : 16, y = m ? 18 : 82; NSUInteger most = m ? 5 : 3; if (!t.count) [self put:@"都做完了" size:14 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(x, y, 146, 20)];
    for (NSUInteger i = 0; i < MIN(most, t.count); i++) {
        CGFloat k = y + i * 29; UIView *b = [[UIView alloc] initWithFrame:CGRectMake(x, k + 2, 15, 15)]; b.layer.cornerRadius = 7.5; b.layer.borderWidth = 1.2; b.layer.borderColor = [self sub].CGColor; [_in addSubview:b];
        [self put:t[i] size:14 weight:UIFontWeightRegular color:[self ink] frame:CGRectMake(x + 22, k, self.bounds.size.width - x - 38, 19)]; if (i + 1 < MIN(most, t.count)) [self bar:CGRectMake(x + 22, k + 23.5, self.bounds.size.width - x - 38, 0.5) color:[self line]];
    }
}

- (void)photo {   // 滿版照片，左下角日期
    if ([PHPhotoLibrary authorizationStatus] != PHAuthorizationStatusAuthorized) { [self say:[PHPhotoLibrary authorizationStatus] == PHAuthorizationStatusNotDetermined ? @"點一下，允許看照片" : @"到「設定 › 隱私權 › 照片」允許 miniDuo"]; return; }
    PHFetchResult<PHAsset *> *a = [PHAsset fetchAssetsWithMediaType:PHAssetMediaTypeImage options:nil]; if (!a.count) { [self say:@"沒有照片"]; return; }
    PHAsset *as = a[arc4random_uniform((uint32_t)a.count)]; PHImageRequestOptions *o = [[PHImageRequestOptions alloc] init]; o.networkAccessAllowed = YES; o.deliveryMode = PHImageRequestOptionsDeliveryModeHighQualityFormat; CGSize z = self.bounds.size; __weak SMWidget *w = self;
    [[PHImageManager defaultManager] requestImageForAsset:as targetSize:CGSizeMake(z.width * 2, z.height * 2) contentMode:PHImageContentModeAspectFill options:o resultHandler:^(UIImage *i, NSDictionary *d) { if (i) [w draw:i date:as.creationDate]; }];
}
- (void)draw:(UIImage *)i date:(NSDate *)d {
    _shown = YES; [self clear]; UIImageView *v = [[UIImageView alloc] initWithFrame:_in.bounds]; v.contentMode = UIViewContentModeScaleAspectFill; v.clipsToBounds = YES; SMRound(v.layer, 26); v.image = i; [_in addSubview:v];
    CAGradientLayer *g = [CAGradientLayer layer]; g.frame = CGRectMake(0, v.bounds.size.height - 80, v.bounds.size.width, 80); g.colors = @[(id)[UIColor clearColor].CGColor, (id)[UIColor colorWithWhite:0 alpha:0.55].CGColor]; [v.layer addSublayer:g];
    if (d) [self put:[self fmt:@"yyyy年M月d日" of:d] size:14 weight:UIFontWeightSemibold color:[UIColor whiteColor] frame:CGRectMake(16, _in.bounds.size.height - 34, _in.bounds.size.width - 32, 20)];
}
// 靈感庫：滿版圖，左下角分類和名稱；每 5 分鐘換一張
- (void)inspo {
    __weak SMWidget *w = self; NSString *was = _pid;
    SMWall(^(NSInteger c, NSArray<NSDictionary *> *a) {
        SMWidget *me = w; if (!me || ![me->_pid ?: @"" isEqual:was ?: @""]) return;   // 已經換過了
        NSMutableArray *ok = [NSMutableArray array]; for (NSDictionary *d in a) if ([d[@"imgs"] count] && ![d[@"id"] isEqual:was]) [ok addObject:d];
        if (!ok.count) { if (!me.shown) [me say:c ? a ? @"還沒有靈感圖" : SMDeskWhy(c) : @"讀取靈感庫"]; return; }
        NSDictionary *d = ok[arc4random_uniform((uint32_t)ok.count)]; me->_pid = d[@"id"]; if (!me.shown) [me say:@"讀取靈感庫"];
        SMWallPic([d[@"imgs"] firstObject], 900, ^(UIImage *i) { if (i) [w hang:i card:d]; else if (w && !w.shown) { [w say:@"連不到桌上面板"]; SMWidget *x = w; x->_pid = nil; } });
    });
}
- (UIImage *)soften:(UIImage *)i to:(CGSize)z {   // 照滿版的裁法縮小再模糊
    CGSize q = CGSizeMake(z.width / 2, z.height / 2); CGFloat k = MAX(q.width / i.size.width, q.height / i.size.height), w = i.size.width * k, h = i.size.height * k;
    UIGraphicsBeginImageContextWithOptions(q, YES, 1); [i drawInRect:CGRectMake((q.width - w) / 2, (q.height - h) / 2, w, h)]; UIImage *s = UIGraphicsGetImageFromCurrentImageContext(); UIGraphicsEndImageContext();
    static CIContext *x; static dispatch_once_t o; dispatch_once(&o, ^{ x = [CIContext contextWithOptions:@{ kCIContextUseSoftwareRenderer: @YES }]; }); CIImage *a = [CIImage imageWithCGImage:s.CGImage]; if (!a) return nil;
    CGImageRef c = [x createCGImage:[[a imageByClampingToExtent] imageByApplyingGaussianBlurWithSigma:7] fromRect:a.extent]; if (!c) return nil; UIImage *r = [UIImage imageWithCGImage:c]; CGImageRelease(c); return r;
}
- (void)hang:(UIImage *)i card:(NSDictionary *)d {
    if (_shown) { CATransition *t = [CATransition animation]; t.type = kCATransitionFade; t.duration = 0.6; [_in.layer addAnimation:t forKey:@"swap"]; }
    _shown = YES; [self clear]; CGSize z = _in.bounds.size; UIImageView *v = [[UIImageView alloc] initWithFrame:_in.bounds]; v.contentMode = UIViewContentModeScaleAspectFill; v.clipsToBounds = YES; SMRound(v.layer, 26); v.image = i; [_in addSubview:v];
    UIImage *soft = [self soften:i to:z]; if (soft) {   // 字底下的圖漸漸糊掉，才不會跟圖裡的字打架
        UIImageView *b = [[UIImageView alloc] initWithImage:soft]; b.frame = v.bounds; CAGradientLayer *k = [CAGradientLayer layer]; k.frame = b.bounds; k.colors = @[(id)[UIColor clearColor].CGColor, (id)[UIColor blackColor].CGColor]; k.startPoint = CGPointMake(0.5, _size == SMSizeS ? 0.38 : 0.45); k.endPoint = CGPointMake(0.5, _size == SMSizeS ? 0.62 : 0.7); b.layer.mask = k; [v addSubview:b];
    }
    CAGradientLayer *g = [CAGradientLayer layer]; g.frame = CGRectMake(0, z.height - 124, z.width, 124); g.colors = @[(id)[UIColor colorWithWhite:0 alpha:0].CGColor, (id)[UIColor colorWithWhite:0 alpha:0.52].CGColor, (id)[UIColor colorWithWhite:0 alpha:0.74].CGColor]; g.locations = @[@0, @0.55, @1]; [v.layer addSublayer:g];
    UILabel *n = [self put:SMWallName(d) size:_size == SMSizeS ? 15 : 17 weight:UIFontWeightBold color:[UIColor whiteColor] frame:CGRectMake(16, 0, z.width - 32, 44)]; n.numberOfLines = _size == SMSizeS ? 2 : 1; CGFloat h = MIN(44, ceil([n sizeThatFits:CGSizeMake(z.width - 32, 100)].height)); n.frame = CGRectMake(16, z.height - 14 - h, z.width - 32, h);
    [self put:d[@"cat"] size:12 weight:UIFontWeightSemibold color:WHITE(0.78) frame:CGRectMake(16, z.height - 14 - h - 18, z.width - 32, 16)]; self.accessibilityLabel = [NSString stringWithFormat:@"靈感庫，%@", d[@"title"]];
}
// 日期倒數：左邊是最近的一個，中尺寸右邊是後面幾個
- (void)days {
    [self clear]; NSMutableArray<NSDictionary *> *a = [NSMutableArray array]; for (NSDictionary *d in SMDays()) if (SMDaysTo(d[@"d"]) >= 0) [a addObject:d];
    if (!a.count) { [self say:@"點一下，加一個重要日子"]; self.accessibilityLabel = @"日期倒數，還沒有日期"; return; }
    NSDictionary *d = a[0]; NSInteger n = SMDaysTo(d[@"d"]); [self put:d[@"n"] size:16 weight:UIFontWeightSemibold color:[self red] frame:CGRectMake(16, 15, 146, 20)];
    NSString *t = n ? [NSString stringWithFormat:@"%ld", (long)n] : @"今天"; UILabel *l = [self put:t size:n ? 66 : 46 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(15, 44, 148, 74)]; l.adjustsFontSizeToFitWidth = YES;
    if (n) { CGFloat w = MIN(116, ceil([t sizeWithAttributes:@{ NSFontAttributeName: l.font }].width)); l.frame = CGRectMake(15, 44, w + 2, 74); [self put:@"天" size:18 weight:UIFontWeightSemibold color:[self sub] frame:CGRectMake(15 + w + 6, 86, 30, 22)]; }
    NSDate *day = [SMYmd() dateFromString:d[@"d"]]; [self put:[self fmt:@"M月d日 EEEE" of:day] size:13 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(16, 144, 148, 18)]; self.accessibilityLabel = [NSString stringWithFormat:@"日期倒數，%@，%@", d[@"n"], SMDaysSay(n)];
    if (_size != SMSizeM) return;
    if (a.count == 1) { UILabel *h = [self put:@"點一下，再加一個日子" size:13 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(196, 80, 166, 18)]; h.textAlignment = NSTextAlignmentCenter; return; }
    for (NSUInteger i = 1; i < MIN((NSUInteger)4, a.count); i++) {
        CGFloat y = 17 + (i - 1) * 50; NSDictionary *e = a[i]; NSInteger k = SMDaysTo(e[@"d"]); if (i > 1) [self bar:CGRectMake(196, y - 7, 166, 0.5) color:[self line]];
        [self put:e[@"n"] size:14.5 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(196, y, 102, 18)]; [self put:[self fmt:@"M月d日" of:[SMYmd() dateFromString:e[@"d"]]] size:12 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(196, y + 18, 102, 16)];
        [self put:k ? [NSString stringWithFormat:@"%ld 天", (long)k] : @"今天" size:16 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(290, y + 7, 72, 20)].textAlignment = NSTextAlignmentRight;
    }
}
// 設備狀態：iPad 自己讀，其他最多三台問伺服器（標 host 的是伺服器自己）。連不到時不報舊數字
- (void)devices:(NSDictionary *)j code:(NSInteger)c {
    if (c == 401) { [self say:SMDeskWhy(c)]; return; }
    UIDevice *u = [UIDevice currentDevice]; BOOL ch = u.batteryState == UIDeviceBatteryStateCharging || u.batteryState == UIDeviceBatteryStateFull, wait = c == 0, dead = c != 0 && c != 200, m = _size == SMSizeM;
    NSMutableDictionary *by = [NSMutableDictionary dictionary]; if (!wait && !dead && [j[@"items"] isKindOfClass:[NSArray class]]) for (NSDictionary *d in j[@"items"]) if ([d isKindOfClass:[NSDictionary class]] && [d[@"id"] isKindOfClass:[NSString class]]) by[d[@"id"]] = d;
    if (wait && _in.subviews.count) return;   // 更新時先留著原本的，不要閃
    [self clear]; NSMutableString *say = [@"設備狀態" mutableCopy]; NSMutableArray *ids = [@[@"ipad"] mutableCopy], *nm = [@[@"iPad"] mutableCopy]; NSInteger host = -1;
    for (NSDictionary *d in [j[@"items"] isKindOfClass:[NSArray class]] ? j[@"items"] : @[]) if (ids.count < 4 && [d isKindOfClass:[NSDictionary class]] && [d[@"id"] isKindOfClass:[NSString class]]) { if ([d[@"host"] isEqual:@YES]) host = ids.count; [ids addObject:d[@"id"]]; [nm addObject:[d[@"name"] isKindOfClass:[NSString class]] ? d[@"name"] : d[@"id"]]; }
    if (ids.count == 1) { [ids addObject:@"-"]; [nm addObject:@"伺服器"]; host = 1; }
    for (int i = 0; i < (int)ids.count; i++) {
        NSDictionary *d = i ? by[ids[i]] : @{ @"ok": @YES, @"bat": @(lround(MAX(0, u.batteryLevel) * 100)), @"ac": @(ch), @"note": ch ? @"充電中" : @"使用電池" }; NSNumber *bat = [d[@"bat"] isKindOfClass:[NSNumber class]] && [d[@"bat"] intValue] >= 0 ? d[@"bat"] : nil; NSString *note = [d[@"note"] isKindOfClass:[NSString class]] ? d[@"note"] : @"";
        BOOL ok = [d[@"ok"] isKindOfClass:[NSNumber class]] && [d[@"ok"] boolValue], ac = [d[@"ac"] isKindOfClass:[NSNumber class]] && [d[@"ac"] boolValue], unknown = !d && !(dead && i == host), low = ok && bat && bat.intValue <= 20 && !ac; CGFloat y = 14 + i * 38.5;
        if (dead && i == host) note = @"連不到"; else if (unknown) note = wait ? @"讀取中" : @"不知道"; else if (!ok && !note.length) note = @"沒連上";
        UIColor *dot = unknown ? [self sub] : ok ? low ? RGB(255, 149, 0) : (_dark ? RGB(48, 209, 88) : RGB(52, 199, 89)) : [self red]; if (i) [self bar:CGRectMake(16, y - 3, self.bounds.size.width - 32, 0.5) color:[self line]];
        [self bar:CGRectMake(16, y + 12, 9, 9) color:dot]; [self put:nm[i] size:15 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(33, y + 6, m ? 90 : 76, 21)];
        NSString *v = ok && bat ? [NSString stringWithFormat:@"%@%%", bat] : ok ? [d[@"short"] isKindOfClass:[NSString class]] ? d[@"short"] : @"開著" : unknown ? @"–" : m ? @"" : @"沒連上"; CGFloat W = self.bounds.size.width;
        UILabel *r = [self put:v size:v.length > 4 || (!ok && !unknown) ? 13 : 16 weight:UIFontWeightSemibold color:low ? [self red] : ok ? [self ink] : [self sub] frame:CGRectMake(W - 86, y + 6, 70, 21)]; r.textAlignment = NSTextAlignmentRight;
        if (ok && bat && ac) { CGFloat w = ceil([v sizeWithAttributes:@{ NSFontAttributeName: r.font }].width); [self image:SMBolt(_dark ? RGB(48, 209, 88) : RGB(52, 199, 89)) at:CGRectMake(W - 16 - w - 15, y + 10, 13, 13)]; }
        if (m) [self put:note size:13 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(126, y + 7, v.length ? 160 : 236, 19)].textAlignment = v.length ? NSTextAlignmentLeft : NSTextAlignmentRight;
        [say appendFormat:@"，%@ %@%@", nm[i], v, note];
    }
    self.accessibilityLabel = say;
}
// 降雨與空氣：左邊下一場雨和 AQI，中尺寸右邊是六小時的機率
- (void)rain {
    NSDictionary *h = _wx[@"hourly"], *air = [_wx[@"air"] isKindOfClass:[NSDictionary class]] ? _wx[@"air"] : nil; NSArray *p = h[@"precipitation_probability"], *t = h[@"time"]; if (![p isKindOfClass:[NSArray class]] || ![t isKindOfClass:[NSArray class]] || p.count < 6 || t.count < 6) { [self say:gWxBad ? @"天氣讀不到\n會自動再試" : @"讀取天氣"]; return; }
    [self clear]; UIColor *blue = _dark ? RGB(100, 180, 255) : RGB(0, 122, 255); int code = [_wx[@"current"][@"weather_code"] intValue], most = 0, first = -1; for (int i = 0; i < 6; i++) { int v = (int)[self n:p at:i]; most = MAX(most, v); if (first < 0 && v >= 60) first = i; }
    NSString *(^hr)(int) = ^(int i) { NSString *q = [t[i] isKindOfClass:[NSString class]] ? t[i] : @""; return q.length > 12 ? [NSString stringWithFormat:@"%d 點", [[q substringWithRange:NSMakeRange(11, 2)] intValue]] : @"–"; };
    BOOL now = SMWet(code); NSString *a = now ? @"正在下雨" : first == 0 ? @"快下雨了" : first > 0 ? [hr(first) stringByAppendingString:@"會下雨"] : most >= 30 ? @"可能下雨" : @"不會下雨";
    [self put:@"未來六小時" size:12 weight:UIFontWeightSemibold color:[self sub] frame:CGRectMake(16, 14, 146, 16)]; [self put:a size:21 weight:UIFontWeightBold color:now || first >= 0 ? blue : [self ink] frame:CGRectMake(16, 31, 150, 28)]; [self put:[NSString stringWithFormat:@"降雨機率最高 %d%%", most] size:12.5 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(16, 60, 150, 17)];
    [self bar:CGRectMake(16, 90, 146, 0.5) color:[self line]]; NSNumber *q = [air[@"us_aqi"] isKindOfClass:[NSNumber class]] ? air[@"us_aqi"] : nil; int v = q.intValue;
    UIColor *k = !q ? [self sub] : v <= 50 ? RGB(52, 199, 89) : v <= 100 ? RGB(240, 180, 0) : v <= 150 ? RGB(255, 149, 0) : v <= 200 ? RGB(255, 59, 48) : v <= 300 ? RGB(175, 82, 222) : RGB(140, 40, 50); NSString *lv = !q ? @"讀不到" : v <= 50 ? @"良好" : v <= 100 ? @"普通" : v <= 150 ? @"敏感的人注意" : v <= 200 ? @"不健康" : v <= 300 ? @"很不健康" : @"危害";
    [self put:@"空氣品質 AQI" size:12 weight:UIFontWeightSemibold color:[self sub] frame:CGRectMake(16, 100, 146, 16)]; UILabel *l = [self put:q ? q.stringValue : @"–" size:34 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(15, 120, 70, 40)]; CGFloat w = MIN(66, ceil([l.text sizeWithAttributes:@{ NSFontAttributeName: l.font }].width)); l.adjustsFontSizeToFitWidth = YES;
    [self bar:CGRectMake(15 + w + 9, 138, 9, 9) color:k]; UILabel *lb = [self put:lv size:13 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(15 + w + 23, 133, 124 - w, 19)]; lb.adjustsFontSizeToFitWidth = YES; lb.minimumScaleFactor = 0.7; self.accessibilityLabel = [NSString stringWithFormat:@"降雨與空氣，%@，機率最高 %d%%，空氣品質 %@，%@", a, most, l.text, lv];
    if (_size != SMSizeM) return;
    for (int i = 0; i < 6; i++) {
        CGFloat x = 192 + i * 29; int z = (int)[self n:p at:i]; [self bar:CGRectMake(x + 8, 38, 12, 96) color:_dark ? WHITE(0.12) : RGB(236, 236, 241)]; if (z > 0) { CGFloat b = MAX(12, 96 * MIN(100, z) / 100.0); [self bar:CGRectMake(x + 8, 134 - b, 12, b) color:z >= 60 ? blue : [blue colorWithAlphaComponent:0.45]]; }
        [self put:[NSString stringWithFormat:@"%d", z] size:12 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(x, 17, 28, 15)].textAlignment = NSTextAlignmentCenter; NSString *s = i ? [hr(i) stringByReplacingOccurrencesOfString:@" 點" withString:@""] : @"現在"; [self put:s size:12 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(x - 2, 144, 32, 15)].textAlignment = NSTextAlignmentCenter;
    }
}
// 用量：小的每家一條（5 小時；每週快用完時改放每週），中的左右各一家、兩種都放
- (NSString *)until:(NSTimeInterval)at {
    NSDate *d = [NSDate dateWithTimeIntervalSince1970:at]; if (at < 1) return @""; if (d.timeIntervalSinceNow < 0) return @"已重置";
    if ([[NSCalendar currentCalendar] isDateInToday:d]) return [[self fmt:@"H:mm" of:d] stringByAppendingString:@" 重置"];
    NSArray *w = @[@"週日", @"週一", @"週二", @"週三", @"週四", @"週五", @"週六"]; return [NSString stringWithFormat:@"%@ %@ 重置", w[[[NSCalendar currentCalendar] component:NSCalendarUnitWeekday fromDate:d] - 1], [self fmt:@"H:mm" of:d]];
}
- (void)usage:(NSDictionary *)j code:(NSInteger)c {
    if (!j) { [self say:c ? SMDeskWhy(c) : @"讀取用量"]; return; }
    NSMutableArray<NSDictionary *> *its = [NSMutableArray array]; if ([j[@"items"] isKindOfClass:[NSArray class]]) for (NSDictionary *d in j[@"items"]) if (its.count < 2 && [d isKindOfClass:[NSDictionary class]] && [d[@"name"] isKindOfClass:[NSString class]]) [its addObject:d];
    double (^num)(id) = ^double(id v) { return [v isKindOfClass:[NSNumber class]] ? [v doubleValue] : -1; };
    NSTimeInterval t = num(j[@"t"]), now = [NSDate date].timeIntervalSince1970; BOOL old = now - t > 1200, m = _size == SMSizeM; [self clear]; NSMutableString *say = [@"用量" mutableCopy];
    double (^pct)(NSDictionary *) = ^double(NSDictionary *d) { double at = num(d[@"at"]); return at > 0 && at < now ? -1 : num(d[@"pct"]); };   // 過了重置時間又沒有新資料，就不報舊數字
    NSString *(^txt)(double) = ^(double p) { return p < 0 ? @"–" : [NSString stringWithFormat:@"%ld%%", lround(p)]; };
    void (^line)(CGRect, double, UIColor *) = ^(CGRect f, double p, UIColor *k) { [self bar:f color:self->_dark ? WHITE(0.16) : RGB(229, 229, 234)]; if (p >= 0.5) { f.size.width = MAX(f.size.height, f.size.width * MIN(1, p / 100)); [self bar:f color:p >= 90 ? [self red] : k]; } };
    for (int i = 0; i < (int)its.count; i++) {
        NSString *name = its[i][@"name"]; UIColor *k = SMHexColor(its[i][@"color"], i ? (_dark ? RGB(10, 132, 255) : RGB(0, 122, 255)) : RGB(217, 119, 87)); NSDictionary *a = SMDic(its[i][@"short"]), *b = SMDic(its[i][@"week"]); double p = pct(a), q = pct(b);
        [say appendFormat:@"，%@ 5 小時 %@，每週 %@", name, txt(p), txt(q)];
        if (!m) {
            BOOL wk = q >= 80 && q > p; CGFloat y = (old ? 13 : 20) + i * (old ? 68 : 74); NSString *u = [self until:num((wk ? b : a)[@"at"])];
            [self put:name size:15 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(16, y + 4, 90, 20)]; [self put:txt(wk ? q : p) size:22 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(92, y, 70, 26)].textAlignment = NSTextAlignmentRight;
            line(CGRectMake(16, y + 32, 146, 7), wk ? q : p, k); [self put:[wk ? @"每週" : @"5 小時" stringByAppendingString:u.length ? [@" · " stringByAppendingString:u] : @""] size:12 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(16, y + 44, 150, 16)]; continue;
        }
        CGFloat x = 18 + i * 180, w = 162, y = 16;
        [self put:name size:15 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(x, y, w, 20)];
        for (int s = 0; s < 2; s++) {
            NSDictionary *d = s ? b : a; double v = s ? q : p; CGFloat r = y + 26 + s * 62;
            [self put:s ? @"每週" : @"5 小時" size:13 weight:UIFontWeightMedium color:[self ink] frame:CGRectMake(x, r + 5, 80, 17)]; [self put:txt(v) size:20 weight:UIFontWeightSemibold color:[self ink] frame:CGRectMake(x + 72, r, w - 72, 24)].textAlignment = NSTextAlignmentRight;
            line(CGRectMake(x, r + 28, w, 6), v, k); [self put:[self until:num(d[@"at"])] size:12 weight:UIFontWeightMedium color:[self sub] frame:CGRectMake(x, r + 37, w, 16)];
        }
    }
    if (old) { NSDate *d = [NSDate dateWithTimeIntervalSince1970:t]; NSString *u = t < 1 ? @"還沒有資料" : [@"上次更新 " stringByAppendingString:[self fmt:[[NSCalendar currentCalendar] isDateInToday:d] ? @"H:mm" : @"M/d H:mm" of:d]]; [self put:u size:11 weight:UIFontWeightMedium color:[self sub] frame:m ? CGRectMake(220, 19, 140, 14) : CGRectMake(16, 155, 146, 14)].textAlignment = m ? NSTextAlignmentRight : NSTextAlignmentLeft; [say appendFormat:@"，%@", u]; }
    self.accessibilityLabel = say;
}
@end

// ---- 主畫面上的一格：App 圖示，或一疊小工具 ----
static BOOL gSMBare;   // 藏名稱（編輯模式的開關）
@interface SMTile : UIView
@property (nonatomic, assign) int size;
@property (nonatomic, copy) NSDictionary *item;          // 圖示
@property (nonatomic, copy) NSArray<NSString *> *ids;     // 小工具
@property (nonatomic, strong) SMAppView *app;
@property (nonatomic, strong) SMStack *stack;
@property (nonatomic, copy) NSDictionary<NSString *, UIView *> *cards;
@property (nonatomic, assign) BOOL dock, locked;          // locked：編輯中，裡面的按鈕不能按
@property (nonatomic, assign) int half, r, c;
@property (nonatomic, copy) void (^minus)(SMTile *t);
- (void)jiggle:(BOOL)on;
- (void)named;
- (void)bare;
- (void)ringed:(BOOL)on;
- (void)lifted:(BOOL)on;
- (NSString *)code;
@end
@implementation SMTile { UILabel *_name; UIButton *_x; }
- (instancetype)initWithItem:(NSDictionary *)it dock:(BOOL)d {
    CGRect f = d ? CGRectMake(0, 0, 54, 54) : CGRectMake(0, 0, 68, 90);
    if ((self = [super initWithFrame:f])) { _item = [it copy]; _dock = d; _app = [[SMAppView alloc] initWithItem:it size:d ? 54 : 68 label:!d]; _app.frame = f; [self addSubview:_app]; [self bare]; }
    return self;
}
- (instancetype)initWithSize:(int)z ids:(NSArray *)ids {
    CGSize s = SMTileSize(z);
    if ((self = [super initWithFrame:CGRectMake(0, 0, s.width, s.height)])) {
        _size = z; _ids = [ids copy]; _stack = [[SMStack alloc] initWithFrame:self.bounds]; __weak SMTile *w = self; _stack.moved = ^(SMStack *x) { [w named]; }; [self addSubview:_stack];
        _name = SMLabel(13, UIFontWeightMedium, 1); _name.textAlignment = NSTextAlignmentCenter; _name.frame = CGRectMake(0, s.height + 5, s.width, 17); _name.layer.shadowOpacity = 0.55; _name.layer.shadowRadius = 3; _name.layer.shadowOffset = CGSizeMake(0, 1); _name.layer.shouldRasterize = YES; _name.layer.rasterizationScale = 2; [self addSubview:_name];
        _x = [UIButton buttonWithType:UIButtonTypeCustom]; _x.frame = CGRectMake(-14, -14, 40, 40); [_x setImage:[self badge] forState:UIControlStateNormal]; _x.alpha = 0; _x.accessibilityLabel = @"移除小工具"; [_x addTarget:self action:@selector(cut) forControlEvents:UIControlEventTouchUpInside]; [self addSubview:_x]; [self bare];
    }
    return self;
}
- (UIImage *)badge {
    return [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(26, 26)] imageWithActions:^(UIGraphicsImageRendererContext *x) {
        [RGBA(214, 214, 220, 0.96) setFill]; [[UIBezierPath bezierPathWithOvalInRect:CGRectMake(1, 1, 24, 24)] fill]; [[UIColor blackColor] setFill]; [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(7, 11.9, 12, 2.2) cornerRadius:1.1] fill]; }];
}
- (void)lifted:(BOOL)on { [UIView animateWithDuration:0.15 animations:^{ self->_name.alpha = on ? 0 : 1; }]; if (on) _x.alpha = 0; }   // 拿起來時不顯示名稱和減號
- (void)bare { _name.hidden = gSMBare; [_app bare:gSMBare]; }
- (void)cut { if (_minus) _minus(self); }
- (void)named { _name.text = _stack.at < (NSInteger)_ids.count ? SMKind(_ids[_stack.at])[@"n"] : @""; }
- (NSString *)code { return _item ? [@"a:" stringByAppendingString:_item[@"id"] ?: [@"panel" stringByAppendingString:_item[@"hash"] ?: @""]] : [NSString stringWithFormat:@"w:%d:%@", _size, [_ids componentsJoinedByString:@","]]; }
- (UIView *)hitTest:(CGPoint)p withEvent:(UIEvent *)e {
    if (self.hidden || self.alpha < 0.01 || !self.userInteractionEnabled) return nil;
    if (_locked && _x && CGRectContainsPoint(_x.frame, p)) return _x;
    if (_locked) return [self pointInside:p withEvent:e] ? self : nil;
    return [super hitTest:p withEvent:e];
}
- (void)jiggle:(BOOL)on {
    _locked = on; [UIView animateWithDuration:0.2 animations:^{ self->_x.alpha = on; }]; [self.layer removeAnimationForKey:@"jig"]; if (!on) return;
    CGFloat a = _size ? (_size == SMSizeS ? 0.012 : 0.007) : 0.028; CAKeyframeAnimation *k = [CAKeyframeAnimation animationWithKeyPath:@"transform.rotation.z"]; k.values = @[@(-a), @(a), @(-a)]; k.duration = 0.26 + arc4random_uniform(60) / 1000.0; k.repeatCount = HUGE_VALF; k.additive = YES; k.removedOnCompletion = NO; k.timeOffset = arc4random_uniform(200) / 1000.0;
    [self.layer addAnimation:k forKey:@"jig"];
}
- (void)ringed:(BOOL)on {   // 放手會疊在一起
    [UIView animateWithDuration:0.2 animations:^{ self.transform = on ? CGAffineTransformMakeScale(1.05, 1.05) : CGAffineTransformIdentity; }];
    _stack.layer.borderWidth = on ? 4 : 0; _stack.layer.borderColor = WHITE(0.85).CGColor; SMRound(_stack.layer, on ? 28 : 0);
}
@end

// ---- 一頁：左右兩半，各 4 欄 6 列 ----
@interface SMGrid : UIView
@property (nonatomic, strong) NSMutableArray<NSMutableArray<SMTile *> *> *lists;   // 左半、右半
@end
@implementation SMGrid
- (instancetype)initWithFrame:(CGRect)f { if ((self = [super initWithFrame:f])) _lists = [@[[NSMutableArray array], [NSMutableArray array]] mutableCopy]; return self; }
@end
static NSArray<SMTile *> *SMPack(NSArray<SMTile *> *l) {   // 依順序找第一個放得下的位置；回傳放不下的
    BOOL u[6][4] = {{NO}}; NSMutableArray *no = [NSMutableArray array];
    for (SMTile *t in l) {
        int w = t.size == SMSizeIcon ? 1 : t.size == SMSizeS ? 2 : 4, h = t.size == SMSizeIcon ? 1 : t.size == SMSizeL ? 4 : 2; BOOL ok = NO;
        for (int r = 0; r + h <= 6 && !ok; r++) for (int c = 0; c + w <= 4 && !ok; c += w) {
            BOOL free = YES; for (int y = r; y < r + h; y++) for (int x = c; x < c + w; x++) if (u[y][x]) free = NO;
            if (!free) continue;
            for (int y = r; y < r + h; y++) for (int x = c; x < c + w; x++) u[y][x] = YES;
            t.r = r; t.c = c; ok = YES;
        }
        if (!ok) [no addObject:t];
    }
    return no;
}
// 每一半放不下的，先找同一頁的另一半，再往下一頁擠；maxPages 到了還放不下回 NO
static BOOL SMFlow(NSMutableArray<NSMutableArray<SMTile *> *> *l, NSUInteger maxPages) {
    for (NSUInteger i = 0; i < l.count; i++) {
        NSArray<SMTile *> *no = SMPack(l[i]); if (!no.count) continue;
        [l[i] removeObjectsInArray:no]; NSMutableArray *carry = [NSMutableArray array]; NSMutableArray *o = l[i ^ 1];
        for (SMTile *t in no) { [o addObject:t]; if (SMPack(o).count) { [o removeLastObject]; [carry addObject:t]; } }
        if (!carry.count) continue;
        NSUInteger n = (i / 2 + 1) * 2; if (n >= maxPages * 2) return NO;
        while (l.count < n + 2) [l addObject:[NSMutableArray array]];
        [l[n] insertObjects:carry atIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0, carry.count)]];
    }
    for (NSUInteger i = 0; i < l.count; i++) { SMPack(l[i]); for (SMTile *t in l[i]) t.half = (int)i; }
    return YES;
}

// ---- 加入小工具：左邊清單可搜尋，右邊左右滑選尺寸 ----
@interface SMGallery : UIView <UITableViewDataSource, UITableViewDelegate, UITextFieldDelegate, UIScrollViewDelegate>
@property (nonatomic, copy) UIView *(^preview)(NSString *kind, int size);
@property (nonatomic, copy) void (^add)(NSString *kind, int size);
- (void)pick:(NSString *)k page:(NSInteger)p;
- (void)shut;
@end
@implementation SMGallery { UIView *_box, *_right; UITableView *_t; UITextField *_q; NSArray<NSDictionary *> *_hit; NSDictionary *_k; UIScrollView *_sc; UIPageControl *_pg; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        UIButton *bg = [UIButton buttonWithType:UIButtonTypeCustom]; bg.frame = self.bounds; bg.backgroundColor = [UIColor colorWithWhite:0 alpha:0.4]; bg.accessibilityLabel = @"關閉"; [bg addTarget:self action:@selector(shut) forControlEvents:UIControlEventTouchUpInside]; [self addSubview:bg];
        _box = [[UIView alloc] initWithFrame:CGRectMake(102, 74, 820, 620)]; _box.backgroundColor = RGB(242, 242, 247); _box.clipsToBounds = YES; SMRound(_box.layer, 30); [self addSubview:_box];
        UIView *side = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 268, 620)]; side.backgroundColor = RGB(228, 228, 234); [_box addSubview:side];
        UIView *qb = [[UIView alloc] initWithFrame:CGRectMake(16, 20, 236, 38)]; qb.backgroundColor = RGB(212, 212, 219); qb.layer.cornerRadius = 11; [side addSubview:qb];
        UIImageView *m = [[UIImageView alloc] initWithImage:SMGlyphImage(SMGlyphSearch, 16, RGB(120, 120, 126))]; m.frame = CGRectMake(11, 11, 16, 16); [qb addSubview:m];
        _q = [[UITextField alloc] initWithFrame:CGRectMake(34, 0, 194, 38)]; _q.placeholder = @"搜尋小工具"; _q.font = [UIFont systemFontOfSize:16]; _q.textColor = [UIColor blackColor]; _q.delegate = self; _q.returnKeyType = UIReturnKeyDone; _q.autocorrectionType = UITextAutocorrectionTypeNo; [_q addTarget:self action:@selector(typed) forControlEvents:UIControlEventEditingChanged]; [qb addSubview:_q];
        _t = [[UITableView alloc] initWithFrame:CGRectMake(8, 68, 252, 552) style:UITableViewStylePlain]; _t.backgroundColor = [UIColor clearColor]; _t.separatorStyle = UITableViewCellSeparatorStyleNone; _t.tableFooterView = [UIView new]; _t.dataSource = self; _t.delegate = self; [side addSubview:_t];
        _right = [[UIView alloc] initWithFrame:CGRectMake(268, 0, 552, 620)]; [_box addSubview:_right]; _hit = SMKinds();
    }
    return self;
}
- (void)didMoveToSuperview {
    if (!self.superview || _k) return;
    [self pick:@"batt" page:0]; self.alpha = 0; _box.transform = CGAffineTransformMakeTranslation(0, 60);
    [UIView animateWithDuration:0.4 delay:0 usingSpringWithDamping:0.88 initialSpringVelocity:0 options:0 animations:^{ self.alpha = 1; self->_box.transform = CGAffineTransformIdentity; } completion:nil];
}
- (void)shut { [_q resignFirstResponder]; [UIView animateWithDuration:0.24 animations:^{ self.alpha = 0; self->_box.transform = CGAffineTransformMakeTranslation(0, 60); } completion:^(BOOL f) { [self removeFromSuperview]; }]; }
- (UILabel *)put:(NSString *)t size:(CGFloat)z weight:(UIFontWeight)w color:(UIColor *)c y:(CGFloat)y h:(CGFloat)h { UILabel *l = SMLabel(z, w, 1); l.text = t; l.textColor = c; l.textAlignment = NSTextAlignmentCenter; l.frame = CGRectMake(20, y, 512, h); [_right addSubview:l]; return l; }
- (void)pick:(NSString *)k page:(NSInteger)p {
    _k = SMKind(k); [_right.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)]; NSArray *z = _k[@"z"];
    [self put:_k[@"n"] size:24 weight:UIFontWeightBold color:[UIColor blackColor] y:22 h:30]; [self put:_k[@"d"] size:15 weight:UIFontWeightRegular color:RGB(110, 110, 116) y:54 h:20];
    _sc = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 84, 552, 420)]; _sc.pagingEnabled = YES; _sc.showsHorizontalScrollIndicator = NO; _sc.delegate = self; _sc.contentSize = CGSizeMake(552 * z.count, 420); [_right addSubview:_sc];
    for (NSUInteger i = 0; i < z.count; i++) {
        UIView *v = _preview ? _preview(k, [z[i] intValue]) : nil; if (!v) continue;
        CGSize s = SMTileSize([z[i] intValue]); UIView *w = [[UIView alloc] initWithFrame:CGRectMake(552 * i + (552 - s.width) / 2, (420 - s.height) / 2, s.width, s.height)]; w.userInteractionEnabled = NO; v.frame = w.bounds; [w addSubview:v];
        w.layer.shadowOpacity = 0.16; w.layer.shadowRadius = 14; w.layer.shadowOffset = CGSizeMake(0, 6); w.layer.shadowPath = [UIBezierPath bezierPathWithRoundedRect:w.bounds cornerRadius:26].CGPath; [_sc addSubview:w];
    }
    _pg = [[UIPageControl alloc] initWithFrame:CGRectMake(126, 508, 300, 20)]; _pg.numberOfPages = z.count; _pg.hidesForSinglePage = YES; _pg.pageIndicatorTintColor = RGB(200, 200, 206); _pg.currentPageIndicatorTintColor = RGB(70, 70, 76); _pg.userInteractionEnabled = NO; [_right addSubview:_pg];
    p = MIN(p, (NSInteger)z.count - 1); _pg.currentPage = p; _sc.contentOffset = CGPointMake(552 * p, 0);
    SMPress *b = [[SMPress alloc] initWithFrame:CGRectMake(151, 542, 250, 50)]; b.backgroundColor = RGB(0, 122, 255); b.layer.cornerRadius = 25; [b addTarget:self action:@selector(go) forControlEvents:UIControlEventTouchUpInside]; UILabel *l = SMLabel(17, UIFontWeightSemibold, 1); l.text = @"＋ 加入小工具"; l.textAlignment = NSTextAlignmentCenter; l.frame = b.bounds; [b addSubview:l]; b.isAccessibilityElement = YES; b.accessibilityLabel = @"加入小工具"; [_right addSubview:b];
    SMPress *x = [[SMPress alloc] initWithFrame:CGRectMake(506, 16, 30, 30)]; x.backgroundColor = RGB(218, 218, 224); x.layer.cornerRadius = 15; [x addTarget:self action:@selector(shut) forControlEvents:UIControlEventTouchUpInside]; UILabel *xl = SMLabel(15, UIFontWeightBold, 1); xl.text = @"✕"; xl.textColor = RGB(110, 110, 116); xl.textAlignment = NSTextAlignmentCenter; xl.frame = x.bounds; [x addSubview:xl]; x.isAccessibilityElement = YES; x.accessibilityLabel = @"關閉"; [_right addSubview:x];
    [_t reloadData];
}
- (void)go { if (_add) _add(_k[@"k"], [_k[@"z"][_pg.currentPage] intValue]); [self shut]; }
- (void)scrollViewDidScroll:(UIScrollView *)s { if (s == _sc) _pg.currentPage = lround(s.contentOffset.x / 552); }
- (void)typed { NSString *q = [_q.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]]; _hit = q.length ? [SMKinds() filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NSDictionary *d, id b) { return [d[@"n"] localizedStandardContainsString:q] || [d[@"d"] localizedStandardContainsString:q]; }]] : SMKinds(); [_t reloadData]; }
- (BOOL)textFieldShouldReturn:(UITextField *)f { [f resignFirstResponder]; return NO; }
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return _hit.count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { return 50; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    UITableViewCell *c = [t dequeueReusableCellWithIdentifier:@"g"] ?: [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"g"]; NSDictionary *d = _hit[p.row]; BOOL on = d == _k || [d[@"k"] isEqual:_k[@"k"]];
    c.backgroundColor = [UIColor clearColor]; c.selectionStyle = UITableViewCellSelectionStyleNone; c.textLabel.text = d[@"n"]; c.textLabel.font = [UIFont systemFontOfSize:17 weight:on ? UIFontWeightSemibold : UIFontWeightRegular]; c.textLabel.textColor = [UIColor blackColor]; c.contentView.backgroundColor = on ? RGB(208, 208, 216) : [UIColor clearColor]; c.contentView.layer.cornerRadius = 12;
    NSString *a = d[@"app"]; UIImage *i = [a isEqual:@"draw"] ? SMKindIcon(d[@"k"]) : !a ? SMTileIcon(SMGlyphCloud, RGB(42, 126, 220), RGB(112, 186, 244), 30) : [a hasPrefix:@"icon_"] ? [UIImage imageNamed:a] : [a isEqual:@"com.apple.mobilecal"] ? SMCalendarIcon(30) : SMAppIcon(a); c.imageView.image = i ? SMRimmed(i, 30) : nil; return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p { [_q resignFirstResponder]; [self pick:_hit[p.row][@"k"] page:0]; }
@end
