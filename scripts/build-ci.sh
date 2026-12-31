#!/bin/bash
# miniDuo HK prototype — CI build (macOS runner only; do not run repo code elsewhere)
# Usage: scripts/build-ci.sh [rootless|rootful]
#   rootless (default): .deb installs to /var/jb/Applications  (Dopamine)
#   rootful:            .deb installs to /Applications        (palera1n fallback)
set -euo pipefail
cd "$(dirname "$0")/.."

MODE="${1:-rootless}"
case "$MODE" in
  rootless) PREFIX="var/jb"; ARCH="iphoneos-arm64"; SUFFIX="rootless" ;;
  rootful)  PREFIX="";       ARCH="iphoneos-arm";   SUFFIX="rootful" ;;
  *) echo "unknown mode: $MODE" >&2; exit 1 ;;
esac

SDK="$(xcrun --sdk iphoneos --show-sdk-path)"
echo "SDK: $SDK"
xcodebuild -version || true
command -v ldid >/dev/null || { echo "ldid not found (brew install ldid)" >&2; exit 1; }

APP_DIR="build/miniDuo.app"
rm -rf build dist
mkdir -p "$APP_DIR" dist
cp Info.plist "$APP_DIR/Info.plist"
cp icons/*.png "$APP_DIR/"
# No config.json is bundled: defaults are Hong Kong; server/pages stay empty
# until Vvi drops a config into /var/mobile/Library/miniDuo/config.json.

# App icon (same drawing approach as upstream build_and_install.sh)
python3 - <<'PY'
import os, subprocess, tempfile
src = r'''
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <CoreServices/CoreServices.h>
static void drawIcon(const char *path, int px) {
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, px, px, 8, px * 4, cs, kCGImageAlphaPremultipliedLast);
    CGFloat w = px, h = px;
    CGFloat comps[] = {0.10,0.13,0.33,1.0, 0.50,0.40,0.66,1.0, 0.98,0.72,0.66,1.0};
    CGFloat locs[] = {0.0, 0.60, 1.0};
    CGGradientRef g = CGGradientCreateWithColorComponents(cs, comps, locs, 3);
    CGContextDrawLinearGradient(ctx, g, CGPointMake(0, h), CGPointMake(0, 0), 0);
    CGGradientRelease(g);
    CGRect card = CGRectMake(w*0.10, h*0.56, w*0.58, h*0.30);
    CGPathRef p = CGPathCreateWithRoundedRect(card, w*0.07, w*0.07, NULL);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.28);
    CGContextAddPath(ctx, p); CGContextFillPath(ctx); CGPathRelease(p);
    CGContextSetRGBStrokeColor(ctx, 1, 1, 1, 0.90);
    CGContextSetLineWidth(ctx, w*0.032);
    CGContextAddArc(ctx, w*0.81, h*0.72, w*0.08, 0.3, 5.4, 0);
    CGContextStrokePath(ctx);
    for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) {
        CGRect tile = CGRectMake(w*(0.11 + c*0.30), h*(0.14 + r*0.20), w*0.24, h*0.15);
        CGPathRef tp = CGPathCreateWithRoundedRect(tile, w*0.04, w*0.04, NULL);
        CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.22);
        CGContextAddPath(ctx, tp); CGContextFillPath(ctx); CGPathRelease(tp);
    }
    CGRect dock = CGRectMake(w*0.73, h*0.12, w*0.17, h*0.44);
    CGPathRef dp = CGPathCreateWithRoundedRect(dock, w*0.06, w*0.06, NULL);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.32);
    CGContextAddPath(ctx, dp); CGContextFillPath(ctx); CGPathRelease(dp);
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
    m = os.path.join(d, 'gen.m'); b = os.path.join(d, 'gen')
    open(m, 'w').write(src)
    subprocess.check_call(['clang', '-framework', 'Foundation', '-framework', 'CoreGraphics',
                           '-framework', 'ImageIO', '-framework', 'CoreServices', m, '-o', b])
    subprocess.check_call([b])
PY

FW=(-framework Foundation -framework ImageIO -framework UIKit -framework CoreGraphics
    -framework QuartzCore -framework WebKit -framework MediaPlayer -framework CoreImage
    -framework AVKit -framework StoreKit -framework EventKit -framework EventKitUI
    -framework Photos -framework QuickLook -framework MobileCoreServices
    -framework AVFoundation -framework CoreMedia -framework Network -framework CoreLocation)

# iPad mini 4 = arm64, iPadOS 15.8.8. Deployment target 15.0 (upstream was 12.0).
clang -target arm64-apple-ios15.0 -isysroot "$SDK" -fobjc-arc -O2 -Wall \
  "${FW[@]}" -o "$APP_DIR/miniDuo" miniDuo.m LegacyDisplay/LDStreamReceiver.m

# Platform-application entitlements need ldid on rootless jailbreaks
# (upstream used adhoc codesign on rootful Chimera).
ldid -S"entitlements.plist" "$APP_DIR/miniDuo"
chmod 755 "$APP_DIR/miniDuo"

# --- package .deb ---
STAGE="build/deb-stage"
mkdir -p "$STAGE/DEBIAN" "$STAGE/$PREFIX/Applications"
cp -R "$APP_DIR" "$STAGE/$PREFIX/Applications/miniDuo.app"
sed -e "s/@ARCH@/$ARCH/" -e "s/@MODE@/$MODE/" packaging/DEBIAN/control > "$STAGE/DEBIAN/control"
sed -e "s|@APP_PATH@|/$PREFIX/Applications/miniDuo.app|g" packaging/DEBIAN/postinst > "$STAGE/DEBIAN/postinst"
sed -e "s|@APP_PATH@|/$PREFIX/Applications/miniDuo.app|g" packaging/DEBIAN/prerm > "$STAGE/DEBIAN/prerm"
# rootful: /Applications (collapse double slash from empty prefix)
sed -i '' 's|//Applications|/Applications|g' "$STAGE/DEBIAN/postinst" "$STAGE/DEBIAN/prerm" || \
  sed -i 's|//Applications|/Applications|g' "$STAGE/DEBIAN/postinst" "$STAGE/DEBIAN/prerm"
chmod 755 "$STAGE/DEBIAN/postinst" "$STAGE/DEBIAN/prerm"

VERSION="$(awk -F': ' '/^Version:/{print $2}' "$STAGE/DEBIAN/control")"
DEB="dist/dev.miniduo.hk_${VERSION}_${ARCH}_${SUFFIX}.deb"
dpkg-deb --root-owner-group -b "$STAGE" "$DEB" 2>/dev/null || dpkg-deb -b "$STAGE" "$DEB"

# --- package .app zip (manual SSH install / inspection) ---
(cd build && zip -qr "../dist/miniDuo-${SUFFIX}.app.zip" miniDuo.app)
# --- package .ipa for TrollStore-only install (no jailbreak) ---
mkdir -p build/Payload
cp -R "$APP_DIR" build/Payload/miniDuo.app
(cd build && zip -qr "../dist/miniDuo-${SUFFIX}.ipa" Payload)

ls -lh dist/
echo "OK ($MODE): $DEB"
