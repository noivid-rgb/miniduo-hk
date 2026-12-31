// 照 iPhone Duo 預設桌布的感覺自己畫的：幾張絲綢曲面疊在一起，邊緣受光。純 CoreGraphics，Mac 上也能預覽
#import <CoreGraphics/CoreGraphics.h>

typedef struct { CGFloat x, y; } SMPt;

static void SMCurve(CGMutablePathRef p, const SMPt *a, int n, CGFloat w, CGFloat h, BOOL move) {   // Catmull-Rom 平滑曲線
    if (move) CGPathMoveToPoint(p, NULL, a[0].x * w, a[0].y * h); else CGPathAddLineToPoint(p, NULL, a[0].x * w, a[0].y * h);
    for (int i = 0; i < n - 1; i++) {
        SMPt p0 = a[i ? i - 1 : 0], p1 = a[i], p2 = a[i + 1], p3 = a[i + 2 < n ? i + 2 : n - 1];
        CGPathAddCurveToPoint(p, NULL, (p1.x + (p2.x - p0.x) / 6) * w, (p1.y + (p2.y - p0.y) / 6) * h,
                              (p2.x - (p3.x - p1.x) / 6) * w, (p2.y - (p3.y - p1.y) / 6) * h, p2.x * w, p2.y * h);
    }
}

static CGGradientRef SMGrad(CGColorSpaceRef cs, const CGFloat *c, const CGFloat *loc, int n) {   // c：每色 r g b（0–255）＋alpha
    CGFloat v[32];
    for (int i = 0; i < n; i++) { for (int k = 0; k < 3; k++) v[i * 4 + k] = c[i * 4 + k] / 255; v[i * 4 + 3] = c[i * 4 + 3]; }
    return CGGradientCreateWithColorComponents(cs, v, loc, n);
}

// 一張曲面：沿 edge 的那一側受光，corner 是把形狀補滿的角
static void SMSheet(CGContextRef c, CGColorSpaceRef cs, CGFloat w, CGFloat h, const SMPt *edge, int n, const SMPt *corner, int m,
                    const CGFloat *col, const CGFloat *loc, int k, SMPt from, SMPt to, CGFloat lip) {
    CGMutablePathRef area = CGPathCreateMutable(), line = CGPathCreateMutable();
    SMCurve(area, edge, n, w, h, YES);
    if (m > 3) SMCurve(area, corner, m, w, h, NO);   // 點多的那側也走曲線
    else for (int i = 0; i < m; i++) CGPathAddLineToPoint(area, NULL, corner[i].x * w, corner[i].y * h);
    CGPathCloseSubpath(area);
    SMCurve(line, edge, n, w, h, YES);
    CGFloat u = w / 1024, sh[] = {0.10, 0.06, 0.05, 0.50}, one[] = {1, 1, 1, 1};
    CGColorRef dark = CGColorCreate(cs, sh);
    CGContextSaveGState(c);   // 投在下面那張的影子
    CGContextSetShadowWithColor(c, CGSizeZero, 34 * u, dark);
    CGContextSetFillColorWithColor(c, dark); CGContextAddPath(c, area); CGContextFillPath(c);
    CGContextRestoreGState(c);
    CGContextSaveGState(c);
    CGContextAddPath(c, area); CGContextClip(c);
    CGGradientRef g = SMGrad(cs, col, loc, k);
    CGContextDrawLinearGradient(c, g, CGPointMake(from.x * w, from.y * h), CGPointMake(to.x * w, to.y * h), kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation);
    CGGradientRelease(g);
    CGContextSetLineCap(c, kCGLineCapRound); CGContextSetLineJoin(c, kCGLineJoinRound);
    for (int i = 0; i < 9; i++) {   // 邊緣往內漸淡的反光
        CGFloat t = i / 8.0;
        one[3] = 0.012 + 0.05 * t * t;
        CGContextSetStrokeColorSpace(c, cs); CGContextSetStrokeColor(c, one);
        CGContextSetLineWidth(c, lip * u * (1 - t * 0.86)); CGContextAddPath(c, line); CGContextStrokePath(c);
    }
    one[3] = 0.62; CGContextSetStrokeColor(c, one); CGContextSetLineWidth(c, 3.2 * u);
    CGContextAddPath(c, line); CGContextStrokePath(c);
    CGContextRestoreGState(c);
    CGColorRelease(dark); CGPathRelease(area); CGPathRelease(line);
}

static void SMDrawDuo(CGContextRef c, CGFloat w, CGFloat h) {   // 原點在左上
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    #define SHEET(e, k, col, loc, x1, y1, x2, y2, lip) SMSheet(c, cs, w, h, e, sizeof(e) / sizeof(SMPt), k, sizeof(k) / sizeof(SMPt), col, loc, sizeof(loc) / sizeof(CGFloat), (SMPt){x1, y1}, (SMPt){x2, y2}, lip)

    // 底：右側古銅
    { const CGFloat a[] = {196,152,84,1, 140,102,62,1, 82,60,48,1, 64,46,40,1}, l[] = {0, .3, .7, 1};
      CGGradientRef g = SMGrad(cs, a, l, 4);
      CGContextDrawLinearGradient(c, g, CGPointMake(w * .74, 0), CGPointMake(w * .98, h * .5), kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation);
      CGGradientRelease(g); }
    // 右下米白大曲面，上緣是一道往右揚起的弧
    { const SMPt e[] = {{.50,-.02},{.60,.07},{.69,.18},{.77,.34},{.84,.46},{.92,.505},{1.02,.47}}, k[] = {{1.02,1.02},{.45,1.02}};
      const CGFloat a[] = {176,138,86,1, 214,196,176,1, 222,213,205,1, 206,196,188,1}, l[] = {0, .35, .65, 1};
      SHEET(e, k, a, l, .56, .02, .92, .62, 46); }
    // 中間深棕摺子
    { const SMPt e[] = {{.55,-.02},{.60,.12},{.645,.34},{.70,.58},{.76,.80},{.86,1.02}}, k[] = {{1.02,1.02},{1.03,.92},{.985,.80},{.91,.68},{.82,.53},{.74,.36},{.68,.20},{.62,.08}};
      const CGFloat a[] = {188,150,104,1, 120,92,72,1, 70,51,43,1, 96,76,66,1, 168,152,142,1}, l[] = {0, .3, .55, .78, 1};
      SHEET(e, k, a, l, .58, .20, .97, .84, 30); }
    // 中間直立的米色長面
    { const SMPt e[] = {{.86,1.02},{.76,.80},{.70,.58},{.645,.34},{.60,.12},{.55,-.02}}, k[] = {{.40,-.02},{.40,1.02}};
      const CGFloat a[] = {150,128,116,1, 206,192,180,1, 226,217,208,1, 178,160,148,1}, l[] = {0, .35, .68, 1};
      SHEET(e, k, a, l, .47, .30, .76, .56, 26); }
    // 左半：深紫灰往右變暖
    { const SMPt e[] = {{.585,1.02},{.50,.90},{.482,.74},{.505,.56},{.545,.36},{.558,.18},{.525,-.02}}, k[] = {{-.02,-.02},{-.02,1.02}};
      const CGFloat a[] = {38,34,48,1, 74,66,76,1, 136,118,116,1, 178,158,148,1}, l[] = {0, .34, .72, 1};
      SHEET(e, k, a, l, .02, .02, .56, .42, 34); }
    // 左邊往下滑的淡紫灰面
    { const SMPt e[] = {{.05,-.02},{.16,.05},{.245,.19},{.30,.38},{.36,.62},{.44,.84},{.56,1.02}}, k[] = {{-.02,1.02},{-.02,-.02}};
      const CGFloat a[] = {32,32,46,1, 58,56,72,1, 118,108,114,1, 166,152,150,1}, l[] = {0, .38, .74, 1};
      SHEET(e, k, a, l, .02, .10, .40, .92, 30); }
    // 左下藍灰弧面
    { const SMPt e[] = {{-.02,.66},{.02,.545},{.085,.492},{.16,.52},{.24,.64},{.33,.82},{.42,.93},{.53,1.02}}, k[] = {{-.02,1.02}};
      const CGFloat a[] = {42,52,74,1, 86,100,124,1, 150,150,160,1, 186,176,176,1}, l[] = {0, .4, .75, 1};
      SHEET(e, k, a, l, .02, .56, .30, 1.0, 30); }
    #undef SHEET
    CGColorSpaceRelease(cs);
}
