// miniDuo - 把越獄的 iOS 12 iPad mini 變成桌上主控台。版面參考 iPhone Duo 內螢幕的主畫面
// 兩頁 4×6 格並排｜左頁：天氣、行事曆、App、正在播放｜右頁：今日、App、家｜右緣：時間、狀態環、Dock、搜尋
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreImage/CoreImage.h>
#import <WebKit/WebKit.h>
#import <MediaPlayer/MediaPlayer.h>
#import <AVKit/AVKit.h>
#import <StoreKit/StoreKit.h>
#import <objc/message.h>
#import <ifaddrs.h>
#import <arpa/inet.h>
#import <sys/socket.h>
#import <fcntl.h>
#import <dlfcn.h>
#import "duo_wallpaper.h"
#import "SoloConfig.h"
#import "SoloPlace.h"

#define kDeskPanelBase SMServer()   // 自己的伺服器，在 config.json 設定

#define RGBA(r, g, b, a) [UIColor colorWithRed:(r) / 255.0 green:(g) / 255.0 blue:(b) / 255.0 alpha:(a)]
#define RGB(r, g, b) [UIColor colorWithRed:(r)/255.0 green:(g)/255.0 blue:(b)/255.0 alpha:1]
#define WHITE(a) [UIColor colorWithWhite:1 alpha:(a)]

// ============================================================================
// 系統小工具
// ============================================================================
static BOOL SMOpenBundleID(NSString *bundleID) {
    if (!bundleID.length) return NO;
    Class cls = NSClassFromString(@"LSApplicationWorkspace");
    SEL defSel = NSSelectorFromString(@"defaultWorkspace");
    SEL openSel = NSSelectorFromString(@"openApplicationWithBundleID:");
    if (!cls || ![cls respondsToSelector:defSel]) return NO;
    id ws = ((id (*)(id, SEL))objc_msgSend)(cls, defSel);
    if (!ws || ![ws respondsToSelector:openSel]) return NO;
    return ((BOOL (*)(id, SEL, id))objc_msgSend)(ws, openSel, bundleID);
}

// ---- Spotify 留在背景：不切畫面把它叫醒，並請系統先別凍結它，選歌才送得到這台 iPad ----
@interface NSObject (SMSpotify)
+ (id)sharedService;
- (void)openApplication:(NSString *)b options:(NSDictionary *)o withResult:(void (^)(NSError *))r;
- (id)initWithBundleIdentifier:(NSString *)b flags:(unsigned)f reason:(unsigned)r name:(NSString *)n withHandler:(void (^)(BOOL))h;
- (BOOL)valid;
- (void)invalidate;
@end
static NSString *const kSpotify = @"com.spotify.client";
static id gSpotifyHold; static BOOL gSpotifyUsed, gSpotifyGuided;   // gSpotifyGuided：被引導使用模式擋下來
static NSMutableArray<void (^)(BOOL)> *gSpotifyWait; static NSInteger gSpotifyTurn;   // 同時好幾個人要叫醒，只叫一次
static void SMHoldSpotify(void (^done)(BOOL)) {   // 都在主執行緒叫；最多等 10 秒，一定會回話
    dlopen("/System/Library/PrivateFrameworks/AssertionServices.framework/AssertionServices", RTLD_NOW);
    dlopen("/System/Library/PrivateFrameworks/FrontBoardServices.framework/FrontBoardServices", RTLD_NOW);
    gSpotifyUsed = YES;
    if (gSpotifyHold && [gSpotifyHold valid]) { done(YES); return; }
    if (!gSpotifyWait) gSpotifyWait = [NSMutableArray array];
    [gSpotifyWait addObject:done]; if (gSpotifyWait.count > 1) return;
    NSInteger me = ++gSpotifyTurn;
    void (^end)(BOOL) = ^(BOOL ok) { dispatch_async(dispatch_get_main_queue(), ^{ if (me != gSpotifyTurn) return; gSpotifyTurn++; NSArray *w = [gSpotifyWait copy]; [gSpotifyWait removeAllObjects]; for (void (^f)(BOOL) in w) f(ok); }); };
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ end(NO); });
    id sv = [NSClassFromString(@"FBSSystemService") sharedService]; if (!sv) { end(NO); return; }
    [sv openApplication:kSpotify options:@{ @"__ActivateSuspended": @YES } withResult:^(NSError *e) {
        dispatch_async(dispatch_get_main_queue(), ^{
            gSpotifyGuided = e && UIAccessibilityIsGuidedAccessEnabled();
            if (e) NSLog(@"miniDuo：叫醒 Spotify 失敗 %@", e);
            if (e && !gSpotifyGuided) { end(NO); return; }   // 引導使用模式不准開別的 App，但 Spotify 本來就開著的話還是留得住
            [gSpotifyHold invalidate];
            gSpotifyHold = [[NSClassFromString(@"BKSProcessAssertion") alloc] initWithBundleIdentifier:kSpotify flags:0xF reason:1 name:@"miniDuo" withHandler:^(BOOL ok) { end(ok); }];
            if (!gSpotifyHold) end(NO);
        });
    }];
}
static NSString *SMSpotifyWhy(void) { return gSpotifyGuided ? @"引導使用模式擋住了：先關掉它、開一次 Spotify，再打開引導使用模式" : @"Spotify 叫不醒，先確認有裝、有登入"; }
static void SMReleaseSpotify(void) { [gSpotifyHold invalidate]; gSpotifyHold = nil; }   // 正在放歌時 Spotify 自己會留著

// 讀系統裡真正的 App 圖示
static UIImage *SMAppIcon(NSString *bundleID) {
    SEL sel = NSSelectorFromString(@"_applicationIconImageForBundleIdentifier:format:scale:");
    if (![UIImage respondsToSelector:sel]) return nil;
    return ((UIImage *(*)(id, SEL, id, int, CGFloat))objc_msgSend)([UIImage class], sel, bundleID, 2, 2.0);
}

static NSString *SMGetWiFiIP(void) {
    NSString *address = @"--";
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list) == 0) {
        for (struct ifaddrs *t = list; t; t = t->ifa_next) {
            if (!t->ifa_addr || t->ifa_addr->sa_family != AF_INET || strcmp(t->ifa_name, "en0")) continue;
            char buf[INET_ADDRSTRLEN];
            if (inet_ntop(AF_INET, &((struct sockaddr_in *)t->ifa_addr)->sin_addr, buf, sizeof(buf)))
                address = [NSString stringWithUTF8String:buf];
        }
        freeifaddrs(list);
    }
    return address;
}

// 連續曲率圓角（iOS 12 只有私有屬性）
static void SMRound(CALayer *layer, CGFloat r) {
    layer.cornerRadius = r;
    SEL sel = NSSelectorFromString(@"setContinuousCorners:");
    if ([layer respondsToSelector:sel]) ((void (*)(id, SEL, BOOL))objc_msgSend)(layer, sel, YES);
}

static UILabel *SMLabel(CGFloat size, UIFontWeight weight, CGFloat alpha) {
    UILabel *l = [[UILabel alloc] init];
    l.font = [UIFont systemFontOfSize:size weight:weight];
    l.textColor = WHITE(alpha);
    return l;
}

// ============================================================================
// 圖示（100 單位座標，實心為主）
// ============================================================================
typedef NS_ENUM(NSInteger, SMGlyph) {
    SMGlyphNone = 0, SMGlyphPanel, SMGlyphRemote, SMGlyphQueue, SMGlyphBall, SMGlyphChart,
    SMGlyphFilm, SMGlyphCase, SMGlyphMoon, SMGlyphLamp, SMGlyphSun, SMGlyphAwake,
    SMGlyphPlay, SMGlyphPause, SMGlyphNext, SMGlyphPrev, SMGlyphMinus, SMGlyphPlus,
    SMGlyphBack, SMGlyphChevron, SMGlyphNote, SMGlyphApp, SMGlyphWifi, SMGlyphSearch, SMGlyphCloud, SMGlyphRain, SMGlyphBolt, SMGlyphFlag,
    SMGlyphAir, SMGlyphBT, SMGlyphPower, SMGlyphSpeaker, SMGlyphMute, SMGlyphQR, SMGlyphTimer, SMGlyphCamera, SMGlyphBattery, SMGlyphHeart, SMGlyphSignal
};

static void SMTri(CGFloat x, CGFloat y, CGFloat w, CGFloat h) {   // 圓角三角形，朝右；w 給負值朝左
    UIBezierPath *p = [UIBezierPath bezierPath];
    [p moveToPoint:CGPointMake(x, y)];
    [p addLineToPoint:CGPointMake(x + w, y + h / 2)];
    [p addLineToPoint:CGPointMake(x, y + h)];
    [p closePath];
    p.lineWidth = 7; p.lineJoinStyle = kCGLineJoinRound;
    [p fill]; [p stroke];
}
static void SMBox(CGFloat x, CGFloat y, CGFloat w, CGFloat h, CGFloat r) {
    [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(x, y, w, h) cornerRadius:r] fill];
}
static void SMDot(CGFloat x, CGFloat y, CGFloat r) {
    [[UIBezierPath bezierPathWithArcCenter:CGPointMake(x, y) radius:r startAngle:0 endAngle:M_PI * 2 clockwise:YES] fill];
}
static void SMLine(const CGFloat *pts, int n, CGFloat width) {
    UIBezierPath *p = [UIBezierPath bezierPath];
    [p moveToPoint:CGPointMake(pts[0], pts[1])];
    for (int i = 1; i < n; i++) [p addLineToPoint:CGPointMake(pts[i * 2], pts[i * 2 + 1])];
    p.lineWidth = width; p.lineCapStyle = kCGLineCapRound; p.lineJoinStyle = kCGLineJoinRound;
    [p stroke];
}

static void SMDrawGlyph(SMGlyph g, CGRect rect, UIColor *tint) {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, rect.origin.x, rect.origin.y);
    CGContextScaleCTM(c, rect.size.width / 100, rect.size.height / 100);
    CGContextBeginTransparencyLayer(c, NULL);   // 讓挖空只影響圖示本身
    [tint set];
    switch (g) {
        case SMGlyphPanel:
            SMBox(12, 14, 34, 42, 9); SMBox(54, 14, 34, 26, 9);
            SMBox(12, 64, 34, 22, 9); SMBox(54, 48, 34, 38, 9);
            break;
        case SMGlyphRemote:
            SMBox(30, 6, 40, 88, 17);
            CGContextSetBlendMode(c, kCGBlendModeClear);
            SMDot(50, 30, 12); SMDot(41, 56, 4.5); SMDot(59, 56, 4.5); SMDot(41, 72, 4.5); SMDot(59, 72, 4.5);
            break;
        case SMGlyphQueue: {
            const CGFloat a[] = {12, 26, 54, 26}, b[] = {12, 46, 54, 46}, d[] = {12, 66, 36, 66}, s[] = {76, 74, 76, 24, 90, 32};
            SMLine(a, 2, 9); SMLine(b, 2, 9); SMLine(d, 2, 9); SMLine(s, 3, 8);
            SMDot(66, 75, 13);
            break;
        }
        case SMGlyphBall: {
            SMDot(50, 50, 42);
            CGContextSetBlendMode(c, kCGBlendModeClear);
            const CGFloat v[] = {50, 0, 50, 100}, h[] = {0, 50, 100, 50};
            SMLine(v, 2, 5); SMLine(h, 2, 5);
            for (int i = 0; i < 2; i++) {
                UIBezierPath *arc = [UIBezierPath bezierPathWithArcCenter:CGPointMake(i ? 104 : -4, 50) radius:36 startAngle:0 endAngle:M_PI * 2 clockwise:YES];
                arc.lineWidth = 5; [arc stroke];
            }
            break;
        }
        case SMGlyphChart: {
            const CGFloat a[] = {10, 72, 32, 48, 50, 60, 88, 22}, b[] = {64, 20, 89, 20, 89, 45};
            SMLine(a, 4, 9); SMLine(b, 3, 9);
            break;
        }
        case SMGlyphFilm:
            SMBox(8, 20, 84, 60, 12);
            CGContextSetBlendMode(c, kCGBlendModeClear);
            SMTri(43, 37, 21, 26);
            break;
        case SMGlyphCase: {
            UIBezierPath *h = [UIBezierPath bezierPathWithRoundedRect:CGRectMake(35, 15, 30, 24) cornerRadius:7];
            h.lineWidth = 8; [h stroke];
            SMBox(8, 28, 84, 56, 12);
            CGContextSetBlendMode(c, kCGBlendModeClear);
            SMBox(8, 53, 34, 5, 0); SMBox(58, 53, 34, 5, 0);
            break;
        }
        case SMGlyphMoon:
            SMDot(47, 53, 38);
            CGContextSetBlendMode(c, kCGBlendModeClear);
            SMDot(65, 38, 31);
            break;
        case SMGlyphLamp: {
            UIBezierPath *s = [UIBezierPath bezierPath];
            [s moveToPoint:CGPointMake(34, 14)]; [s addLineToPoint:CGPointMake(66, 14)];
            [s addLineToPoint:CGPointMake(84, 52)]; [s addLineToPoint:CGPointMake(16, 52)]; [s closePath];
            s.lineWidth = 8; s.lineJoinStyle = kCGLineJoinRound; [s fill]; [s stroke];
            const CGFloat a[] = {50, 56, 50, 86}, b[] = {32, 88, 68, 88};
            SMLine(a, 2, 8); SMLine(b, 2, 8);
            break;
        }
        case SMGlyphSun:
            SMDot(50, 50, 18);
            for (int i = 0; i < 8; i++) {
                CGFloat a = i * M_PI / 4;
                const CGFloat r[] = {50 + cos(a) * 31, 50 + sin(a) * 31, 50 + cos(a) * 42, 50 + sin(a) * 42};
                SMLine(r, 2, 8);
            }
            break;
        case SMGlyphAwake: {   // 眼睛：螢幕常亮
            UIBezierPath *e = [UIBezierPath bezierPath];
            [e moveToPoint:CGPointMake(6, 50)];
            [e addQuadCurveToPoint:CGPointMake(94, 50) controlPoint:CGPointMake(50, -4)];
            [e addQuadCurveToPoint:CGPointMake(6, 50) controlPoint:CGPointMake(50, 104)];
            [e fill];
            CGContextSetBlendMode(c, kCGBlendModeClear); SMDot(50, 50, 18);
            CGContextSetBlendMode(c, kCGBlendModeNormal); SMDot(50, 50, 10);
            break;
        }
        case SMGlyphPlay:  SMTri(28, 17, 54, 66); break;
        case SMGlyphPause: SMBox(24, 15, 19, 70, 6); SMBox(57, 15, 19, 70, 6); break;
        case SMGlyphNext:  SMTri(10, 27, 36, 46); SMTri(53, 27, 36, 46); break;
        case SMGlyphPrev:  SMTri(90, 27, -36, 46); SMTri(47, 27, -36, 46); break;
        case SMGlyphMinus: SMBox(18, 44, 64, 12, 6); break;
        case SMGlyphPlus:  SMBox(18, 44, 64, 12, 6); SMBox(44, 18, 12, 64, 6); break;
        case SMGlyphBack:    { const CGFloat a[] = {62, 18, 32, 50, 62, 82}; SMLine(a, 3, 11); break; }
        case SMGlyphChevron: { const CGFloat a[] = {38, 20, 66, 50, 38, 80}; SMLine(a, 3, 12); break; }
        case SMGlyphNote: {
            const CGFloat a[] = {38, 74, 38, 24, 78, 15, 78, 65}, b[] = {38, 35, 78, 26};
            SMLine(a, 4, 7); SMLine(b, 2, 9);
            SMDot(28, 75, 13); SMDot(68, 66, 13);
            break;
        }
        case SMGlyphApp: SMBox(20, 20, 60, 60, 15); break;
        case SMGlyphWifi:
            for (int i = 0; i < 2; i++) {
                UIBezierPath *a = [UIBezierPath bezierPathWithArcCenter:CGPointMake(50, 84) radius:i ? 62 : 38 startAngle:M_PI * 1.25 endAngle:M_PI * 1.75 clockwise:YES];
                a.lineWidth = 13; a.lineCapStyle = kCGLineCapRound; [a stroke];
            }
            SMDot(50, 78, 11);
            break;
        case SMGlyphSearch: {
            UIBezierPath *o = [UIBezierPath bezierPathWithArcCenter:CGPointMake(42, 42) radius:27 startAngle:0 endAngle:M_PI * 2 clockwise:YES];
            o.lineWidth = 8; [o stroke];
            const CGFloat a[] = {63, 63, 86, 86}; SMLine(a, 2, 9);
            break;
        }
        case SMGlyphCloud: case SMGlyphRain: case SMGlyphBolt: {
            CGFloat dy = g == SMGlyphCloud ? 10 : -6;
            SMDot(30, 52 + dy, 18); SMDot(52, 40 + dy, 24); SMDot(74, 53 + dy, 17); SMBox(16, 50 + dy, 70, 20, 10);
            if (g == SMGlyphRain) for (int i = 0; i < 3; i++) { const CGFloat a[] = {34 + i * 18, 76, 29 + i * 18, 90}; SMLine(a, 2, 6); }
            if (g == SMGlyphBolt) { const CGFloat a[] = {54, 70, 44, 82, 56, 82, 47, 96}; SMLine(a, 4, 6); }
            break;
        }
        case SMGlyphFlag: {   // 方格旗
            const CGFloat a[] = {16, 12, 16, 90}; SMLine(a, 2, 8);
            for (int y = 0; y < 4; y++) for (int x = 0; x < 5; x++) if ((x + y) % 2 == 0) SMBox(22 + x * 13.5, 12 + y * 13.5, 13.7, 13.7, 0);
            break;
        }
        case SMGlyphAir: {
            const CGFloat a[] = {14, 50, 86, 50}, b[] = {38, 14, 58, 50, 38, 86}, t[] = {12, 34, 21, 50, 12, 66};
            SMLine(a, 2, 13); SMLine(b, 3, 10); SMLine(t, 3, 7); break;
        }
        case SMGlyphBT: { const CGFloat a[] = {27, 31, 71, 69, 50, 88, 50, 12, 71, 31, 27, 69}; SMLine(a, 6, 7.5); break; }
        case SMGlyphPower: {
            UIBezierPath *a = [UIBezierPath bezierPathWithArcCenter:CGPointMake(50, 54) radius:33 startAngle:-M_PI * 0.30 endAngle:M_PI * 1.30 clockwise:YES]; a.lineWidth = 10; a.lineCapStyle = kCGLineCapRound; [a stroke];
            const CGFloat l[] = {50, 10, 50, 46}; SMLine(l, 2, 10); break;
        }
        case SMGlyphSpeaker: case SMGlyphMute: {
            CGFloat dx = g == SMGlyphMute ? 14 : 0; UIBezierPath *p = [UIBezierPath bezierPath]; [p moveToPoint:CGPointMake(10 + dx, 38)]; [p addLineToPoint:CGPointMake(26 + dx, 38)]; [p addLineToPoint:CGPointMake(48 + dx, 19)]; [p addLineToPoint:CGPointMake(48 + dx, 81)]; [p addLineToPoint:CGPointMake(26 + dx, 62)]; [p addLineToPoint:CGPointMake(10 + dx, 62)]; [p closePath]; p.lineWidth = 6; p.lineJoinStyle = kCGLineJoinRound; [p fill]; [p stroke];
            if (g == SMGlyphSpeaker) { for (int i = 0; i < 2; i++) { UIBezierPath *a = [UIBezierPath bezierPathWithArcCenter:CGPointMake(48, 50) radius:20 + i * 17 startAngle:-M_PI * 0.24 endAngle:M_PI * 0.24 clockwise:YES]; a.lineWidth = 7.5; a.lineCapStyle = kCGLineCapRound; [a stroke]; } }
            else { const CGFloat x[] = {16, 12, 88, 88}, y[] = {23, 7, 95, 83}; CGContextSetBlendMode(c, kCGBlendModeClear); SMLine(y, 2, 9); CGContextSetBlendMode(c, kCGBlendModeNormal); SMLine(x, 2, 8); }
            break;
        }
        case SMGlyphQR:
            for (int i = 0; i < 4; i++) { CGFloat x = i % 2 ? 90 : 10, y = i / 2 ? 90 : 10, sx = i % 2 ? -1 : 1, sy = i / 2 ? -1 : 1; const CGFloat a[] = {x, y + 20 * sy, x, y, x + 20 * sx, y}; SMLine(a, 3, 8); }
            SMBox(27, 27, 20, 20, 4); SMBox(53, 27, 20, 20, 4); SMBox(27, 53, 20, 20, 4); SMBox(53, 53, 9, 9, 2); SMBox(64, 64, 9, 9, 2); break;
        case SMGlyphTimer: {
            UIBezierPath *o = [UIBezierPath bezierPathWithArcCenter:CGPointMake(50, 50) radius:36 startAngle:0 endAngle:M_PI * 2 clockwise:YES]; o.lineWidth = 9; [o stroke];
            const CGFloat a[] = {50, 28, 50, 52, 64, 60}; SMLine(a, 3, 8); break;
        }
        case SMGlyphCamera:
            SMBox(8, 27, 84, 56, 13); SMBox(32, 16, 36, 24, 9); CGContextSetBlendMode(c, kCGBlendModeClear); SMDot(50, 54, 20); CGContextSetBlendMode(c, kCGBlendModeNormal); SMDot(50, 54, 13); break;
        case SMGlyphBattery: SMBox(6, 28, 78, 44, 12); SMBox(88, 41, 7, 18, 3); break;
        case SMGlyphHeart: {
            UIBezierPath *h = [UIBezierPath bezierPath]; [h moveToPoint:CGPointMake(50, 86)]; [h addCurveToPoint:CGPointMake(10, 36) controlPoint1:CGPointMake(28, 70) controlPoint2:CGPointMake(10, 56)]; [h addCurveToPoint:CGPointMake(50, 30) controlPoint1:CGPointMake(10, 12) controlPoint2:CGPointMake(40, 8)];
            [h addCurveToPoint:CGPointMake(90, 36) controlPoint1:CGPointMake(60, 8) controlPoint2:CGPointMake(90, 12)]; [h addCurveToPoint:CGPointMake(50, 86) controlPoint1:CGPointMake(90, 56) controlPoint2:CGPointMake(72, 70)]; [h fill]; break;
        }
        case SMGlyphSignal:
            SMDot(50, 44, 9); { const CGFloat a[] = {50, 48, 50, 88}; SMLine(a, 2, 8); }
            for (int i = 0; i < 4; i++) { CGFloat m = i % 2 ? M_PI : 0, rr = i / 2 ? 40 : 23; UIBezierPath *a = [UIBezierPath bezierPathWithArcCenter:CGPointMake(50, 44) radius:rr startAngle:m - M_PI * 0.25 endAngle:m + M_PI * 0.25 clockwise:YES]; a.lineWidth = 7.5; a.lineCapStyle = kCGLineCapRound; [a stroke]; }
            break;
        default: break;
    }
    CGContextEndTransparencyLayer(c);
    CGContextRestoreGState(c);
}

static UIImage *SMGlyphImage(SMGlyph g, CGFloat size, UIColor *tint) {
    UIGraphicsBeginImageContextWithOptions(CGSizeMake(size, size), NO, 0);
    SMDrawGlyph(g, CGRectMake(0, 0, size, size), tint);
    UIImage *img = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return img;
}

// 面板分頁用的彩色圖示：上淺下深的漸層＋白色圖形
static UIImage *SMTileIcon(SMGlyph g, UIColor *top, UIColor *bottom, CGFloat size) {
    UIGraphicsBeginImageContextWithOptions(CGSizeMake(size, size), YES, 0);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGGradientRef gr = CGGradientCreateWithColors(cs, (__bridge CFArrayRef)@[(id)top.CGColor, (id)bottom.CGColor], NULL);
    CGContextDrawLinearGradient(UIGraphicsGetCurrentContext(), gr, CGPointZero, CGPointMake(0, size), 0);
    CGGradientRelease(gr); CGColorSpaceRelease(cs);
    SMDrawGlyph(g, CGRectInset(CGRectMake(0, 0, size, size), size * 0.22, size * 0.22), [UIColor whiteColor]);
    UIImage *img = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return img;
}

// 圖示裁成圓角並描一圈受光邊，跟 Duo 的玻璃圖示同一種質感
static UIImage *SMRimmed(UIImage *src, CGFloat size) {
    UIGraphicsBeginImageContextWithOptions(CGSizeMake(size, size), NO, 0);
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGRect r = CGRectMake(0, 0, size, size);
    UIBezierPath *p = [UIBezierPath bezierPathWithRoundedRect:r cornerRadius:size * 0.255];
    [p addClip];
    [src drawInRect:r];
    p.lineWidth = 2;   // 裁切後剩 1pt
    CGContextAddPath(c, p.CGPath); CGContextSetLineWidth(c, 2); CGContextReplacePathWithStrokedPath(c); CGContextClip(c);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGFloat loc[] = {0, 0.4, 0.75, 1};
    CGGradientRef g = CGGradientCreateWithColors(cs, (__bridge CFArrayRef)@[(id)WHITE(0.55).CGColor, (id)WHITE(0.10).CGColor, (id)WHITE(0.05).CGColor, (id)WHITE(0.32).CGColor], loc);
    CGContextDrawLinearGradient(c, g, CGPointZero, CGPointMake(size, size), 0);
    CGGradientRelease(g); CGColorSpaceRelease(cs);
    UIImage *img = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return img;
}

static UIImage *SMCalendarIcon(CGFloat size) {
    NSDate *now = [NSDate date];
    NSDateFormatter *f = [[NSDateFormatter alloc] init];
    f.locale = [NSLocale localeWithLocaleIdentifier:@"zh_HK"]; f.dateFormat = @"EEEE";
    NSString *wk = [f stringFromDate:now];
    NSString *day = [NSString stringWithFormat:@"%ld", (long)[[NSCalendar currentCalendar] component:NSCalendarUnitDay fromDate:now]];
    UIGraphicsBeginImageContextWithOptions(CGSizeMake(size, size), YES, 0);
    [[UIColor whiteColor] setFill]; UIRectFill(CGRectMake(0, 0, size, size));
    NSDictionary *a = @{ NSFontAttributeName: [UIFont systemFontOfSize:size * 0.165 weight:UIFontWeightSemibold], NSForegroundColorAttributeName: RGB(255, 59, 48) };
    NSDictionary *b = @{ NSFontAttributeName: [UIFont systemFontOfSize:size * 0.56 weight:UIFontWeightRegular], NSForegroundColorAttributeName: [UIColor blackColor] };
    CGSize sa = [wk sizeWithAttributes:a], sb = [day sizeWithAttributes:b];
    [wk drawAtPoint:CGPointMake((size - sa.width) / 2, size * 0.10) withAttributes:a];
    [day drawAtPoint:CGPointMake((size - sb.width) / 2, size * 0.26) withAttributes:b];
    UIImage *img = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return img;
}

// ============================================================================
// 桌布：自己畫的天空＋山，另存一張模糊版給玻璃用（A7 不跑即時模糊）
// ============================================================================
static UIImage *SMWallpaper(CGSize size, NSArray<UIColor *> *sky, UIColor *ridge, BOOL stars) {
    UIGraphicsBeginImageContextWithOptions(size, YES, 0);
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGFloat w = size.width, h = size.height;
    NSMutableArray *cg = [NSMutableArray array];
    for (UIColor *u in sky) [cg addObject:(id)u.CGColor];
    CGFloat loc[] = {0, 0.38, 0.66, 0.86};
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGGradientRef gr = CGGradientCreateWithColors(cs, (__bridge CFArrayRef)cg, loc);
    CGContextDrawLinearGradient(c, gr, CGPointZero, CGPointMake(0, h), kCGGradientDrawsAfterEndLocation);
    CGGradientRelease(gr); CGColorSpaceRelease(cs);

    if (stars) {
        srand48(7);
        for (int i = 0; i < 90; i++) {
            CGFloat y = pow(drand48(), 1.6) * h * 0.55, r = 0.4 + drand48() * 0.7;
            CGContextSetRGBFillColor(c, 1, 1, 1, (0.25 + drand48() * 0.5) * (1 - y / (h * 0.62)));
            CGContextFillEllipseInRect(c, CGRectMake(drand48() * w, y, r * 2, r * 2));
        }
    }
    CGFloat hue, sat, bri, al;
    [ridge getHue:&hue saturation:&sat brightness:&bri alpha:&al];
    for (int k = 0; k < 3; k++) {   // 遠到近三層山
        UIBezierPath *p = [UIBezierPath bezierPath];
        [p moveToPoint:CGPointMake(0, h)];
        CGFloat base = h * (0.755 + k * 0.075);
        for (CGFloat x = 0; x <= w + 4; x += 4) {
            CGFloat t = x / w;
            CGFloat y = base - h * 0.050 * sin(t * (5.0 + k * 1.7) + k * 2.1)
                             - h * 0.022 * sin(t * (13 + k * 4) + k)
                             - h * 0.006 * sin(t * (41 + k * 9));
            [p addLineToPoint:CGPointMake(x, y)];
        }
        [p addLineToPoint:CGPointMake(w, h)]; [p closePath];
        [[UIColor colorWithHue:hue saturation:sat brightness:bri * (1.0 - k * 0.32) alpha:1] setFill];
        [p fill];
    }
    UIImage *img = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return img;
}

static UIImage *SMDuoWallpaper(CGSize size) {
    UIGraphicsBeginImageContextWithOptions(size, YES, 0);
    SMDrawDuo(UIGraphicsGetCurrentContext(), size.width, size.height);
    UIImage *img = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return img;
}

static UIImage *SMBlurred(UIImage *src) {
    CGSize s = CGSizeMake(256, 192);
    UIGraphicsBeginImageContextWithOptions(s, YES, 1);
    [src drawInRect:CGRectMake(0, 0, s.width, s.height)];
    UIImage *small = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    CIImage *in = [CIImage imageWithCGImage:small.CGImage];
    CIImage *out = [[in imageByClampingToExtent] imageByApplyingFilter:@"CIGaussianBlur" withInputParameters:@{ kCIInputRadiusKey: @7 }];
    CGImageRef cg = [[CIContext contextWithOptions:@{ kCIContextUseSoftwareRenderer: @YES }] createCGImage:out fromRect:in.extent];
    if (!cg) return small;
    UIImage *img = [UIImage imageWithCGImage:cg];
    CGImageRelease(cg);
    return img;
}

// ============================================================================
// 玻璃底
// ============================================================================
@interface SMGlass : UIView
@property (nonatomic, assign) CGFloat radius;
@property (nonatomic, assign) BOOL plain;
- (void)setWallpaper:(UIImage *)blurred in:(UIView *)root;
- (void)setWallpaper:(UIImage *)img rect:(CGRect)f of:(CGSize)s;
@property (nonatomic, assign) BOOL lit;   // 控制中心用的亮邊玻璃
@end
@implementation SMGlass {
    CALayer *_lens; CAShapeLayer *_lensMask, *_glowMask; CAGradientLayer *_glow;   // lit 才有
    CALayer *_back, *_tint;
    CAGradientLayer *_edge;
    CAShapeLayer *_edgeMask;
}
- (instancetype)initWithRadius:(CGFloat)r tint:(UIColor *)tint {
    if ((self = [super initWithFrame:CGRectZero])) {
        _radius = r;
        _back = [CALayer layer]; _back.masksToBounds = YES; SMRound(_back, r);
        _tint = [CALayer layer]; _tint.backgroundColor = tint.CGColor;
        [_back addSublayer:_tint];
        _edge = [CAGradientLayer layer];   // 邊緣受光：左上亮、中段暗、右下微亮
        _edge.colors = @[(id)WHITE(0.50).CGColor, (id)WHITE(0.10).CGColor, (id)WHITE(0.08).CGColor, (id)WHITE(0.30).CGColor];
        _edge.locations = @[@0, @0.35, @0.7, @1];
        _edge.startPoint = CGPointZero; _edge.endPoint = CGPointMake(1, 1);
        _edgeMask = [CAShapeLayer layer];
        _edgeMask.fillColor = nil; _edgeMask.strokeColor = [UIColor blackColor].CGColor; _edgeMask.lineWidth = 1;
        _edge.mask = _edgeMask;
        [self.layer addSublayer:_back];
        [self.layer addSublayer:_edge];
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    _back.frame = _tint.frame = _edge.frame = _edgeMask.frame = self.bounds;
    CGRect e = CGRectInset(self.bounds, 0.5, 0.5);
    if (_plain && e.size.width >= _radius * 2 - 1 && e.size.height >= _radius * 2 - 1) {   // 窄長的 Dock 用正圓角，兩層才會貼齊
        CGFloat r = MIN(_radius - 0.5, MIN(e.size.width, e.size.height) / 2);
        CGPathRef path = CGPathCreateWithRoundedRect(e, r, r, NULL);
        _edgeMask.path = path; CGPathRelease(path);
    } else _edgeMask.path = [UIBezierPath bezierPathWithRoundedRect:e cornerRadius:_radius - 0.5].CGPath;
    if (_lens) { _lens.frame = _lensMask.frame = _glow.frame = _glowMask.frame = self.bounds; _lensMask.path = _glowMask.path = _edgeMask.path; }
    [CATransaction commit];
}
- (void)setLit:(BOOL)lit {   // 控制中心的玻璃：邊緣把外面的顏色折進來、亮邊、內側一圈柔光
    _lit = lit; if (!lit || _lens) return;
    _lens = [CALayer layer]; _lensMask = [CAShapeLayer layer]; _lensMask.fillColor = nil; _lensMask.strokeColor = [UIColor blackColor].CGColor; _lensMask.lineWidth = 9; _lens.mask = _lensMask; [_back insertSublayer:_lens below:_tint];
    _glow = [CAGradientLayer layer]; _glow.colors = @[(id)WHITE(0.26).CGColor, (id)WHITE(0.07).CGColor, (id)WHITE(0.05).CGColor, (id)WHITE(0.18).CGColor]; _glow.locations = @[@0, @0.4, @0.65, @1]; _glow.startPoint = CGPointZero; _glow.endPoint = CGPointMake(1, 1);
    _glowMask = [CAShapeLayer layer]; _glowMask.fillColor = nil; _glowMask.strokeColor = [UIColor blackColor].CGColor; _glowMask.lineWidth = 5; _glow.mask = _glowMask; [_back addSublayer:_glow];
    _edge.colors = @[(id)WHITE(0.92).CGColor, (id)WHITE(0.34).CGColor, (id)WHITE(0.26).CGColor, (id)WHITE(0.74).CGColor]; _edgeMask.lineWidth = 1.2; [self setNeedsLayout];
}
- (void)setPlain:(BOOL)plain {
    _plain = plain;
    SEL sel = NSSelectorFromString(@"setContinuousCorners:");
    if ([_back respondsToSelector:sel]) ((void (*)(id, SEL, BOOL))objc_msgSend)(_back, sel, !plain);
    [self setNeedsLayout];
}
- (void)setWallpaper:(UIImage *)img in:(UIView *)root { [self setWallpaper:img rect:[self convertRect:self.bounds toView:root] of:root.bounds.size]; }
- (void)setWallpaper:(UIImage *)img rect:(CGRect)f of:(CGSize)s {
    if (s.width <= 0) return;
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    _back.contents = (id)img.CGImage;
    _back.contentsRect = CGRectMake(f.origin.x / s.width, f.origin.y / s.height, f.size.width / s.width, f.size.height / s.height);
    if (_lens) { CGRect o = CGRectInset(_back.contentsRect, -14 / s.width, -14 / s.height); _lens.contents = (id)img.CGImage; _lens.contentsRect = o; }   // 取大一圈的範圍縮進來
    [CATransaction commit];
}
@end

// ============================================================================
// 會縮放的按鈕底、圓形按鈕、App 圖示
// ============================================================================
@interface SMPress : UIControl
@property (nonatomic) BOOL gone;   // 收起來了：放開手指的回彈不能把它變回看得見
@end
@implementation SMPress
- (void)setHighlighted:(BOOL)h {
    [super setHighlighted:h];
    [UIView animateWithDuration:h ? 0.12 : 0.35 delay:0 usingSpringWithDamping:h ? 1 : 0.62 initialSpringVelocity:0
                        options:UIViewAnimationOptionAllowUserInteraction | UIViewAnimationOptionBeginFromCurrentState
                     animations:^{ CGFloat k = h ? 0.92 : 1; self.transform = CGAffineTransformMakeScale(self.transform.a < 0 ? -k : k, k); self.alpha = self->_gone ? 0 : h ? 0.75 : 1; }   // 左右翻過的（下個月）要維持翻過
                     completion:nil];
}
@end

static UIImage *SMSym(NSString *n, CGFloat s, UIColor *c) {   // 單色符號（icons/sym_*，原稿是 icons/src/symbols.py）；s 是方框
    static NSCache *memo; if (!memo) memo = [[NSCache alloc] init]; NSString *key = [NSString stringWithFormat:@"%@|%.1f|%@", n, s, c]; UIImage *had = [memo objectForKey:key]; if (had) return had;
    UIImage *i = [UIImage imageNamed:[@"sym_" stringByAppendingString:[n stringByReplacingOccurrencesOfString:@"." withString:@"_"]]]; if (!i || s <= 0) return nil;
    had = [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(s, s)] imageWithActions:^(UIGraphicsImageRendererContext *x) { [c setFill]; UIRectFill(CGRectMake(0, 0, s, s)); [i drawInRect:CGRectMake(0, 0, s, s) blendMode:kCGBlendModeDestinationIn alpha:1]; }]; [memo setObject:had forKey:key]; return had;
}
@interface SMRoundBtn : SMPress
@property (nonatomic, copy) NSString *sym;   // 有就用 icons/ 裡的符號，不用程式畫的
@property (nonatomic, strong) UIColor *onInk;   // 打開時圖示的顏色
@property (nonatomic, copy) NSString *word;   // 有字就是膠囊：圖示＋字
@property (nonatomic, strong) UIColor *onColor, *idle;
@property (nonatomic, assign) BOOL on;
@property (nonatomic, assign) CGFloat scale;
- (void)setGlyph:(SMGlyph)g;
@end
@implementation SMRoundBtn { UIImageView *_iv; UILabel *_wl; SMGlyph _g; }
+ (instancetype)glyph:(SMGlyph)g scale:(CGFloat)s name:(NSString *)name target:(id)t action:(SEL)a {
    SMRoundBtn *b = [[self alloc] init];
    b->_g = g; b->_scale = s;
    b->_iv = [[UIImageView alloc] init];
    b.backgroundColor = WHITE(0.16);
    b.accessibilityLabel = name; b.isAccessibilityElement = YES;
    [b addSubview:b->_iv];
    [b addTarget:t action:a forControlEvents:UIControlEventTouchUpInside];
    return b;
}
- (void)setGlyph:(SMGlyph)g { if (_g != g) { _g = g; [self paint]; } }
- (void)setWord:(NSString *)w {
    _word = [w copy]; if (!_wl) { _wl = SMLabel(15, UIFontWeightBold, 1); [self addSubview:_wl]; }
    _wl.text = w; [self setNeedsLayout];
}
- (void)setOn:(BOOL)on { if (_on == on && _iv.image) return; _on = on; [self paint]; }
- (void)setSym:(NSString *)n { if ([_sym isEqual:n]) return; _sym = [n copy]; [self paint]; }
- (void)paint {
    CGFloat s = floor(MIN(self.bounds.size.width, self.bounds.size.height) * _scale);
    if (s <= 0) return;
    self.backgroundColor = _on ? (_onColor ?: [UIColor whiteColor]) : (_idle ?: WHITE(0.16));
    BOOL dark = _on && (!_onColor || [_onColor isEqual:[UIColor whiteColor]]);
    UIColor *ink = _on && _onInk ? _onInk : dark ? [UIColor colorWithWhite:0.08 alpha:1] : [UIColor whiteColor]; _iv.image = _sym ? SMSym(_sym, s, ink) : SMGlyphImage(_g, s, ink); _wl.textColor = ink;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, s = floor(MIN(w, h) * _scale);
    self.layer.cornerRadius = MIN(w, h) / 2;
    CGFloat tw = _wl ? ceil([_wl sizeThatFits:CGSizeMake(w, h)].width) : 0, gap = s > 0 ? 7 : 0, x = (w - s - (tw ? tw + gap : 0)) / 2;
    _iv.frame = CGRectMake(x, (h - s) / 2, s, s); _wl.frame = CGRectMake(x + s + gap, 0, tw, h);
    if (!_iv.image || _iv.image.size.width != s) [self paint];
}
@end

@interface SMAppView : SMPress
@property (nonatomic, copy) NSDictionary *item;
- (void)refreshCalendar;
- (void)bare:(BOOL)on;   // 藏名稱
@end
@implementation SMAppView { UIImageView *_iv; UILabel *_lbl; CGFloat _size; }
- (instancetype)initWithItem:(NSDictionary *)item size:(CGFloat)size label:(BOOL)label {
    if ((self = [super init])) {
        _item = [item copy]; _size = size;
        UIImage *img = item[@"icon"] ? [UIImage imageNamed:item[@"icon"]] : nil;   // icons/ 裡自己畫的圖，原稿在 icons/src/
        if (!img) img = item[@"glyph"] ? SMTileIcon([item[@"glyph"] integerValue], item[@"top"], item[@"bottom"], size) : SMAppIcon(item[@"id"]);
        _iv = [[UIImageView alloc] initWithImage:img ?: SMTileIcon(SMGlyphApp, RGB(150, 154, 166), RGB(96, 100, 112), size)];
        _iv.contentMode = UIViewContentModeScaleAspectFill;
        _iv.clipsToBounds = YES;
        _iv.image = SMRimmed(_iv.image, size);
        [self addSubview:_iv];
        if (label) {
            _lbl = SMLabel(13, UIFontWeightMedium, 1);
            _lbl.text = item[@"title"]; _lbl.textAlignment = NSTextAlignmentCenter;
            _lbl.layer.shadowOpacity = 0.55; _lbl.layer.shadowRadius = 3; _lbl.layer.shadowOffset = CGSizeMake(0, 1);
            _lbl.layer.shouldRasterize = YES; _lbl.layer.rasterizationScale = 2;
            [self addSubview:_lbl];
        }
        self.isAccessibilityElement = YES; self.accessibilityLabel = item[@"title"];
        [self refreshCalendar];
    }
    return self;
}
- (void)bare:(BOOL)on { _lbl.hidden = on; }
- (void)refreshCalendar { if ([_item[@"id"] isEqual:@"com.apple.mobilecal"]) _iv.image = SMRimmed(SMCalendarIcon(_size), _size); }
- (void)layoutSubviews {
    [super layoutSubviews];
    _iv.frame = CGRectMake((self.bounds.size.width - _size) / 2, 0, _size, _size);
    _lbl.frame = CGRectMake(-14, _size + 5, self.bounds.size.width + 28, 17);
}
@end

// ============================================================================
// 右上狀態環：弧線＝電量，中間 Wi-Fi，下方四點＝有沒有連到伺服器
// ============================================================================
@interface SMStatusRing : SMPress
@property (nonatomic, assign) CGFloat level;
@property (nonatomic, assign) BOOL charging, linked;
- (NSString *)summary;
@end
@implementation SMStatusRing
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) { self.backgroundColor = [UIColor clearColor]; self.isAccessibilityElement = YES; _level = -1; }
    return self;
}
- (NSString *)summary { return [NSString stringWithFormat:@"電量 %d%%%@", (int)lround(MAX(0, _level) * 100), _charging ? @"，充電中" : @""]; }
- (void)setLevel:(CGFloat)v charging:(BOOL)c linked:(BOOL)k {
    if (v == _level && c == _charging && k == _linked) return;
    _level = v; _charging = c; _linked = k;
    self.accessibilityLabel = [[self summary] stringByAppendingString:@"，點一下打開控制中心"];
    [self setNeedsDisplay];
}
- (void)drawRect:(CGRect)r {
    CGPoint c = CGPointMake(r.size.width / 2, r.size.height / 2);
    CGFloat R = 21, a0 = M_PI * 0.825, sweep = M_PI * 1.35;
    UIBezierPath *bg = [UIBezierPath bezierPathWithArcCenter:c radius:R startAngle:a0 endAngle:a0 + sweep clockwise:YES];
    bg.lineWidth = 3.4; bg.lineCapStyle = kCGLineCapRound; [WHITE(0.32) setStroke]; [bg stroke];
    UIBezierPath *fg = [UIBezierPath bezierPathWithArcCenter:c radius:R startAngle:a0 endAngle:a0 + sweep * MAX(0.02, _level) clockwise:YES];
    fg.lineWidth = 3.4; fg.lineCapStyle = kCGLineCapRound;
    [(_level <= 0.2 && !_charging ? RGB(255, 69, 58) : [UIColor whiteColor]) setStroke]; [fg stroke];
    SMDrawGlyph(SMGlyphWifi, CGRectMake(c.x - 11, c.y - 12, 22, 22), WHITE(_linked ? 1 : 0.35));
    [WHITE(_linked ? 1 : 0.35) setFill];
    for (int i = 0; i < 4; i++) {
        CGFloat a = M_PI * (0.665 - i * 0.11);
        SMDot(c.x + cos(a) * R, c.y + sin(a) * R, 2.2);
    }
}
@end

// ============================================================================
// StandBy 風格指針時鐘
// ============================================================================
@interface SMClock : UIView
@end
@implementation SMClock { CAShapeLayer *_h, *_m, *_s; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        self.backgroundColor = [UIColor blackColor];
        CGFloat k = f.size.width / 180;
        _h = [self hand:0.40 stem:0.11 width:5.8 * k color:[UIColor whiteColor]];
        _m = [self hand:0.72 stem:0.11 width:4.8 * k color:[UIColor whiteColor]];
        _s = [self hand:0.80 stem:-0.16 width:1.8 * k color:RGB(255, 159, 10)];
        CALayer *cap = [CALayer layer];
        cap.bounds = CGRectMake(0, 0, 9 * k, 9 * k); cap.cornerRadius = 4.5 * k; cap.position = CGPointMake(f.size.width / 2, f.size.height / 2);
        cap.backgroundColor = [UIColor blackColor].CGColor; cap.borderWidth = 2.5 * k; cap.borderColor = RGB(255, 159, 10).CGColor;
        [self.layer addSublayer:cap];
    }
    return self;
}
- (CAShapeLayer *)hand:(CGFloat)len stem:(CGFloat)stem width:(CGFloat)w color:(UIColor *)col {
    CGFloat R = self.bounds.size.width / 2;
    CAShapeLayer *l = [CAShapeLayer layer];
    l.bounds = self.bounds; l.position = CGPointMake(R, R);
    UIBezierPath *p = [UIBezierPath bezierPathWithRoundedRect:CGRectMake(R - w / 2, R - R * len, w, R * (len - stem)) cornerRadius:w / 2];
    if (stem > 0) [p appendPath:[UIBezierPath bezierPathWithRect:CGRectMake(R - R / 60, R - R * (stem + 0.04), R / 30, R * (stem + 0.04))]];
    l.path = p.CGPath; l.fillColor = [UIColor blackColor].CGColor; l.strokeColor = [UIColor blackColor].CGColor; l.lineWidth = stem > 0 ? R / 60 : 0;   // 黑邊墊底，指針重疊或壓到數字時分得開
    CAShapeLayer *f = [CAShapeLayer layer]; f.path = p.CGPath; f.fillColor = col.CGColor; [l addSublayer:f];
    [self.layer addSublayer:l];
    return l;
}
- (void)drawRect:(CGRect)rect {
    CGFloat R = self.bounds.size.width / 2, k = R / 90;
    for (int i = 0; i < 60; i++) {
        CGFloat a = i * M_PI / 30 - M_PI_2, cx = cos(a), sy = sin(a);
        CGFloat out = (R - 2) / pow(pow(fabs(cx), 5) + pow(fabs(sy), 5), 0.2);   // 沿著圓角方形排刻度
        BOOL major = i % 5 == 0;
        CGFloat in = out - (major ? 17 : 9) * k;
        const CGFloat p[] = {R + cx * in, R + sy * in, R + cx * out, R + sy * out};
        [(major ? [UIColor whiteColor] : [UIColor colorWithWhite:0.42 alpha:1]) setStroke];
        SMLine(p, 2, (major ? 2.4 : 1.6) * (1 + (k - 1) * 0.6));
    }
    NSDictionary *at = @{ NSFontAttributeName: [UIFont systemFontOfSize:23 * k weight:UIFontWeightSemibold], NSForegroundColorAttributeName: [UIColor whiteColor] };
    NSArray *n = @[@"12", @"3", @"6", @"9"];
    for (int i = 0; i < 4; i++) {
        CGSize s = [n[i] sizeWithAttributes:at];
        CGFloat a = i * M_PI_2 - M_PI_2, d = R - 35 * k;
        [n[i] drawAtPoint:CGPointMake(R + cos(a) * d - s.width / 2, R + sin(a) * d - s.height / 2) withAttributes:at];
    }
}
- (void)tick:(NSDate *)now {
    NSDateComponents *d = [[NSCalendar currentCalendar] components:NSCalendarUnitHour | NSCalendarUnitMinute | NSCalendarUnitSecond fromDate:now];
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    _h.transform = CATransform3DMakeRotation((d.hour % 12 + d.minute / 60.0) * M_PI / 6, 0, 0, 1);
    _m.transform = CATransform3DMakeRotation((d.minute + d.second / 60.0) * M_PI / 30, 0, 0, 1);
    _s.transform = CATransform3DMakeRotation(d.second * M_PI / 30, 0, 0, 1);
    [CATransaction commit];
}
@end

// ============================================================================
// 不透明的小工具底（天氣、行事曆這類）：上下漸層＋受光邊
// ============================================================================
@interface SMCard : UIView
- (void)top:(UIColor *)a bottom:(UIColor *)b;
@end
@implementation SMCard { CAGradientLayer *_g; SMGlass *_rim; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _g = [CAGradientLayer layer]; _g.masksToBounds = YES; SMRound(_g, 26);
        [self.layer addSublayer:_g];
        _rim = [[SMGlass alloc] initWithRadius:26 tint:[UIColor clearColor]]; _rim.userInteractionEnabled = NO;
        [self addSubview:_rim];
    }
    return self;
}
- (void)top:(UIColor *)a bottom:(UIColor *)b { _g.colors = @[(id)a.CGColor, (id)b.CGColor]; }
- (void)layoutSubviews {
    [super layoutSubviews];
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    _g.frame = self.bounds; _rim.frame = self.bounds;
    [CATransaction commit];
}
@end

// ============================================================================
// 待機顯示：點右上角時間進來，點任何地方回去（Duo 立起來的樣子）
// ============================================================================
@interface SMStandByVC : UIViewController
@end
@implementation SMStandByVC { SMClock *_clock; UILabel *_week, *_day, *_month; UIView *_grid; NSInteger _shown; NSTimer *_timer; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];
    _clock = [[SMClock alloc] initWithFrame:CGRectMake(438, 122, 524, 524)];
    _week = SMLabel(46, UIFontWeightSemibold, 1); _week.frame = CGRectMake(72, 116, 330, 54);
    _day = SMLabel(200, UIFontWeightSemibold, 1); _day.frame = CGRectMake(62, 158, 340, 206);
    _month = SMLabel(18, UIFontWeightSemibold, 1); _month.textColor = RGB(255, 159, 10); _month.frame = CGRectMake(76, 392, 200, 24);
    _grid = [[UIView alloc] initWithFrame:CGRectMake(62, 424, 330, 230)];
    for (UIView *v in @[_clock, _week, _day, _month, _grid]) [self.view addSubview:v];
    [self.view addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(leave)]];
    [self tick];
}
- (void)viewWillAppear:(BOOL)a { [super viewWillAppear:a]; _timer = [NSTimer scheduledTimerWithTimeInterval:1 target:self selector:@selector(tick) userInfo:nil repeats:YES]; }
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; [_timer invalidate]; _timer = nil; }
- (void)leave { [self dismissViewControllerAnimated:YES completion:nil]; }
- (void)tick {
    NSDate *now = [NSDate date];
    [_clock tick:now];
    NSCalendar *cal = [NSCalendar currentCalendar];
    NSDateComponents *d = [cal components:NSCalendarUnitYear | NSCalendarUnitMonth | NSCalendarUnitDay | NSCalendarUnitWeekday fromDate:now];
    if (_shown == d.month * 100 + d.day) return;   // 換日才重畫
    _shown = d.month * 100 + d.day;
    NSArray *wd = @[@"日", @"一", @"二", @"三", @"四", @"五", @"六"];
    NSString *wk = [@"週" stringByAppendingString:wd[d.weekday - 1]];
    NSMutableAttributedString *s = [[NSMutableAttributedString alloc] initWithString:[NSString stringWithFormat:@"%@ %ld月", wk, (long)d.month]];
    [s addAttribute:NSForegroundColorAttributeName value:RGB(255, 159, 10) range:NSMakeRange(0, wk.length)];
    [s addAttribute:NSForegroundColorAttributeName value:WHITE(0.5) range:NSMakeRange(wk.length, s.length - wk.length)];
    _week.attributedText = s;
    _day.text = [NSString stringWithFormat:@"%ld", (long)d.day];
    _month.text = [NSString stringWithFormat:@"%ld月", (long)d.month];
    [_grid.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)];
    NSInteger days = [cal rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:now].length;
    NSInteger lead = ((d.weekday - 1 - (d.day - 1)) % 7 + 7) % 7;   // 1 號前面空幾格
    CGFloat cw = 46, ch = 33;
    for (NSInteger i = -7; i < days; i++) {
        NSInteger slot = i < 0 ? i + 7 : i + lead, row = i < 0 ? 0 : slot / 7 + 1, col = slot % 7;
        BOOL today = i + 1 == d.day, rest = col == 0 || col == 6;
        UILabel *l = SMLabel(17, i < 0 ? UIFontWeightMedium : UIFontWeightSemibold, rest || i < 0 ? 0.5 : 1);
        l.text = i < 0 ? wd[i + 7] : [NSString stringWithFormat:@"%ld", (long)i + 1];
        l.textAlignment = NSTextAlignmentCenter;
        l.frame = CGRectMake(col * cw + 8, row * ch, 30, 30);
        if (today) { l.backgroundColor = RGB(255, 159, 10); l.textColor = [UIColor blackColor]; l.layer.cornerRadius = 15; l.clipsToBounds = YES; }
        [_grid addSubview:l];
    }
}
@end

// ============================================================================
// 控制中心式亮度條
// ============================================================================
@interface SMFillSlider : UIControl
@property (nonatomic, assign) CGFloat value;
@end
@implementation SMFillSlider { UIView *_fill; UIImageView *_iv; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        self.backgroundColor = WHITE(0.16); self.clipsToBounds = YES;
        _fill = [[UIView alloc] init]; _fill.backgroundColor = [UIColor whiteColor]; _fill.userInteractionEnabled = NO;
        _iv = [[UIImageView alloc] initWithImage:SMGlyphImage(SMGlyphSun, 24, [UIColor colorWithWhite:0.45 alpha:1])];
        [self addSubview:_fill]; [self addSubview:_iv];
        self.isAccessibilityElement = YES; self.accessibilityLabel = @"iPad 亮度";
    }
    return self;
}
- (void)setValue:(CGFloat)v { _value = MAX(0.08, MIN(1, v)); [self setNeedsLayout]; }
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height;
    self.layer.cornerRadius = h / 2;
    _fill.frame = CGRectMake(0, 0, h + (w - h) * (_value - 0.08) / 0.92, h);
    _iv.frame = CGRectMake((h - 24) / 2 + 2, (h - 24) / 2, 24, 24);
}
- (void)track:(UITouch *)t {
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height;
    self.value = 0.08 + 0.92 * ([t locationInView:self].x - h) / (w - h);
    [self sendActionsForControlEvents:UIControlEventValueChanged];
}
- (BOOL)beginTrackingWithTouch:(UITouch *)t withEvent:(UIEvent *)e { [self track:t]; return YES; }
- (BOOL)continueTrackingWithTouch:(UITouch *)t withEvent:(UIEvent *)e { [self track:t]; return YES; }
@end

// ============================================================================
// 內建桌上面板：網頁靠左，返回鍵放右緣
// ============================================================================
// 右緣的時間和狀態環，主畫面和面板頁共用
static void SMUpdateRail(UILabel *time, SMStatusRing *ring, BOOL linked) {
    static NSDateFormatter *hm;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ hm = [[NSDateFormatter alloc] init]; hm.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; hm.dateFormat = @"H:mm"; });
    time.text = [hm stringFromDate:[NSDate date]];
    UIDevice *d = [UIDevice currentDevice];
    [ring setLevel:MAX(0, d.batteryLevel) charging:d.batteryState == UIDeviceBatteryStateCharging || d.batteryState == UIDeviceBatteryStateFull linked:linked];
}
static const CGFloat kRailX = 966, kRailTimeY = 52, kRailRingY = 95;   // 右緣中心線（1024×768）

@interface SMPanelModalVC : UIViewController
@property (nonatomic, copy) NSString *targetURL;
@property (nonatomic, strong) UIImage *wallpaper;   // 主畫面同一張模糊桌布
@property (nonatomic, assign) BOOL linked;
- (void)dismissSelf;
@end
#ifdef SM_SHOT
static void SMDiag(NSString *l) {
    NSString *f = @"/tmp/miniduo_diag.txt";
    NSString *o = [NSString stringWithContentsOfFile:f encoding:NSUTF8StringEncoding error:nil] ?: @"";
    [[o stringByAppendingFormat:@"%@\n", l] writeToFile:f atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
#else
#define SMDiag(x)
#endif

// 弱參考中繼，免得網頁抓著畫面不放
@interface SMMsgProxy : NSObject <WKScriptMessageHandler>
@property (nonatomic, weak) id<WKScriptMessageHandler> target;
@end
@implementation SMMsgProxy
- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m { [self.target userContentController:c didReceiveScriptMessage:m]; }
@end

@interface SMPanelModalVC () <WKNavigationDelegate, WKScriptMessageHandler>
@end
@implementation SMPanelModalVC { WKWebView *_web; SMRoundBtn *_back; UILabel *_time; SMStatusRing *_ring; NSTimer *_timer; NSHTTPCookie *_desk; NSInteger _code; BOOL _retried, _going; CFTimeInterval _died; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = RGB(11, 11, 11);   // 跟面板網頁同色
    _back = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"返回主畫面" target:self action:@selector(dismissSelf)];
    [self.view addSubview:_back];
    _time = SMLabel(17, UIFontWeightSemibold, 1); _time.textAlignment = NSTextAlignmentCenter;
    _time.font = [UIFont monospacedDigitSystemFontOfSize:17 weight:UIFontWeightSemibold];
    _ring = [[SMStatusRing alloc] initWithFrame:CGRectMake(0, 0, 52, 52)]; _ring.userInteractionEnabled = NO;
    [self.view addSubview:_time]; [self.view addSubview:_ring];
    [self tick];

    WKWebViewConfiguration *cfg = [[WKWebViewConfiguration alloc] init];
    cfg.allowsInlineMediaPlayback = YES;
    // 右緣是返回鍵和狀態環。網頁自己會處理就看 <html class="miniduo">，不會的話先讓出 104 點
    NSString *js = @"document.documentElement.classList.add('miniduo');if(!document.querySelector('meta[name=miniduo]'))document.body.style.paddingRight='104px';";
    [cfg.userContentController addUserScript:[[WKUserScript alloc] initWithSource:js injectionTime:WKUserScriptInjectionTimeAtDocumentEnd forMainFrameOnly:YES]];
    SMMsgProxy *proxy = [[SMMsgProxy alloc] init]; proxy.target = self;
    [cfg.userContentController addScriptMessageHandler:proxy name:@"solo"];
    _web = [[WKWebView alloc] initWithFrame:self.view.bounds configuration:cfg];
    _web.backgroundColor = [UIColor clearColor]; _web.scrollView.backgroundColor = [UIColor clearColor]; _web.opaque = NO;
    _web.alpha = 0;   // 樣式套好才淡入，不會閃一下舊版面
    if (self.wallpaper) {
        UIImageView *bg = [[UIImageView alloc] initWithFrame:self.view.bounds];
        bg.image = self.wallpaper; bg.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        UIView *dim = [[UIView alloc] initWithFrame:bg.bounds];
        dim.backgroundColor = [UIColor colorWithWhite:0 alpha:0.56]; dim.autoresizingMask = bg.autoresizingMask;
        [bg addSubview:dim];
        [self.view insertSubview:bg atIndex:0];
    }
    _web.navigationDelegate = self;
    [self.view insertSubview:_web belowSubview:_back];

    // 把解鎖過的 cookie 帶進網頁。iOS 12 的 WKWebView 不送 SameSite cookie，所以重做一份乾淨的，放好才載入
    NSURL *url = [NSURL URLWithString:self.targetURL ?: kDeskPanelBase];
    NSMutableURLRequest *req = [NSMutableURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:15];
    dispatch_group_t grp = dispatch_group_create();
    for (NSHTTPCookie *c in [[NSHTTPCookieStorage sharedHTTPCookieStorage] cookiesForURL:[NSURL URLWithString:kDeskPanelBase]]) {
        if (![c.name isEqualToString:@"desk"]) continue;
        NSHTTPCookie *clean = [NSHTTPCookie cookieWithProperties:@{ NSHTTPCookieName: c.name, NSHTTPCookieValue: c.value, NSHTTPCookieDomain: c.domain, NSHTTPCookiePath: @"/",
                                                                    NSHTTPCookieExpires: c.expiresDate ?: [NSDate dateWithTimeIntervalSinceNow:31536000] }];
        if (!clean) continue;
        _desk = clean;
        // 網頁自己的程式開始跑之前就先寫好，不然網頁自己的請求偶爾會沒帶到登入
        NSString *set = [NSString stringWithFormat:@"if(location.host==='%@:%@')document.cookie='desk=%@; path=/; max-age=31536000'", url.host, url.port, c.value];
        [cfg.userContentController addUserScript:[[WKUserScript alloc] initWithSource:set injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES]];
        dispatch_group_enter(grp);
        [cfg.websiteDataStore.httpCookieStore setCookie:clean completionHandler:^{ dispatch_group_leave(grp); }];
    }
    WKWebView *web = _web;
    dispatch_group_notify(grp, dispatch_get_main_queue(), ^{ [web loadRequest:req]; });
}
// ---- 自己的網頁可以叫這台 iPad 播 Apple Music：webkit.messageHandlers.solo.postMessage({ ids: ["歌曲編號"], title: "歌名", mode: "play" }) ----
- (void)say:(NSString *)msg {
    NSData *d = [NSJSONSerialization dataWithJSONObject:@[msg] options:0 error:nil];
    NSString *js = [NSString stringWithFormat:@"if(typeof toast==='function')toast(%@[0])", [[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding]];
    dispatch_async(dispatch_get_main_queue(), ^{ [self->_web evaluateJavaScript:js completionHandler:nil]; });
}
- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m {
    NSURL *base = [NSURL URLWithString:kDeskPanelBase];
    if (!m.frameInfo.mainFrame || ![m.frameInfo.securityOrigin.host isEqualToString:base.host] || m.frameInfo.securityOrigin.port != base.port.integerValue) return;
    NSDictionary *b = [m.body isKindOfClass:[NSDictionary class]] ? m.body : nil;
    NSArray *ids = [b[@"ids"] isKindOfClass:[NSArray class]] ? b[@"ids"] : nil;
    if (!ids.count || ids.count > 200) return;
    NSCharacterSet *bad = [[NSCharacterSet characterSetWithCharactersInString:@"0123456789"] invertedSet];
    for (id x in ids) if (![x isKindOfClass:[NSString class]] || ![x length] || [x rangeOfCharacterFromSet:bad].location != NSNotFound) return;
    NSString *title = [b[@"title"] isKindOfClass:[NSString class]] ? b[@"title"] : @"", *mode = [b[@"mode"] isKindOfClass:[NSString class]] ? b[@"mode"] : @"append";
    NSNumber *shuffle = [b[@"shuffle"] isKindOfClass:[NSNumber class]] ? b[@"shuffle"] : nil;
    [SKCloudServiceController requestAuthorization:^(SKCloudServiceAuthorizationStatus st) {
        if (st != SKCloudServiceAuthorizationStatusAuthorized) { [self say:@"⚠ 先到 iPad 設定，允許 miniDuo 使用 Apple Music"]; return; }
        [[[SKCloudServiceController alloc] init] requestCapabilitiesWithCompletionHandler:^(SKCloudServiceCapability cap, NSError *e) {
            if (!(cap & SKCloudServiceCapabilityMusicCatalogPlayback)) { [self say:@"⚠ 這台 iPad 還不能播 Apple Music，先到「音樂」App 登入訂閱帳號"]; return; }
            dispatch_async(dispatch_get_main_queue(), ^{ [self playIDs:ids title:title mode:mode shuffle:shuffle]; });
        }];
    }];
}
- (void)playIDs:(NSArray<NSString *> *)ids title:(NSString *)title mode:(NSString *)mode shuffle:(NSNumber *)shuffle {
    MPMusicPlayerController<MPSystemMusicPlayerController> *p = [MPMusicPlayerController systemMusicPlayer];
    MPMusicPlayerStoreQueueDescriptor *q = [[MPMusicPlayerStoreQueueDescriptor alloc] initWithStoreIDs:ids];
    BOOL playing = p.playbackState == MPMusicPlaybackStatePlaying;
    if (playing && [mode isEqualToString:@"next"]) { [p prependQueueDescriptor:q]; [self say:[@"✓ 已插播下一首：" stringByAppendingString:title]]; return; }
    if (playing && ![mode isEqualToString:@"play"]) { [p appendQueueDescriptor:q]; [self say:[@"✓ 已加入待播：" stringByAppendingString:title]]; return; }
    if (shuffle) p.shuffleMode = shuffle.boolValue ? MPMusicShuffleModeSongs : MPMusicShuffleModeOff;
    [p setQueueWithDescriptor:q];
    [p prepareToPlayWithCompletionHandler:^(NSError *err) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (err) { [self say:@"⚠ 這首在 iPad 上播不出來"]; return; }
            [p play];
            [self say:[@"✓ iPad 播放：" stringByAppendingString:title]];
        });
    }];
}
- (void)viewWillAppear:(BOOL)a { [super viewWillAppear:a]; _timer = [NSTimer scheduledTimerWithTimeInterval:5 target:self selector:@selector(tick) userInfo:nil repeats:YES]; }
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; [_timer invalidate]; _timer = nil; }
- (void)tick { SMUpdateRail(_time, _ring, self.linked); }
- (void)showWeb { [UIView animateWithDuration:0.25 animations:^{ self->_web.alpha = 1; }]; }
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w {   // 記憶體不夠，系統把網頁關掉：自己重載；一分鐘內又被關就停，不要一直轉
    CFTimeInterval now = CACurrentMediaTime(); BOOL again = _died && now - _died < 60; _died = now; _retried = NO; SMDiag(([NSString stringWithFormat:@"web died again=%d", again]));
    if (again) { [w loadHTMLString:@"<meta name=viewport content='width=device-width'><body style='background:transparent;color:#fff;font:20px -apple-system;text-align:center;padding-top:45vh'>記憶體不夠，按返回再開一次" baseURL:nil]; return; }
    [w loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:self.targetURL ?: kDeskPanelBase] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:15]];
}
- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)n withError:(NSError *)e {
    if (e.code == NSURLErrorCancelled) return;
    [w loadHTMLString:@"<meta name=viewport content='width=device-width'><body style='background:transparent;color:#fff;font:20px -apple-system;text-align:center;padding-top:45vh'>連不到伺服器" baseURL:nil];
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationResponse:(WKNavigationResponse *)r decisionHandler:(void (^)(WKNavigationResponsePolicy))ok {
    if (r.forMainFrame) _code = [r.response isKindOfClass:[NSHTTPURLResponse class]] ? [(NSHTTPURLResponse *)r.response statusCode] : 0;
    ok(WKNavigationResponsePolicyAllow);
}
- (void)webView:(WKWebView *)w didFinishNavigation:(WKNavigation *)n {
    SMDiag(([NSString stringWithFormat:@"finish code=%ld native=%d retried=%d", (long)_code, _desk != nil, _retried]));
#ifdef SM_SHOT
    [w.configuration.websiteDataStore.httpCookieStore getAllCookies:^(NSArray<NSHTTPCookie *> *a) { SMDiag(([NSString stringWithFormat:@"store count=%lu names=%@", (unsigned long)a.count, [[a valueForKey:@"name"] componentsJoinedByString:@","]])); }];
#endif
    // cookie store 沒帶到時的備援：在面板自己的網頁裡寫入，再載入一次（只試一次）
    NSURL *base = [NSURL URLWithString:kDeskPanelBase];
    if (_code != 401 || _retried || !_desk || ![w.URL.host isEqualToString:base.host] || w.URL.port.integerValue != base.port.integerValue) { [self showWeb]; return; }
    _retried = YES;
    NSURL *target = [NSURL URLWithString:self.targetURL ?: kDeskPanelBase];
    NSString *js = [NSString stringWithFormat:@"document.cookie='desk=%@; path=/; max-age=31536000'; document.cookie.length", _desk.value];
    [w evaluateJavaScript:js completionHandler:^(id res, NSError *e) {
        SMDiag(([NSString stringWithFormat:@"js len=%@ err=%ld", res, (long)e.code]));
        [w loadRequest:[NSURLRequest requestWithURL:target cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:15]];
    }];
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    CGSize s = self.view.bounds.size;
    _web.frame = CGRectMake(0, 0, s.width, s.height);   // 網頁鋪滿，內容自己讓開右緣
    _time.frame = CGRectMake(kRailX - 42, kRailTimeY - 12, 84, 24);
    _ring.center = CGPointMake(kRailX, kRailRingY);
    _back.frame = CGRectMake(kRailX - 27, 136, 54, 54);
}
- (void)dismissSelf {
    if (_going) return; _going = YES; __block BOOL gone = NO;
    dispatch_block_t go = ^{ if (gone) return; gone = YES; [self dismissViewControllerAnimated:YES completion:nil]; };
    if (!_web) { go(); return; }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), go);   // 網頁當掉時 cookie 不會回來，一秒後照樣返回
    // 在網頁裡輸入過密碼的話，把 cookie 帶回原生這邊
    [_web.configuration.websiteDataStore.httpCookieStore getAllCookies:^(NSArray<NSHTTPCookie *> *cookies) {
        for (NSHTTPCookie *c in cookies)
            if ([c.name isEqualToString:@"desk"]) [[NSHTTPCookieStorage sharedHTTPCookieStorage] setCookie:c];
        dispatch_async(dispatch_get_main_queue(), go);
    }];
}
@end

// ============================================================================
// 天氣：小工具和這一頁共用的名稱、圖示、天空顏色
// ============================================================================
static NSString *SMWxName(int code) {
    return code == 0 ? @"晴" : code == 1 ? @"大致晴" : code == 2 ? @"多雲" : code == 3 ? @"陰" : code <= 48 ? @"霧" : code <= 57 ? @"毛毛雨" :
           code == 61 ? @"小雨" : code == 63 ? @"雨" : code <= 67 ? @"大雨" : code <= 77 ? @"雪" : code <= 81 ? @"陣雨" : code <= 86 ? @"強陣雨" : @"雷雨";
}
static UIImage *SMWxIcon(int code, BOOL day, CGFloat size) {
    BOOL clear = code <= 1;
    SMGlyph g = clear ? (day ? SMGlyphSun : SMGlyphMoon) : code <= 48 ? SMGlyphCloud : code >= 95 ? SMGlyphBolt : SMGlyphRain;
    return SMGlyphImage(g, size, clear ? RGB(255, 214, 10) : [UIColor whiteColor]);
}
static NSArray<UIColor *> *SMWxSky(int code, BOOL day) {
    if (!day) return @[RGB(16, 24, 52), RGB(62, 78, 124)];
    return code <= 2 ? @[RGB(42, 96, 152), RGB(112, 158, 204)] : @[RGB(78, 96, 118), RGB(138, 156, 176)];
}

@interface SMWeatherVC : UIViewController
@property (nonatomic, copy) NSDictionary *data;
@property (nonatomic, assign) BOOL linked;
@end
@implementation SMWeatherVC { UILabel *_time; SMStatusRing *_ring; NSTimer *_timer; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (double)num:(id)v at:(NSUInteger)i { v = [v isKindOfClass:[NSArray class]] && i < [v count] ? v[i] : v; return [v isKindOfClass:[NSNumber class]] ? [v doubleValue] : 0; }
- (NSString *)str:(id)v at:(NSUInteger)i { v = [v isKindOfClass:[NSArray class]] && i < [v count] ? v[i] : nil; return [v isKindOfClass:[NSString class]] ? v : @""; }
- (UILabel *)put:(NSString *)t size:(CGFloat)z weight:(UIFontWeight)w alpha:(CGFloat)a frame:(CGRect)f to:(UIView *)v {
    UILabel *l = SMLabel(z, w, a); l.text = t; l.frame = f; [v addSubview:l]; return l;
}
- (UIView *)box:(CGRect)f {
    UIView *v = [[UIView alloc] initWithFrame:f];
    v.backgroundColor = WHITE(0.12); SMRound(v.layer, 26);
    v.layer.borderWidth = 0.5; v.layer.borderColor = WHITE(0.24).CGColor;
    [self.view addSubview:v]; return v;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    NSDictionary *c = _data[@"current"], *h = _data[@"hourly"], *d = _data[@"daily"];
    int code = (int)[self num:c[@"weather_code"] at:0]; BOOL day = [self num:c[@"is_day"] at:0] != 0;
    CAGradientLayer *bg = [CAGradientLayer layer]; bg.frame = CGRectMake(0, 0, 1024, 768);
    NSArray<UIColor *> *sky = SMWxSky(code, day); bg.colors = @[(id)sky[0].CGColor, (id)sky[1].CGColor];
    [self.view.layer addSublayer:bg];

    // 左：現在
    [self put:gCity size:34 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(60, 56, 300, 42) to:self.view];
    if (SMWxOld()) [self put:SMOldText(gWxAt) size:15 weight:UIFontWeightMedium alpha:0.85 frame:CGRectMake(60, 36, 300, 20) to:self.view];
    [self put:[NSString stringWithFormat:@"%ld°", lround([self num:c[@"temperature_2m"] at:0])] size:140 weight:UIFontWeightThin alpha:1 frame:CGRectMake(52, 98, 330, 156) to:self.view];
    UIImageView *ic = [[UIImageView alloc] initWithImage:SMWxIcon(code, day, 34)]; ic.frame = CGRectMake(60, 268, 34, 34); [self.view addSubview:ic];
    [self put:SMWxName(code) size:24 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(104, 268, 240, 34) to:self.view];
    [self put:[NSString stringWithFormat:@"高 %ld°　低 %ld°", lround([self num:d[@"temperature_2m_max"] at:0]), lround([self num:d[@"temperature_2m_min"] at:0])] size:20 weight:UIFontWeightMedium alpha:0.9 frame:CGRectMake(60, 312, 300, 26) to:self.view];
    NSArray *k = @[@"體感", @"濕度", @"今天降雨"];
    NSArray *v = @[[NSString stringWithFormat:@"%ld°", lround([self num:c[@"apparent_temperature"] at:0])], [NSString stringWithFormat:@"%ld%%", lround([self num:c[@"relative_humidity_2m"] at:0])],
                   [NSString stringWithFormat:@"%ld%%", lround([self num:d[@"precipitation_probability_max"] at:0])]];
    UIView *info = [self box:CGRectMake(53, 536, 300, 177)];
    for (int i = 0; i < 3; i++) {
        [self put:k[i] size:17 weight:UIFontWeightMedium alpha:0.7 frame:CGRectMake(22, 15 + i * 51, 140, 46) to:info];
        [self put:v[i] size:22 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(150, 15 + i * 51, 128, 46) to:info].textAlignment = NSTextAlignmentRight;
    }

    // 右上：接下來 24 小時，可以左右滑
    UIView *hb = [self box:CGRectMake(377, 60, 497, 150)];
    UIScrollView *sc = [[UIScrollView alloc] initWithFrame:hb.bounds]; sc.showsHorizontalScrollIndicator = NO; [hb addSubview:sc];
    SMRound(sc.layer, 26); sc.clipsToBounds = YES;
    NSUInteger n = [h[@"time"] isKindOfClass:[NSArray class]] ? MIN((NSUInteger)24, [h[@"time"] count]) : 0;
    for (NSUInteger i = 0; i < n; i++) {
        CGFloat x = 10 + i * 66;
        NSString *t = [self str:h[@"time"] at:i];
        [self put:i == 0 ? @"現在" : t.length >= 13 ? [NSString stringWithFormat:@"%d時", [[t substringWithRange:NSMakeRange(11, 2)] intValue]] : @"" size:15 weight:UIFontWeightSemibold alpha:0.85 frame:CGRectMake(x, 18, 66, 20) to:sc].textAlignment = NSTextAlignmentCenter;
        UIImageView *iv = [[UIImageView alloc] initWithImage:SMWxIcon((int)[self num:h[@"weather_code"] at:i], [self num:h[@"is_day"] at:i] != 0, 28)];
        iv.frame = CGRectMake(x + 19, 56, 28, 28); [sc addSubview:iv];
        [self put:[NSString stringWithFormat:@"%ld°", lround(i == 0 ? [self num:c[@"temperature_2m"] at:0] : [self num:h[@"temperature_2m"] at:i])] size:19 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(x + 3, 102, 66, 26) to:sc].textAlignment = NSTextAlignmentCenter;
    }
    sc.contentSize = CGSizeMake(20 + n * 66, 150);

    // 右下：七天，溫度條的長短是整週的高低範圍
    UIView *db = [self box:CGRectMake(377, 234, 497, 479)];
    NSUInteger m = [d[@"time"] isKindOfClass:[NSArray class]] ? MIN((NSUInteger)7, [d[@"time"] count]) : 0;
    double lo = 99, hi = -99;
    for (NSUInteger i = 0; i < m; i++) { lo = MIN(lo, [self num:d[@"temperature_2m_min"] at:i]); hi = MAX(hi, [self num:d[@"temperature_2m_max"] at:i]); }
    NSDateFormatter *in = [[NSDateFormatter alloc] init]; in.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; in.dateFormat = @"yyyy-MM-dd";
    NSDateFormatter *out = [[NSDateFormatter alloc] init]; out.locale = [NSLocale localeWithLocaleIdentifier:@"zh_HK"]; out.dateFormat = @"EEE";
    for (NSUInteger i = 0; i < m; i++) {
        CGFloat y = 8 + i * 66, W = 170;
        double a = [self num:d[@"temperature_2m_min"] at:i], b = [self num:d[@"temperature_2m_max"] at:i], span = MAX(1, hi - lo);
        if (i) { UIView *ln = [[UIView alloc] initWithFrame:CGRectMake(20, y, 457, 0.5)]; ln.backgroundColor = WHITE(0.2); [db addSubview:ln]; }
        NSDate *dt = [in dateFromString:[self str:d[@"time"] at:i]];
        [self put:i == 0 ? @"今天" : dt ? [out stringFromDate:dt] : @"" size:20 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(20, y, 60, 66) to:db];
        UIImageView *iv = [[UIImageView alloc] initWithImage:SMWxIcon((int)[self num:d[@"weather_code"] at:i], YES, 28)]; iv.frame = CGRectMake(92, y + 19, 28, 28); [db addSubview:iv];
        [self put:[NSString stringWithFormat:@"%ld%%", lround([self num:d[@"precipitation_probability_max"] at:i])] size:15 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(128, y, 52, 66) to:db].textColor = RGB(140, 214, 255);
        [self put:[NSString stringWithFormat:@"%ld°", lround(a)] size:20 weight:UIFontWeightMedium alpha:0.7 frame:CGRectMake(184, y, 44, 66) to:db].textAlignment = NSTextAlignmentRight;
        UIView *trk = [[UIView alloc] initWithFrame:CGRectMake(242, y + 30, W, 6)]; trk.backgroundColor = [UIColor colorWithWhite:0 alpha:0.2]; trk.layer.cornerRadius = 3; [db addSubview:trk];
        CAGradientLayer *bar = [CAGradientLayer layer]; bar.frame = CGRectMake(W * (a - lo) / span, 0, MAX(6, W * (b - a) / span), 6); bar.cornerRadius = 3;
        bar.startPoint = CGPointMake(0, 0.5); bar.endPoint = CGPointMake(1, 0.5); bar.colors = @[(id)RGB(120, 214, 200).CGColor, (id)RGB(255, 196, 64).CGColor];
        [trk.layer addSublayer:bar];
        [self put:[NSString stringWithFormat:@"%ld°", lround(b)] size:20 weight:UIFontWeightSemibold alpha:1 frame:CGRectMake(424, y, 50, 66) to:db].textAlignment = NSTextAlignmentRight;
    }

    // 右緣：跟面板頁同一套
    _time = SMLabel(17, UIFontWeightSemibold, 1); _time.textAlignment = NSTextAlignmentCenter;
    _time.font = [UIFont monospacedDigitSystemFontOfSize:17 weight:UIFontWeightSemibold]; _time.frame = CGRectMake(kRailX - 42, kRailTimeY - 12, 84, 24);
    _ring = [[SMStatusRing alloc] initWithFrame:CGRectMake(0, 0, 52, 52)]; _ring.center = CGPointMake(kRailX, kRailRingY); _ring.userInteractionEnabled = NO;
    SMRoundBtn *back = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"返回主畫面" target:self action:@selector(leave)]; back.frame = CGRectMake(kRailX - 27, 136, 54, 54);
    for (UIView *x in @[_time, _ring, back]) [self.view addSubview:x];
    [self tick];
}
- (void)viewWillAppear:(BOOL)a { [super viewWillAppear:a]; _timer = [NSTimer scheduledTimerWithTimeInterval:5 target:self selector:@selector(tick) userInfo:nil repeats:YES]; }
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; [_timer invalidate]; _timer = nil; }
- (void)tick { SMUpdateRail(_time, _ring, self.linked); }
- (void)leave { [self dismissViewControllerAnimated:YES completion:nil]; }
@end

// ============================================================================
// 快捷鍵頁：線接上 Mac 才出現。Mac 上的程式透過 USB 連進來（協定在 docs/API.md），這裡只聽本機（127.0.0.1），Wi-Fi 連不到
// ============================================================================
static const uint16_t kDeckPort = 8799;
@interface SMDeckLink : NSObject
@property (nonatomic, copy) void (^onMessage)(NSDictionary *m);
@property (nonatomic, copy) void (^onChange)(BOOL on);
@property (nonatomic, readonly) BOOL on;
- (void)start; - (void)stop; - (void)check;
- (void)send:(NSDictionary *)m;
@end
@implementation SMDeckLink { int _ls, _fd; dispatch_source_t _lsrc, _src; NSMutableData *_buf; CFTimeInterval _last; }
- (instancetype)init { if ((self = [super init])) { _ls = _fd = -1; } return self; }
- (BOOL)on { return _fd >= 0; }
- (void)start {
    if (_ls >= 0) return;
    int fd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    if (fd < 0) return;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = { .sin_len = sizeof a, .sin_family = AF_INET, .sin_port = htons(kDeckPort), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    if (bind(fd, (struct sockaddr *)&a, sizeof a) || listen(fd, 2)) { close(fd); return; }
    fcntl(fd, F_SETFL, O_NONBLOCK);
    _ls = fd;
    _lsrc = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, fd, 0, dispatch_get_main_queue());
    __weak SMDeckLink *w = self;
    dispatch_source_set_event_handler(_lsrc, ^{ int c = accept(fd, NULL, NULL); if (c >= 0) { if (w) [w take:c]; else close(c); } });
    dispatch_source_set_cancel_handler(_lsrc, ^{ close(fd); });
    dispatch_resume(_lsrc);
}
- (void)stop {
    if (_lsrc) { dispatch_source_cancel(_lsrc); _lsrc = nil; _ls = -1; }
    [self drop];
}
- (void)take:(int)c {
    [self drop];
    int one = 1; setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
    fcntl(c, F_SETFL, O_NONBLOCK);
    _fd = c; _buf = [NSMutableData data]; _last = CACurrentMediaTime();
    write(c, "miniDuo\n", 8);
    _src = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, c, 0, dispatch_get_main_queue());
    __weak SMDeckLink *w = self;
    dispatch_source_set_event_handler(_src, ^{ [w readFrom:c]; });
    dispatch_source_set_cancel_handler(_src, ^{ close(c); });
    dispatch_resume(_src);
}
- (void)drop {
    if (_fd < 0) return;
    _fd = -1; dispatch_source_cancel(_src); _src = nil; _buf = nil;
    if (_onChange) _onChange(NO);
}
- (void)check { if (_fd >= 0 && CACurrentMediaTime() - _last > 7) [self drop]; }   // Mac 每 2 秒報到一次，拔線就收起來
- (void)readFrom:(int)c {
    if (c != _fd) return;
    static uint8_t b[65536];
    ssize_t n = read(c, b, sizeof b);
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
    if (n <= 0 || _buf.length > 4 << 20) { [self drop]; return; }
    _last = CACurrentMediaTime();
    [_buf appendBytes:b length:n];
    while (_fd == c) {
        NSRange nl = [_buf rangeOfData:[NSData dataWithBytes:"\n" length:1] options:0 range:NSMakeRange(0, _buf.length)];
        if (nl.location == NSNotFound) break;
        id m = [NSJSONSerialization JSONObjectWithData:[_buf subdataWithRange:NSMakeRange(0, nl.location)] options:0 error:nil];
        [_buf replaceBytesInRange:NSMakeRange(0, nl.location + 1) withBytes:NULL length:0];
        if ([m isKindOfClass:[NSDictionary class]] && !m[@"ping"] && _onMessage) _onMessage(m);
    }
}
- (void)send:(NSDictionary *)m {
    if (_fd < 0) return;
    NSMutableData *d = [[NSJSONSerialization dataWithJSONObject:m options:0 error:nil] mutableCopy];
    [d appendBytes:"\n" length:1];
    if (write(_fd, d.bytes, d.length) != (ssize_t)d.length) [self drop];
}
@end

static NSDictionary *SMDic(id v) { return [v isKindOfClass:[NSDictionary class]] ? v : nil; }
static NSArray *SMArr(id v) { return [v isKindOfClass:[NSArray class]] ? v : @[]; }
static NSString *SMTxt(id v) { return [v isKindOfClass:[NSString class]] ? v : @""; }
static UIImage *SMB64(id v) {
    NSData *d = SMTxt(v).length ? [[NSData alloc] initWithBase64EncodedString:v options:0] : nil;
    return d ? [UIImage imageWithData:d scale:2] : nil;
}

@interface SMDeckKey : SMPress
@end
@implementation SMDeckKey { UIImageView *_iv; UILabel *_t, *_k; }
- (instancetype)initWithItem:(NSDictionary *)d {
    if ((self = [super init])) {
        self.backgroundColor = WHITE(0.10); SMRound(self.layer, 22);
        self.layer.borderWidth = 0.5; self.layer.borderColor = WHITE(0.20).CGColor;
        _iv = [[UIImageView alloc] initWithImage:SMB64(d[@"i"])]; _iv.contentMode = UIViewContentModeCenter;
        _t = SMLabel(18, UIFontWeightSemibold, 1); _t.text = SMTxt(d[@"t"]);
        _k = SMLabel(15, UIFontWeightMedium, 0.80); _k.text = SMTxt(d[@"k"]);
        for (UILabel *l in @[_t, _k]) { l.textAlignment = NSTextAlignmentCenter; l.adjustsFontSizeToFitWidth = YES; l.minimumScaleFactor = 0.7; }
        for (UIView *v in @[_iv, _t, _k]) [self addSubview:v];
        self.isAccessibilityElement = YES; self.accessibilityLabel = _t.text; self.accessibilityHint = _k.text;
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, y = (h - 100) / 2;
    _iv.frame = CGRectMake((w - 44) / 2, y, 44, 44);
    _t.frame = CGRectMake(8, y + 53, w - 16, 23);
    _k.frame = CGRectMake(8, y + 79, w - 16, 18);
}
@end

@interface SMDeckView : UIView
@property (nonatomic, copy) void (^onSend)(NSDictionary *m);
@property (nonatomic, strong, readonly) SMGlass *panel;
- (void)take:(NSDictionary *)m;
@end
@implementation SMDeckView { NSArray *_list, *_running; NSString *_cur; UIView *_keys, *_tabs, *_noteBox, *_dot; UILabel *_note; BOOL _trusted; NSString *_front; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _panel = [[SMGlass alloc] initWithRadius:34 tint:RGBA(20, 20, 24, 0.64)];
        _panel.frame = CGRectMake(53, 108, 821, 606);
        _keys = [[UIView alloc] initWithFrame:_panel.frame];
        _tabs = [[UIView alloc] initWithFrame:CGRectMake(53, 38, 821, 56)];
        for (UIView *v in @[_tabs, _noteBox = [[UIView alloc] init]]) { v.backgroundColor = RGBA(20, 20, 24, 0.5); v.layer.borderWidth = 0.5; v.layer.borderColor = WHITE(0.2).CGColor; }
        _tabs.layer.cornerRadius = 28; _noteBox.layer.cornerRadius = 18;
        _note = SMLabel(15, UIFontWeightMedium, 0.95); _dot = [[UIView alloc] init]; _dot.layer.cornerRadius = 4;
        [_noteBox addSubview:_note]; [_noteBox addSubview:_dot];
        for (UIView *v in @[_panel, _keys, _tabs, _noteBox]) [self addSubview:v];
        _trusted = YES;
    }
    return self;
}
- (NSDictionary *)appFor:(NSString *)b { for (NSDictionary *a in _list) if ([a isKindOfClass:[NSDictionary class]] && [SMTxt(a[@"b"]) isEqualToString:b]) return a; return nil; }
- (void)take:(NSDictionary *)m {
    if (m[@"apps"]) { _list = SMArr(m[@"apps"]); if (![self appFor:_cur]) _cur = SMTxt([_list.firstObject isKindOfClass:[NSDictionary class]] ? _list.firstObject[@"b"] : nil); [self buildKeys]; [self buildTabs]; }
    if (m[@"front"]) {
        _front = SMTxt(m[@"front"]); _running = SMArr(m[@"running"]); _trusted = [m[@"trusted"] isEqual:@YES];
        if ([self appFor:_front] && ![_front isEqualToString:_cur]) { _cur = _front; [self buildKeys]; }   // Mac 切到哪個軟體就換成哪一組
        [self buildTabs];
    }
}
- (void)buildTabs {
    [_tabs.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)];
    CGFloat x = 3; NSInteger i = 0;
    for (NSDictionary *a in _list) {
        BOOL on = [SMTxt(a[@"b"]) isEqualToString:_cur];
        UILabel *l = SMLabel(18, UIFontWeightSemibold, 1); l.text = SMTxt(a[@"n"]);
        CGFloat tw = ceil([l.text sizeWithAttributes:@{ NSFontAttributeName: l.font }].width);
        SMPress *p = [[SMPress alloc] initWithFrame:CGRectMake(x, 3, tw + 74, 50)];
        p.layer.cornerRadius = 25; p.backgroundColor = on ? WHITE(0.2) : [UIColor clearColor];
        UIImageView *iv = [[UIImageView alloc] initWithImage:SMB64(a[@"i"])]; iv.frame = CGRectMake(9, 5, 40, 40); [p addSubview:iv];
        l.frame = CGRectMake(56, 0, tw + 4, 50); [p addSubview:l];
        l.alpha = iv.alpha = on || [_running containsObject:SMTxt(a[@"b"])] ? 1 : 0.7;
        p.tag = i++; p.isAccessibilityElement = YES; p.accessibilityLabel = l.text;
        [p addTarget:self action:@selector(tab:) forControlEvents:UIControlEventTouchUpInside];
        [_tabs addSubview:p]; x += tw + 78;
    }
    _tabs.frame = CGRectMake(53, 38, MAX(0, x - 1), 56); _tabs.hidden = !_list.count;
    BOOL live = [_front isEqualToString:_cur];
    _note.text = !_trusted ? @"Mac 還沒開輔助使用權限" : live ? @"已接上 Mac" : @"點上面的名稱切到這個軟體";
    CGFloat nw = ceil([_note sizeThatFits:CGSizeMake(400, 36)].width); _noteBox.frame = CGRectMake(874 - nw - 41, 48, nw + 41, 36);
    _dot.frame = CGRectMake(14, 14, 8, 8); _note.frame = CGRectMake(28, 0, nw + 2, 36); _dot.backgroundColor = live && _trusted ? RGB(48, 209, 88) : RGB(255, 159, 10);
    [UIView animateWithDuration:0.2 animations:^{ self->_keys.alpha = live && self->_trusted ? 1 : 0.5; }];
}
- (void)buildKeys {
    [_keys.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)];
    const CGFloat pad = 16, gap = 10, w = (821 - pad * 2 - gap * 4) / 5, h = (606 - pad * 2 - gap * 3) / 4;
    NSInteger i = 0;
    for (NSDictionary *d in SMArr([self appFor:_cur][@"buttons"])) {
        if (i >= 20 || ![d isKindOfClass:[NSDictionary class]]) break;
        SMDeckKey *k = [[SMDeckKey alloc] initWithItem:d];
        k.frame = CGRectMake(pad + (i % 5) * (w + gap), pad + (i / 5) * (h + gap), w, h); k.tag = i++;
        [k addTarget:self action:@selector(key:) forControlEvents:UIControlEventTouchUpInside];
        [_keys addSubview:k];
    }
}
- (void)tab:(UIView *)v {
    _cur = SMTxt(_list[v.tag][@"b"]);
    [self buildKeys]; [self buildTabs];
    if (_onSend) _onSend(@{ @"b": _cur, @"go": @1 });
}
- (void)key:(UIView *)v { if (_onSend) _onSend(@{ @"b": _cur, @"press": @(v.tag) }); }
@end

#import "SoloPages.h"
#import "SoloInspo.h"
#import "SoloSpotify.h"
#import "SoloDays.h"
static BOOL SMWet(int c) { return (c >= 51 && c <= 67) || (c >= 80 && c <= 82) || c >= 95; }   // 天氣代碼是不是在下雨
#import "SoloWidgets.h"
#import "SoloLibrary.h"
#import "SoloControl.h"
#import "SoloDisplay.h"

// ============================================================================
// 主畫面
// ============================================================================
// 檔案選擇器和預覽：放在框裡，右側留返回鍵
@interface SMFileVC : SMPageVC
@property (nonatomic, strong) UIViewController *inner;
@end
@implementation SMFileVC
- (void)viewDidLoad {
    [super viewDidLoad]; UIView *b = [self box:CGRectMake(24, 24, kRailX - 42 - 24 - 24, 720)];
    [self addChildViewController:_inner]; _inner.view.frame = b.bounds; _inner.view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight; [b addSubview:_inner.view]; [_inner didMoveToParentViewController:self];
}
@end

// 記住最後一次碰螢幕的時間、鍵盤有沒有開著
static CFTimeInterval gSMTouch; static BOOL gSMKeys;
#ifdef SM_SHOT
static CFTimeInterval kIdle = 600;
#else
static const CFTimeInterval kIdle = 600;
#endif
@interface SMApp : UIApplication
@end
@implementation SMApp
- (void)sendEvent:(UIEvent *)e { gSMTouch = CACurrentMediaTime(); [super sendEvent:e]; }
@end

@interface SoloHomeVC : UIViewController <UIGestureRecognizerDelegate, UIImagePickerControllerDelegate, UINavigationControllerDelegate, UIDocumentPickerDelegate, QLPreviewControllerDataSource, QLPreviewControllerDelegate>
@end

@implementation SoloHomeVC {
    UIImageView *_wall;
    UIImage *_blur;
    NSInteger _theme;
    NSMutableArray<SMGlass *> *_glasses;

    // 右緣
    UILabel *_railTime;
    SMStatusRing *_ring;
    SMGlass *_dock, *_search;

    // 小工具（不透明的是 SMCard，家裡控制是玻璃）
    SMCard *_music, *_today;   // 這兩個和「家」整個畫面只有一個，其他小工具是 SMWidget
    SMGlass *_ctl;
    NSDictionary *_wxData; SMPlace *_place;
    UIImageView *_cover;
    NSString *_coverURL, *_source;
    UILabel *_src, *_song, *_artist, *_vol;
    SMRoundBtn *_prev, *_play, *_next, *_volDown, *_volUp;
    UIView *_volBox;
    NSInteger _macVol;
    AVRoutePickerView *_air;   // 選喇叭
    BOOL _local;               // 正在顯示的是 iPad 自己放的歌，播放鍵就控制 iPad

    UILabel *_news;                      // 提示文字（要密碼、同步中）
    NSArray<UILabel *> *_newsRow; NSArray<UIView *> *_newsLine;
    NSArray<UILabel *> *_mktName, *_mktPct;
    UIButton *_unlock;

    // 主畫面：_grids 是一頁一頁的格子，_left 是 -1 頁
    NSMutableArray<SMGrid *> *_grids; SMGrid *_left; NSMutableArray<SMTile *> *_dockTiles;
    BOOL _editing; SMRoundBtn *_done, *_plus; SMGallery *_gallery; UIView *_menu; SMTile *_menuTile, *_held; CGPoint _heldAt;
    SMTile *_drag, *_onto; CGPoint _grab, _at; NSMutableArray<NSMutableArray<SMTile *> *> *_base, *_baseLeft, *_start, *_startLeft; NSArray<SMTile *> *_startDock; NSString *_spot, *_want; dispatch_block_t _pend; NSInteger _wantID;   // 拖動中
    NSArray<SMRoundBtn *> *_scene;
    NSArray<UILabel *> *_sceneLbl;
    SMFillSlider *_bright;
    SMRoundBtn *_awake;
    BOOL _sleepArmed;

    // 左右滑動切換：-1 頁 _left、主畫面 _grids、快捷鍵 _deck（接上 Mac 才有）、App 資料庫 _lib；右緣不動
    SMDeckView *_deck;
    SMDeckLink *_link;
    UIPageControl *_dots;
    BOOL _deckOn; UIImageView *_veil; SMLibView *_lib;
    NSInteger _h, _where;   // 跟 Duo 一樣一次移半個畫面：-1 頁和主畫面是一長條的半頁，_h 是左邊那個半頁（0、1 是 -1 頁，2 起是主畫面）。_where 0 在長條上、1 快捷鍵、2 App 資料庫
    CGFloat _pos;           // 現在畫到哪，單位是半頁
    SMControl *_cc; UIPanGestureRecognizer *_pull; BOOL _playing; SMRoundBtn *_nameBtn, *_wallBtn;
    NSURL *_file;
    UILabel *_toast;
    NSInteger _toastID;
    BOOL _linked, _locked;
    CFTimeInterval _ctlAt, _newsAt, _volAt;   // 上次問音量、新聞、自己改音量的時間
    SMPress *_wet; UILabel *_wetLbl; NSDate *_wetOff;   // 下雨提醒；按掉後三小時不再提
}

- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeTop; }   // 從上緣滑，第一下給這裡，第二下才是系統的

- (void)viewDidLoad {
    [super viewDidLoad];
    gSMBare = [[NSUserDefaults standardUserDefaults] boolForKey:@"bare"];
    [UIDevice currentDevice].batteryMonitoringEnabled = YES;
    [UIApplication sharedApplication].idleTimerDisabled = YES;
    self.view.backgroundColor = [UIColor blackColor];
    _macVol = 35;
    _glasses = [NSMutableArray array];
    _theme = [[NSUserDefaults standardUserDefaults] integerForKey:@"theme5"];
    _wall = [[UIImageView alloc] init];
    [self.view addSubview:_wall];
    _veil = [[UIImageView alloc] init]; _veil.alpha = 0; [self.view addSubview:_veil];   // -1 頁和 App 資料庫的桌布變模糊

    [self buildMusic];
    [self buildToday];
    [self buildControls];
    [self buildGrid];
    [self buildLeft];
    [self buildDeck];
    [self buildRail];
    [self buildCC];

    _toast = SMLabel(15, UIFontWeightSemibold, 1);
    _toast.backgroundColor = [UIColor colorWithWhite:0.08 alpha:0.92];
    _toast.textAlignment = NSTextAlignmentCenter; _toast.clipsToBounds = YES; _toast.alpha = 0;
    [self.view addSubview:_toast];

    for (NSNotificationName n in @[UIKeyboardDidShowNotification, UIKeyboardDidHideNotification]) [[NSNotificationCenter defaultCenter] addObserverForName:n object:nil queue:nil usingBlock:^(NSNotification *x) { gSMKeys = [x.name isEqual:UIKeyboardDidShowNotification]; }];
    gSMTouch = CACurrentMediaTime();
    [self tick];
    [self refresh];
    [NSTimer scheduledTimerWithTimeInterval:1 target:self selector:@selector(tick) userInfo:nil repeats:YES];
    __weak typeof(self) wp = self; _place = [SMPlace new]; _place.changed = ^{ [wp fetchWx]; };
    [self weather];
    [NSTimer scheduledTimerWithTimeInterval:5 target:self selector:@selector(refresh) userInfo:nil repeats:YES];
    [NSTimer scheduledTimerWithTimeInterval:15 * 60 target:self selector:@selector(weather) userInfo:nil repeats:YES];
#ifdef SM_SHOT
    [self shot];
#endif
}

- (SMGlass *)glass:(CGFloat)r tint:(UIColor *)tint {
    SMGlass *g = [[SMGlass alloc] initWithRadius:r tint:tint];
    [self.view addSubview:g];
    [_glasses addObject:g];
    return g;
}
- (UILabel *)add:(UILabel *)l to:(UIView *)v { [v addSubview:l]; return l; }

// ---- 建構 ----
- (SMCard *)card { return [[SMCard alloc] initWithFrame:CGRectMake(0, 0, 378, 178)]; }

- (void)buildMusic {
    _music = [self card];
    _cover = [[UIImageView alloc] init];
    _cover.contentMode = UIViewContentModeScaleAspectFill; _cover.clipsToBounds = YES;
    SMRound(_cover.layer, 14);
    [_music addSubview:_cover];
    _src = [self add:SMLabel(12, UIFontWeightBold, 0.62) to:_music];
    _song = [self add:SMLabel(20, UIFontWeightBold, 1) to:_music];
    _artist = [self add:SMLabel(17, UIFontWeightMedium, 0.68) to:_music];
    _prev = [SMRoundBtn glyph:SMGlyphPrev scale:0.46 name:@"上一首" target:self action:@selector(mediaPrev)];
    _play = [SMRoundBtn glyph:SMGlyphPlay scale:0.42 name:@"播放／暫停" target:self action:@selector(mediaToggle)];
    _play.word = @"播放"; _play.idle = WHITE(0.28);
    _next = [SMRoundBtn glyph:SMGlyphNext scale:0.46 name:@"下一首" target:self action:@selector(mediaNext)];
    for (UIView *v in @[_prev, _play, _next]) [_music addSubview:v];
    _volBox = [[UIView alloc] init]; _volBox.backgroundColor = WHITE(0.10); _volBox.layer.cornerRadius = 16;
    [_music addSubview:_volBox];
    _volDown = [SMRoundBtn glyph:SMGlyphMinus scale:0.40 name:@"家裡音量減" target:self action:@selector(volDown)];
    _volUp = [SMRoundBtn glyph:SMGlyphPlus scale:0.40 name:@"家裡音量加" target:self action:@selector(volUp)];
    _vol = [self add:SMLabel(14, UIFontWeightSemibold, 1) to:_volBox];
    _vol.font = [UIFont monospacedDigitSystemFontOfSize:14 weight:UIFontWeightSemibold];
    _vol.textAlignment = NSTextAlignmentCenter; _vol.text = @"音量";
    [_volBox addSubview:_volDown]; [_volBox addSubview:_volUp];
    _air = [[AVRoutePickerView alloc] init];
    _air.tintColor = [UIColor whiteColor]; _air.activeTintColor = RGB(255, 159, 10);
    _air.accessibilityLabel = @"選擇 iPad 的播放喇叭";
    [_music addSubview:_air];
    [self showSong:@"讀取中" artist:@"" source:@"家裡" cover:nil playing:NO];
}

- (void)buildToday {
    _today = [self card];
    [_today top:[UIColor whiteColor] bottom:[UIColor whiteColor]];
    [_today addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(openToday)]];
    NSMutableArray *n = [NSMutableArray array], *p = [NSMutableArray array];
    for (int i = 0; i < 3; i++) {
        UILabel *k = [self add:SMLabel(12, UIFontWeightMedium, 1) to:_today]; k.textColor = RGB(138, 138, 142);
        [n addObject:k];
        UILabel *l = [self add:SMLabel(17, UIFontWeightSemibold, 1) to:_today];
        l.font = [UIFont monospacedDigitSystemFontOfSize:17 weight:UIFontWeightSemibold];
        [p addObject:l];
    }
    _mktName = n; _mktPct = p;
    _news = [self add:SMLabel(14, UIFontWeightMedium, 1) to:_today];
    _news.textColor = [UIColor blackColor]; _news.numberOfLines = 0;
    NSMutableArray *nr = [NSMutableArray array], *nl = [NSMutableArray array];
    for (int i = 0; i < 3; i++) {
        UILabel *l = [self add:SMLabel(15, UIFontWeightMedium, 1) to:_today]; l.textColor = [UIColor blackColor]; [nr addObject:l];
        UIView *v = [[UIView alloc] init]; v.backgroundColor = RGB(224, 224, 230); [_today addSubview:v]; [nl addObject:v];
    }
    _newsRow = nr; _newsLine = nl;
    _unlock = [UIButton buttonWithType:UIButtonTypeSystem];
    _unlock.backgroundColor = [UIColor colorWithWhite:0.08 alpha:1]; _unlock.layer.cornerRadius = 22; _unlock.hidden = YES;
    [_unlock setTitle:@"輸入面板密碼" forState:UIControlStateNormal];
    [_unlock setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    _unlock.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightSemibold];
    [_unlock addTarget:self action:@selector(promptUnlockPanel) forControlEvents:UIControlEventTouchUpInside];
    [_today addSubview:_unlock];
    [self setNews:@[@"正在同步新聞"]];
}

// 主畫面預設的圖示：自己的網頁（config.json 的 pages）、系統 App、有裝才出現的其他 App。標 dock 的放右緣
static NSArray<NSDictionary *> *SMItems(void) {
    static NSArray *all; if (all) return all;
    NSSet *have = [NSSet setWithArray:[SMInstalled() valueForKey:@"id"]]; NSMutableArray *m = [NSMutableArray array];
    if (SMServer().length) [m addObject:@{ @"title": @"桌上面板", @"hash": @"", @"icon": @"icon_panel", @"glyph": @(SMGlyphPanel), @"top": RGB(94, 156, 255), @"bottom": RGB(28, 92, 232) }];
    NSDictionary *g = @{ @"panel": @(SMGlyphPanel), @"remote": @(SMGlyphRemote), @"music": @(SMGlyphQueue), @"ball": @(SMGlyphBall), @"chart": @(SMGlyphChart), @"flag": @(SMGlyphFlag), @"cloud": @(SMGlyphCloud) };
    for (NSDictionary *d in SMConfigPages()) {
        if (![d[@"path"] length]) continue;
        UIColor *c = SMHexColor(d[@"color"], RGB(90, 96, 112)); CGFloat h, s, b, a; [c getHue:&h saturation:&s brightness:&b alpha:&a];
        [m addObject:@{ @"title": d[@"title"], @"hash": d[@"path"], @"glyph": g[SMTxt(d[@"glyph"])] ?: @(SMGlyphPanel), @"top": [UIColor colorWithHue:h saturation:s * 0.86 brightness:MIN(1, b * 1.18) alpha:1], @"bottom": [UIColor colorWithHue:h saturation:s brightness:b * 0.82 alpha:1] }];
    }
    [m addObjectsFromArray:@[
        @{ @"title": @"充電上限", @"id": @"chaoge.ChargeLimiter", @"icon": @"icon_charge" },
        @{ @"title": @"Sileo",    @"id": @"org.coolstar.SileoStore" },
        @{ @"title": @"行事曆",   @"id": @"com.apple.mobilecal" },
        @{ @"title": @"備忘錄",   @"id": @"com.apple.mobilenotes" },
        @{ @"title": @"照片",     @"id": @"com.apple.mobileslideshow" },
        @{ @"title": @"相機",     @"id": @"com.apple.camera" },
        @{ @"title": @"時鐘",     @"id": @"com.apple.mobiletimer" },
        @{ @"title": @"檔案",     @"id": @"com.apple.DocumentsApp" },
        @{ @"title": @"提醒事項", @"id": @"com.apple.reminders" },
        @{ @"title": @"App Store", @"id": @"com.apple.AppStore" },
        @{ @"title": @"副螢幕",   @"id": @"org.opendisplay-legacy.receiver", @"icon": @"icon_display", @"dock": @YES },
        @{ @"title": @"Safari",   @"id": @"com.apple.mobilesafari", @"dock": @YES },
        @{ @"title": @"音樂",     @"id": @"com.apple.Music", @"dock": @YES },
        @{ @"title": @"Spotify",  @"id": kSpotify, @"dock": @YES },
        @{ @"title": @"設定",     @"id": @"com.apple.Preferences", @"dock": @YES }
    ]];
    for (NSDictionary *d in [m copy]) if (d[@"id"] && ![d[@"id"] hasPrefix:@"com.apple."] && ![d[@"id"] hasPrefix:@"org.opendisplay"] && ![have containsObject:d[@"id"]]) [m removeObject:d];   // 副螢幕是內建的，一定放
    return all = [m copy];
}
// 存的順序：[主畫面, Dock]；有新增或拿掉的圖示也不會壞
static NSArray<NSArray<NSDictionary *> *> *SMOrder(void) {
    NSArray *all = SMItems(), *had = [[NSUserDefaults standardUserDefaults] arrayForKey:@"order1"]; NSMutableDictionary *by = [NSMutableDictionary dictionary]; NSMutableArray *o = [NSMutableArray array];
    for (NSDictionary *it in all) by[SMKey(it)] = it;
    for (int i = 0; i < 2; i++) { NSMutableArray *m = [NSMutableArray array]; if (had.count == 2 && [had[i] isKindOfClass:[NSArray class]]) for (NSString *k in had[i]) if (by[k]) { [m addObject:by[k]]; [by removeObjectForKey:k]; } [o addObject:m]; }
    for (NSUInteger i = 0; i < all.count; i++) if (by[SMKey(all[i])]) [o[all[i][@"dock"] ? 1 : 0] addObject:all[i]];
    return o;
}
// ---- 主畫面格子：每頁左右兩半各 4×6，圖示和小工具一起排（SMGrid、SMFlow 在 SoloWidgets.h） ----
static const NSUInteger kMaxPages = 6;
- (SMTile *)tile:(NSDictionary *)it dock:(BOOL)d {
    SMTile *t = [[SMTile alloc] initWithItem:it dock:d]; [t.app addTarget:self action:@selector(appTapped:) forControlEvents:UIControlEventTouchUpInside]; [self wire:t]; return t;
}
- (SMTile *)tile:(int)size ids:(NSArray *)ids {
    SMTile *t = [[SMTile alloc] initWithSize:size ids:ids]; __weak SoloHomeVC *me = self; t.minus = ^(SMTile *x) { [me askRemove:x]; }; [self wire:t]; return t;
}
- (void)wire:(SMTile *)t {
    UILongPressGestureRecognizer *g = [[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(hold:)]; g.minimumPressDuration = _editing ? 0.08 : 0.5; g.delegate = self; [t addGestureRecognizer:g];
    if (_editing) [t jiggle:YES];
}
- (NSArray<SMTile *> *)tilesIn:(SMGrid *)g { return [g.lists[0] arrayByAddingObjectsFromArray:g.lists[1]]; }
- (NSArray<SMTile *> *)allTiles {
    NSMutableArray *a = [NSMutableArray array]; for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) [a addObjectsFromArray:[self tilesIn:g]];
    if (_drag && !_drag.dock && ![a containsObject:_drag]) [a addObject:_drag]; return a;
}
- (NSArray<SMWidget *> *)live { NSMutableArray *a = [NSMutableArray array]; for (SMTile *t in [self allTiles]) for (UIView *v in t.cards.allValues) if ([v isKindOfClass:[SMWidget class]]) [a addObject:v]; return a; }
- (UIView *)only:(NSString *)k { return [k isEqual:@"music"] ? _music : [k isEqual:@"today"] ? _today : [k isEqual:@"home"] ? _ctl : nil; }
- (SMWidget *)widget:(NSString *)k size:(int)z dark:(BOOL)d {
    SMWidget *v = [[SMWidget alloc] initWithKind:k size:z dark:d]; __weak SoloHomeVC *me = self;
    NSString *b = @{ @"batt": @"chaoge.ChargeLimiter", @"cal": @"com.apple.mobilecal", @"month": @"com.apple.mobilecal", @"todo": @"com.apple.reminders", @"pic": @"com.apple.mobileslideshow", @"clock": @"com.apple.mobiletimer" }[k];
    __weak SMWidget *mv = v; v.tapped = ^{ if ([k isEqual:@"inspo"]) [me show:[SMInspoVC new]]; else if ([k isEqual:@"usage"] || [k isEqual:@"dev"]) [mv reload]; else if ([k isEqual:@"days"]) [me openDays]; else if (b) [me openInside:b]; else [me openWeather]; };
    if (_wxData) v.wx = _wxData;
    [v reload]; return v;
}
- (void)fill:(SMTile *)t dark:(BOOL)d {   // 把這一疊的卡片放好；已經有的沿用
    NSMutableDictionary *c = [NSMutableDictionary dictionary]; NSMutableArray *v = [NSMutableArray array];
    for (NSString *k in t.ids) {
        UIView *w = [self only:k]; if (!w) { w = t.cards[k]; if (!w || [(SMWidget *)w dark] != d) w = [self widget:k size:t.size dark:d]; }
        c[k] = w; [v addObject:w];
    }
    t.cards = c; [t.stack setCards:v]; [t named];
}
- (void)fillAll { for (SMTile *t in [self allTiles]) if (t.ids) { BOOL d = [[self tilesIn:_left] containsObject:t], ok = t.cards.count == t.ids.count; for (NSString *k in t.ids) { UIView *w = t.cards[k]; if (!w || ([w isKindOfClass:[SMWidget class]] && [(SMWidget *)w dark] != d)) ok = NO; } if (!ok) [self fill:t dark:d]; } }

- (NSArray *)codes:(NSArray<NSArray<SMTile *> *> *)l { NSMutableArray *o = [NSMutableArray array]; for (NSArray *a in l) [o addObject:[a valueForKey:@"code"]]; return o; }
- (void)store {
#ifndef SM_SHOT   // 測試版不要動到他排好的樣子
    [[NSUserDefaults standardUserDefaults] setObject:@{ @"left": [self codes:_left.lists], @"pages": [self codes:[self mainLists]], @"dock": [self codes:@[_dockTiles]][0] } forKey:@"layout1"];
#endif
}
- (void)buildGrid {
    CGRect all = CGRectMake(0, 0, 886, 768); _left = [[SMGrid alloc] initWithFrame:all]; _grids = [NSMutableArray array]; [self addGrid];
    NSMutableDictionary *by = [NSMutableDictionary dictionary]; for (NSDictionary *it in SMItems()) by[SMKey(it)] = it;
    NSMutableSet *one = [NSMutableSet set];
    SMTile *(^make)(id, BOOL) = ^SMTile *(id s, BOOL dock) {   // 認不得、重複的就跳過
        if (![s isKindOfClass:[NSString class]]) return nil;
        if ([s hasPrefix:@"a:"]) { NSString *k = [s substringFromIndex:2]; NSDictionary *it = by[k]; if (!it) return nil; [by removeObjectForKey:k]; return [self tile:it dock:dock]; }
        NSArray *p = [s componentsSeparatedByString:@":"]; if (dock || p.count != 3) return nil;
        int z = [p[1] intValue]; NSMutableArray *ids = [NSMutableArray array];
        for (NSString *k in [p[2] componentsSeparatedByString:@","]) { NSDictionary *d = SMKind(k); if (![d[@"z"] containsObject:@(z)] || [ids containsObject:k] || [one containsObject:k]) continue; if (d[@"only"]) [one addObject:k]; [ids addObject:k]; }
        return ids.count ? [self tile:z ids:ids] : nil;
    };
    NSDictionary *had = [[NSUserDefaults standardUserDefaults] dictionaryForKey:@"layout1"]; NSArray *L = SMArr(had[@"left"]), *P = SMArr(had[@"pages"]), *D = SMArr(had[@"dock"]);
    if (P.count < 2 || L.count != 2) {   // 第一次：沿用原本的排法
        NSMutableArray *a = [NSMutableArray array], *k = [NSMutableArray array]; NSArray *o = SMOrder(); for (NSDictionary *it in o[0]) [a addObject:[@"a:" stringByAppendingString:SMKey(it)]]; for (NSDictionary *it in o[1]) [k addObject:[@"a:" stringByAppendingString:SMKey(it)]];
        NSUInteger h = MIN((NSUInteger)8, a.count); D = k; L = @[@[@"w:3:month", @"w:1:todo", @"w:1:batt"], @[@"w:3:cal", @"w:2:wx"]];
        P = @[ [[@[@"w:1:wx,clock", @"w:1:cal,batt"] arrayByAddingObjectsFromArray:[a subarrayWithRange:NSMakeRange(0, h)]] arrayByAddingObject:@"w:2:music"], [[@[@"w:2:today,wx"] arrayByAddingObjectsFromArray:[a subarrayWithRange:NSMakeRange(h, a.count - h)]] arrayByAddingObject:@"w:2:home"] ];
    }
    _dockTiles = [NSMutableArray array]; for (id s in D) { SMTile *t = _dockTiles.count < 5 ? make(s, YES) : nil; if (t) [_dockTiles addObject:t]; }
    NSMutableArray *m = [NSMutableArray array], *l = [NSMutableArray array];
    for (id a in P) { NSMutableArray *x = [NSMutableArray array]; for (id s in SMArr(a)) { SMTile *t = make(s, NO); if (t) [x addObject:t]; } [m addObject:x]; }
    for (id a in L) { NSMutableArray *x = [NSMutableArray array]; for (id s in SMArr(a)) { SMTile *t = make(s, NO); if (t && t.ids) [x addObject:t]; } [l addObject:x]; }
    if (m.count % 2) [m addObject:[NSMutableArray array]];
    for (NSDictionary *it in SMItems()) if (by[SMKey(it)]) [m.lastObject addObject:[self tile:it dock:NO]];   // 沒存到的圖示補在最後
    SMFlow(m, 99); SMFlow(l, 1); [self setMain:m]; [self setLeft:l]; [self prune]; [self fillAll]; [self placeAll];
    [NSTimer scheduledTimerWithTimeInterval:300 target:self selector:@selector(reloadLive) userInfo:nil repeats:YES];
}
- (SMGrid *)addGrid {
    SMGrid *g = [[SMGrid alloc] initWithFrame:CGRectMake(0, 0, 886, 768)]; g.hidden = _grids.count > 0; [self.view insertSubview:g aboveSubview:_grids.lastObject ?: _veil]; [_grids addObject:g];
    UILongPressGestureRecognizer *b = [[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(holdBlank:)]; b.delegate = self; [g addGestureRecognizer:b]; return g;
}
- (void)prune {   // 空的頁收掉，至少留一頁
    for (NSInteger i = _grids.count - 1; i > 0; i--) { SMGrid *g = _grids[i]; if ([self tilesIn:g].count) continue; [_grids removeObjectAtIndex:i]; [g removeFromSuperview]; }
}
static NSMutableArray *SMCopy2(NSArray<NSArray *> *l) { NSMutableArray *o = [NSMutableArray array]; for (NSArray *a in l) [o addObject:[a mutableCopy]]; return o; }
- (NSMutableArray<NSMutableArray<SMTile *> *> *)mainLists { NSMutableArray *m = [NSMutableArray array]; for (SMGrid *g in _grids) [m addObjectsFromArray:SMCopy2(g.lists)]; return m; }
- (void)take:(NSArray<NSMutableArray<SMTile *> *> *)l at:(NSUInteger)i in:(SMGrid *)g {
    for (int h = 0; h < 2; h++) { g.lists[h] = i + h < l.count ? l[i + h] : [NSMutableArray array]; for (SMTile *t in g.lists[h]) if (t != _drag && t.superview != g) [g addSubview:t]; }
}
- (void)setMain:(NSArray<NSMutableArray<SMTile *> *> *)l {
    BOOL more = NO; while (_grids.count * 2 < l.count) { [self addGrid]; more = YES; }
    for (NSUInteger i = 0; i < _grids.count; i++) [self take:l at:i * 2 in:_grids[i]];
    if (more && _dots) [self settle];
}
- (void)setLeft:(NSArray<NSMutableArray<SMTile *> *> *)l { [self take:l at:0 in:_left]; }
- (CGPoint)spot:(SMTile *)t half:(NSInteger)h { CGSize s = SMTileSize(t.size); return CGPointMake((h ? 496 : 53) + (t.size ? 0 : 5) + t.c * 100 + s.width / 2, 60 + 112 * t.r + s.height / 2); }
- (void)placeAll {
    for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) for (int h = 0; h < 2; h++) { SMPack(g.lists[h]); for (SMTile *t in g.lists[h]) if (t != _drag) t.center = [self spot:t half:h]; }
    [_dockTiles enumerateObjectsUsingBlock:^(SMTile *t, NSUInteger i, BOOL *stop) { if (t != self->_drag) t.center = CGPointMake(39, 41 + i * 72); }];
    [self shade]; [self glassHome];
}
- (void)glassHome {   // 「家」是玻璃，換位置要重新對桌布
    for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) for (SMTile *t in [self tilesIn:g]) if ([t.ids containsObject:@"home"]) { CGSize s = t.bounds.size; [_ctl setWallpaper:_blur rect:CGRectMake(t.center.x - s.width / 2 + kHalf * ([self unit:g] - _pos), t.center.y - s.height / 2, s.width, s.height) of:self.view.bounds.size]; }
}
- (void)spring:(dispatch_block_t)b { [UIView animateWithDuration:0.36 delay:0 usingSpringWithDamping:0.86 initialSpringVelocity:0 options:UIViewAnimationOptionAllowUserInteraction | UIViewAnimationOptionBeginFromCurrentState animations:b completion:nil]; }
- (void)reloadLive { if (_drag) return; for (SMTile *t in [self allTiles]) for (UIView *v in t.cards.allValues) if ([v isKindOfClass:[SMWidget class]]) { if (v.window && t.superview == _left && _left.hidden) continue; [(SMWidget *)v reload]; } }
- (void)viewDidAppear:(BOOL)a { [super viewDidAppear:a]; for (SMWidget *v in [self live]) if ([v.kind isEqual:@"inspo"] ? !v.shown : ![v.kind isEqual:@"pic"] || [PHPhotoLibrary authorizationStatus] != PHAuthorizationStatusAuthorized || !v.shown) [v reload]; }   // 從行事曆、提醒事項回來就更新

// ---- 編輯模式 ----
- (void)edit:(BOOL)on {
    if (_editing == on) return;
    _editing = on;
    for (SMTile *t in [[self allTiles] arrayByAddingObjectsFromArray:_dockTiles]) { [t jiggle:on]; for (UIGestureRecognizer *g in t.gestureRecognizers) if ([g isKindOfClass:[UILongPressGestureRecognizer class]]) ((UILongPressGestureRecognizer *)g).minimumPressDuration = on ? 0.08 : 0.5; }
    if (!_done) {
        _done = [SMRoundBtn glyph:SMGlyphNone scale:0 name:@"完成" target:self action:@selector(endEdit)]; _done.word = @"完成"; _done.idle = WHITE(0.28); _done.frame = CGRectMake(802, 13, 72, 34); _done.alpha = 0; [self.view addSubview:_done];
        _plus = [SMRoundBtn glyph:SMGlyphPlus scale:0.46 name:@"加入小工具" target:self action:@selector(openGallery)]; _plus.idle = WHITE(0.28); _plus.frame = CGRectMake(53, 13, 58, 34); _plus.alpha = 0; [self.view addSubview:_plus];
        _nameBtn = [SMRoundBtn glyph:SMGlyphNone scale:0 name:@"名稱" target:self action:@selector(toggleNames)]; _nameBtn.idle = WHITE(0.28); _nameBtn.frame = CGRectMake(121, 13, 100, 34); _nameBtn.alpha = 0; [self.view addSubview:_nameBtn]; _nameBtn.word = gSMBare ? @"顯示名稱" : @"隱藏名稱";
        _wallBtn = [SMRoundBtn glyph:SMGlyphNone scale:0 name:@"換桌布" target:self action:@selector(cycleTheme)]; _wallBtn.idle = WHITE(0.28); _wallBtn.frame = CGRectMake(231, 13, 86, 34); _wallBtn.alpha = 0; [self.view addSubview:_wallBtn]; _wallBtn.word = @"換桌布";
    }
    for (SMPress *v in @[_done, _plus, _nameBtn, _wallBtn]) { v.gone = !on; [self.view bringSubviewToFront:v]; [UIView animateWithDuration:0.25 animations:^{ v.alpha = on; }]; }
    [self dots];
}
- (void)toggleNames {
    gSMBare = !gSMBare; _nameBtn.word = gSMBare ? @"顯示名稱" : @"隱藏名稱"; for (SMTile *t in [self allTiles]) [t bare];
#ifndef SM_SHOT
    [[NSUserDefaults standardUserDefaults] setBool:gSMBare forKey:@"bare"];
#endif
}
- (void)endEdit { if (_drag || !_editing) return; [self edit:NO]; [_gallery shut]; [self prune]; [self settle]; [self store]; }
- (void)blankTap:(UIGestureRecognizer *)g { [self endEdit]; }
- (void)holdBlank:(UIGestureRecognizer *)g { if (g.state == UIGestureRecognizerStateBegan && !_editing && !_drag) { [self buzz]; [self edit:YES]; } }
- (void)buzz { [[[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium] impactOccurred]; }
- (BOOL)onGrid { return _where == 0; }

// 按住小工具：先出選單；手指不放直接移動就變成拖動
- (void)hold:(UILongPressGestureRecognizer *)g {
    SMTile *t = (SMTile *)g.view; CGPoint p = [g locationInView:self.view];
    if (g.state == UIGestureRecognizerStateBegan) {
        if (_drag || ![self onGrid]) return;
        if (t.ids && !_editing) { [self buzz]; _held = t; _heldAt = p; [self menuFor:t]; }
        else { [self edit:YES]; [self lift:t at:p]; }
    } else if (g.state == UIGestureRecognizerStateChanged) {
        if (_held == t && !_drag && hypot(p.x - _heldAt.x, p.y - _heldAt.y) > 14) { [self closeMenu]; [self edit:YES]; [self lift:t at:_heldAt]; }
        if (_drag == t) [self dragTo:p];
    } else if (g.state != UIGestureRecognizerStatePossible) { _held = nil; if (_drag == t) [self dropAt:p ok:g.state == UIGestureRecognizerStateEnded]; }
}
- (void)menuFor:(SMTile *)t {
    [_menu removeFromSuperview]; UIButton *m = [UIButton buttonWithType:UIButtonTypeCustom]; m.frame = self.view.bounds; m.backgroundColor = [UIColor colorWithWhite:0 alpha:0.28]; m.accessibilityLabel = @"關閉選單"; [m addTarget:self action:@selector(closeMenu) forControlEvents:UIControlEventTouchUpInside]; _menu = m; _menuTile = t;
    UIView *b = [[UIView alloc] init]; b.backgroundColor = RGBA(246, 246, 248, 0.97); SMRound(b.layer, 14); b.clipsToBounds = YES; [m addSubview:b];
    NSArray *n = @[@"編輯堆疊", @"編輯主畫面", t.ids.count > 1 ? @"移除堆疊" : @"移除小工具"]; const CGFloat w = 250, h = 46; CGRect f = [t convertRect:t.bounds toView:self.view];
    for (int i = 0; i < 3; i++) {
        UIButton *r = [UIButton buttonWithType:UIButtonTypeSystem]; r.frame = CGRectMake(0, i * h, w, h); r.tag = i; [r setTitle:n[i] forState:UIControlStateNormal]; [r setTitleColor:i == 2 ? RGB(255, 59, 48) : [UIColor blackColor] forState:UIControlStateNormal]; r.titleLabel.font = [UIFont systemFontOfSize:17]; r.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeft; r.contentEdgeInsets = UIEdgeInsetsMake(0, 18, 0, 18); [r addTarget:self action:@selector(menuPick:) forControlEvents:UIControlEventTouchUpInside]; [b addSubview:r];
        if (i) { UIView *l = [[UIView alloc] initWithFrame:CGRectMake(0, i * h, w, 0.5)]; l.backgroundColor = RGB(206, 206, 212); [b addSubview:l]; }
    }
    CGFloat x = CGRectGetMaxX(f) + 14; if (x + w > 910) x = f.origin.x - w - 14; if (x < 20) x = 20;
    b.frame = CGRectMake(x, MIN(MAX(20, f.origin.y), 768 - h * 3 - 20), w, h * 3); m.alpha = 0; [self.view addSubview:m]; [UIView animateWithDuration:0.18 animations:^{ m.alpha = 1; }];
}
- (void)closeMenu { UIView *m = _menu; _menu = nil; [UIView animateWithDuration:0.15 animations:^{ m.alpha = 0; } completion:^(BOOL f) { [m removeFromSuperview]; }]; }
- (void)menuPick:(UIButton *)b { SMTile *t = _menuTile; [self closeMenu]; if (b.tag == 0) [self editStack:t]; else if (b.tag == 1) [self edit:YES]; else [self askRemove:t]; }
- (void)askRemove:(SMTile *)t {
    if (_drag || self.presentedViewController) return;
    BOOL s = t.ids.count > 1; NSString *n = SMKind(t.ids.firstObject)[@"n"];
    UIAlertController *a = [UIAlertController alertControllerWithTitle:s ? @"移除小工具堆疊？" : [NSString stringWithFormat:@"移除「%@」小工具？", n] message:s ? @"這一疊裡的小工具會一起移除，App 和資料都不會刪掉。" : @"App 和資料都不會刪掉。" preferredStyle:UIAlertControllerStyleAlert];
    [a addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]]; [a addAction:[UIAlertAction actionWithTitle:@"移除" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *x) { [self remove:t]; }]]; [self presentViewController:a animated:YES completion:nil];
}
- (void)drop:(SMTile *)t { for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) for (NSMutableArray *l in g.lists) [l removeObject:t]; }
- (void)remove:(SMTile *)t {
    [self drop:t]; [UIView animateWithDuration:0.2 animations:^{ t.alpha = 0; t.transform = CGAffineTransformMakeScale(0.4, 0.4); } completion:^(BOOL f) { [t removeFromSuperview]; }];
    [self spring:^{ [self placeAll]; }]; if (!_editing) { [self prune]; [self settle]; } [self store];
}
- (void)steal:(NSString *)k except:(SMTile *)me {   // 整個畫面只有一個的小工具，從原本那疊拿走
    if (![self only:k]) return;
    for (SMTile *t in [self allTiles]) if (t != me && [t.ids containsObject:k]) {
        NSMutableArray *i = [t.ids mutableCopy]; [i removeObject:k]; t.ids = i;
        if (i.count) [self fill:t dark:t.superview == _left]; else { [self drop:t]; [t removeFromSuperview]; }
    }
}
- (void)editStack:(SMTile *)t {
    if (self.presentedViewController) return;
    SMStackEditVC *v = [SMStackEditVC new]; v.mine = [t.ids mutableCopy]; v.others = [NSMutableArray array]; NSMutableDictionary *n = [NSMutableDictionary dictionary], *u = [NSMutableDictionary dictionary];
    for (NSDictionary *d in SMKinds()) { NSString *k = d[@"k"]; n[k] = d[@"n"]; if ([d[@"z"] containsObject:@(t.size)] && ![t.ids containsObject:k]) { [v.others addObject:k]; if (d[@"only"]) for (SMTile *o in [self allTiles]) if ([o.ids containsObject:k]) u[k] = @"1"; } }
    v.names = n; v.used = u; __weak SoloHomeVC *me = self; v.done = ^(NSArray<NSString *> *ids) { [me tile:t become:ids]; }; [self show:v];
}
- (void)tile:(SMTile *)t become:(NSArray<NSString *> *)ids {
    if (!ids.count) { [self remove:t]; return; }
    NSArray *old = t.ids; if ([old isEqual:ids]) return;
    for (NSString *k in ids) if (![old containsObject:k]) [self steal:k except:t];
    t.ids = ids; [self fill:t dark:t.superview == _left];
    for (NSString *k in ids) if (![old containsObject:k]) { [t.stack goTo:[ids indexOfObject:k]]; if ([t.cards[k] isKindOfClass:[SMWidget class]]) [(SMWidget *)t.cards[k] askThenReload]; }   // 停在剛加的那張
    [self spring:^{ [self placeAll]; }]; [self store];
}

// ---- 小工具圖庫 ----
- (void)openGallery {
    if (_drag || _gallery.superview || ![self onGrid]) return;
    SMGallery *g = [[SMGallery alloc] initWithFrame:self.view.bounds]; __weak SoloHomeVC *me = self; _gallery = g;
    g.preview = ^UIView *(NSString *k, int z) { return [me sample:k size:z]; }; g.add = ^(NSString *k, int z) { [me add:k size:z]; }; [self.view addSubview:g];
}
- (UIView *)sample:(NSString *)k size:(int)z {
    UIView *v = [self only:k]; if (!v) return [self widget:k size:z dark:NO];
    [v layoutIfNeeded]; UIImage *i = [[[UIGraphicsImageRenderer alloc] initWithSize:SMTileSize(z)] imageWithActions:^(UIGraphicsImageRendererContext *c) { [v.layer renderInContext:c.CGContext]; }];
    return [[UIImageView alloc] initWithImage:i];
}
- (void)add:(NSString *)k size:(int)z {   // 放在現在這頁的最前面，其他的往後讓；放不下就多一頁
    BOOL left = _h == 0; SMTile *t = [self tile:z ids:@[k]], *was = nil; if ([self only:k]) for (SMTile *o in [self allTiles]) if ([o.ids isEqual:@[k]]) was = o;
    NSMutableArray<NSMutableArray<SMTile *> *> *l = left ? SMCopy2(_left.lists) : [self mainLists]; if (was) for (NSMutableArray *a in l) [a removeObject:was];
    NSUInteger at = MAX(0, _h - 2);   // 左邊那個半頁；一半是 -1 頁時加在主畫面那半
    if (at >= l.count) return;
    [l[at] insertObject:t atIndex:0];
    if (!SMFlow(l, left ? 1 : kMaxPages)) { [self showToast:left ? @"這一頁滿了，先移除一個再加" : @"頁數滿了，先移除一個再加"]; return; }
    [self steal:k except:nil]; if (left) [self setLeft:l]; else [self setMain:l];
    [self fill:t dark:left]; for (int h = 0; h < 2; h++) for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) if ([g.lists[h] containsObject:t]) t.center = [self spot:t half:h];
    t.alpha = 0; t.transform = CGAffineTransformMakeScale(0.6, 0.6); [self spring:^{ t.alpha = 1; t.transform = CGAffineTransformIdentity; [self placeAll]; }];
    if ([t.cards[k] isKindOfClass:[SMWidget class]]) [(SMWidget *)t.cards[k] askThenReload];
    if (!_editing) [self settle];
    [self store];
}

// ---- 拖動：圖示和小工具在同一個格子裡讓位；停在同尺寸的小工具上就疊起來；停在左右邊緣翻頁；圖示和 Dock 互換 ----
- (void)lift:(SMTile *)t at:(CGPoint)p {
    CGPoint c = [t.superview convertPoint:t.center toView:self.view]; _start = [self mainLists]; _startLeft = SMCopy2(_left.lists); _startDock = [_dockTiles copy]; _drag = t; _grab = CGPointMake(c.x - p.x, c.y - p.y); _onto = nil; _spot = _want = nil; _pend = nil;
    _base = [self mainLists]; _baseLeft = SMCopy2(_left.lists); for (NSMutableArray *a in [_base arrayByAddingObjectsFromArray:_baseLeft]) [a removeObject:t];
    [t jiggle:NO]; t.locked = YES; [t lifted:YES]; [self.view addSubview:t]; t.center = c; [self buzz];
    [UIView animateWithDuration:0.2 animations:^{ t.transform = CGAffineTransformMakeScale(t.size ? 1.05 : 1.16, t.size ? 1.05 : 1.16); t.alpha = 0.9; }];
}
- (void)want:(NSString *)k after:(double)s do:(dispatch_block_t)b {   // 停一下才動，跟原廠一樣；k 是 nil 就取消
    if (k == _want || [k isEqual:_want]) return;
    _want = [k copy]; _pend = b; NSInteger me = ++_wantID; if (!k) return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(s * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (me == self->_wantID && self->_pend) { self->_pend = nil; b(); } });
}
- (void)over:(SMTile *)t { if (_onto == t) return; [_onto ringed:NO]; _onto = t; [t ringed:YES]; }
- (NSArray *)merged:(SMTile *)t with:(SMTile *)u { NSMutableArray *a = [NSMutableArray array]; for (NSString *k in t.ids) if (![u.ids containsObject:k]) [a addObject:k]; return a; }
- (void)dragTo:(CGPoint)p {
    if (!_drag) return;
    SMTile *t = _drag; CGPoint c = CGPointMake(p.x + _grab.x, p.y + _grab.y); t.center = c; _at = p; BOOL inDock = CGRectContainsPoint(CGRectInset(_dock.frame, -16, -16), p);
    if (t.dock) {   // Dock 裡面換順序
        if (!inDock) return;
        NSInteger to = MAX(0, MIN((NSInteger)_dockTiles.count - 1, (NSInteger)lround((p.y - _dock.frame.origin.y - 41) / 72))); if (to == (NSInteger)[_dockTiles indexOfObject:t]) return;
        [_dockTiles removeObject:t]; [_dockTiles insertObject:t atIndex:to]; [self spring:^{ [self placeAll]; }]; return;
    }
    if (!t.size && inDock) { [self over:nil]; [self want:nil after:0 do:nil]; return; }
    if (p.x < 26 || (p.x > 886 && !inDock)) { NSInteger to = p.x < 26 ? -1 : 1; [self over:nil]; [self want:[NSString stringWithFormat:@"page%ld", (long)to] after:0.55 do:^{ [self turn:to]; }]; return; }
    NSInteger u0 = _h + (c.x > 463), gi = u0 / 2 - 1; SMGrid *g = _where ? nil : gi < 0 ? _left : gi < (NSInteger)_grids.count ? _grids[gi] : nil; if (!g || (g == _left && !t.size)) { [self over:nil]; [self want:nil after:0 do:nil]; return; }
    c.x -= kHalf * ([self unit:g] - _h);   // 換成那一頁自己的座標
    if (t.size) {
        CGSize s = t.bounds.size;
        for (SMTile *u in [self tilesIn:g]) if (u != t && u.size == t.size && fabs(u.center.x - c.x) < s.width * 0.3 && fabs(u.center.y - c.y) < s.height * 0.3 && [self merged:t with:u].count) {
            if (_onto != u) { [self over:nil]; [self want:[NSString stringWithFormat:@"on%p", u] after:0.3 do:^{ [self buzz]; [self over:u]; }]; } return;
        }
    }
    [self over:nil];
    if (g != _left && [_grids indexOfObject:g] * 2 + 1 >= _base.count) return;
    NSInteger h = u0 % 2, best = -1; CGFloat m = 1e9; NSArray<SMTile *> *l = g == _left ? _baseLeft[h] : _base[[_grids indexOfObject:g] * 2 + h];
    for (NSInteger k = 0; k <= (NSInteger)l.count; k++) {   // 試每個位置，挑離手指最近的
        NSMutableArray *a = [l mutableCopy]; [a insertObject:t atIndex:k]; if ([SMPack(a) containsObject:t]) continue;
        CGPoint q = [self spot:t half:h]; CGFloat d = hypot(q.x - c.x, q.y - c.y); if (d <= m + 0.5) { m = d; best = k; }
    }
    for (SMGrid *x in [@[_left] arrayByAddingObjectsFromArray:_grids]) for (NSMutableArray *a in x.lists) SMPack(a);   // 上面試排動過座標，還原
    if (best < 0) return;
    NSString *key = [NSString stringWithFormat:@"%p/%ld/%ld", g, (long)h, (long)best]; if ([key isEqual:_spot]) { [self want:nil after:0 do:nil]; return; }
    [self want:key after:t.size ? 0.22 : 0.1 do:^{ [self put:t in:g half:h at:best key:key]; }];
}
- (void)put:(SMTile *)t in:(SMGrid *)g half:(NSInteger)h at:(NSInteger)k key:(NSString *)key {
    NSMutableArray<NSMutableArray<SMTile *> *> *m = SMCopy2(_base), *l = SMCopy2(_baseLeft); BOOL left = g == _left; _spot = key;
    if (left) [l[h] insertObject:t atIndex:k]; else [m[[_grids indexOfObject:g] * 2 + h] insertObject:t atIndex:k];
    if (!SMFlow(left ? l : m, left ? 1 : kMaxPages)) return;   // 放不下就維持原樣
    [self setMain:m]; [self setLeft:l]; while (_base.count < _grids.count * 2) [_base addObject:[NSMutableArray array]];   // 擠出新的一頁時，底稿也要跟著多一頁
    [self spring:^{ [self placeAll]; }];
}
- (void)turn:(NSInteger)d {   // 拖到邊緣翻頁；右邊沒有了就多一頁
    SMDiag(([NSString stringWithFormat:@"turn %ld h=%ld", (long)d, (long)_h])); NSInteger i = _h + d; _want = nil; if (i < 0 || _where) return;
    if (i > [self homes]) {
        if (!_base.lastObject.count || _grids.count >= kMaxPages) return;
        [self addGrid]; [_base addObjectsFromArray:@[[NSMutableArray array], [NSMutableArray array]]]; [self settle];
    }
    [self goTo:i]; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.45 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self dragTo:self->_at]; });   // 手指停著不動也會接著翻
}
- (void)dropAt:(CGPoint)p ok:(BOOL)ok {
    SMTile *t = _drag; if (!t) return;
    dispatch_block_t b = _pend; BOOL page = [_want hasPrefix:@"page"] || [_want hasPrefix:@"on"]; [self want:nil after:0 do:nil]; _pend = nil; if (ok && b && !page) b();   // 還沒停夠久就放手：不翻頁、也不疊起來
    if (!ok) { [self setMain:_start]; [self setLeft:_startLeft]; [_dockTiles setArray:_startDock]; }   // 被系統打斷：回到拿起來之前的樣子
    BOOL inDock = CGRectContainsPoint(CGRectInset(_dock.frame, -16, -16), p); SMTile *swap = nil;
    if (ok && !t.size && t.dock != inDock) {   // 主畫面和 Dock 互換
        CGFloat m = t.dock ? 62 : 60; for (SMTile *u in t.dock ? [self seen] : _dockTiles) { CGPoint q = [u.superview convertPoint:u.center toView:self.view]; CGFloat d = hypot(q.x - p.x, q.y - p.y); if (!u.size && d < m) { m = d; swap = u; } }
    }
    if (swap) {
        SMTile *x = [self tile:t.item dock:!t.dock], *y = [self tile:swap.item dock:t.dock]; _drag = nil;
        NSMutableArray *all = [NSMutableArray arrayWithObject:_dockTiles]; for (SMGrid *g in _grids) [all addObjectsFromArray:g.lists];
        for (NSMutableArray *a in all) for (NSUInteger i = 0; i < a.count; i++) { if (a[i] == t) a[i] = y; else if (a[i] == swap) a[i] = x; }
        for (SMTile *u in _dockTiles) if (u.superview != _dock) [_dock addSubview:u];
        for (SMGrid *g in _grids) for (SMTile *u in [self tilesIn:g]) if (u.superview != g) [g addSubview:u];
        [t removeFromSuperview]; [swap removeFromSuperview]; [self placeAll]; x.alpha = y.alpha = 0; [UIView animateWithDuration:0.25 animations:^{ x.alpha = y.alpha = 1; }]; [self store]; return;
    }
    SMTile *u = _onto; if (u && ok) {   // 疊在一起
        [self over:nil]; NSArray *new = [self merged:t with:u]; NSMutableDictionary *c = [u.cards mutableCopy]; for (NSString *k in new) c[k] = t.cards[k];
        _drag = nil; [t.stack setCards:@[]]; [self setMain:_base]; [self setLeft:_baseLeft]; u.cards = c; u.ids = [u.ids arrayByAddingObjectsFromArray:new]; [self fill:u dark:u.superview == _left]; [u.stack goTo:u.ids.count - new.count];
        [UIView animateWithDuration:0.2 animations:^{ t.alpha = 0; t.transform = CGAffineTransformMakeScale(0.7, 0.7); } completion:^(BOOL f) { [t removeFromSuperview]; }]; [self buzz]; [self spring:^{ [self placeAll]; }]; [self store]; return;
    }
    [self over:nil]; UIView *home = _dock; if (!t.dock) for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) if ([[self tilesIn:g] containsObject:t]) home = g;
    if (home != _dock) { NSInteger u = [self unit:home] + ([((SMGrid *)home).lists[1] containsObject:t] ? 1 : 0); if (u < _h || u > _h + 1) { if (ok && t.size && _h < 2 && home != _left) [self showToast:@"這一頁放不下"]; [self goTo:u < _h ? u : u - 1]; } }
    CGPoint c = [self.view convertPoint:t.center toView:home]; [home addSubview:t]; t.center = c; _drag = nil; [t lifted:NO]; [self fillAll];
    [UIView animateWithDuration:0.36 delay:0 usingSpringWithDamping:0.82 initialSpringVelocity:0 options:UIViewAnimationOptionAllowUserInteraction animations:^{ t.transform = CGAffineTransformIdentity; t.alpha = 1; [self placeAll]; } completion:^(BOOL f) { if (self->_editing && self->_drag != t) [t jiggle:YES]; }];
    [self store];
}

- (void)buildControls {
    _ctl = [[SMGlass alloc] initWithRadius:26 tint:[UIColor colorWithWhite:0.05 alpha:0.42]]; _ctl.frame = CGRectMake(0, 0, 378, 178);
    NSArray *def = @[ @[@(SMGlyphFilm), @"看片", @"sceneMovie"], @[@(SMGlyphCase), @"工作", @"sceneWork"],
                      @[@(SMGlyphMoon), @"睡覺／出門", @"sceneSleep"], @[@(SMGlyphLamp), @"檯燈", @"toggleLamp"] ];
    NSMutableArray *b = [NSMutableArray array], *l = [NSMutableArray array];
    for (NSArray *d in def) {
        SMRoundBtn *r = [SMRoundBtn glyph:[d[0] integerValue] scale:0.44 name:d[1] target:self action:NSSelectorFromString(d[2])];
        [_ctl addSubview:r]; [b addObject:r];
        UILabel *t = [self add:SMLabel(12, UIFontWeightMedium, 0.9) to:_ctl];
        t.text = d[1]; t.textAlignment = NSTextAlignmentCenter; [l addObject:t];
    }
    _scene = b; _sceneLbl = l;
    ((SMRoundBtn *)b[2]).onColor = RGB(255, 69, 58);
    _bright = [[SMFillSlider alloc] init];
    _bright.value = [UIScreen mainScreen].brightness;
    [_bright addTarget:self action:@selector(brightnessChanged) forControlEvents:UIControlEventValueChanged];
    [_ctl addSubview:_bright];
    _awake = [SMRoundBtn glyph:SMGlyphAwake scale:0.50 name:@"螢幕常亮" target:self action:@selector(toggleAwake)];
    _awake.on = YES;
    [_ctl addSubview:_awake];
}

- (void)buildDeck {
    _deck = [[SMDeckView alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; _deck.hidden = YES;
    [self.view addSubview:_deck];
    _dots = [[UIPageControl alloc] initWithFrame:CGRectMake(363, 730, 200, 24)];
    _dots.userInteractionEnabled = NO; [self.view addSubview:_dots]; [self settle];
    UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)];
    pan.delegate = self; pan.maximumNumberOfTouches = 1;
    [self.view addGestureRecognizer:pan];
    UITapGestureRecognizer *blank = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(blankTap:)]; blank.delegate = self; [self.view addGestureRecognizer:blank];

    _link = [[SMDeckLink alloc] init];
    __weak SoloHomeVC *w = self;
    _deck.onSend = ^(NSDictionary *m) { SoloHomeVC *me = w; if (me) [me->_link send:m]; };
    _link.onMessage = ^(NSDictionary *m) { [w deckMessage:m]; };
    _link.onChange = ^(BOOL on) { [w deckGone]; };
    NSNotificationCenter *n = [NSNotificationCenter defaultCenter];
    [n addObserver:_link selector:@selector(start) name:UIApplicationDidBecomeActiveNotification object:nil];
    [n addObserverForName:UIApplicationDidEnterBackgroundNotification object:nil queue:nil usingBlock:^(NSNotification *x) { [w endEdit]; SMReleaseSpotify(); }];
    [n addObserverForName:UIApplicationWillEnterForegroundNotification object:nil queue:nil usingBlock:^(NSNotification *x) { if (gSpotifyUsed) SMHoldSpotify(^(BOOL ok) {}); }];
    [n addObserver:_link selector:@selector(stop) name:UIApplicationDidEnterBackgroundNotification object:nil];
    [_link start];
}
- (void)deckMessage:(NSDictionary *)m {
    [_deck take:m];
    if ([m[@"msg"] isKindOfClass:[NSString class]]) [self showToast:m[@"msg"]];
    if (m[@"apps"] && !_deckOn) {
        _deckOn = YES; [self settle];
        [self showToast:@"已接上 Mac，往左滑是快捷鍵"];
    }
}
- (void)deckGone {
    if (!_deckOn) return;
    _deckOn = NO; _deck.hidden = YES;
    if (_where == 1) { _where = 0; _h = [self homes]; }
    [self settle];
}

// ---- 分頁 ----
- (void)buildLeft {   // -1 頁只放小工具，跟主畫面同一套格子；最後面是 App 資料庫
    _left.hidden = YES; [self.view addSubview:_left]; UILongPressGestureRecognizer *b = [[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(holdBlank:)]; b.delegate = self; [_left addGestureRecognizer:b];
    _lib = [[SMLibView alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; _lib.hidden = YES; _lib.target = self; _lib.action = @selector(appTapped:); [self.view addSubview:_lib];
    NSMutableArray *p = [NSMutableArray array]; for (NSDictionary *it in SMItems()) if (it[@"hash"]) [p addObject:it];
    _lib.panel = p; _h = 2;
}
static const CGFloat kHalf = 443;   // 半頁的寬
- (NSInteger)homes {   // 主畫面有幾個半頁（最少 2）；最後一個空的不算，編輯時才滑得過去
    NSInteger n = _grids.count * 2; return !_editing && !_drag && n > 2 && !_grids.lastObject.lists[1].count ? n - 1 : n;
}
- (NSArray<UIView *> *)pages { NSMutableArray *p = [NSMutableArray arrayWithObject:_left]; [p addObjectsFromArray:_grids]; if (_deckOn) [p addObject:_deck]; [p addObject:_lib]; return p; }
- (NSInteger)unit:(UIView *)v {   // 這一頁的左緣在第幾個半頁
    if (v == _left) return 0; if (v == _deck) return [self homes] + 2; if (v == _lib) return [self homes] + (_deckOn ? 4 : 2);
    return ([_grids indexOfObject:(SMGrid *)v] + 1) * 2;
}
// 停的位置：0…homes 在長條上一次一個半頁，之後快捷鍵、App 資料庫各佔一整個畫面
- (NSInteger)stops { return [self homes] + (_deckOn ? 3 : 2); }
- (NSInteger)at { return _where == 0 ? _h : _where == 1 ? [self homes] + 1 : [self stops] - 1; }
- (CGFloat)unitAt:(NSInteger)i { NSInteger n = [self homes]; return i <= n ? i : n + 2 * (i - n); }
- (void)setAt:(NSInteger)i { NSInteger n = [self homes]; _where = i <= n ? 0 : _deckOn && i == n + 1 ? 1 : 2; if (!_where) _h = MAX(0, i); }
- (NSArray<SMTile *> *)seen { NSMutableArray *a = [NSMutableArray array]; if (!_where) for (NSInteger u = MAX(2, _h); u <= _h + 1; u++) if (u / 2 - 1 < (NSInteger)_grids.count) [a addObjectsFromArray:_grids[u / 2 - 1].lists[u % 2]]; return a; }   // 畫面上看得到的主畫面圖示
- (void)shade {   // 右邊下一個半頁會壓在右緣下面，靠近才顯示
    for (SMGrid *g in [@[_left] arrayByAddingObjectsFromArray:_grids]) for (int k = 0; k < 2; k++) { CGFloat o = [self unit:g] + k - _pos, a = MAX(0, MIN(1, (2 - o) * 3)); for (SMTile *t in g.lists[k]) if (t != _drag && t.alpha != a) t.alpha = a; }
}
- (void)slide:(CGFloat)p {   // p 的單位是半頁，可以是小數
    _pos = p; for (UIView *v in [self pages]) { CGFloat o = [self unit:v] - p; v.transform = CGAffineTransformMakeTranslation(kHalf * o, 0); if (v == _deck || v == _lib) v.alpha = MAX(0, 1 - fabs(o) / 2); }
    [self shade]; [self glassHome];
    CGFloat lib = [self unit:_lib], away = MIN(1, MAX(0, MAX(1 - p, (p - lib + 2) / 2))); _veil.alpha = away; _dots.alpha = 1 - away;
}
- (void)reveal:(CGFloat)p { for (UIView *v in [self pages]) if (v.hidden && fabs([self unit:v] - p) < 2) { [self prepare:v]; v.hidden = NO; } }
- (void)hideFar { for (UIView *v in [self pages]) v.hidden = fabs([self unit:v] - _pos) >= 2; }
- (void)dots { _dots.numberOfPages = [self homes] + (_deckOn ? 1 : 0); _dots.currentPage = _where == 1 ? [self homes] : MAX(0, _h - 1); }   // 亮的是右邊那個半頁
- (void)settle {   // 不用動畫，直接停在現在這頁
    _h = MAX(0, MIN([self homes], _h)); [self dots]; [self reveal:[self unitAt:[self at]]]; [self slide:[self unitAt:[self at]]]; [self hideFar];
}
- (void)goTo:(NSInteger)i {
    i = MAX(0, MIN([self stops] - 1, i)); [self setAt:i]; [self dots]; CGFloat p = [self unitAt:i]; [self reveal:p];
    [UIView animateWithDuration:0.42 delay:0 usingSpringWithDamping:0.9 initialSpringVelocity:0 options:UIViewAnimationOptionAllowUserInteraction | UIViewAnimationOptionBeginFromCurrentState
                     animations:^{ [self slide:p]; } completion:^(BOOL f) { if (f && self->_pos == p) [self hideFar]; }];
}
- (void)prepare:(UIView *)v {   // 快要看到了才更新
    if (v == _lib) [_lib refresh];
    if (v == _left && !_drag) for (SMTile *t in [self tilesIn:_left]) for (UIView *w in t.cards.allValues) if ([w isKindOfClass:[SMWidget class]]) [(SMWidget *)w reload];
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)t {
    BOOL grid = [t.view isKindOfClass:[SMGrid class]]; if (!_cc.hidden) return NO;
    if (g == _pull) return !_menu && !_drag && !_editing;
    if ([g isKindOfClass:[UITapGestureRecognizer class]]) return _editing && (grid || t.view == self.view);
    if ([g isKindOfClass:[UILongPressGestureRecognizer class]]) return [g.view isKindOfClass:[SMGrid class]] ? grid : ![t.view isKindOfClass:[SMFillSlider class]] && !(_editing && [t.view isKindOfClass:[UIButton class]]);
    return !_menu && !_drag && (!_editing || grid) && !(_where == 2 && _lib.busy) && ![t.view isKindOfClass:[SMFillSlider class]];
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g {
    if (![g isKindOfClass:[UIPanGestureRecognizer class]]) return YES;
    CGPoint v = [(UIPanGestureRecognizer *)g velocityInView:self.view];
    if (g == _pull) { CGPoint p = [g locationInView:self.view], d = [_pull translationInView:self.view]; return p.x - d.x > 640 && p.y - d.y < 48 && v.y > fabs(v.x); }
    return fabs(v.x) > fabs(v.y) * 1.3;
}
- (void)pan:(UIPanGestureRecognizer *)g {
    NSInteger a = [self at], last = _editing ? [self homes] : [self stops] - 1;   // 編輯中只在 -1 頁和主畫面之間翻
    CGFloat t = -[g translationInView:self.view].x / kHalf, v = [g velocityInView:self.view].x; NSInteger to = t > 0 ? a + 1 : a - 1; BOOL ok = to >= 0 && to <= last;
    CGFloat u = [self unitAt:a], w = ok ? fabs([self unitAt:to] - u) : 1, d = MAX(-w, MIN(w, t));   // 手指走多少就移多少，一次最多一格
    if (g.state == UIGestureRecognizerStateChanged) { CGFloat p = u + (ok ? d : d * 0.25); [self reveal:p]; [self slide:p]; }
    else if (g.state == UIGestureRecognizerStateEnded) [self goTo:!ok ? a : fabs(v) > 350 ? ((v < 0) == (t > 0) ? to : a) : fabs(d) > w * 0.5 ? to : a];
    else if (g.state == UIGestureRecognizerStateCancelled) [self goTo:a];
}

- (void)buildRail {
    _railTime = SMLabel(17, UIFontWeightSemibold, 1);
    _railTime.font = [UIFont monospacedDigitSystemFontOfSize:17 weight:UIFontWeightSemibold];
    _railTime.textAlignment = NSTextAlignmentCenter; _railTime.userInteractionEnabled = YES;
    [_railTime addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(openStandBy)]];
    _railTime.accessibilityHint = @"點一下看大時鐘";
    [self.view addSubview:_railTime];
    _ring = [[SMStatusRing alloc] initWithFrame:CGRectMake(0, 0, 52, 52)];
    [_ring addTarget:self action:@selector(openCC) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:_ring];
    _dock = [self glass:27 tint:RGBA(20, 20, 24, 0.36)]; _dock.plain = YES;
    for (SMTile *t in _dockTiles) [_dock addSubview:t];
    _search = [self glass:27 tint:RGBA(20, 20, 24, 0.36)]; _search.plain = YES;
    SMRoundBtn *b = [SMRoundBtn glyph:SMGlyphSearch scale:0.44 name:@"搜尋 App" target:self action:@selector(openSearch)];
    b.idle = [UIColor clearColor]; b.frame = CGRectMake(0, 0, 54, 54);
    [_search addSubview:b];
}

// ---- 控制中心：右上角往下滑，或點狀態環 ----
- (void)buildCC {
    _cc = [[SMControl alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; [self.view addSubview:_cc]; __weak SoloHomeVC *w = self;
    _cc.say = ^(NSString *s) { [w showToast:s]; }; _cc.home = ^(NSInteger v) { [w setMacVolume:v]; }; _cc.act = ^(NSString *s) { [w ccAct:s]; }; _cc.sync = ^{ [w ccSync]; };
    _pull = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pull:)]; _pull.delegate = self; _pull.maximumNumberOfTouches = 1; [self.view addGestureRecognizer:_pull];
    [[NSNotificationCenter defaultCenter] addObserverForName:UIApplicationDidEnterBackgroundNotification object:nil queue:nil usingBlock:^(NSNotification *n) { SoloHomeVC *me = w; if (me) [me->_cc finish:NO]; }];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ SoloHomeVC *me = w; if (me && me->_cc.hidden) [me->_cc warm]; });
}
- (void)ccBegin { [self.view bringSubviewToFront:_cc]; [_cc begin:self.view hide:@[_railTime, _ring] wall:_blur]; }
- (void)openCC { if (_editing || _drag || _menu) return; [self ccBegin]; [_cc finish:YES]; }
- (void)pull:(UIPanGestureRecognizer *)g {
    CGFloat d = [g translationInView:self.view].y / 260;
    if (g.state == UIGestureRecognizerStateBegan) [self ccBegin];
    else if (g.state == UIGestureRecognizerStateChanged) [_cc to:d];
    else if (g.state == UIGestureRecognizerStateEnded) [_cc finish:[g velocityInView:self.view].y > 250 || (d > 0.4 && [g velocityInView:self.view].y > -250)];
    else if (g.state == UIGestureRecognizerStateCancelled) [_cc finish:NO];
}
- (void)ccSync { _cc.linked = _linked; _cc.why = _locked ? @"要重新解鎖" : @"連不到伺服器"; _cc.homeVol = _macVol; _bright.value = [UIScreen mainScreen].brightness; [_cc song:_song.text artist:_artist.text source:_src.text cover:_cover.image playing:_playing]; }
- (void)ccAct:(NSString *)s {
    if ([s isEqual:@"prev"]) [self mediaPrev]; else if ([s isEqual:@"play"]) [self mediaToggle]; else if ([s isEqual:@"next"]) [self mediaNext]; else if ([s isEqual:@"lamp"]) [self toggleLamp]; else if ([s isEqual:@"awake"]) [self toggleAwake];
    else if ([s isEqual:@"clock"]) SMOpenBundleID(@"com.apple.mobiletimer"); else if ([s isEqual:@"camera"]) [self openCamera];
    else if ([s isEqual:@"power"]) { if (!SMOpenBundleID(@"com.ichitaso.powerselectorapp")) [self showToast:@"打不開電源選單"]; }
    else if ([s isEqual:@"scan"]) { SMScanVC *v = [SMScanVC new]; v.modalPresentationStyle = UIModalPresentationFullScreen; [self presentViewController:v animated:YES completion:nil]; }
}

// ---- 排版：比例取自 Apple 設計指南的 iPhone Duo 內螢幕主畫面，換算到 1024×768 ----
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    CGSize S = self.view.bounds.size;
    if (S.width < S.height) return;
    const CGFloat wh = 178, wm = 378;   // 中尺寸小工具；格子在 spot:half:
    const CGFloat p = 16;

    BOOL first = !CGSizeEqualToSize(_wall.bounds.size, S);
    _wall.frame = self.view.bounds; _veil.frame = self.view.bounds;
    // 正在播放：左邊大封面，右邊小標、歌名、歌手，下面「上一首｜播放｜下一首」和音量
    CGFloat cs = wh - p * 2, tx = p + cs + 16, tw = wm - tx - p;
    _cover.frame = CGRectMake(p, p, cs, cs);
    _air.frame = CGRectMake(wm - p - 34, p - 14, 40, 40);
    CGFloat sy = p + (_artist.text.length ? 0 : 10);   // 沒有歌手時兩行置中
    _src.frame = CGRectMake(tx, sy, tw - 36, 15);
    _song.frame = CGRectMake(tx, sy + 16, tw, 25);
    _artist.frame = CGRectMake(tx, p + 40, tw, 21);
    _prev.frame = CGRectMake(tx, 82, 37, 37);
    _play.frame = CGRectMake(tx + 45, 82, tw - 90, 37);
    _next.frame = CGRectMake(tx + tw - 37, 82, 37, 37);
    _volBox.frame = CGRectMake(tx, wh - p - 32, tw, 32);
    _volDown.frame = CGRectMake(3, 2, 28, 28);
    _volUp.frame = CGRectMake(tw - 31, 2, 28, 28);
    _vol.frame = CGRectMake(38, 0, tw - 76, 32);

    CGFloat mw = (wm - 36) / 3;
    for (int i = 0; i < 3; i++) {
        _mktName[i].frame = CGRectMake(18 + mw * i, 15, mw - 8, 16);
        _mktPct[i].frame = CGRectMake(18 + mw * i, 31, mw - 8, 22);
    }
    [self layoutNews];
    _unlock.frame = CGRectMake(18, wh - 16 - 44, 150, 44);

    CGFloat bs = 56, cp = (wm - 24 * 2 - bs) / 3;
    for (int i = 0; i < 4; i++) {
        _scene[i].bounds = CGRectMake(0, 0, bs, bs);
        _scene[i].center = CGPointMake(24 + bs / 2 + cp * i, 14 + bs / 2);
        _sceneLbl[i].frame = CGRectMake(_scene[i].center.x - 48, 14 + bs + 5, 96, 16);
    }
    _awake.frame = CGRectMake(wm - p - 48, wh - p - 48, 48, 48);
    _bright.frame = CGRectMake(p, wh - p - 48, wm - p * 2 - 48 - 12, 48);

    _railTime.frame = CGRectMake(kRailX - 42, kRailTimeY - 22, 84, 44);
    _ring.center = CGPointMake(kRailX, kRailRingY);
    const CGFloat dw = 78, dp = 72, dpad = 14, dh = dpad * 2 + 54 + dp * (_dockTiles.count - 1);
    _dock.frame = CGRectMake(kRailX - dw / 2, 424 - dh / 2, dw, dh);
    if (!_drag) [self placeAll];
    _search.frame = CGRectMake(kRailX - 27, 711 - 27, 54, 54);

    if (first) [self applyTheme];
}

- (void)layoutNews {
    CGFloat w = _today.bounds.size.width, h = _today.bounds.size.height; BOOL mk = _mktName[0].text.length > 0; CGFloat y = mk ? 64 : 18;
    CGSize z = [_news sizeThatFits:CGSizeMake(w - 36, CGFLOAT_MAX)];
    _news.frame = CGRectMake(18, y, w - 36, MIN(z.height, h - y - (_unlock.hidden ? 12 : 70)));
    CGFloat top = mk ? 60 : 8, rh = (h - top - 8) / 3;
    for (int i = 0; i < 3; i++) {
        BOOL on = _newsRow[i].text.length > 0;
        _newsRow[i].frame = CGRectMake(18, top + rh * i, w - 36, rh);
        _newsLine[i].frame = CGRectMake(18, top + rh * i - 0.25, w - 36, 0.5); _newsLine[i].hidden = !on || (i == 0 && !mk);
    }
}

// ---- 桌布 ----
- (void)applyTheme {
    NSArray *t = @[
        @[ @"Duo" ],
        @[ @"暮色", @[RGB(26, 32, 84), RGB(92, 80, 150), RGB(214, 142, 170), RGB(250, 196, 170)], RGB(74, 62, 104), @YES ],
        @[ @"午夜", @[RGB(6, 10, 26), RGB(16, 30, 66), RGB(38, 66, 112), RGB(84, 118, 158)],        RGB(26, 40, 68),  @YES ],
        @[ @"晨霧", @[RGB(66, 118, 168), RGB(120, 168, 200), RGB(196, 212, 214), RGB(240, 224, 200)], RGB(78, 112, 128), @NO ],
        @[ @"石墨", @[RGB(18, 18, 20), RGB(34, 35, 40), RGB(58, 60, 66), RGB(84, 86, 92)],          RGB(38, 39, 44),  @NO ]
    ];
    NSInteger n = t.count; _theme = ((_theme % n) + n) % n;
    UIImage *img = _theme == 0 ? SMDuoWallpaper(self.view.bounds.size) : SMWallpaper(self.view.bounds.size, t[_theme][1], t[_theme][2], [t[_theme][3] boolValue]);
    _blur = SMBlurred(img);
    [UIView transitionWithView:_wall duration:0.4 options:UIViewAnimationOptionTransitionCrossDissolve animations:^{ self->_wall.image = img; } completion:nil];
    for (SMGlass *g in _glasses) [g setWallpaper:_blur in:g.superview];   // 都用先模糊好的桌布，線條不會穿過圖示
    [_deck.panel setWallpaper:_blur in:_deck]; _veil.image = _blur; [_lib setWallpaper:_blur]; [self glassHome];
    self.title = t[_theme][0];
}
- (void)cycleTheme {
    _theme++;
    [self applyTheme];
    [[NSUserDefaults standardUserDefaults] setInteger:_theme forKey:@"theme5"];
    [self showToast:[NSString stringWithFormat:@"桌布：%@　%@", self.title, [_ring summary]]];
}

// ---- 每秒更新 ----
- (void)tick {
    static NSInteger shown = -1;
    SMUpdateRail(_railTime, _ring, _linked);
    [_link check]; [self idle];
    if (!self.presentedViewController) for (SMWidget *c in [self live]) [c tick];
    NSInteger day = [[NSCalendar currentCalendar] component:NSCalendarUnitDay fromDate:[NSDate date]];
    if (shown == day) return;   // 換日才更新
    if (shown >= 0) [self reloadLive];
    shown = day; for (SMTile *t in [[self allTiles] arrayByAddingObjectsFromArray:_dockTiles]) [t.app refreshCalendar];
}

// ---- 天氣：跟桌上面板同一個來源；地點看 SoloPlace.h ----
- (void)weather { [_place refresh]; [self fetchWx]; }
- (void)fetchWx {
    double la = gLat, lo = gLon;
    NSURL *u = [NSURL URLWithString:[NSString stringWithFormat:@"https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,is_day&hourly=temperature_2m,weather_code,is_day,precipitation_probability&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&timezone=auto&forecast_days=7&forecast_hours=24", gLat, gLon]];
    [[[NSURLSession sharedSession] dataTaskWithURL:u completionHandler:^(NSData *data, NSURLResponse *r, NSError *e) {
        id j = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
        NSDictionary *c = [j isKindOfClass:[NSDictionary class]] ? j[@"current"] : nil;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (la != gLat || lo != gLon) return;   // 等的時候換了地點，新的那次會補上
            if (![c[@"temperature_2m"] isKindOfClass:[NSNumber class]] || ![c[@"weather_code"] isKindOfClass:[NSNumber class]]) {
                [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(weather) object:nil]; if (!self->_wxData) [self performSelector:@selector(weather) withObject:nil afterDelay:60];   // 同時只排一個重試
                gWxBad = YES; if (!self->_wxData) for (SMWidget *x in [self live]) x.wx = nil; [self wetCheck];   // 沒資料就寫讀不到，過期的下雨提醒收掉
                return;
            }
            [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(weather) object:nil];
            NSMutableDictionary *m = [j mutableCopy]; if (self->_wxData[@"air"]) m[@"air"] = self->_wxData[@"air"]; gWxAt = [NSDate date]; gWxBad = NO; [self gotWx:m]; [self airQuality];
        });
    }] resume];
}
- (void)gotWx:(NSDictionary *)j { _wxData = j; for (SMWidget *x in [self live]) x.wx = j; [self wetCheck]; }
- (void)airQuality { double la = gLat, lo = gLon;   // 空氣品質：open-meteo 的模型估計值，不是測站
    [[[NSURLSession sharedSession] dataTaskWithURL:[NSURL URLWithString:[NSString stringWithFormat:@"https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.2f&longitude=%.2f&current=us_aqi,pm2_5&timezone=auto", gLat, gLon]] completionHandler:^(NSData *data, NSURLResponse *r, NSError *e) {
        id j = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil; NSDictionary *c = [j isKindOfClass:[NSDictionary class]] && [j[@"current"] isKindOfClass:[NSDictionary class]] ? j[@"current"] : nil;
        dispatch_async(dispatch_get_main_queue(), ^{ if (!self->_wxData || la != gLat || lo != gLon) return; NSMutableDictionary *m = [self->_wxData mutableCopy]; if (c) m[@"air"] = c; else [m removeObjectForKey:@"air"]; [self gotWx:m]; });
    }] resume];
}
// ---- 下雨提醒：三小時內機率到 60% 就在主畫面上緣掛一條，點一下收掉 ----
- (void)wetCheck {
    NSDictionary *h = _wxData[@"hourly"]; NSArray *p = [h[@"precipitation_probability"] isKindOfClass:[NSArray class]] ? h[@"precipitation_probability"] : @[], *t = [h[@"time"] isKindOfClass:[NSArray class]] ? h[@"time"] : @[]; NSString *s = nil;
    if (!SMWxOld() && !SMWet([_wxData[@"current"][@"weather_code"] intValue])) for (NSUInteger i = 0; i < 4 && i < p.count && i < t.count && !s; i++) {   // 已經在下就不用提醒
        if (![p[i] isKindOfClass:[NSNumber class]] || [p[i] intValue] < 60 || SMStr(t[i]).length < 13) continue;
        s = [NSString stringWithFormat:i ? @"%d 點左右可能下雨・機率 %d%%" : @"%d 點這一小時可能下雨・機率 %d%%", [[t[i] substringWithRange:NSMakeRange(11, 2)] intValue], [p[i] intValue]];
    }
    if (s && _wetOff && -_wetOff.timeIntervalSinceNow < 3 * 3600) s = nil;
    if (s && !_wet) {
        _wet = [[SMPress alloc] init]; _wet.backgroundColor = RGBA(24, 96, 204, 0.94); _wet.layer.cornerRadius = 18; _wet.alpha = 0; _wet.isAccessibilityElement = YES; [_wet addTarget:self action:@selector(wetTap) forControlEvents:UIControlEventTouchUpInside];
        _wetLbl = SMLabel(15, UIFontWeightSemibold, 1); _wetLbl.textAlignment = NSTextAlignmentCenter; [_wet addSubview:_wetLbl]; [self.view addSubview:_wet];
    }
    _wetLbl.text = s; if (s) { CGFloat w = ceil([s sizeWithAttributes:@{ NSFontAttributeName: _wetLbl.font }].width) + 44; _wet.bounds = CGRectMake(0, 0, w, 36); _wet.center = CGPointMake(463, 30); _wetLbl.frame = _wet.bounds; _wet.accessibilityLabel = [s stringByAppendingString:@"，點一下收掉"]; }
    [self wetShow];
}
- (void)wetTap { _wetOff = [NSDate date]; _wetLbl.text = nil; [self wetShow]; }
- (void)wetShow { BOOL on = _wetLbl.text.length && !_where && !_editing; if (on == (_wet.alpha > 0.5) || !_wet) return; _wet.gone = !on; [UIView animateWithDuration:0.3 animations:^{ self->_wet.alpha = on; }]; }

// ---- 十分鐘沒人碰就回主畫面第一頁。副螢幕、大時鐘、影片、看檔案、打字、標了 stay 的網頁、播放頁聽歌、快捷鍵頁不動 ----
- (void)idle {
    [self wetShow]; if ([UIApplication sharedApplication].applicationState != UIApplicationStateActive || _drag) { gSMTouch = CACurrentMediaTime(); return; }
    if (CACurrentMediaTime() - gSMTouch < kIdle) return;
    UIViewController *p = self.presentedViewController;
    for (UIViewController *v = p; v; v = v.presentedViewController) {
        for (Class c in @[[SMDisplayVC class], [SMStandByVC class], [AVPlayerViewController class], [QLPreviewController class], [UIDocumentPickerViewController class], [EKEventEditViewController class]]) if ([v isKindOfClass:c]) return;
        if ([v isKindOfClass:[SMPanelModalVC class]]) { NSString *u = ((SMPanelModalVC *)v).targetURL; for (NSDictionary *d in SMConfigPages()) if ([d[@"stay"] isEqual:@YES] && [d[@"path"] length] && [u hasSuffix:d[@"path"]]) return; }
        if ([v isKindOfClass:[SMSpotifyVC class]] && [(SMSpotifyVC *)v staying]) return;
    }
    if (gSMKeys) return;   // 鍵盤開著
    if (!p && _where == 1 && _deckOn) return;
    gSMTouch = CACurrentMediaTime(); SMDiag(@"idle home");
    if (p) { if ([p isKindOfClass:[SMPanelModalVC class]] && !p.presentedViewController) [(SMPanelModalVC *)p dismissSelf]; else [self dismissViewControllerAnimated:YES completion:nil]; }
    if (_menu) [self closeMenu]; if (_gallery.superview) [_gallery shut]; [self endEdit]; if (_cc.open) [_cc finish:NO]; if (_where || _h != 2) [self goTo:2];
}

// ---- 桌上面板資料 ----
- (void)deskRequest:(NSString *)path method:(NSString *)method body:(NSString *)body completion:(void (^)(NSInteger code, id json))cb {
    NSMutableURLRequest *req = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:[kDeskPanelBase stringByAppendingString:path]]
                                                       cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:4];
    req.HTTPMethod = method;
    if (body) {
        req.HTTPBody = [body dataUsingEncoding:NSUTF8StringEncoding];
        [req setValue:@"application/x-www-form-urlencoded" forHTTPHeaderField:@"Content-Type"];
    }
    [[[NSURLSession sharedSession] dataTaskWithRequest:req completionHandler:^(NSData *data, NSURLResponse *resp, NSError *err) {
        NSInteger code = err ? -1 : [(NSHTTPURLResponse *)resp statusCode];
        id json = data.length ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
        dispatch_async(dispatch_get_main_queue(), ^{ if (cb) cb(code, json); });
    }] resume];
}

static NSString *SMStr(id v) { return [v isKindOfClass:[NSString class]] ? v : @""; }

- (void)showSong:(NSString *)title artist:(NSString *)artist source:(NSString *)src cover:(NSString *)cover playing:(BOOL)playing {
    if (!_artist.text.length != !artist.length) [self.view setNeedsLayout];   // 只有歌手有無會影響排版
    _song.text = title; _artist.text = artist; _src.text = [@[@"沒有在播放", @"讀取中"] containsObject:title] ? src : [@"正在播放・" stringByAppendingString:src ?: @""];
    _playing = playing;
    [_play setGlyph:playing ? SMGlyphPause : SMGlyphPlay]; _play.word = playing ? @"暫停" : @"播放";
    cover = cover ?: @"";
    if ([_coverURL isEqualToString:cover]) return;
    _coverURL = cover;
    _cover.image = SMTileIcon(SMGlyphNote, RGB(120, 116, 140), RGB(78, 74, 98), 146);
    [self tintMusic:nil];
    if (!cover.length) return;
    NSURL *u = [NSURL URLWithString:[cover hasPrefix:@"/"] ? [kDeskPanelBase stringByAppendingString:cover] : cover];
    if (!u) return;
    [[[NSURLSession sharedSession] dataTaskWithURL:u completionHandler:^(NSData *data, NSURLResponse *r, NSError *e) {
        UIImage *img = data ? [UIImage imageWithData:data] : nil;
        if (img) dispatch_async(dispatch_get_main_queue(), ^{ if ([self->_coverURL isEqualToString:cover]) { self->_cover.image = img; [self tintMusic:img]; } });
    }] resume];
}

// 小工具底色跟著封面走：取平均色，壓暗到白字看得清楚
- (void)tintMusic:(UIImage *)img {
    CGFloat h = 0.72, s = 0.10, b = 0.3, a;
    if (img.CGImage) {
        unsigned char px[4] = {0};
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef c = CGBitmapContextCreate(px, 1, 1, 8, 4, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
        CGContextSetInterpolationQuality(c, kCGInterpolationMedium);
        CGContextDrawImage(c, CGRectMake(0, 0, 1, 1), img.CGImage);
        CGContextRelease(c); CGColorSpaceRelease(cs);
        [RGB(px[0], px[1], px[2]) getHue:&h saturation:&s brightness:&b alpha:&a];
    }
    b = MIN(0.42, MAX(0.26, b)); s = MIN(0.62, s * 1.15);
    [_music top:[UIColor colorWithHue:h saturation:s brightness:b alpha:1] bottom:[UIColor colorWithHue:h saturation:s brightness:b * 0.68 alpha:1]];
}

- (void)setNews:(NSArray<NSString *> *)lines {   // 一則以上是新聞，各佔一行；只有一句的是提示
    BOOL one = lines.count < 2; _news.text = one ? lines.firstObject : @"";
    for (NSUInteger i = 0; i < 3; i++) _newsRow[i].text = !one && i < lines.count ? lines[i] : @"";
    [self layoutNews];
}

- (void)needUnlock {
    for (UILabel *l in [_mktName arrayByAddingObjectsFromArray:_mktPct]) l.text = @"";
    _unlock.hidden = NO;
    [self setNews:@[@"輸入一次桌上面板的密碼，就能看新聞和切情境，之後記住一年"]];
}

- (void)refresh {
    if (self.presentedViewController) return;   // 看面板或輸入密碼時不更新
    [self deskRequest:@"/api/state" method:@"GET" body:nil completion:^(NSInteger code, id j) {
        self->_linked = code == 200 && !self->_locked;
        MPMusicPlayerController *mp = [MPMusicPlayerController systemMusicPlayer];
        MPMediaItem *it = mp.nowPlayingItem;
        BOOL mine = it && mp.playbackState == MPMusicPlaybackStatePlaying;
        self->_local = NO;
        if (code == 200 && [j isKindOfClass:[NSDictionary class]]) {
            self->_source = SMStr(j[@"source"]);
            // iPad 正在放、又是送到家裡的喇叭（伺服器會說來源是 AirPlay），就當成 iPad 的歌
            if (!(mine && [self->_source isEqualToString:@"AirPlay"]) && ![j[@"idle"] boolValue] && SMStr(j[@"title"]).length) {
                [self showSong:j[@"title"] artist:SMStr(j[@"artist"]) source:self->_source cover:SMStr(j[@"cover"]) playing:[(j[@"playing"] ?: j[@"is_playing"]) boolValue]];
                return;
            }
        }
        self->_local = it != nil;   // 家裡沒在播就看 iPad 自己
        if (it) [self showSong:it.title.length ? it.title : @"未知曲目" artist:it.artist ?: @"" source:@"iPad" cover:nil playing:mp.playbackState == MPMusicPlaybackStatePlaying];
        else [self showSong:@"沒有在播放" artist:@"" source:code == 200 ? @"家裡" : code > 0 ? @"伺服器出錯了" : @"連不到伺服器" cover:nil playing:NO];
    }];

    CFTimeInterval now = CACurrentMediaTime();   // 歌曲每 5 秒、音量每 15 秒（控制中心開著時 5 秒）、新聞每 5 分鐘
    if (!_ctlAt || _cc.open || now - _ctlAt > 14) { _ctlAt = now; [self deskRequest:@"/api/ctl" method:@"GET" body:nil completion:^(NSInteger code, id j) {
        if (code == 401) { self->_locked = YES; self->_linked = NO; self->_newsAt = 0; [self needUnlock]; return; }
        if (code != 200 || ![j isKindOfClass:[NSDictionary class]]) return;
        self->_locked = NO; self->_unlock.hidden = YES;
        if ([j[@"vol"] isKindOfClass:[NSNumber class]] && now > self->_volAt) {   // 問到一半自己改過音量，就不用這次的舊數字
            self->_macVol = [j[@"vol"] integerValue];
            self->_vol.text = [j[@"muted"] isKindOfClass:[NSNumber class]] && [j[@"muted"] boolValue] ? @"靜音" : [NSString stringWithFormat:@"%ld%%", (long)self->_macVol];
        }
    }]; }

    if (_locked || (_newsAt && now - _newsAt < 299)) return;
    _newsAt = now; [self deskRequest:@"/api/news" method:@"GET" body:nil completion:^(NSInteger code, id j) {
        if (code != 200 || ![j isKindOfClass:[NSDictionary class]]) { if (self->_newsAt) self->_newsAt = now - 285; return; }   // 沒拿到，15 秒後再試
        NSArray *mk = [j[@"market"] isKindOfClass:[NSArray class]] ? j[@"market"] : @[];
        for (NSUInteger i = 0; i < 3; i++) {
            NSDictionary *m = i < mk.count && [mk[i] isKindOfClass:[NSDictionary class]] ? mk[i] : nil;
            double pct = [m[@"pct"] respondsToSelector:@selector(doubleValue)] ? [m[@"pct"] doubleValue] : 0;
            self->_mktName[i].text = SMStr(m[@"name"]);
            self->_mktPct[i].text = m ? [NSString stringWithFormat:@"%+.1f%%", pct] : @"";
            self->_mktPct[i].textColor = pct > 0 ? RGB(230, 40, 32) : (pct < 0 ? RGB(24, 150, 64) : [UIColor blackColor]);   // 台股慣例：紅漲綠跌
        }
        NSMutableArray *l = [NSMutableArray array];
        for (NSDictionary *s in ([j[@"stories"] isKindOfClass:[NSArray class]] ? j[@"stories"] : @[]))
            if (l.count < 3 && SMStr(s[@"title"]).length) [l addObject:s[@"title"]];
        [self setNews:l.count ? l : @[@"目前沒有新聞"]];
    }];
}

- (void)promptUnlockPanel {
    UIAlertController *ac = [UIAlertController alertControllerWithTitle:@"解鎖桌上面板" message:@"輸入一次，之後記住一年" preferredStyle:UIAlertControllerStyleAlert];
    [ac addTextFieldWithConfigurationHandler:^(UITextField *tf) { tf.secureTextEntry = YES; tf.placeholder = @"面板密碼"; }];
    [ac addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    __weak UIAlertController *wac = ac;
    [ac addAction:[UIAlertAction actionWithTitle:@"解鎖" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a) {
        NSString *enc = [wac.textFields.firstObject.text ?: @"" stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet alphanumericCharacterSet]];
        [self deskRequest:@"/unlock" method:@"POST" body:[@"key=" stringByAppendingString:enc] completion:^(NSInteger code, id j) {
            if (code == 200 || code == 303) {
                self->_unlock.hidden = YES; self->_locked = NO; self->_ctlAt = self->_newsAt = 0;
                [self showToast:@"已解鎖"]; [self refresh];
            } else [self showToast:code < 0 ? @"連不到伺服器" : @"密碼不對"];
        }];
    }]];
    [self presentViewController:ac animated:YES completion:nil];
}

// ---- 動作 ----
- (void)appTapped:(SMAppView *)a {
    if (_editing) return;
    SMCountUse(a.item);
    NSString *hash = a.item[@"hash"];
    if (hash) { [self openPanel:hash]; return; }
    if ([self openInside:a.item[@"id"]]) return;
    if (!SMOpenBundleID(a.item[@"id"])) [self showToast:[NSString stringWithFormat:@"打不開%@", a.item[@"title"]]];
}
- (void)openPanel:(NSString *)hash {
    SMPanelModalVC *vc = [[SMPanelModalVC alloc] init];
    vc.targetURL = [NSString stringWithFormat:@"%@/%@", kDeskPanelBase, hash];
    vc.wallpaper = _blur; vc.linked = _linked;
    vc.modalPresentationStyle = UIModalPresentationFullScreen;
    vc.modalTransitionStyle = UIModalTransitionStyleCrossDissolve;
    [self presentViewController:vc animated:YES completion:nil];
}
- (void)openSpotify {
    SMSpotifyVC *v = [SMSpotifyVC new];
    [self show:v];
    SMHoldSpotify(^(BOOL ok) { SMDiag(([NSString stringWithFormat:@"spotify hold=%d state=%ld", ok, (long)[UIApplication sharedApplication].applicationState])); if (!ok) [v say:SMSpotifyWhy()]; });
}
- (void)openSearch { [self goTo:[self stops] - 1]; }   // App 資料庫，上面就是搜尋框
- (void)show:(SMPageVC *)vc {
    vc.wallpaper = _blur; vc.linked = _linked;
    vc.modalPresentationStyle = UIModalPresentationFullScreen; vc.modalTransitionStyle = UIModalTransitionStyleCrossDissolve;
    [self presentViewController:vc animated:YES completion:nil];
}
// 能在這裡開的都在這裡開；回傳 NO 的（設定、App Store、Sileo、備忘錄）才跳出去
- (BOOL)openInside:(NSString *)b {
    if ([b isEqual:kSpotify]) [self openSpotify];
    else if ([b isEqual:@"com.apple.mobilecal"]) [self show:[SMCalVC new]];
    else if ([b isEqual:@"com.apple.reminders"]) [self show:[SMTodoVC new]];
    else if ([b isEqual:@"com.apple.mobileslideshow"]) [self show:[SMPhotosVC new]];
    else if ([b isEqual:@"com.apple.mobiletimer"]) [self openStandBy];
    else if ([b isEqual:@"com.apple.mobilesafari"]) { SMWebVC *v = [SMWebVC new]; v.start = @"https://www.google.com/"; [self show:v]; }
    else if ([b isEqual:@"chaoge.ChargeLimiter"]) { SMWebVC *v = [SMWebVC new]; v.start = @"http://127.0.0.1:1230/"; v.bare = YES; [self show:v]; }
    else if ([b isEqual:@"com.apple.camera"]) [self openCamera];
    else if ([b isEqual:@"org.opendisplay-legacy.receiver"]) [self show:[SMDisplayVC new]];
    else if ([b isEqual:@"com.apple.DocumentsApp"]) {
        UIDocumentPickerViewController *v = [[UIDocumentPickerViewController alloc] initWithDocumentTypes:@[@"public.item"] inMode:UIDocumentPickerModeOpen];
        v.delegate = self; [self showFile:v];
    } else return NO;
    return YES;
}
- (void)openCamera {
    if (![UIImagePickerController isSourceTypeAvailable:UIImagePickerControllerSourceTypeCamera]) { [self showToast:@"相機現在不能用"]; return; }
    UIImagePickerController *v = [[UIImagePickerController alloc] init]; v.sourceType = UIImagePickerControllerSourceTypeCamera;
    v.mediaTypes = @[(NSString *)kUTTypeImage, (NSString *)kUTTypeMovie]; v.videoQuality = UIImagePickerControllerQualityTypeHigh; v.delegate = self; v.modalPresentationStyle = UIModalPresentationFullScreen;
    [self presentViewController:v animated:YES completion:nil];
}
- (void)imagePickerController:(UIImagePickerController *)v didFinishPickingMediaWithInfo:(NSDictionary *)i {
    NSString *mov = [i[UIImagePickerControllerMediaURL] path]; UIImage *img = i[UIImagePickerControllerOriginalImage];
    if (mov) UISaveVideoAtPathToSavedPhotosAlbum(mov, self, @selector(saved:error:ctx:), NULL); else if (img) UIImageWriteToSavedPhotosAlbum(img, self, @selector(saved:error:ctx:), NULL);
    [v dismissViewControllerAnimated:YES completion:nil];
}
- (void)saved:(id)x error:(NSError *)e ctx:(void *)c { dispatch_async(dispatch_get_main_queue(), ^{ [self showToast:e ? @"沒存成功，檢查「設定 › 隱私權 › 照片」" : @"已存到照片"]; }); }
- (void)imagePickerControllerDidCancel:(UIImagePickerController *)v { [v dismissViewControllerAnimated:YES completion:nil]; }
- (void)documentPicker:(UIDocumentPickerViewController *)v didPickDocumentsAtURLs:(NSArray<NSURL *> *)u {
    if (!u.count) return;
    [_file stopAccessingSecurityScopedResource]; _file = u[0]; [_file startAccessingSecurityScopedResource]; [self previewWhenClear:20];
}
- (void)showFile:(UIViewController *)c { SMFileVC *p = [SMFileVC new]; p.inner = c; [self show:p]; }
// 選完檔案，選擇器可能自己收掉整頁；等畫面收乾淨再開預覽
- (void)previewWhenClear:(int)n {
    if (!self.presentedViewController || !n) { if (!_file || self.presentedViewController) return; QLPreviewController *q = [[QLPreviewController alloc] init]; q.dataSource = self; q.delegate = self; [self showFile:q]; return; }
    if (!self.presentedViewController.isBeingDismissed) [self dismissViewControllerAnimated:YES completion:nil];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self previewWhenClear:n - 1]; });
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)v { if (self.presentedViewController && !self.presentedViewController.isBeingDismissed) [self dismissViewControllerAnimated:YES completion:nil]; }
- (NSInteger)numberOfPreviewItemsInPreviewController:(QLPreviewController *)c { return _file ? 1 : 0; }
- (id<QLPreviewItem>)previewController:(QLPreviewController *)c previewItemAtIndex:(NSInteger)i { return _file; }
- (void)previewControllerDidDismiss:(QLPreviewController *)c { [_file stopAccessingSecurityScopedResource]; _file = nil; }
- (void)openWeather {
    if (!_wxData) { [self showToast:@"天氣還沒讀到，再試一次"]; [self weather]; return; }
    SMWeatherVC *vc = [[SMWeatherVC alloc] init];
    vc.data = _wxData; vc.linked = _linked;
    vc.modalPresentationStyle = UIModalPresentationFullScreen; vc.modalTransitionStyle = UIModalTransitionStyleCrossDissolve;
    [self presentViewController:vc animated:YES completion:nil];
}
- (void)openDays {
    SMDaysVC *v = [SMDaysVC new]; __weak SoloHomeVC *me = self; v.changed = ^{ for (SMWidget *w in [me live]) if ([w.kind isEqual:@"days"]) [w reload]; }; [self show:v];
}
- (void)openStandBy {
    SMStandByVC *vc = [[SMStandByVC alloc] init];
    vc.modalPresentationStyle = UIModalPresentationFullScreen; vc.modalTransitionStyle = UIModalTransitionStyleCrossDissolve;
    [self presentViewController:vc animated:YES completion:nil];
}
- (void)openToday { [self openPanel:@""]; }

- (void)scene:(NSString *)name label:(NSString *)label {
    [self deskRequest:[@"/api/scene?name=" stringByAppendingString:name] method:@"POST" body:nil completion:^(NSInteger code, id j) {
        if (code == 401) [self promptUnlockPanel];
        else [self showToast:code == 200 ? [@"已切換：" stringByAppendingString:label] : @"連不到伺服器"];
    }];
}
- (void)sceneMovie { [self scene:@"movie" label:@"看片"]; }
- (void)sceneWork  { [self scene:@"work" label:@"工作"]; }
- (void)armSleep:(BOOL)on {
    _sleepArmed = on;
    _scene[2].on = on;
    _sceneLbl[2].text = on ? @"再按一次" : @"睡覺／出門";
}
- (void)sceneSleep {
    if (_sleepArmed) { [self armSleep:NO]; [self scene:@"sleep" label:@"睡覺／出門"]; return; }
    [self armSleep:YES];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (self->_sleepArmed) [self armSleep:NO]; });
}
- (void)toggleLamp {
    [self deskRequest:@"/api/lamp?toggle=1" method:@"POST" body:nil completion:^(NSInteger code, id j) {
        if (code == 401) [self promptUnlockPanel];
        else [self showToast:code == 200 ? @"已切換檯燈" : @"檯燈沒有反應"];
    }];
}
- (void)media:(NSString *)path {
    [self deskRequest:path method:@"POST" body:nil completion:^(NSInteger code, id j) {
        if (code == 401) [self promptUnlockPanel]; else [self refresh];
    }];
}
- (BOOL)localMedia:(NSInteger)what {
    if (!_local) return NO;
    MPMusicPlayerController *p = [MPMusicPlayerController systemMusicPlayer];
    if (what < 0) [p skipToPreviousItem]; else if (what > 0) [p skipToNextItem];
    else if (p.playbackState == MPMusicPlaybackStatePlaying) [p pause]; else [p play];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.6 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self refresh]; });
    return YES;
}
- (void)mediaPrev { if ([self localMedia:-1]) return; [self media:@"/api/prev"]; }
- (void)mediaNext { if ([self localMedia:1]) return; [self media:@"/api/next"]; }
- (void)mediaToggle { if ([self localMedia:0]) return; [self media:@"/api/toggle"]; }
- (void)volDown { [self setMacVolume:MAX(0, _macVol - 8)]; }
- (void)volUp   { [self setMacVolume:MIN(100, _macVol + 8)]; }
- (void)setMacVolume:(NSInteger)v {
    _macVol = v; _volAt = CACurrentMediaTime();
    _vol.text = [NSString stringWithFormat:@"%ld%%", (long)v];
    [self deskRequest:[NSString stringWithFormat:@"/api/ctl?vol=%ld", (long)v] method:@"POST" body:nil completion:^(NSInteger code, id j) {
        if (code == 401) [self promptUnlockPanel];
    }];
}
- (void)brightnessChanged { [UIScreen mainScreen].brightness = _bright.value; }
- (void)toggleAwake {
    BOOL on = ![UIApplication sharedApplication].idleTimerDisabled;
    [UIApplication sharedApplication].idleTimerDisabled = on;
    _awake.on = on;
    [self showToast:[NSString stringWithFormat:@"螢幕常亮：%@　IP %@", on ? @"開" : @"關", SMGetWiFiIP()]];
}

- (void)showToast:(NSString *)msg {
    _toast.text = msg; [self.view bringSubviewToFront:_toast];
    CGFloat w = ceil([msg sizeWithAttributes:@{ NSFontAttributeName: _toast.font }].width) + 48;
    _toast.frame = CGRectMake((self.view.bounds.size.width - w) / 2, 20, w, 44);
    _toast.layer.cornerRadius = 22;
    NSInteger me = ++_toastID;
    [UIView animateWithDuration:0.2 animations:^{ self->_toast.alpha = 1; }];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.0 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        if (me == self->_toastID) [UIView animateWithDuration:0.3 animations:^{ self->_toast.alpha = 0; }];
    });
}

#ifdef SM_SHOT   // 只有測試版會編進去：存截圖給 Mac 看
- (void)save:(NSString *)name {
    UIView *v = self.presentedViewController ? self.presentedViewController.view : self.view;
    UIGraphicsBeginImageContextWithOptions(v.bounds.size, YES, 0);
    [v drawViewHierarchyInRect:v.bounds afterScreenUpdates:YES];
    [UIImagePNGRepresentation(UIGraphicsGetImageFromCurrentImageContext()) writeToFile:[NSString stringWithFormat:@"/tmp/miniduo_%@.png", name] atomically:YES];
    UIGraphicsEndImageContext();
}
- (void)after:(double)s run:(dispatch_block_t)b { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(s * NSEC_PER_SEC)), dispatch_get_main_queue(), b); }
- (void)shot {   // 只看畫面，不送任何控制
    [self after:8 run:^{ [self save:@"home"]; [self goTo:0]; }];
    [self after:11 run:^{ [self save:@"left"]; [self goTo:2]; }];
    [self after:13 run:^{ [self edit:YES]; [self openGallery]; [self->_gallery pick:@"dev" page:1]; }];
    [self after:16 run:^{ [self save:@"gallery"]; [self->_gallery shut]; [self endEdit]; }];
    [self after:18 run:^{ [self openWeather]; }];
    [self after:21 run:^{ [self save:@"weather"]; [self dismissViewControllerAnimated:NO completion:nil]; [self show:[SMInspoVC new]]; }];
    [self after:26 run:^{ [self save:@"wall"]; [self dismissViewControllerAnimated:NO completion:nil]; [self openPanel:@""]; }];
    [self after:31 run:^{ [self save:@"panel"]; [self dismissViewControllerAnimated:NO completion:nil]; [self show:[SMCalVC new]]; }];
    [self after:34 run:^{ [self save:@"calendar"]; [self dismissViewControllerAnimated:NO completion:nil]; [self openStandBy]; }];
    [self after:36 run:^{ [self save:@"standby"]; [self dismissViewControllerAnimated:NO completion:nil]; }];
    [self after:38 run:^{ [self save:@"end"]; }];
}
#endif
@end

// ============================================================================
@interface SoloAppDelegate : UIResponder <UIApplicationDelegate>
@property (strong, nonatomic) UIWindow *window;
@end
@implementation SoloAppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)opts {
    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
    self.window.rootViewController = [[SoloHomeVC alloc] init];
    [self.window makeKeyAndVisible];
    return YES;
}
@end

int main(int argc, char *argv[]) {
    @autoreleasepool { return UIApplicationMain(argc, argv, NSStringFromClass([SMApp class]), NSStringFromClass([SoloAppDelegate class])); }
}
