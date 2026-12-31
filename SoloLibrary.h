// App 資料庫（由 miniDuo.m 引入，排在 SoloPages.h 後面）

// ---- App 資料庫 ----
static NSString *SMKey(NSDictionary *it) { return it[@"id"] ?: [@"panel" stringByAppendingString:it[@"hash"] ?: @""]; }
static void SMCountUse(NSDictionary *it) {   // 記點了幾次，「建議」用
    NSUserDefaults *u = [NSUserDefaults standardUserDefaults]; NSMutableDictionary *d = [([u dictionaryForKey:@"uses"] ?: @{}) mutableCopy];
    d[SMKey(it)] = @([d[SMKey(it)] integerValue] + 1); [u setObject:d forKey:@"uses"];
}
static NSArray<NSDictionary *> *SMInstalled(void) {   // 這台 iPad 上看得到的 App
    Class cls = NSClassFromString(@"LSApplicationWorkspace"); SEL a = NSSelectorFromString(@"defaultWorkspace"), b = NSSelectorFromString(@"allInstalledApplications");
    if (![cls respondsToSelector:a]) return @[];
    id ws = ((id (*)(id, SEL))objc_msgSend)(cls, a); if (![ws respondsToSelector:b]) return @[];
    NSDictionary *zh = @{ @"com.apple.tips": @"提示", @"com.apple.podcasts": @"Podcast", @"com.apple.DocumentsApp": @"檔案", @"com.apple.mobilecal": @"行事曆", @"com.apple.Music": @"音樂", @"com.apple.Home": @"家庭", @"com.apple.reminders": @"提醒事項",
        @"com.96641.28456": @"Chimera", @"com.apple.mobilemail": @"郵件", @"com.apple.mobilenotes": @"備忘錄", @"com.apple.MobileSMS": @"訊息", @"com.apple.Preferences": @"設定", @"com.apple.mobiletimer": @"時鐘", @"com.apple.mobileme.fmip1": @"尋找 iPhone",
        @"com.ichitaso.powerselectorapp": @"電源選單", @"chaoge.ChargeLimiter": @"充電上限", @"com.apple.mobileslideshow": @"照片", @"org.opendisplay-legacy.receiver": @"副螢幕", @"com.apple.camera": @"相機" };
    NSSet *skip = [NSSet setWithArray:@[[NSBundle mainBundle].bundleIdentifier ?: @"", @"com.apple.webapp", @"com.apple.webapp1", @"com.apple.appleseed.FeedbackAssistant"]]; NSMutableArray *m = [NSMutableArray array];
    for (id p in ((id (*)(id, SEL))objc_msgSend)(ws, b)) {
        @try {
            NSString *i = [p valueForKey:@"applicationIdentifier"]; if (!i.length || [skip containsObject:i] || [[p valueForKey:@"appTags"] containsObject:@"hidden"]) continue;
            NSMutableDictionary *d = [@{ @"id": i, @"title": zh[i] ?: [p valueForKey:@"localizedName"] ?: i, @"en": [p valueForKey:@"localizedName"] ?: @"" } mutableCopy]; if ([i isEqual:@"chaoge.ChargeLimiter"]) d[@"icon"] = @"icon_charge";
            NSURL *u = [p valueForKey:@"bundleURL"]; NSDate *t = u.path ? [[NSFileManager defaultManager] attributesOfItemAtPath:u.path error:nil].fileCreationDate : nil; if (t) d[@"date"] = t;
            [m addObject:d];
        } @catch (NSException *x) {}
    }
    return m;
}

@interface SMLibView : UIView <UITextFieldDelegate, UITableViewDataSource, UITableViewDelegate>
@property (nonatomic, copy) NSArray<NSDictionary *> *panel;   // 自己伺服器的網頁
@property (nonatomic, weak) id target;
@property (nonatomic, assign) SEL action;
@property (nonatomic, readonly) BOOL busy;   // 搜尋中或資料夾打開時，左右滑不換頁
- (void)refresh;
- (void)reset;
- (void)setWallpaper:(UIImage *)img;
- (void)openFolder:(NSInteger)i;
@end
@implementation SMLibView { UIScrollView *_sc; UITextField *_q; UILabel *_ph; UIImageView *_mag; UIButton *_cancel; SMGlass *_pill; UITableView *_table; UIView *_over; NSMutableArray<SMGlass *> *_glass; UIImage *_img; NSString *_sig; NSArray<NSDictionary *> *_all, *_hit; NSArray<NSArray *> *_cats; UIView *_tableBox; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _glass = [NSMutableArray array];
        _sc = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 94, 900, 674)]; _sc.showsVerticalScrollIndicator = NO; [self addSubview:_sc];
        _pill = [[SMGlass alloc] initWithRadius:22 tint:RGBA(20, 20, 24, 0.36)]; _pill.plain = YES; _pill.frame = CGRectMake(53, 40, 821, 44); [self addSubview:_pill];
        _q = [[UITextField alloc] initWithFrame:CGRectMake(48, 0, 730, 44)]; _q.textColor = [UIColor whiteColor]; _q.tintColor = [UIColor whiteColor]; _q.font = [UIFont systemFontOfSize:18 weight:UIFontWeightMedium];
        _q.autocorrectionType = UITextAutocorrectionTypeNo; _q.autocapitalizationType = UITextAutocapitalizationTypeNone; _q.returnKeyType = UIReturnKeyGo; _q.keyboardAppearance = UIKeyboardAppearanceDark; _q.delegate = self; _q.accessibilityLabel = @"搜尋 App";
        [_q addTarget:self action:@selector(typed) forControlEvents:UIControlEventEditingChanged]; [_pill addSubview:_q];
        _ph = SMLabel(18, UIFontWeightSemibold, 1); _ph.text = @"App 資料庫"; [_pill addSubview:_ph];
        _mag = [[UIImageView alloc] initWithImage:SMGlyphImage(SMGlyphSearch, 20, [UIColor whiteColor])]; [_pill addSubview:_mag];
        _cancel = [UIButton buttonWithType:UIButtonTypeSystem]; [_cancel setTitle:@"取消" forState:UIControlStateNormal]; _cancel.tintColor = [UIColor whiteColor]; _cancel.titleLabel.font = [UIFont systemFontOfSize:18 weight:UIFontWeightMedium];
        _cancel.frame = CGRectMake(810, 40, 64, 44); _cancel.alpha = 0; [_cancel addTarget:self action:@selector(reset) forControlEvents:UIControlEventTouchUpInside]; [self addSubview:_cancel];
        _tableBox = [[UIView alloc] initWithFrame:CGRectMake(53, 96, 821, 672)]; _tableBox.alpha = 0; _tableBox.hidden = YES; [self addSubview:_tableBox];
        _table = SMTable(_tableBox.bounds, self); _table.contentInset = UIEdgeInsetsMake(0, 0, 410, 0); _table.keyboardDismissMode = UIScrollViewKeyboardDismissModeNone; [_tableBox addSubview:_table];
        [self pill:NO];
    }
    return self;
}
- (BOOL)busy { return _over != nil || !_tableBox.hidden; }
- (void)pill:(BOOL)on {   // 沒在搜尋時圖示和字置中
    CGFloat w = on ? 745 : 821, t = ceil([_ph sizeThatFits:CGSizeMake(300, 44)].width), x = (w - 28 - t) / 2;
    _pill.frame = CGRectMake(53, 40, w, 44); _mag.frame = CGRectMake(on ? 16 : x, 12, 20, 20); _ph.frame = CGRectMake(on ? 48 : x + 28, 0, t, 44);
    _ph.alpha = _q.text.length ? 0 : on ? 0.5 : 1; _q.frame = CGRectMake(48, 0, w - 64, 44); _cancel.alpha = on;
}
- (void)setWallpaper:(UIImage *)img {
    _img = img; CGPoint o = _sc.contentOffset; _sc.contentOffset = CGPointZero;
    for (SMGlass *g in _glass) [g setWallpaper:img in:self];
    [_pill setWallpaper:img in:self]; _sc.contentOffset = o;
}
- (NSArray *)cats {
    NSDictionary *of = @{ @"com.apple.mobilecal": @1, @"com.apple.mobilenotes": @1, @"com.apple.reminders": @1, @"com.apple.DocumentsApp": @1, @"com.apple.mobilemail": @1, @"org.opendisplay-legacy.receiver": @1,
        @"com.apple.mobileslideshow": @2, @"com.apple.camera": @2, @"com.apple.Photo-Booth": @2, kSpotify: @3, @"com.apple.Music": @3, @"com.apple.podcasts": @3, @"ph.telegra.Telegraph": @4, @"com.apple.MobileSMS": @4,
        @"com.apple.news": @5, @"com.apple.mobilesafari": @5, @"com.apple.tips": @5, @"com.apple.Home": @0 };
    NSArray *names = @[@"家裡", @"生產力", @"創意", @"影音與運動", @"社交", @"資訊與閱讀", @"工具程式", @"其他"]; NSMutableArray<NSMutableArray *> *b = [NSMutableArray array]; for (NSUInteger i = 0; i < names.count; i++) [b addObject:[NSMutableArray array]];
    NSSet *tool = [NSSet setWithArray:@[@"com.apple.Preferences", @"com.apple.AppStore", @"com.apple.mobiletimer", @"org.coolstar.SileoStore", @"chaoge.ChargeLimiter", @"io.tailscale.ipn.ios", @"com.96641.28456", @"com.ichitaso.powerselectorapp", @"com.apple.mobileme.fmip1"]];
    for (NSDictionary *it in _all) { NSNumber *n = it[@"hash"] ? @0 : of[it[@"id"]]; [b[n ? n.integerValue : [tool containsObject:it[@"id"] ?: @""] ? 6 : 7] addObject:it]; }
    // 建議：點最多次的，不夠就用常用的補
    NSDictionary *use = [[NSUserDefaults standardUserDefaults] dictionaryForKey:@"uses"] ?: @{}; NSArray *base = @[@"com.apple.mobilecal", kSpotify, @"panel"];
    NSArray *top = [_all sortedArrayUsingComparator:^(NSDictionary *x, NSDictionary *y) { NSInteger p = [use[SMKey(x)] integerValue] * 10 + ([base containsObject:SMKey(x)] ? 1 : 0), q = [use[SMKey(y)] integerValue] * 10 + ([base containsObject:SMKey(y)] ? 1 : 0); return p == q ? NSOrderedSame : p > q ? NSOrderedAscending : NSOrderedDescending; }];
    NSMutableArray *add = [NSMutableArray array]; for (NSDictionary *it in _all) if (it[@"date"] && ![it[@"id"] hasPrefix:@"com.apple."]) [add addObject:it];
    [add sortUsingComparator:^(NSDictionary *x, NSDictionary *y) { return [y[@"date"] compare:x[@"date"]]; }];
    NSMutableArray *r = [NSMutableArray array]; [r addObject:@[@"建議", [top subarrayWithRange:NSMakeRange(0, MIN((NSUInteger)4, top.count))]]]; if (add.count) [r addObject:@[@"最近加入", add]];
    for (NSUInteger i = 0; i < names.count; i++) if (b[i].count) [r addObject:@[names[i], b[i]]];
    return r;
}
- (void)refresh {   // 每次滑過來看一次，有變才重排
    NSMutableArray *a = [NSMutableArray arrayWithArray:_panel ?: @[]]; [a addObjectsFromArray:SMInstalled()];
    [a sortUsingComparator:^(NSDictionary *x, NSDictionary *y) { return [x[@"title"] localizedStandardCompare:y[@"title"]]; }];
    _all = a; _cats = [self cats];
    NSMutableString *s = [NSMutableString stringWithFormat:@"%ld", (long)[[NSCalendar currentCalendar] component:NSCalendarUnitDay fromDate:[NSDate date]]];
    for (NSArray *c in _cats) { [s appendString:c[0]]; for (NSDictionary *it in c[1]) [s appendString:SMKey(it)]; }
    if ([s isEqual:_sig]) return;
    _sig = s; [_sc.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)]; [_glass removeAllObjects];
    const CGFloat xs[] = {53, 253, 496, 696};   // 跟主畫面的小工具同一組欄位
    for (NSUInteger i = 0; i < _cats.count; i++) {
        NSArray *its = _cats[i][1]; CGFloat x = xs[i % 4], y = 10 + (i / 4) * 216;
        SMGlass *g = [[SMGlass alloc] initWithRadius:26 tint:RGBA(50, 50, 58, 0.40)]; g.frame = CGRectMake(x, y, 178, 178); [_sc addSubview:g]; [_glass addObject:g];
        BOOL more = its.count > 4;
        for (NSUInteger k = 0; k < MIN((NSUInteger)(more ? 3 : 4), its.count); k++) [g addSubview:[self app:its[k] size:62 label:NO at:CGPointMake(18 + (k % 2) * 80, 18 + (k / 2) * 80)]];
        if (more) {
            SMPress *p = [[SMPress alloc] initWithFrame:CGRectMake(98, 98, 62, 62)]; p.tag = i; [p addTarget:self action:@selector(folder:) forControlEvents:UIControlEventTouchUpInside]; p.isAccessibilityElement = YES; p.accessibilityLabel = [NSString stringWithFormat:@"打開%@", _cats[i][0]];
            for (NSUInteger k = 3; k < MIN((NSUInteger)7, its.count); k++) { SMAppView *v = [self app:its[k] size:27 label:NO at:CGPointMake(((k - 3) % 2) * 35, ((k - 3) / 2) * 35)]; v.userInteractionEnabled = NO; v.isAccessibilityElement = NO; [p addSubview:v]; }
            [g addSubview:p];
        }
        UILabel *l = SMLabel(13, UIFontWeightMedium, 1); l.text = _cats[i][0]; l.textAlignment = NSTextAlignmentCenter; l.frame = CGRectMake(x, y + 183, 178, 17); [_sc addSubview:l];
    }
    _sc.contentSize = CGSizeMake(900, 10 + ((_cats.count + 3) / 4) * 216 + 20);
    if (_img) [self setWallpaper:_img];
}
- (SMAppView *)app:(NSDictionary *)it size:(CGFloat)z label:(BOOL)l at:(CGPoint)p {
    SMAppView *a = [[SMAppView alloc] initWithItem:it size:z label:l]; a.frame = CGRectMake(p.x, p.y, z, z + (l ? 22 : 0));
    [a addTarget:self action:@selector(tap:) forControlEvents:UIControlEventTouchUpInside]; return a;
}
- (void)tap:(SMAppView *)a { [self go:a]; }
- (void)go:(SMAppView *)a {
    id t = _target; if (t) ((void (*)(id, SEL, id))objc_msgSend)(t, _action, a);
    [self reset];
}
// 點四個小圖示：整個分類攤開
- (void)folder:(UIView *)v { [self openFolder:v.tag]; }
- (void)openFolder:(NSInteger)i {
    if (_over || i >= (NSInteger)_cats.count) return;
    NSArray *its = _cats[i][1]; NSUInteger rows = (its.count + 3) / 4; CGFloat w = 480, h = MIN(560, 34 + rows * 112), y = (768 - h) / 2 + 18;
    _over = [[UIView alloc] initWithFrame:self.bounds]; UIButton *bg = [UIButton buttonWithType:UIButtonTypeCustom]; bg.frame = _over.bounds; bg.backgroundColor = [UIColor colorWithWhite:0 alpha:0.45]; bg.accessibilityLabel = @"關閉"; [bg addTarget:self action:@selector(reset) forControlEvents:UIControlEventTouchUpInside]; [_over addSubview:bg];
    UILabel *t = SMLabel(30, UIFontWeightBold, 1); t.text = _cats[i][0]; t.textAlignment = NSTextAlignmentCenter; t.frame = CGRectMake(463.5 - w / 2, y - 56, w, 40); [_over addSubview:t];
    SMGlass *g = [[SMGlass alloc] initWithRadius:34 tint:RGBA(50, 50, 58, 0.55)]; g.frame = CGRectMake(463.5 - w / 2, y, w, h); [_over addSubview:g];
    UIScrollView *s = [[UIScrollView alloc] initWithFrame:g.bounds]; s.contentSize = CGSizeMake(w, 34 + rows * 112); s.showsVerticalScrollIndicator = NO; [g addSubview:s];
    for (NSUInteger k = 0; k < its.count; k++) [s addSubview:[self app:its[k] size:68 label:YES at:CGPointMake(38 + (k % 4) * 112, 28 + (k / 4) * 112)]];
    [self addSubview:_over]; [g layoutIfNeeded]; if (_img) [g setWallpaper:_img in:self];
    _over.alpha = 0; g.transform = CGAffineTransformMakeScale(0.86, 0.86);
    [UIView animateWithDuration:0.36 delay:0 usingSpringWithDamping:0.84 initialSpringVelocity:0 options:UIViewAnimationOptionAllowUserInteraction animations:^{ self->_over.alpha = 1; g.transform = CGAffineTransformIdentity; } completion:nil];
}
- (void)reset {
    UIView *o = _over; _over = nil;
    [_q resignFirstResponder]; _q.text = @"";
    [UIView animateWithDuration:0.2 animations:^{ o.alpha = 0; self->_tableBox.alpha = 0; self->_sc.alpha = 1; [self pill:NO]; } completion:^(BOOL f) { [o removeFromSuperview]; if (!self->_q.isFirstResponder) self->_tableBox.hidden = YES; }];
}
// ---- 搜尋：點下去先列全部，打字就篩選 ----
- (void)textFieldDidBeginEditing:(UITextField *)f {
    [self typed]; _tableBox.hidden = NO;
    [UIView animateWithDuration:0.25 animations:^{ self->_tableBox.alpha = 1; self->_sc.alpha = 0; [self pill:YES]; }];
}
- (void)typed {
    NSString *q = [_q.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]]; _ph.alpha = _q.text.length ? 0 : 0.5;
    _hit = q.length ? [_all filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NSDictionary *it, id b) { return [it[@"title"] localizedStandardContainsString:q] || [it[@"en"] localizedStandardContainsString:q]; }]] : _all;
    [_table reloadData];
}
- (BOOL)textFieldShouldReturn:(UITextField *)f { if (_q.text.length && _hit.count) [self pick:0]; return NO; }
- (void)pick:(NSInteger)i { [self go:[[SMAppView alloc] initWithItem:_hit[i] size:40 label:NO]]; }
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return _hit.count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { return 60; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    UITableViewCell *c = SMCell(t); [[c.contentView viewWithTag:77] removeFromSuperview];
    SMAppView *a = [[SMAppView alloc] initWithItem:_hit[p.row] size:40 label:NO]; a.tag = 77; a.userInteractionEnabled = NO; a.frame = CGRectMake(20, 10, 40, 40); [c.contentView addSubview:a];
    c.textLabel.text = _hit[p.row][@"title"]; c.detailTextLabel.text = nil; c.indentationWidth = 56; c.indentationLevel = 1; return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p { [t deselectRowAtIndexPath:p animated:YES]; [self pick:p.row]; }
@end
