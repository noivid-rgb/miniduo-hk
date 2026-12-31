// Spotify 頁：首頁、搜尋、音樂庫、播放頁（由 miniDuo.m 引入，排在 SoloInspo.h 後面）
// 資料和控制都走自己伺服器的 /api/sp/*（格式在 docs/API.md），聲音由這台 iPad 背景的 Spotify 出。外觀是 miniDuo 自己的玻璃，不仿 Spotify；封面照規定不裁切、只收小圓角
static NSString *SMEsc(NSString *s) { return [s ?: @"" stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet characterSetWithCharactersInString:@"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_."]] ?: @""; }
static void SMSp(NSString *path, BOOL post, void (^cb)(NSDictionary *j, NSString *err)) {   // err 是要給人看的話，沒事就是 nil
    NSMutableURLRequest *q = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:[NSString stringWithFormat:@"%@/api/sp/%@", kDeskPanelBase, path]] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:25];
    if (post) q.HTTPMethod = @"POST";
    [[[NSURLSession sharedSession] dataTaskWithRequest:q completionHandler:^(NSData *d, NSURLResponse *r, NSError *e) {
        NSInteger c = e ? -1 : [(NSHTTPURLResponse *)r statusCode]; NSDictionary *j = SMJSON(d); NSString *w = c != 200 || !j ? SMDeskWhy(c) : [j[@"error"] isKindOfClass:[NSString class]] ? j[@"error"] : nil;
        dispatch_async(dispatch_get_main_queue(), ^{ cb(j ?: @{}, w); });
    }] resume];
}
static void SMSpPic(NSString *u, CGFloat px, void (^cb)(UIImage *i)) {   // 照要用的大小解碼；下載過的由系統快取
    static NSCache *mem; static dispatch_queue_t q; static dispatch_once_t o; dispatch_once(&o, ^{ mem = [[NSCache alloc] init]; mem.totalCostLimit = 30 << 20; q = dispatch_queue_create("solo.sp", DISPATCH_QUEUE_SERIAL); });
    NSURL *l = u.length ? [NSURL URLWithString:u] : nil; if (!l) { cb(nil); return; }
    NSString *k = [NSString stringWithFormat:@"%@@%d", u, (int)px]; UIImage *hit = [mem objectForKey:k]; if (hit) { cb(hit); return; }
    [[[NSURLSession sharedSession] dataTaskWithRequest:[NSURLRequest requestWithURL:l cachePolicy:NSURLRequestReturnCacheDataElseLoad timeoutInterval:20] completionHandler:^(NSData *d, NSURLResponse *r, NSError *e) { dispatch_async(q, ^{
        CGImageSourceRef s = d ? CGImageSourceCreateWithData((__bridge CFDataRef)d, NULL) : NULL;
        CGImageRef c = s ? CGImageSourceCreateThumbnailAtIndex(s, 0, (__bridge CFDictionaryRef)@{ (id)kCGImageSourceCreateThumbnailFromImageAlways: @YES, (id)kCGImageSourceShouldCacheImmediately: @YES, (id)kCGImageSourceThumbnailMaxPixelSize: @(px) }) : NULL;
        UIImage *i = c ? [UIImage imageWithCGImage:c scale:2 orientation:UIImageOrientationUp] : nil; if (i) [mem setObject:i forKey:k cost:CGImageGetBytesPerRow(c) * CGImageGetHeight(c)];
        if (c) CGImageRelease(c);
        if (s) CFRelease(s);
        dispatch_async(dispatch_get_main_queue(), ^{ cb(i); });
    }); }] resume];
}

@interface SMCover : UIImageView   // 封面；沒圖就放音符
- (void)show:(NSString *)u;
@end
@implementation SMCover { NSString *_want; UIImageView *_note; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) { self.contentMode = UIViewContentModeScaleAspectFit; self.clipsToBounds = YES; self.backgroundColor = WHITE(0.10); _note = [[UIImageView alloc] init]; _note.contentMode = UIViewContentModeCenter; [self addSubview:_note]; }
    return self;
}
- (void)layoutSubviews { [super layoutSubviews]; CGFloat w = self.bounds.size.width; self.layer.cornerRadius = w > 100 ? 8 : 4; _note.frame = self.bounds; _note.image = SMSym(@"music.note", floor(w * 0.42), WHITE(0.35)); }
- (void)show:(NSString *)u {
    u = SMTxt(u); if (_want && [_want isEqual:u]) return;
    _want = u; self.image = nil; _note.hidden = NO; __weak SMCover *w = self;
    SMSpPic(u, self.bounds.size.width * 2, ^(UIImage *i) { SMCover *s = w; if (!s || ![s->_want isEqual:u]) return; s.image = i; s->_note.hidden = i != nil; if (!i) s->_want = nil; });
}
@end

// ---- 一列：歌、專輯、歌手、播放清單 ----
@interface SMSpCell : UITableViewCell
@property (nonatomic, strong) SMCover *pic; @property (nonatomic, strong) UILabel *num, *a, *b; @property (nonatomic, strong) UIButton *add; @property (nonatomic, copy) void (^onAdd)(void);
@end
@implementation SMSpCell
- (instancetype)initWithStyle:(UITableViewCellStyle)s reuseIdentifier:(NSString *)r {
    if ((self = [super initWithStyle:s reuseIdentifier:r])) {
        self.backgroundColor = [UIColor clearColor]; UIView *v = [UIView new]; v.backgroundColor = WHITE(0.12); self.selectedBackgroundView = v;
        _pic = [[SMCover alloc] initWithFrame:CGRectMake(20, 8, 48, 48)]; _num = SMLabel(16, UIFontWeightMedium, 0.55); _num.textAlignment = NSTextAlignmentCenter; _num.frame = _pic.frame; _a = SMLabel(17, UIFontWeightSemibold, 1); _b = SMLabel(14, UIFontWeightMedium, 0.62);
        _add = [UIButton buttonWithType:UIButtonTypeCustom]; [_add setImage:SMGlyphImage(SMGlyphPlus, 20, WHITE(0.7)) forState:UIControlStateNormal]; [_add addTarget:self action:@selector(tapAdd) forControlEvents:UIControlEventTouchUpInside];
        for (UIView *x in @[_pic, _num, _a, _b, _add]) [self.contentView addSubview:x];
    }
    return self;
}
- (void)tapAdd { if (_onAdd) _onAdd(); }
- (void)layoutSubviews {
    [super layoutSubviews]; CGFloat w = self.contentView.bounds.size.width, r = _add.hidden ? 20 : 68; _add.frame = CGRectMake(w - 64, 4, 56, 56); BOOL one = !_b.text.length;
    _a.frame = CGRectMake(84, one ? 20 : 10, w - 84 - r, 24); _b.frame = CGRectMake(84, 34, w - 84 - r, 20);
}
@end

// ---- 橫排的封面 ----
@interface SMShelfItem : UICollectionViewCell
@property (nonatomic, strong) SMCover *pic; @property (nonatomic, strong) UILabel *a, *b;
@end
@implementation SMShelfItem
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _pic = [[SMCover alloc] initWithFrame:CGRectMake(0, 0, 144, 144)]; _a = SMLabel(15, UIFontWeightSemibold, 1); _a.frame = CGRectMake(0, 152, 144, 20); _b = SMLabel(13, UIFontWeightMedium, 0.6); _b.frame = CGRectMake(0, 172, 144, 18);
        for (UIView *x in @[_pic, _a, _b]) [self.contentView addSubview:x];
        self.isAccessibilityElement = YES;
    }
    return self;
}
- (void)setHighlighted:(BOOL)h { [super setHighlighted:h]; [UIView animateWithDuration:0.15 animations:^{ self.contentView.alpha = h ? 0.6 : 1; }]; }
@end
@interface SMShelf : UITableViewCell <UICollectionViewDataSource, UICollectionViewDelegate>
@property (nonatomic, copy) NSArray<NSDictionary *> *items; @property (nonatomic, copy) void (^onPick)(NSInteger i);
@end
@implementation SMShelf { UICollectionView *_c; }
- (instancetype)initWithStyle:(UITableViewCellStyle)s reuseIdentifier:(NSString *)r {
    if ((self = [super initWithStyle:s reuseIdentifier:r])) {
        self.backgroundColor = [UIColor clearColor]; self.selectionStyle = UITableViewCellSelectionStyleNone;
        UICollectionViewFlowLayout *l = [[UICollectionViewFlowLayout alloc] init]; l.scrollDirection = UICollectionViewScrollDirectionHorizontal; l.itemSize = CGSizeMake(144, 192); l.minimumLineSpacing = 16; l.sectionInset = UIEdgeInsetsMake(0, 20, 0, 20);
        _c = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 821, 196) collectionViewLayout:l]; _c.backgroundColor = [UIColor clearColor]; _c.showsHorizontalScrollIndicator = NO; _c.alwaysBounceHorizontal = YES; _c.dataSource = self; _c.delegate = self;
        [_c registerClass:[SMShelfItem class] forCellWithReuseIdentifier:@"s"]; [self.contentView addSubview:_c];
    }
    return self;
}
- (void)setItems:(NSArray *)a { if ([_items isEqual:a]) return; _items = [a copy]; [_c reloadData]; _c.contentOffset = CGPointZero; }
- (NSInteger)collectionView:(UICollectionView *)c numberOfItemsInSection:(NSInteger)s { return _items.count; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)c cellForItemAtIndexPath:(NSIndexPath *)p {
    SMShelfItem *x = [c dequeueReusableCellWithReuseIdentifier:@"s" forIndexPath:p]; NSDictionary *d = _items[p.item]; NSString *y = SMTxt(d[@"year"]);
    x.a.text = SMTxt(d[@"title"]); x.b.text = y.length ? [NSString stringWithFormat:@"%@・%@", y, SMTxt(d[@"kind"])] : SMTxt(d[@"artist"]); [x.pic show:d[@"cover"]]; x.accessibilityLabel = x.a.text; return x;
}
- (void)collectionView:(UICollectionView *)c didSelectItemAtIndexPath:(NSIndexPath *)p { if (_onPick) _onPick(p.item); }
@end

// ---- 專輯、播放清單、歌手頁最上面 ----
@interface SMHero : UITableViewCell
@property (nonatomic, strong) SMCover *pic; @property (nonatomic, strong) UILabel *a, *b; @property (nonatomic, strong) SMRoundBtn *play, *mix; @property (nonatomic, copy) void (^onPlay)(BOOL mix);
@end
@implementation SMHero
- (instancetype)initWithStyle:(UITableViewCellStyle)s reuseIdentifier:(NSString *)r {
    if ((self = [super initWithStyle:s reuseIdentifier:r])) {
        self.backgroundColor = [UIColor clearColor]; self.selectionStyle = UITableViewCellSelectionStyleNone; _pic = [[SMCover alloc] initWithFrame:CGRectMake(20, 20, 200, 200)];
        _a = SMLabel(30, UIFontWeightBold, 1); _a.numberOfLines = 2; _b = SMLabel(16, UIFontWeightMedium, 0.66);
        _play = [SMRoundBtn glyph:SMGlyphPlay scale:0.40 name:@"播放" target:self action:@selector(go)]; _play.word = @"播放"; _play.on = YES; _play.frame = CGRectMake(244, 172, 124, 48);
        _mix = [SMRoundBtn glyph:SMGlyphNone scale:0.50 name:@"隨機播放" target:self action:@selector(goMix)]; _mix.sym = @"shuffle"; _mix.word = @"隨機"; _mix.frame = CGRectMake(380, 172, 124, 48);
        for (UIView *x in @[_pic, _a, _b, _play, _mix]) [self.contentView addSubview:x];
    }
    return self;
}
- (void)layoutSubviews { [super layoutSubviews]; CGFloat h = MIN(80, ceil([_a sizeThatFits:CGSizeMake(550, 80)].height)); _b.frame = CGRectMake(244, 132, 550, 22); _a.frame = CGRectMake(244, 126 - h, 550, h); }
- (void)go { if (_onPlay) _onPlay(NO); }
- (void)goMix { if (_onPlay) _onPlay(YES); }
@end

// ---- 一頁的內容。kind：home、search、library、playlist、album、artist ----
@interface SMSpPage : NSObject
@property (nonatomic, copy) NSString *kind, *cid, *cover, *title, *sub, *next, *say, *term; @property (nonatomic, strong) NSDate *at; @property (nonatomic, assign) BOOL fresh; @property (nonatomic, strong) NSMutableArray<NSDictionary *> *rows, *tracks; @property (nonatomic, assign) BOOL busy; @property (nonatomic, assign) CGFloat y; @property (nonatomic, assign) NSInteger turn;
@end
@implementation SMSpPage
+ (instancetype)kind:(NSString *)k { SMSpPage *p = [self new]; p.kind = k; p.next = @""; p.rows = [NSMutableArray array]; p.tracks = [NSMutableArray array]; return p; }
@end

@interface SMSpotifyVC : SMPageVC <UITableViewDataSource, UITableViewDelegate, UITextFieldDelegate>
- (BOOL)staying;
- (void)say:(NSString *)m;
@end
@implementation SMSpotifyVC {
    UIView *_seg, *_thumb, *_box, *_bar, *_top, *_line, *_full; UITableView *_table, *_queue; UITextField *_q; UIButton *_x; NSMutableArray<UIButton *> *_chips; UILabel *_none, *_toast, *_song, *_who, *_fSong, *_fWho, *_t0, *_t1, *_fDev, *_qNone;
    SMCover *_pic, *_fPic; SMRoundBtn *_play, *_fPlay, *_fMix, *_fLoop; UISlider *_seek; NSTimer *_poll, *_tick; NSInteger _tab, _lib, _find, _toastID, _nowID; BOOL _drag, _nowBusy, _starting; NSString *_dragSong, *_wait;
    NSArray<SMSpPage *> *_roots; NSMutableArray<SMSpPage *> *_stack; NSDictionary *_now; NSDate *_nowAt; NSArray<NSDictionary *> *_up; NSString *_upFor;
}
- (NSArray<NSString *> *)libKinds { return @[@"playlists", @"tracks", @"albums", @"artists"]; }
- (NSArray<NSString *> *)findKinds { return @[@"track", @"album", @"artist", @"playlist"]; }
- (SMSpPage *)page { return _stack.lastObject; }
- (void)viewDidLoad {
    self.head = @"Spotify"; [super viewDidLoad];
    _seg = [[UIView alloc] initWithFrame:CGRectMake(544, 48, 330, 36)]; _seg.backgroundColor = RGBA(118, 118, 128, 0.36); SMRound(_seg.layer, 10); [self.view addSubview:_seg];
    _thumb = [[UIView alloc] initWithFrame:CGRectMake(2, 2, 106, 32)]; _thumb.backgroundColor = RGBA(140, 140, 148, 0.9); SMRound(_thumb.layer, 8); [_seg addSubview:_thumb];
    for (NSInteger i = 0; i < 3; i++) { UIButton *b = [self word:@[@"首頁", @"搜尋", @"音樂庫"][i] frame:CGRectMake(110 * i, -4, 110, 44) action:@selector(turn:)]; b.tag = i; [_seg addSubview:b]; }
    _box = [self box:CGRectMake(53, 108, 821, 516)]; _none = [self note:@"" in:_box];
    _table = SMTable(_box.bounds, self); _table.separatorStyle = UITableViewCellSeparatorStyleNone; _table.keyboardDismissMode = UIScrollViewKeyboardDismissModeOnDrag; _table.contentInset = UIEdgeInsetsMake(0, 0, 12, 0); [_box addSubview:_table];
    for (Class c in @[[SMSpCell class], [SMShelf class], [SMHero class]]) [_table registerClass:c forCellReuseIdentifier:NSStringFromClass(c)];
    _top = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 821, 112)]; [_box addSubview:_top]; [self buildTop]; [self buildBar];
    _toast = SMLabel(16, UIFontWeightSemibold, 1); _toast.textAlignment = NSTextAlignmentCenter; _toast.backgroundColor = RGBA(40, 40, 46, 0.96); _toast.clipsToBounds = YES; _toast.alpha = 0; [self.view addSubview:_toast];
    _roots = @[[SMSpPage kind:@"home"], [SMSpPage kind:@"search"], [SMSpPage kind:@"library"]]; _roots[1].say = @"找歌、專輯、歌手或播放清單"; _stack = [NSMutableArray arrayWithObject:_roots[0]]; [self showPage]; [self load];
    NSNotificationCenter *n = [NSNotificationCenter defaultCenter]; [n addObserver:self selector:@selector(kb:) name:UIKeyboardWillChangeFrameNotification object:nil]; [n addObserver:self selector:@selector(awake) name:UIApplicationDidBecomeActiveNotification object:nil];
}
- (UIButton *)word:(NSString *)t frame:(CGRect)f action:(SEL)a { UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom]; b.frame = f; [b setTitle:t forState:UIControlStateNormal]; b.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightMedium]; [b addTarget:self action:a forControlEvents:UIControlEventTouchUpInside]; return b; }
- (void)viewWillAppear:(BOOL)a {
    [super viewWillAppear:a]; [_poll invalidate]; [_tick invalidate]; [self now];
    _poll = [NSTimer scheduledTimerWithTimeInterval:5 target:self selector:@selector(now) userInfo:nil repeats:YES]; _tick = [NSTimer scheduledTimerWithTimeInterval:0.5 target:self selector:@selector(step) userInfo:nil repeats:YES];
}
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; [_poll invalidate]; [_tick invalidate]; _poll = _tick = nil; }
- (void)awake { if (_poll) [self now]; if ([self page].say.length && ![self page].rows.count && ![[self page].kind isEqual:@"search"]) [self load]; }   // 授權完切回來就自己重讀
- (void)leave { if (_full) { [self shut]; return; } if (_stack.count > 1) { [_stack removeLastObject]; [self slide:-1]; return; } [super leave]; }
- (void)say:(NSString *)m {
    if (!_toast || !m.length) return;
    CGFloat w = MIN(800, ceil([m sizeWithAttributes:@{ NSFontAttributeName: _toast.font }].width) + 48); _toast.text = m; _toast.frame = CGRectMake(463.5 - w / 2, 20, w, 44); _toast.layer.cornerRadius = 22; [self.view bringSubviewToFront:_toast]; NSInteger me = ++_toastID;
    [UIView animateWithDuration:0.2 animations:^{ self->_toast.alpha = 1; }]; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.4 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (me == self->_toastID) [UIView animateWithDuration:0.3 animations:^{ self->_toast.alpha = 0; }]; });
}

// ---- 上面那條：搜尋框和分類 ----
- (void)buildTop {
    UIView *f = [[UIView alloc] initWithFrame:CGRectMake(20, 16, 781, 44)]; f.backgroundColor = WHITE(0.12); SMRound(f.layer, 14); f.tag = 9; [_top addSubview:f];
    UIImageView *m = [[UIImageView alloc] initWithImage:SMGlyphImage(SMGlyphSearch, 20, WHITE(0.6))]; m.frame = CGRectMake(14, 12, 20, 20); [f addSubview:m];
    _q = [[UITextField alloc] initWithFrame:CGRectMake(44, 0, 684, 44)]; _q.textColor = [UIColor whiteColor]; _q.tintColor = [UIColor whiteColor]; _q.font = [UIFont systemFontOfSize:18 weight:UIFontWeightMedium]; _q.keyboardAppearance = UIKeyboardAppearanceDark; _q.returnKeyType = UIReturnKeySearch; _q.autocorrectionType = UITextAutocorrectionTypeNo; _q.delegate = self;
    _q.attributedPlaceholder = [[NSAttributedString alloc] initWithString:@"搜尋 Spotify" attributes:@{ NSForegroundColorAttributeName: WHITE(0.5) }]; [f addSubview:_q];
    UIButton *x = [UIButton buttonWithType:UIButtonTypeCustom]; x.frame = CGRectMake(0, 0, 44, 44); [x setImage:SMGlyphImage(SMGlyphPlus, 20, WHITE(0.7)) forState:UIControlStateNormal]; x.transform = CGAffineTransformMakeRotation(M_PI_4); x.accessibilityLabel = @"清除"; [x addTarget:self action:@selector(clearQ) forControlEvents:UIControlEventTouchUpInside]; x.center = CGPointMake(755, 22); x.hidden = YES; _x = x; [f addSubview:x]; [_q addTarget:self action:@selector(typed) forControlEvents:UIControlEventEditingChanged];
    _chips = [NSMutableArray array]; for (NSInteger i = 0; i < 4; i++) { UIButton *b = [self word:@"" frame:CGRectMake(20 + 104 * i, 0, 96, 36) action:@selector(chip:)]; b.tag = i; b.layer.cornerRadius = 18; [_chips addObject:b]; [_top addSubview:b]; }
}
- (void)paintTop {
    SMSpPage *p = [self page]; BOOL s = [p.kind isEqual:@"search"], l = [p.kind isEqual:@"library"]; _top.hidden = !s && !l; [_top viewWithTag:9].hidden = !s; NSInteger on = s ? _find : _lib; CGFloat y = s ? 70 : 16;
    NSArray *w = s ? @[@"歌曲", @"專輯", @"歌手", @"播放清單"] : @[@"播放清單", @"已按讚", @"專輯", @"歌手"];
    for (UIButton *b in _chips) { BOOL o = b.tag == on; b.frame = CGRectMake(20 + 104 * b.tag, y, 96, 36); [b setTitle:w[b.tag] forState:UIControlStateNormal]; b.backgroundColor = WHITE(o ? 0.95 : 0.14); [b setTitleColor:o ? [UIColor colorWithWhite:0.08 alpha:1] : [UIColor whiteColor] forState:UIControlStateNormal]; }
    CGFloat h = _top.hidden ? 0 : y + 46; _top.frame = CGRectMake(0, 0, 821, h); _table.frame = CGRectMake(0, h, 821, 516 - h);
}
- (void)chip:(UIButton *)b {
    BOOL s = _tab == 1; if (b.tag == (s ? _find : _lib)) { [_table setContentOffset:CGPointZero animated:YES]; return; }
    if (s) { _find = b.tag; _roots[1].term = _q.text; } else _lib = b.tag;
    [self wipe:[self page]]; if (s && !_q.text.length) _roots[1].say = @"找歌、專輯、歌手或播放清單"; [self showPage]; [self load];
}
- (void)wipe:(SMSpPage *)p { p.turn++; p.busy = NO; p.next = @""; p.say = nil; p.y = 0; [p.rows removeAllObjects]; [p.tracks removeAllObjects]; }
- (void)turn:(UIButton *)b {
    if (b.tag == _tab && _stack.count == 1) { [_table setContentOffset:CGPointZero animated:YES]; return; }
    [self page].y = _table.contentOffset.y; [_q resignFirstResponder]; _tab = b.tag; _stack = [NSMutableArray arrayWithObject:_roots[_tab]];
    [UIView animateWithDuration:0.3 delay:0 usingSpringWithDamping:0.86 initialSpringVelocity:0 options:UIViewAnimationOptionBeginFromCurrentState animations:^{ self->_thumb.frame = CGRectMake(2 + 110 * self->_tab, 2, 106, 32); } completion:nil];
    [self slide:0]; if (!_roots[_tab].rows.count && _tab != 1) [self load]; else [self renew];
}
- (BOOL)textFieldShouldReturn:(UITextField *)f { [f resignFirstResponder]; [self wipe:_roots[1]]; _roots[1].term = f.text; if (!f.text.length) _roots[1].say = @"找歌、專輯、歌手或播放清單"; [self showPage]; [self load]; return NO; }
- (void)typed { _x.hidden = !_q.text.length; }
- (void)clearQ { _q.text = @""; [self typed]; [_q becomeFirstResponder]; [self wipe:_roots[1]]; _roots[1].term = nil; _roots[1].say = @"找歌、專輯、歌手或播放清單"; [self showPage]; }
- (void)kb:(NSNotification *)n { CGRect k = [self.view convertRect:[n.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue] fromView:nil]; CGFloat over = MAX(0, 624 - k.origin.y); _table.contentInset = UIEdgeInsetsMake(0, 0, 12 + over, 0); }

// ---- 換頁 ----
- (void)slide:(int)d {   // 1 往裡、-1 回來、0 換分頁
    if (d) { CATransition *t = [CATransition animation]; t.type = kCATransitionPush; t.subtype = d > 0 ? kCATransitionFromRight : kCATransitionFromLeft; t.duration = 0.28; t.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut]; [_table.layer addAnimation:t forKey:@"p"]; }
    [self showPage];
}
- (void)showPage { SMSpPage *p = [self page]; [self paintTop]; [self words]; [_table reloadData]; [_table layoutIfNeeded]; _table.contentOffset = CGPointMake(0, p.y); }
- (void)words { SMSpPage *p = [self page]; _none.text = p.rows.count ? @"" : p.say ?: p.busy ? @"讀取中" : @""; _none.frame = CGRectMake(60, _table.frame.origin.y, 701, 516 - _table.frame.origin.y); }
- (void)open:(NSString *)kind item:(NSDictionary *)d {
    NSString *i = SMTxt(d[@"id"]); if (!i.length) return;
    [_q resignFirstResponder]; [self page].y = _table.contentOffset.y; SMSpPage *p = [SMSpPage kind:kind]; p.cid = i; p.title = SMTxt(d[@"title"]); p.cover = SMTxt(d[@"cover"]); p.sub = SMTxt(d[@"artist"]);
    [p.rows addObject:@{ @"t": @"hero" }]; [_stack addObject:p]; [self slide:1]; [self load];
}

// ---- 讀資料，變成一列一列 ----
- (void)renew {   // 首頁和音樂庫放超過 5 分鐘就在背景重讀；捲到下面時不動，免得位置跳掉
    SMSpPage *p = [self page]; if (_stack.count > 1 || _tab == 1 || !p.rows.count || p.busy || !p.at || -[p.at timeIntervalSinceNow] < 300 || _table.contentOffset.y > 300 || _table.isDragging || _table.isDecelerating) return;
    p.fresh = YES; [self load];
}
- (void)load {
    SMSpPage *p = [self page]; if (p.busy) return;
    BOOL fresh = p.fresh; p.fresh = NO;
    NSString *k = p.kind, *u; NSString *nx = fresh ? @"" : SMEsc(p.next); BOOL more = nx.length > 0;
    if ([k isEqual:@"home"]) u = @"home";
    else if ([k isEqual:@"library"]) u = [NSString stringWithFormat:@"library?kind=%@&next=%@", [self libKinds][_lib], nx];
    else if ([k isEqual:@"search"]) { if (!p.term.length) return; u = [NSString stringWithFormat:@"search?kind=%@&next=%@&q=%@", [self findKinds][_find], nx, SMEsc(p.term)]; }
    else u = [NSString stringWithFormat:@"%@?id=%@&next=%@", k, p.cid, nx];
    p.busy = YES; p.say = nil; NSInteger me = ++p.turn; [self words]; __weak SMSpotifyVC *w = self;
    SMSp(u, NO, ^(NSDictionary *j, NSString *e) {
        SMSpotifyVC *s = w; if (!s || me != p.turn) return;
        p.busy = NO; p.at = [NSDate date];
        if (e) { if ([[j[@"need"] description] isEqual:@"scope"]) e = [e stringByAppendingString:@"\n搜尋和播放現在就能用"]; if (fresh) { }   // 背景更新失敗就留著舊的
            else if (more || p.cid) { if ([p.rows.lastObject[@"t"] isEqual:@"more"]) [p.rows removeLastObject]; [p.rows addObject:@{ @"t": @"retry", @"text": [e stringByAppendingString:@"\n點一下重試"] }]; } else p.say = e; }
        else { if (fresh) { [p.rows removeAllObjects]; [p.tracks removeAllObjects]; } [s fill:p with:j]; }
        if (p != [s page]) return;
        [s words]; [s->_table reloadData];
    });
}
- (void)tracks:(NSArray<NSDictionary *> *)a to:(SMSpPage *)p { for (NSDictionary *d in a) { [p.rows addObject:@{ @"t": @"track", @"d": d, @"n": @(p.tracks.count) }]; [p.tracks addObject:d]; } }
- (void)shelf:(NSArray *)a named:(NSString *)n kind:(NSString *)k to:(SMSpPage *)p { if (!a.count) return; [p.rows addObject:@{ @"t": @"head", @"text": n }]; [p.rows addObject:@{ @"t": @"shelf", @"items": a, @"kind": k }]; }
- (void)fill:(SMSpPage *)p with:(NSDictionary *)j {
    if ([@[@"more", @"retry"] containsObject:p.rows.lastObject[@"t"] ?: @""]) [p.rows removeLastObject];
    NSString *k = p.kind; p.next = SMTxt(j[@"next"]);
    if ([k isEqual:@"home"]) {
        [self shelf:SMArr(j[@"recent"]) named:@"最近播放" kind:@"track" to:p]; [self shelf:SMArr(j[@"artists"]) named:@"常聽的歌手" kind:@"artist" to:p];
        NSArray *t = SMArr(j[@"tracks"]); if (t.count) { [p.rows addObject:@{ @"t": @"head", @"text": @"最近常聽的歌" }]; [self tracks:t to:p]; }
        if (!p.rows.count) p.say = @"還沒有聽歌紀錄";
    } else if ([k isEqual:@"library"] || [k isEqual:@"search"]) {
        BOOL s = [k isEqual:@"search"]; NSString *what = s ? [self findKinds][_find] : @[@"playlist", @"track", @"album", @"artist"][_lib]; NSArray *a = SMArr(j[@"items"]);
        if ([what isEqual:@"track"]) [self tracks:a to:p]; else for (NSDictionary *d in a) [p.rows addObject:@{ @"t": @"item", @"kind": what, @"d": d }];
        if (!p.rows.count) p.say = s ? @"沒有找到" : @"這裡還沒有東西";
    } else {
        NSArray *t = SMArr(j[@"tracks"]);
        if ([k isEqual:@"artist"]) { p.sub = @"歌手"; if (SMTxt(j[@"name"]).length) p.title = j[@"name"]; [self shelf:SMArr(j[@"albums"]) named:@"專輯和單曲" kind:@"album" to:p]; if (t.count) [p.rows addObject:@{ @"t": @"head", @"text": @"歌曲" }]; }
        else if (SMTxt(j[@"title"]).length) {
            p.title = j[@"title"]; p.cover = SMTxt(j[@"cover"]); NSMutableArray *b = [NSMutableArray array]; for (NSString *x in @[SMTxt(j[@"artist"]), SMTxt(j[@"year"])]) if (x.length) [b addObject:x];
            NSInteger n = [j[@"count"] isKindOfClass:[NSNumber class]] ? [j[@"count"] integerValue] : [k isEqual:@"album"] ? (NSInteger)t.count : 0; if (n) [b addObject:[NSString stringWithFormat:@"%ld 首", (long)n]]; p.sub = [b componentsJoinedByString:@"・"];
        }
        [self tracks:t to:p];
        if ([j[@"locked"] boolValue]) [p.rows addObject:@{ @"t": @"note", @"text": @"這是別人的播放清單，Spotify 不開放看裡面的歌，只能整張播" }];
        else if (!p.tracks.count) [p.rows addObject:@{ @"t": @"note", @"text": @"裡面沒有歌" }];
    }
    if (p.next.length) [p.rows addObject:@{ @"t": @"more", @"text": @"讀取更多" }];
}
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return t == _queue ? _up.count : [self page].rows.count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { NSString *k = t == _queue ? @"track" : [self page].rows[p.row][@"t"]; return [@{ @"head": @56, @"shelf": @204, @"hero": @240, @"note": @110, @"retry": @76, @"more": @56 }[k] ?: @64 doubleValue]; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    SMSpPage *g = [self page]; NSDictionary *r = t == _queue ? @{ @"t": @"track", @"d": _up[p.row] } : g.rows[p.row], *d = r[@"d"]; NSString *k = r[@"t"]; __weak SMSpotifyVC *w = self;
    if ([k isEqual:@"shelf"]) { SMShelf *c = [t dequeueReusableCellWithIdentifier:@"SMShelf"]; NSArray *a = r[@"items"]; NSString *what = r[@"kind"]; c.items = a; c.onPick = ^(NSInteger i) { if ([what isEqual:@"track"]) [w playList:a from:i]; else [w open:what item:a[i]]; }; return c; }
    if ([k isEqual:@"hero"]) { SMHero *c = [t dequeueReusableCellWithIdentifier:@"SMHero"]; c.a.text = g.title; c.b.text = g.sub; [c.pic show:g.cover]; [c setNeedsLayout]; c.onPlay = ^(BOOL m) { [w start:[NSString stringWithFormat:@"ctx=%@&cid=%@&shuffle=%d", g.kind, g.cid, m]]; }; return c; }
    if (!d) { UITableViewCell *c = SMCell(t); BOOL h = [k isEqual:@"head"]; c.selectionStyle = UITableViewCellSelectionStyleNone; c.textLabel.text = r[@"text"]; c.detailTextLabel.text = nil; c.textLabel.font = [UIFont systemFontOfSize:h ? 21 : 16 weight:h ? UIFontWeightBold : UIFontWeightMedium]; c.textLabel.textColor = WHITE(h ? 1 : 0.6); return c; }
    SMSpCell *c = [t dequeueReusableCellWithIdentifier:@"SMSpCell" forIndexPath:p]; BOOL tr = [k isEqual:@"track"], here = tr && [_now[@"id"] isEqual:d[@"id"]]; NSString *cov = SMTxt(d[@"cover"]), *n = [d[@"count"] isKindOfClass:[NSNumber class]] ? [d[@"count"] stringValue] : @""; BOOL num = [g.kind isEqual:@"album"] && t != _queue;
    c.pic.hidden = num; c.num.hidden = !num; if (num) c.num.text = [NSString stringWithFormat:@"%d", [r[@"n"] intValue] + 1]; else [c.pic show:cov];
    c.a.text = SMTxt(d[@"title"]); c.a.textColor = here ? RGB(255, 214, 110) : [UIColor whiteColor]; c.b.text = tr || !n.length ? SMTxt(d[@"artist"]) : [NSString stringWithFormat:@"%@・%@ 首", SMTxt(d[@"artist"]), n];
    c.add.hidden = !tr || t == _queue; c.add.accessibilityLabel = [@"加到接下來播：" stringByAppendingString:c.a.text]; c.selectionStyle = t == _queue ? UITableViewCellSelectionStyleNone : UITableViewCellSelectionStyleDefault;
    c.onAdd = ^{ [w ctl:[@"add?v=" stringByAppendingString:SMTxt(d[@"id"])] ok:@"已加到接下來播"]; }; [c setNeedsLayout]; return c;
}
- (void)tableView:(UITableView *)t willDisplayCell:(UITableViewCell *)c forRowAtIndexPath:(NSIndexPath *)p { if (t == _table && [[self page].rows[p.row][@"t"] isEqual:@"more"]) dispatch_async(dispatch_get_main_queue(), ^{ [self load]; }); }
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p {
    [t deselectRowAtIndexPath:p animated:YES]; if (t == _queue) return;
    SMSpPage *g = [self page]; NSDictionary *r = g.rows[p.row], *d = r[@"d"];
    if ([r[@"t"] isEqual:@"retry"] && !g.busy) { g.rows[p.row] = @{ @"t": @"more", @"text": @"讀取中" }; [t reloadData]; return; }   // 變回「讀取更多」，一出現就會重讀
    if (!d) return;
    if ([r[@"t"] isEqual:@"item"]) { [self open:r[@"kind"] item:d]; return; }
    if ([@[@"album", @"playlist"] containsObject:g.kind]) [self start:[NSString stringWithFormat:@"ctx=%@&cid=%@&first=%@", g.kind, g.cid, SMTxt(d[@"id"])]]; else [self playList:g.tracks from:[r[@"n"] integerValue]];
}

// ---- 播放 ----
- (void)playList:(NSArray<NSDictionary *> *)a from:(NSInteger)i { NSArray *b = [a subarrayWithRange:NSMakeRange(i, MIN(60, a.count - i))]; [self start:[@"ids=" stringByAppendingString:[[b valueForKey:@"id"] componentsJoinedByString:@","]]]; }
- (void)start:(NSString *)q {
    [self say:@"準備播放"]; __weak SMSpotifyVC *w = self;
    if (_starting) { _wait = q; return; }   // 前一首還在送，只記最後點的那首
    _starting = YES; void (^end)(NSString *) = ^(NSString *e) { SMSpotifyVC *s = w; if (!s) return; s->_starting = NO; NSString *n = s->_wait; s->_wait = nil; if (n) { [s start:n]; return; } if (e) [s say:e]; else { s->_toastID++; s->_toast.alpha = 0; } [s soon]; };
    SMHoldSpotify(^(BOOL ok) { if (!ok) { end(SMSpotifyWhy()); return; } SMSp([@"play?" stringByAppendingString:q], YES, ^(NSDictionary *j, NSString *e) { end(e); }); });
}
- (void)ctl:(NSString *)q ok:(NSString *)m { __weak SMSpotifyVC *w = self; SMSp(q, YES, ^(NSDictionary *j, NSString *e) { if (e ?: m) [w say:e ?: m]; [w soon]; }); }
- (void)soon { _nowID++; _upFor = nil; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.7 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (self->_poll) [self now]; }); }
- (void)now {
    [self renew]; if (_nowBusy) return;   // 一次只問一個，慢的時候才不會每次都作廢
    _nowBusy = YES; NSInteger me = _nowID; __weak SMSpotifyVC *w = self;
    SMSp(@"now", NO, ^(NSDictionary *j, NSString *e) {
        SMSpotifyVC *s = w; if (!s) return;
        s->_nowBusy = NO; if (me != s->_nowID) { if (s->_poll) [s now]; return; }   // 中間按過鍵，這份是舊的
        if (e) return;
        BOOL same = SMTxt(j[@"id"]).length && [s->_now[@"id"] isEqual:j[@"id"]]; s->_now = j; s->_nowAt = [NSDate date]; [s paintNow]; if (!same) for (UITableViewCell *c in s->_table.visibleCells) if ([c isKindOfClass:[SMSpCell class]]) { NSIndexPath *p = [s->_table indexPathForCell:c]; if (p) { NSDictionary *d = [s page].rows[p.row]; ((SMSpCell *)c).a.textColor = [d[@"t"] isEqual:@"track"] && [d[@"d"][@"id"] isEqual:j[@"id"]] ? RGB(255, 214, 110) : [UIColor whiteColor]; } } [s upNext]; });
}
- (BOOL)staying { return _full && [self playing]; }   // 開著播放頁聽歌，不要自動回主畫面
- (BOOL)playing { return [_now[@"playing"] boolValue]; }
- (double)at { double d = [_now[@"duration"] doubleValue], p = [_now[@"progress"] doubleValue]; if ([self playing]) p -= [_nowAt timeIntervalSinceNow] * 1000; return MAX(0, MIN(d, p)); }
- (void)toggle {
    if (!SMTxt(_now[@"title"]).length) {   // 停太久 Spotify 會當成沒有裝置，叫醒這台接著放
        [self say:@"接著上次的播"]; __weak SMSpotifyVC *w = self; SMHoldSpotify(^(BOOL ok) { if (ok) [w ctl:@"toggle?v=1" ok:nil]; else [w say:SMSpotifyWhy()]; }); return;
    }
    BOOL on = ![self playing]; NSMutableDictionary *m = [_now mutableCopy]; m[@"progress"] = @([self at]); m[@"playing"] = @(on); _now = m; _nowAt = [NSDate date]; [self paintNow]; [self ctl:[NSString stringWithFormat:@"toggle?v=%d", on] ok:nil];
}
- (void)prev { [self ctl:@"previous" ok:nil]; }
- (void)nextSong { [self ctl:@"next" ok:nil]; }
- (void)mix { [self ctl:[NSString stringWithFormat:@"shuffle?v=%d", ![_now[@"shuffle"] boolValue]] ok:nil]; }
- (void)loop { [self ctl:[NSString stringWithFormat:@"repeat?v=%d", ([_now[@"repeat"] intValue] + 1) % 3] ok:nil]; }
- (void)seekStart { _drag = YES; _dragSong = SMTxt(_now[@"id"]); }
- (void)seekCancel { _drag = NO; [self step]; }
- (void)seekMove { _t0.text = [self clock:_seek.value]; }
- (void)seekEnd { _drag = NO; if (![_dragSong isEqual:SMTxt(_now[@"id"])] || [_now[@"duration"] doubleValue] <= 0) { [self step]; return; }   // 拖到一半換歌了，不送
    NSMutableDictionary *m = [_now mutableCopy]; if (!m) return; m[@"progress"] = @(_seek.value); _now = m; _nowAt = [NSDate date]; [self ctl:[NSString stringWithFormat:@"seek?v=%d", (int)_seek.value] ok:nil]; }
- (NSString *)clock:(double)ms { int s = ms / 1000; return [NSString stringWithFormat:@"%d:%02d", s / 60, s % 60]; }
- (void)step {
    double d = [_now[@"duration"] doubleValue], a = [self at]; _line.frame = CGRectMake(0, 0, d ? 821 * a / d : 0, 2);
    if (_full && !_drag) { _seek.enabled = d > 0; _seek.maximumValue = MAX(1, d); _seek.value = a; _t0.text = [self clock:a]; _t1.text = [self clock:d]; }
}
- (void)buildBar {
    _bar = [self box:CGRectMake(53, 636, 821, 78)]; _line = [[UIView alloc] init]; _line.backgroundColor = WHITE(0.85); [_bar addSubview:_line];
    UIControl *o = [[UIControl alloc] initWithFrame:CGRectMake(0, 0, 610, 78)]; [o addTarget:self action:@selector(openFull) forControlEvents:UIControlEventTouchUpInside]; o.isAccessibilityElement = YES; o.accessibilityLabel = @"打開播放頁"; [_bar addSubview:o];
    _pic = [[SMCover alloc] initWithFrame:CGRectMake(14, 13, 52, 52)]; _song = SMLabel(17, UIFontWeightSemibold, 1); _song.frame = CGRectMake(80, 17, 520, 23); _who = SMLabel(14, UIFontWeightMedium, 0.62); _who.frame = CGRectMake(80, 41, 520, 19); for (UIView *x in @[_pic, _song, _who]) { x.userInteractionEnabled = NO; [o addSubview:x]; }
    SMRoundBtn *a = [SMRoundBtn glyph:SMGlyphPrev scale:0.42 name:@"上一首" target:self action:@selector(prev)], *b = [SMRoundBtn glyph:SMGlyphNext scale:0.42 name:@"下一首" target:self action:@selector(nextSong)]; _play = [SMRoundBtn glyph:SMGlyphPlay scale:0.40 name:@"播放／暫停" target:self action:@selector(toggle)];
    a.idle = b.idle = [UIColor clearColor]; a.frame = CGRectMake(626, 15, 48, 48); _play.frame = CGRectMake(686, 13, 52, 52); b.frame = CGRectMake(750, 15, 48, 48); for (UIView *x in @[a, _play, b]) [_bar addSubview:x];
    [self paintNow];
}
- (void)paintNow {
    NSString *t = SMTxt(_now[@"title"]), *dev = SMTxt(_now[@"device"]), *who = SMTxt(_now[@"artist"]); BOOL p = [self playing]; SMGlyph g = p ? SMGlyphPause : SMGlyphPlay;
    _song.text = t.length ? t : @"沒有在播放"; _who.text = t.length ? dev.length ? [NSString stringWithFormat:@"%@・%@", who, dev] : who : @"選一首歌就會從這台 iPad 播"; [_pic show:_now[@"cover"]]; [_play setGlyph:g]; [self step];
    if (!_full) return;
    _fSong.text = _song.text; _fWho.text = t.length ? [NSString stringWithFormat:@"%@・%@", who, SMTxt(_now[@"album"])] : @""; _fDev.text = dev.length ? [@"在 " stringByAppendingFormat:@"%@ 播放", dev] : @""; [_fPic show:_now[@"cover"]]; [_fPlay setGlyph:g];
    _fMix.on = [_now[@"shuffle"] boolValue]; int r = [_now[@"repeat"] intValue]; _fLoop.on = r > 0; _fLoop.sym = r == 2 ? @"repeat.1" : @"repeat"; _fMix.accessibilityValue = _fMix.on ? @"開" : @"關"; _fLoop.accessibilityValue = @[@"關", @"整張", @"單曲"][MAX(0, MIN(2, r))];
}

// ---- 播放頁 ----
- (void)openFull {
    if (_full) return;
    [_q resignFirstResponder]; _full = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 900, 768)]; _full.clipsToBounds = YES; _full.backgroundColor = RGB(20, 20, 24);
    UIImageView *bg = [[UIImageView alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; bg.image = self.wallpaper; UIView *dim = [[UIView alloc] initWithFrame:bg.bounds]; dim.backgroundColor = [UIColor colorWithWhite:0 alpha:0.5]; [bg addSubview:dim]; [_full addSubview:bg];
    _fPic = [[SMCover alloc] initWithFrame:CGRectMake(53, 54, 400, 400)]; _fSong = SMLabel(26, UIFontWeightBold, 1); _fSong.frame = CGRectMake(53, 474, 400, 34); _fWho = SMLabel(17, UIFontWeightMedium, 0.66); _fWho.frame = CGRectMake(53, 510, 400, 24);
    _seek = [[UISlider alloc] initWithFrame:CGRectMake(51, 548, 404, 34)]; _seek.minimumTrackTintColor = WHITE(0.95); _seek.maximumTrackTintColor = WHITE(0.24); [_seek setThumbImage:SMDotImage([UIColor whiteColor], 18, NO) forState:UIControlStateNormal]; _seek.accessibilityLabel = @"播放進度";
    [_seek addTarget:self action:@selector(seekStart) forControlEvents:UIControlEventTouchDown]; [_seek addTarget:self action:@selector(seekMove) forControlEvents:UIControlEventValueChanged]; [_seek addTarget:self action:@selector(seekEnd) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside]; [_seek addTarget:self action:@selector(seekCancel) forControlEvents:UIControlEventTouchCancel];
    _t0 = SMLabel(13, UIFontWeightMedium, 0.62); _t0.font = [UIFont monospacedDigitSystemFontOfSize:13 weight:UIFontWeightMedium]; _t0.frame = CGRectMake(53, 582, 100, 18); _t1 = SMLabel(13, UIFontWeightMedium, 0.62); _t1.font = _t0.font; _t1.textAlignment = NSTextAlignmentRight; _t1.frame = CGRectMake(353, 582, 100, 18);
    _fMix = [SMRoundBtn glyph:SMGlyphNone scale:0.50 name:@"隨機" target:self action:@selector(mix)]; _fMix.sym = @"shuffle"; _fLoop = [SMRoundBtn glyph:SMGlyphNone scale:0.50 name:@"循環" target:self action:@selector(loop)]; _fLoop.sym = @"repeat";
    SMRoundBtn *a = [SMRoundBtn glyph:SMGlyphPrev scale:0.42 name:@"上一首" target:self action:@selector(prev)], *b = [SMRoundBtn glyph:SMGlyphNext scale:0.42 name:@"下一首" target:self action:@selector(nextSong)]; _fPlay = [SMRoundBtn glyph:SMGlyphPlay scale:0.40 name:@"播放／暫停" target:self action:@selector(toggle)]; _fPlay.on = YES;
    _fMix.frame = CGRectMake(53, 630, 48, 48); a.frame = CGRectMake(133, 625, 58, 58); _fPlay.frame = CGRectMake(215, 616, 76, 76); b.frame = CGRectMake(315, 625, 58, 58); _fLoop.frame = CGRectMake(405, 630, 48, 48);
    UIView *r = [[UIView alloc] initWithFrame:CGRectMake(493, 54, 381, 660)]; r.backgroundColor = RGBA(50, 50, 58, 0.50); SMRound(r.layer, 26); r.clipsToBounds = YES; r.layer.borderWidth = 0.5; r.layer.borderColor = WHITE(0.24).CGColor;
    UILabel *h = SMLabel(21, UIFontWeightBold, 1); h.text = @"接下來播"; h.frame = CGRectMake(20, 16, 341, 28); _fDev = SMLabel(13, UIFontWeightMedium, 0.6); _fDev.frame = CGRectMake(20, 44, 341, 18); _qNone = SMLabel(16, UIFontWeightMedium, 0.6); _qNone.textAlignment = NSTextAlignmentCenter; _qNone.frame = CGRectMake(20, 300, 341, 24);
    _queue = SMTable(CGRectMake(0, 72, 381, 588), self); _queue.separatorStyle = UITableViewCellSeparatorStyleNone; [_queue registerClass:[SMSpCell class] forCellReuseIdentifier:@"SMSpCell"]; for (UIView *x in @[h, _fDev, _qNone, _queue]) [r addSubview:x];
    for (UIView *x in @[_fPic, _fSong, _fWho, _seek, _t0, _t1, _fMix, a, _fPlay, b, _fLoop, r]) [_full addSubview:x];
    [self.view addSubview:_full]; _upFor = nil; [self paintNow]; [self upNext]; _full.alpha = 0; _full.transform = CGAffineTransformMakeTranslation(0, 60);
    [UIView animateWithDuration:0.36 delay:0 usingSpringWithDamping:0.9 initialSpringVelocity:0 options:0 animations:^{ self->_full.alpha = 1; self->_full.transform = CGAffineTransformIdentity; } completion:nil];
}
- (void)shut { UIView *v = _full; _full = nil; _drag = NO; _queue.delegate = nil; _queue.dataSource = nil; _queue = nil; _up = nil; [UIView animateWithDuration:0.22 animations:^{ v.alpha = 0; v.transform = CGAffineTransformMakeTranslation(0, 60); } completion:^(BOOL f) { [v removeFromSuperview]; }]; }
- (void)upNext {   // 換歌才重讀
    NSString *k = SMTxt(_now[@"id"]); if (!_full || [_upFor isEqual:k]) return;
    _upFor = k; __weak SMSpotifyVC *w = self; SMSp(@"queue", NO, ^(NSDictionary *j, NSString *e) { SMSpotifyVC *s = w; if (!s || !s->_full) return; if (e) s->_upFor = nil; else s->_up = SMArr(j[@"tracks"]); s->_qNone.text = s->_up.count ? @"" : @"沒有排歌"; [s->_queue reloadData]; });
}
@end
