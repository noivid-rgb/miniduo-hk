// 靈感庫（圖牆、整頁）和額度的資料：都從自己的伺服器拿，拿不到就用上次存的（由 miniDuo.m 引入）
#import <ImageIO/ImageIO.h>
static void SMDeskGet(NSString *path, void (^cb)(NSInteger code, NSData *d)) {   // cb 在主執行緒；cookie 是解鎖桌上面板時存的
    NSURLRequest *q = [NSURLRequest requestWithURL:[NSURL URLWithString:[kDeskPanelBase stringByAppendingString:path]] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:12];
    [[[NSURLSession sharedSession] dataTaskWithRequest:q completionHandler:^(NSData *d, NSURLResponse *r, NSError *e) { NSInteger c = e ? -1 : [(NSHTTPURLResponse *)r statusCode]; dispatch_async(dispatch_get_main_queue(), ^{ cb(c, c == 200 ? d : nil); }); }] resume];
}
static NSString *SMKeep(NSString *name) {
    static NSString *dir; static dispatch_once_t o; dispatch_once(&o, ^{ dir = [NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES).firstObject stringByAppendingPathComponent:@"miniduo"]; [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil]; });
    return [dir stringByAppendingPathComponent:name];
}
static NSDictionary *SMJSON(NSData *d) { id j = d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil; return [j isKindOfClass:[NSDictionary class]] ? j : nil; }
// 拿一份 JSON：先給上次存的，再給新的。code 是這次連線的結果，0 是還沒連
static void SMDeskJSON(NSString *path, NSString *file, void (^cb)(NSInteger code, NSDictionary *j)) {
    NSDictionary *old = SMJSON([NSData dataWithContentsOfFile:SMKeep(file)]); if (old) cb(0, old);
    SMDeskGet(path, ^(NSInteger c, NSData *d) { NSDictionary *j = SMJSON(d); if (j) [d writeToFile:SMKeep(file) atomically:YES]; cb(j ? 200 : c == 200 ? -1 : c, j ?: old); });
}
static NSString *SMDeskWhy(NSInteger c) { return c == 401 ? @"打開「桌上面板」輸入一次密碼" : @"連不到桌上面板"; }

// ---- 靈感卡 ----
static NSArray<NSDictionary *> *sWall; static NSDate *sWallAt;
static void SMWall(void (^cb)(NSInteger code, NSArray<NSDictionary *> *cards)) {   // 10 分鐘內不重拿
    if (sWall && -[sWallAt timeIntervalSinceNow] < 600) { cb(200, sWall); return; }
    SMDeskJSON(@"/api/wall", @"wall.json", ^(NSInteger c, NSDictionary *j) {
        NSArray *a = [j[@"cards"] isKindOfClass:[NSArray class]] ? j[@"cards"] : nil; if (a.count) sWall = a; if (c == 200) sWallAt = [NSDate date];
        cb(c, sWall);
    });
}
static NSString *SMWallName(NSDictionary *c) {   // 標題多半是「名稱：說明」，小地方只放名稱
    NSString *t = [c[@"title"] isKindOfClass:[NSString class]] ? c[@"title"] : @""; NSRange r = [t rangeOfString:@"：" options:NSBackwardsSearch];
    while (r.location != NSNotFound && r.location > 24) r = [t rangeOfString:@"：" options:NSBackwardsSearch range:NSMakeRange(0, r.location)];
    return r.location != NSNotFound && r.location > 1 ? [t substringToIndex:r.location] : t;
}
static void SMWallPic(NSString *h, CGFloat px, void (^cb)(UIImage *i)) {   // 照要用的大小解碼，省記憶體；檔名就是內容，存過就不再下載
    static NSCache *mem; static dispatch_queue_t q; static dispatch_once_t o; dispatch_once(&o, ^{ mem = [[NSCache alloc] init]; mem.totalCostLimit = 40 << 20; q = dispatch_queue_create("solo.wall", DISPATCH_QUEUE_SERIAL); });
    NSString *k = [NSString stringWithFormat:@"%@@%d", h, (int)px]; UIImage *hit = [mem objectForKey:k]; if (hit) { cb(hit); return; }
    UIImage *(^make)(NSData *) = ^UIImage *(NSData *d) {
        CGImageSourceRef s = d ? CGImageSourceCreateWithData((__bridge CFDataRef)d, NULL) : NULL; if (!s) return nil;
        CGImageRef c = CGImageSourceCreateThumbnailAtIndex(s, 0, (__bridge CFDictionaryRef)@{ (id)kCGImageSourceCreateThumbnailFromImageAlways: @YES, (id)kCGImageSourceCreateThumbnailWithTransform: @YES, (id)kCGImageSourceShouldCacheImmediately: @YES, (id)kCGImageSourceThumbnailMaxPixelSize: @(px) }); CFRelease(s);
        if (!c) return nil;
        UIImage *i = [UIImage imageWithCGImage:c scale:2 orientation:UIImageOrientationUp]; [mem setObject:i forKey:k cost:CGImageGetBytesPerRow(c) * CGImageGetHeight(c)]; CGImageRelease(c); return i;
    };
    dispatch_async(q, ^{
        UIImage *i = make([NSData dataWithContentsOfFile:SMKeep(h)]); if (i) { dispatch_async(dispatch_get_main_queue(), ^{ cb(i); }); return; }
        SMDeskGet([@"/api/wall/" stringByAppendingString:h], ^(NSInteger c, NSData *d) { dispatch_async(q, ^{ UIImage *n = make(d); if (n) [d writeToFile:SMKeep(h) atomically:YES]; dispatch_async(dispatch_get_main_queue(), ^{ cb(n); }); }); });
    });
}

// ---- 整頁：上面切分類，下面圖牆；點一張看大圖和「好在哪」 ----
@interface SMInspoCell : UICollectionViewCell
@property (nonatomic, strong) UIImageView *iv; @property (nonatomic, strong) UILabel *name, *mark; @property (nonatomic, copy) NSString *want;
- (void)show:(NSString *)h px:(CGFloat)px;
@end
@implementation SMInspoCell
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _iv = [[UIImageView alloc] init]; _iv.clipsToBounds = YES; _iv.contentMode = UIViewContentModeScaleAspectFill; [self.contentView addSubview:_iv];
        _mark = SMLabel(20, UIFontWeightSemibold, 0.4); _mark.textAlignment = NSTextAlignmentCenter; [self.contentView addSubview:_mark];
        _name = SMLabel(14, UIFontWeightMedium, 0.92); _name.numberOfLines = 2; [self.contentView addSubview:_name];
    }
    return self;
}
- (void)show:(NSString *)h px:(CGFloat)px {
    _want = h; _iv.image = nil; if (!h) return; __weak SMInspoCell *w = self; __block BOOL now = YES;
    SMWallPic(h, px, ^(UIImage *i) { if (![w.want isEqual:h]) return; w.iv.image = i; if (now) return; w.iv.alpha = 0; [UIView animateWithDuration:0.2 animations:^{ w.iv.alpha = 1; }]; }); now = NO;
}
@end

@interface SMInspoVC : SMPageVC <UICollectionViewDataSource, UICollectionViewDelegate>
@end
@implementation SMInspoVC { NSArray<NSDictionary *> *_all, *_hit; NSDictionary *_card; UICollectionView *_wall, *_big; UIView *_seg, *_thumb, *_viewer; UILabel *_none; UIPageControl *_pg; NSInteger _cat; }
- (NSArray<NSString *> *)cats { return @[@"全部", @"剪輯", @"動態", @"平面", @"攝影", @"手作"]; }
- (UICollectionView *)grid:(CGRect)f layout:(UICollectionViewFlowLayout *)l {
    UICollectionView *c = [[UICollectionView alloc] initWithFrame:f collectionViewLayout:l]; c.backgroundColor = [UIColor clearColor]; c.dataSource = self; c.delegate = self; c.indicatorStyle = UIScrollViewIndicatorStyleWhite; c.showsHorizontalScrollIndicator = NO;
    c.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever; [c registerClass:[SMInspoCell class] forCellWithReuseIdentifier:@"i"]; return c;
}
- (void)viewDidLoad {
    self.head = @"靈感庫"; [super viewDidLoad];
    _seg = [[UIView alloc] initWithFrame:CGRectMake(454, 48, 420, 36)]; _seg.backgroundColor = RGBA(118, 118, 128, 0.36); SMRound(_seg.layer, 10); [self.view addSubview:_seg];
    _thumb = [[UIView alloc] initWithFrame:CGRectMake(2, 2, 66, 32)]; _thumb.backgroundColor = RGBA(140, 140, 148, 0.9); SMRound(_thumb.layer, 8); [_seg addSubview:_thumb];
    for (NSInteger i = 0; i < 6; i++) {
        UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom]; b.frame = CGRectMake(70 * i, -4, 70, 44); b.tag = i; [b setTitle:[self cats][i] forState:UIControlStateNormal]; b.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightMedium];
        [b addTarget:self action:@selector(turn:) forControlEvents:UIControlEventTouchUpInside]; [_seg addSubview:b];
    }
    UIView *b = [self box:CGRectMake(53, 108, 821, 605)]; _none = [self note:@"讀取中" in:b];
    UICollectionViewFlowLayout *l = [[UICollectionViewFlowLayout alloc] init]; l.itemSize = CGSizeMake(184, 232); l.minimumInteritemSpacing = 12; l.minimumLineSpacing = 16; l.sectionInset = UIEdgeInsetsMake(20, 20, 20, 20);
    _wall = [self grid:b.bounds layout:l]; _wall.alwaysBounceVertical = YES; [b addSubview:_wall];
    __weak SMInspoVC *w = self; SMWall(^(NSInteger c, NSArray *a) { [w got:a code:c]; });
}
- (void)got:(NSArray *)a code:(NSInteger)c {
    if (!a.count) { _none.text = c ? SMDeskWhy(c) : @"讀取中"; return; }
    if ([a isEqual:_all]) return;
    _all = a; [self filter];
}
- (void)filter {
    NSString *k = [self cats][_cat]; _hit = _cat ? [_all filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NSDictionary *d, id b) { return [d[@"cat"] isEqual:k]; }]] : _all;
    _none.text = _hit.count || !_all ? @"" : [NSString stringWithFormat:@"還沒有%@的靈感", k]; [_wall reloadData]; _wall.contentOffset = CGPointZero;
}
- (void)turn:(UIButton *)b {
    if (b.tag == _cat) return;
    _cat = b.tag; [UIView animateWithDuration:0.3 delay:0 usingSpringWithDamping:0.86 initialSpringVelocity:0 options:UIViewAnimationOptionBeginFromCurrentState animations:^{ self->_thumb.frame = CGRectMake(2 + 70 * self->_cat, 2, 66, 32); } completion:nil];
    if (_all) [UIView transitionWithView:_wall duration:0.2 options:UIViewAnimationOptionTransitionCrossDissolve animations:^{ [self filter]; } completion:nil];
}
- (NSInteger)collectionView:(UICollectionView *)c numberOfItemsInSection:(NSInteger)s { return c == _big ? [_card[@"imgs"] count] : _hit.count; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)c cellForItemAtIndexPath:(NSIndexPath *)p {
    SMInspoCell *x = [c dequeueReusableCellWithReuseIdentifier:@"i" forIndexPath:p];
    if (c == _big) { x.iv.frame = x.bounds; x.iv.contentMode = UIViewContentModeScaleAspectFit; [x show:_card[@"imgs"][p.item] px:900]; return x; }
    NSDictionary *d = _hit[p.item]; x.iv.frame = CGRectMake(0, 0, 184, 184); x.mark.frame = x.iv.frame; SMRound(x.iv.layer, 16); x.iv.backgroundColor = WHITE(0.10);
    NSString *h = [d[@"imgs"] firstObject]; x.mark.text = h ? @"" : d[@"cat"]; x.name.frame = CGRectMake(2, 191, 180, 36); x.name.text = SMWallName(d); [x.name sizeToFit]; x.name.frame = CGRectMake(2, 191, 180, MIN(36, x.name.bounds.size.height));
    x.isAccessibilityElement = YES; x.accessibilityLabel = d[@"title"]; [x show:h px:560]; return x;
}
- (void)collectionView:(UICollectionView *)c didSelectItemAtIndexPath:(NSIndexPath *)p { if (c == _wall) [self open:_hit[p.item]]; }
- (void)scrollViewDidScroll:(UIScrollView *)s { if (s == _big && s.bounds.size.width) _pg.currentPage = lround(s.contentOffset.x / s.bounds.size.width); }

- (NSAttributedString *)words:(NSDictionary *)c {   // 「好在哪」排最前面，其他照筆記的順序
    NSMutableArray<NSString *> *cur = [NSMutableArray arrayWithObject:@""]; NSMutableArray<NSMutableArray<NSString *> *> *good = [NSMutableArray array], *rest = [NSMutableArray arrayWithObject:cur];
    for (NSString *raw in [c[@"body"] componentsSeparatedByString:@"\n"]) {
        NSString *l = [[[raw stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] stringByReplacingOccurrencesOfString:@"**" withString:@""] stringByReplacingOccurrencesOfString:@"`" withString:@""];
        if (!l.length || [l hasPrefix:@"# "] || [l hasPrefix:@"---"]) continue;
        if ([l hasPrefix:@"##"]) { l = [l stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"# "]]; cur = [NSMutableArray arrayWithObject:l]; [[l hasPrefix:@"好在哪"] ? good : rest addObject:cur]; continue; }
        [cur addObject:l];
    }
    NSMutableAttributedString *o = [[NSMutableAttributedString alloc] init];
    void (^add)(NSString *, CGFloat, UIFontWeight, CGFloat, CGFloat, CGFloat) = ^(NSString *t, CGFloat z, UIFontWeight w, CGFloat a, CGFloat before, CGFloat hang) {
        NSMutableParagraphStyle *g = [[NSMutableParagraphStyle alloc] init]; g.lineSpacing = z * 0.24; g.paragraphSpacingBefore = before; g.headIndent = hang; g.tabStops = @[[[NSTextTab alloc] initWithTextAlignment:NSTextAlignmentLeft location:MAX(1, hang) options:@{}]];
        [o appendAttributedString:[[NSAttributedString alloc] initWithString:[t stringByAppendingString:@"\n"] attributes:@{ NSFontAttributeName: [UIFont systemFontOfSize:z weight:w], NSForegroundColorAttributeName: WHITE(a), NSParagraphStyleAttributeName: g }]];
    };
    add([NSString stringWithFormat:@"%@・%@", c[@"cat"], [c[@"date"] stringByReplacingOccurrencesOfString:@"-" withString:@"/"]], 14, UIFontWeightSemibold, 0.55, 0, 0); add(c[@"title"], 23, UIFontWeightBold, 1, 6, 0);
    for (NSArray<NSString *> *s in [good arrayByAddingObjectsFromArray:rest]) {
        if (s.count < 2) continue;
        if (s[0].length) add(s[0], 17, UIFontWeightSemibold, 1, 22, 0);
        for (NSUInteger i = 1; i < s.count; i++) { BOOL b = [s[i] hasPrefix:@"- "]; add(b ? [@"•\t" stringByAppendingString:[s[i] substringFromIndex:2]] : s[i], 15, UIFontWeightRegular, 0.82, i == 1 && !s[0].length ? 14 : 8, b ? 15 : 0); }
    }
    return o;
}
- (void)open:(NSDictionary *)c {
    if (_viewer) return;
    _card = c; _viewer = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; _viewer.backgroundColor = RGB(12, 12, 14); _viewer.alpha = 0; NSArray *im = c[@"imgs"]; CGFloat x = 53;
    if (im.count) {
        UICollectionViewFlowLayout *l = [[UICollectionViewFlowLayout alloc] init]; l.itemSize = CGSizeMake(490, 636); l.minimumLineSpacing = 0; l.minimumInteritemSpacing = 0; l.scrollDirection = UICollectionViewScrollDirectionHorizontal;
        _big = [self grid:CGRectMake(53, 54, 490, 636) layout:l]; _big.pagingEnabled = YES; [_viewer addSubview:_big];
        _pg = [[UIPageControl alloc] initWithFrame:CGRectMake(53, 702, 490, 20)]; _pg.numberOfPages = im.count; _pg.hidesForSinglePage = YES; _pg.userInteractionEnabled = NO; _pg.pageIndicatorTintColor = WHITE(0.3); _pg.currentPageIndicatorTintColor = [UIColor whiteColor]; [_viewer addSubview:_pg]; x = 575;
    }
    UITextView *t = [[UITextView alloc] initWithFrame:CGRectMake(x, 0, 886 - x, 768)]; t.backgroundColor = [UIColor clearColor]; t.editable = NO; t.selectable = NO; t.textContainerInset = UIEdgeInsetsMake(54, 0, 54, 8); t.textContainer.lineFragmentPadding = 0; t.indicatorStyle = UIScrollViewIndicatorStyleWhite;
    t.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever; t.attributedText = [self words:c]; [_viewer addSubview:t];
    SMRoundBtn *b = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"回靈感庫" target:self action:@selector(shut)]; b.frame = CGRectMake(kRailX - 27, 136, 54, 54); [_viewer addSubview:b];
    [self.view addSubview:_viewer]; _viewer.transform = CGAffineTransformMakeScale(0.96, 0.96);
    [UIView animateWithDuration:0.28 delay:0 usingSpringWithDamping:0.9 initialSpringVelocity:0 options:0 animations:^{ self->_viewer.alpha = 1; self->_viewer.transform = CGAffineTransformIdentity; } completion:nil];
}
- (void)shut { UIView *v = _viewer; _viewer = nil; _big.delegate = nil; _big.dataSource = nil; _big = nil; [UIView animateWithDuration:0.2 animations:^{ v.alpha = 0; v.transform = CGAffineTransformMakeScale(0.96, 0.96); } completion:^(BOOL f) { [v removeFromSuperview]; }]; }
@end
