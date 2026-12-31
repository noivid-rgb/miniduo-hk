#!/bin/zsh
set -e
cd "${0:A:h}"

# 用法：./build_and_install.sh            只編譯
#       IPAD_HOST=root@<iPad 的 IP> ./build_and_install.sh --install
# SDK 要用還能編 arm64 iOS 12 的版本；沒指定就用 Xcode 目前的
SDK=${SDK:-$(xcrun --sdk iphoneos --show-sdk-path)}
SSH=(ssh); SCP=(scp -q -r)
[ -n "${SSH_KEY:-}" ] && { SSH+=(-i "$SSH_KEY"); SCP+=(-i "$SSH_KEY"); }
APP_DIR="build/miniDuo.app"

[ -d "$SDK" ] || { echo "找不到 SDK: $SDK"; exit 1; }

rm -rf build
mkdir -p "$APP_DIR"
cp Info.plist "$APP_DIR/Info.plist"
cp icons/*.png "$APP_DIR/"
[ -f config.json ] && cp config.json "$APP_DIR/config.json"   # 自己的設定；沒有也能編

# 產生 App Icon (152x152 與 120x120)
python3 - <<'PY'
import os, subprocess, tempfile
# 用 CoreGraphics 在本機畫 App Icon（暮色漸層＋上方卡片＋右側 5 格 Dock 縮影）
src = r'''
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <CoreServices/CoreServices.h>

static void drawIcon(const char *path, int px) {
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, px, px, 8, px * 4, cs, kCGImageAlphaPremultipliedLast);
    CGFloat w = px, h = px;

    // 漸層背景
    CGFloat comps[] = {
        0.10, 0.13, 0.33, 1.0,
        0.50, 0.40, 0.66, 1.0,
        0.98, 0.72, 0.66, 1.0
    };
    CGFloat locs[] = {0.0, 0.60, 1.0};
    CGGradientRef g = CGGradientCreateWithColorComponents(cs, comps, locs, 3);
    CGContextDrawLinearGradient(ctx, g, CGPointMake(0, h), CGPointMake(0, 0), 0);
    CGGradientRelease(g);

    // 左上卡片
    CGRect card = CGRectMake(w*0.10, h*0.56, w*0.58, h*0.30);
    CGPathRef p = CGPathCreateWithRoundedRect(card, w*0.07, w*0.07, NULL);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.28);
    CGContextAddPath(ctx, p); CGContextFillPath(ctx);
    CGPathRelease(p);

    // 右上圓環
    CGContextSetRGBStrokeColor(ctx, 1, 1, 1, 0.90);
    CGContextSetLineWidth(ctx, w*0.032);
    CGContextAddArc(ctx, w*0.81, h*0.72, w*0.08, 0.3, 5.4, 0);
    CGContextStrokePath(ctx);

    // 左下 2x2 方塊
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 2; c++) {
            CGRect tile = CGRectMake(w*(0.11 + c*0.30), h*(0.14 + r*0.20), w*0.24, h*0.15);
            CGPathRef tp = CGPathCreateWithRoundedRect(tile, w*0.04, w*0.04, NULL);
            CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.22);
            CGContextAddPath(ctx, tp); CGContextFillPath(ctx);
            CGPathRelease(tp);
        }
    }

    // 右側垂直 Dock
    CGRect dock = CGRectMake(w*0.73, h*0.12, w*0.17, h*0.44);
    CGPathRef dp = CGPathCreateWithRoundedRect(dock, w*0.06, w*0.06, NULL);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.32);
    CGContextAddPath(ctx, dp); CGContextFillPath(ctx);
    CGPathRelease(dp);

    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
    CGImageDestinationRef dest = CGImageDestinationCreateWithURL(url, kUTTypePNG, 1, NULL);
    CGImageDestinationAddImage(dest, img, NULL);
    CGImageDestinationFinalize(dest);
    CFRelease(dest); CFRelease(url); CGImageRelease(img);
    CGContextRelease(ctx); CGColorSpaceRelease(cs);
}

int main() {
    drawIcon("build/miniDuo.app/AppIcon76x76@2x.png", 152);
    drawIcon("build/miniDuo.app/AppIcon60x60@2x.png", 120);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    m = os.path.join(d, 'gen.m')
    b = os.path.join(d, 'gen')
    open(m, 'w').write(src)
    subprocess.check_call(['clang', '-framework', 'Foundation', '-framework', 'CoreGraphics', '-framework', 'ImageIO', '-framework', 'CoreServices', m, '-o', b])
    subprocess.check_call([b])
PY

FW=(-framework Foundation -framework ImageIO -framework UIKit -framework CoreGraphics -framework QuartzCore -framework WebKit -framework MediaPlayer -framework CoreImage -framework AVKit -framework StoreKit -framework EventKit -framework EventKitUI -framework Photos -framework QuickLook -framework MobileCoreServices -framework AVFoundation -framework CoreMedia -framework Network -framework CoreLocation)
clang -target arm64-apple-ios12.0 -isysroot "$SDK" -fobjc-arc -O2 -Wall ${=EXTRA:-} $FW -o "$APP_DIR/miniDuo" miniDuo.m LegacyDisplay/LDStreamReceiver.m   # 副螢幕的連線核心是 LegacyDisplay（MIT）
codesign -f -s - --entitlements entitlements.plist "$APP_DIR/miniDuo"

echo "編譯完成：$APP_DIR"

if [ "${1:-}" = "--install" ]; then
    [ -n "${IPAD_HOST:-}" ] || { echo "error: 先設定 IPAD_HOST，例如 IPAD_HOST=root@192.0.2.20"; exit 1; }
    echo "部署到 $IPAD_HOST..."
    # 先整包傳到暫存區、確認執行檔完整，再一次換上去。少了執行檔的 App 會讓 iPad 主畫面一直當掉
    SUM=$(md5 -q "$APP_DIR/miniDuo")
    $SSH "$IPAD_HOST" "rm -rf /var/root/smnew; mkdir -p /var/root/smnew"
    $SCP "$APP_DIR" "$IPAD_HOST:/var/root/smnew/"
    GOT=$($SSH "$IPAD_HOST" "cat /var/root/smnew/miniDuo.app/miniDuo" | md5 -q)
    [ "$SUM" = "$GOT" ] || { echo "error: 傳輸不完整，沒有更換 iPad 上的版本"; exit 1; }
    D=/Applications/${APP_NAME:-miniDuo}.app
    $SSH "$IPAD_HOST" "chmod 755 /var/root/smnew/miniDuo.app/miniDuo; killall miniDuo 2>/dev/null; rm -rf /var/root/smold; [ -d $D ] && mv $D /var/root/smold; mv /var/root/smnew/miniDuo.app $D && uicache -p $D; rm -rf /var/root/smold /var/root/smnew"
    echo "安裝完成！"
fi
