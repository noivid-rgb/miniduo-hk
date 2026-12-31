// miniDuo 自己的頁面：行事曆、提醒事項、照片、網頁。都在 App 裡開，不跳出去（由 miniDuo.m 引入）
#import <EventKitUI/EventKitUI.h>
#import <Photos/Photos.h>
#import <QuickLook/QuickLook.h>
#import <MobileCoreServices/MobileCoreServices.h>

// ---- 共用外框：模糊桌布、標題、右緣時間和返回 ----
@interface SMPageVC : UIViewController
@property (nonatomic, strong) UIImage *wallpaper;
@property (nonatomic, assign) BOOL linked;
@property (nonatomic, copy) NSString *head;
- (UIView *)box:(CGRect)f;
- (UILabel *)note:(NSString *)t in:(UIView *)v;
@end
@implementation SMPageVC { UILabel *_time; SMStatusRing *_ring; NSTimer *_timer; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (UIView *)box:(CGRect)f {
    UIView *v = [[UIView alloc] initWithFrame:f];
    v.backgroundColor = RGBA(50, 50, 58, 0.50); SMRound(v.layer, 26); v.clipsToBounds = YES;
    v.layer.borderWidth = 0.5; v.layer.borderColor = WHITE(0.24).CGColor;
    [self.view addSubview:v]; return v;
}
- (UILabel *)note:(NSString *)t in:(UIView *)v {
    UILabel *l = SMLabel(17, UIFontWeightMedium, 0.7); l.text = t; l.numberOfLines = 0; l.textAlignment = NSTextAlignmentCenter;
    l.frame = CGRectInset(v.bounds, 24, 0); [v addSubview:l]; return l;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = RGB(20, 20, 24);
    UIImageView *bg = [[UIImageView alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; bg.image = self.wallpaper;
    UIView *dim = [[UIView alloc] initWithFrame:bg.bounds]; dim.backgroundColor = [UIColor colorWithWhite:0 alpha:0.5]; [bg addSubview:dim];
    [self.view addSubview:bg];
    if (_head) { UILabel *h = SMLabel(34, UIFontWeightBold, 1); h.text = _head; h.frame = CGRectMake(60, 44, 500, 44); [self.view addSubview:h]; }
    _time = SMLabel(17, UIFontWeightSemibold, 1); _time.textAlignment = NSTextAlignmentCenter;
    _time.font = [UIFont monospacedDigitSystemFontOfSize:17 weight:UIFontWeightSemibold]; _time.frame = CGRectMake(kRailX - 42, kRailTimeY - 12, 84, 24);
    _ring = [[SMStatusRing alloc] initWithFrame:CGRectMake(0, 0, 52, 52)]; _ring.center = CGPointMake(kRailX, kRailRingY); _ring.userInteractionEnabled = NO;
    SMRoundBtn *b = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"返回主畫面" target:self action:@selector(leave)]; b.frame = CGRectMake(kRailX - 27, 136, 54, 54);
    for (UIView *x in @[_time, _ring, b]) [self.view addSubview:x];
    [self tick];
}
- (void)viewWillAppear:(BOOL)a { [super viewWillAppear:a]; [_timer invalidate]; _timer = [NSTimer scheduledTimerWithTimeInterval:5 target:self selector:@selector(tick) userInfo:nil repeats:YES]; }
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; [_timer invalidate]; _timer = nil; }
- (void)tick { SMUpdateRail(_time, _ring, self.linked); }
- (void)leave { [self dismissViewControllerAnimated:YES completion:nil]; }
@end

static UITableView *SMTable(CGRect f, id owner) {
    UITableView *t = [[UITableView alloc] initWithFrame:f style:UITableViewStylePlain];
    t.backgroundColor = [UIColor clearColor]; t.separatorColor = WHITE(0.16); t.separatorInset = UIEdgeInsetsMake(0, 20, 0, 20);
    t.indicatorStyle = UIScrollViewIndicatorStyleWhite; t.tableFooterView = [UIView new]; t.dataSource = owner; t.delegate = owner;
    return t;
}
static UITableViewCell *SMCell(UITableView *t) {
    UITableViewCell *c = [t dequeueReusableCellWithIdentifier:@"c"];
    if (!c) {
        c = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"c"]; c.backgroundColor = [UIColor clearColor];
        UIView *s = [UIView new]; s.backgroundColor = WHITE(0.12); c.selectedBackgroundView = s;
        c.textLabel.textColor = [UIColor whiteColor]; c.textLabel.font = [UIFont systemFontOfSize:18 weight:UIFontWeightSemibold]; c.textLabel.numberOfLines = 2;
        c.detailTextLabel.textColor = WHITE(0.66); c.detailTextLabel.font = [UIFont systemFontOfSize:14 weight:UIFontWeightMedium];
    }
    return c;
}
static UIImage *SMDotImage(UIColor *c, CGFloat d, BOOL hollow) {
    UIGraphicsImageRenderer *r = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(d, d)];
    return [r imageWithActions:^(UIGraphicsImageRendererContext *x) {
        UIBezierPath *p = [UIBezierPath bezierPathWithOvalInRect:CGRectInset(CGRectMake(0, 0, d, d), 1.5, 1.5)];
        if (hollow) { [c setStroke]; p.lineWidth = 2; [p stroke]; } else { [c setFill]; [p fill]; }
    }];
}

// ---- 行程：外部行程檔（events.json，自己的電腦定時送來，只能看）和 iPad 自己的行事曆，合成同一種格式 ----
@interface SMEv : NSObject
@property (nonatomic, copy) NSString *title, *loc, *note, *cal;
@property (nonatomic, strong) NSDate *start, *end;
@property (nonatomic, strong) UIColor *color;
@property (nonatomic, assign) BOOL all;
@property (nonatomic, strong) EKEvent *ek;   // iPad 自己的才有
@end
@implementation SMEv
@end
static NSString *const kFeedPath = @"/var/mobile/Library/miniDuo/events.json";
static NSDate *SMFeedStamp(void) { return [[NSFileManager defaultManager] attributesOfItemAtPath:kFeedPath error:nil].fileModificationDate; }
static NSDate *sFeedAt;   // 行程檔是什麼時候的資料
static NSArray<SMEv *> *SMFeed(void) {   // 沒有檔案回 nil；檔案沒變就用上次讀的
    static NSArray *had; static NSDate *stamp; NSDate *now = SMFeedStamp();
    if (!now) return nil;
    if (had && [now isEqual:stamp]) return had;
    NSData *d = [NSData dataWithContentsOfFile:kFeedPath]; NSDictionary *j = d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
    if (![j isKindOfClass:[NSDictionary class]] || ![j[@"ev"] isKindOfClass:[NSArray class]]) return had;
    NSMutableArray *a = [NSMutableArray array];
    for (NSDictionary *x in j[@"ev"]) {
        SMEv *e = [SMEv new]; e.title = x[@"t"]; e.loc = x[@"loc"]; e.note = x[@"note"]; e.cal = x[@"cal"]; e.all = [x[@"all"] boolValue];
        e.start = [NSDate dateWithTimeIntervalSince1970:[x[@"s"] doubleValue]]; e.end = [NSDate dateWithTimeIntervalSince1970:[x[@"e"] doubleValue]];
        int c = [x[@"col"] intValue]; e.color = RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); [a addObject:e];
    }
    had = a; stamp = now; sFeedAt = [NSDate dateWithTimeIntervalSince1970:[j[@"at"] doubleValue]]; return had;
}
static BOOL SMEKOK(void) { return [EKEventStore authorizationStatusForEntityType:EKEntityTypeEvent] == EKAuthorizationStatusAuthorized; }
static NSArray<SMEv *> *SMEvents(EKEventStore *st, NSDate *a, NSDate *b) {   // 期間內全部，照開始時間排
    NSMutableArray<SMEv *> *m = [NSMutableArray array];
    for (SMEv *e in SMFeed()) if ([e.start compare:b] == NSOrderedAscending && ([e.end compare:a] == NSOrderedDescending || [e.start compare:a] != NSOrderedAscending)) [m addObject:e];
    if (SMEKOK()) for (EKEvent *k in [st eventsMatchingPredicate:[st predicateForEventsWithStartDate:a endDate:b calendars:nil]]) {
        SMEv *e = [SMEv new]; e.title = k.title; e.loc = k.location; e.note = k.notes; e.cal = k.calendar.title; e.all = k.allDay; e.start = k.startDate; e.end = k.endDate; e.ek = k;
        e.color = k.calendar.CGColor ? [UIColor colorWithCGColor:k.calendar.CGColor] : RGB(100, 210, 255); [m addObject:e];
    }
    [m sortUsingComparator:^(SMEv *x, SMEv *y) { NSComparisonResult r = [x.start compare:y.start]; return r != NSOrderedSame ? r : x.all == y.all ? NSOrderedSame : x.all ? NSOrderedAscending : NSOrderedDescending; }];
    return m;
}

// ---- 行事曆：左邊月曆，右邊那天的行程。有行程檔時只能看；沒有才用 iPad 自己的，可以新增和修改 ----
@interface SMCalVC : SMPageVC <UITableViewDataSource, UITableViewDelegate, EKEventEditViewDelegate>
@end
@implementation SMCalVC { EKEventStore *_store; NSDate *_month, *_day; UIView *_grid; UILabel *_title, *_dayT, *_none; UITableView *_table; NSDictionary<NSDate *, NSArray<SMEv *> *> *_map; NSDate *_seen; UILabel *_at; SMRoundBtn *_add; }
- (void)viewDidLoad {
    self.head = @"行事曆"; [super viewDidLoad];
    NSCalendar *c = [NSCalendar currentCalendar];
    _day = [c startOfDayForDate:[NSDate date]]; _month = [c dateFromComponents:[c components:NSCalendarUnitYear | NSCalendarUnitMonth fromDate:_day]];
    UIView *l = [self box:CGRectMake(53, 108, 470, 605)], *r = [self box:CGRectMake(543, 108, 331, 605)];
    _title = SMLabel(22, UIFontWeightSemibold, 1); _title.frame = CGRectMake(26, 20, 220, 44); [l addSubview:_title];
    SMRoundBtn *p = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"上個月" target:self action:@selector(prev)]; p.frame = CGRectMake(350, 20, 44, 44); [l addSubview:p];
    SMRoundBtn *n = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"下個月" target:self action:@selector(next)]; n.frame = CGRectMake(404, 20, 44, 44); n.transform = CGAffineTransformMakeScale(-1, 1); [l addSubview:n];
    UIButton *t = [UIButton buttonWithType:UIButtonTypeSystem]; [t setTitle:@"今天" forState:UIControlStateNormal]; t.tintColor = RGB(255, 105, 97);
    t.titleLabel.font = [UIFont systemFontOfSize:17 weight:UIFontWeightSemibold]; t.frame = CGRectMake(276, 20, 64, 44); [t addTarget:self action:@selector(today) forControlEvents:UIControlEventTouchUpInside]; [l addSubview:t];
    _grid = [[UIView alloc] initWithFrame:CGRectMake(18, 82, 434, 510)]; [l addSubview:_grid];
    _dayT = SMLabel(20, UIFontWeightSemibold, 1); _dayT.frame = CGRectMake(22, 16, 240, 28); [r addSubview:_dayT];
    _at = SMLabel(13, UIFontWeightMedium, 0.6); _at.frame = CGRectMake(22, 45, 290, 18); [r addSubview:_at];
    SMRoundBtn *add = [SMRoundBtn glyph:SMGlyphPlus scale:0.42 name:@"新增行程" target:self action:@selector(add)]; add.frame = CGRectMake(267, 20, 44, 44); [r addSubview:add]; _add = add;
    _table = SMTable(CGRectMake(0, 76, 331, 529), self); [r addSubview:_table];
    UIView *ln = [[UIView alloc] initWithFrame:CGRectMake(20, 75, 291, 0.5)]; ln.backgroundColor = WHITE(0.16); [r addSubview:ln];
    _none = [self note:@"" in:r];
    _store = [[EKEventStore alloc] init];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(changed) name:EKEventStoreChangedNotification object:_store];
    [self load];
    if (!SMFeed()) [_store requestAccessToEntityType:EKEntityTypeEvent completion:^(BOOL ok, NSError *e) { [self changed]; }];
}
- (void)tick { [super tick]; NSDate *n = SMFeedStamp(); if (_grid && n && ![n isEqual:_seen]) [self load]; }   // 有新的就重畫
- (void)dealloc { [[NSNotificationCenter defaultCenter] removeObserver:self]; }
- (void)changed { dispatch_async(dispatch_get_main_queue(), ^{ [self load]; }); }
- (NSDate *)from:(NSDate *)d unit:(NSCalendarUnit)u add:(NSInteger)n { return [[NSCalendar currentCalendar] dateByAddingUnit:u value:n toDate:d options:0]; }
- (void)load {
    NSCalendar *c = [NSCalendar currentCalendar]; NSMutableDictionary<NSDate *, NSMutableArray *> *m = [NSMutableDictionary dictionary];
    NSDate *a = [self from:_month unit:NSCalendarUnitDay add:-7], *b = [self from:_month unit:NSCalendarUnitDay add:45];
    for (SMEv *e in SMEvents(_store, a, b)) {
        NSDate *d = [c startOfDayForDate:[e.start laterDate:a]];
        do { if (!m[d]) m[d] = [NSMutableArray array]; [m[d] addObject:e]; d = [self from:d unit:NSCalendarUnitDay add:1]; } while ([d compare:e.end] == NSOrderedAscending && [d compare:b] == NSOrderedAscending);   // 跨日的每天都列
    }
    BOOL tt = SMFeed() != nil; _seen = SMFeedStamp(); _add.hidden = tt; _at.text = @"";
    if (tt) { NSDateFormatter *f = [[NSDateFormatter alloc] init]; f.dateFormat = [c isDateInToday:sFeedAt] ? @"HH:mm" : @"M/d HH:mm"; _at.text = [NSString stringWithFormat:@"行程檔　%@ 更新", [f stringFromDate:sFeedAt]]; }
    _map = m; [self paint];
}
- (void)paint {
    NSCalendar *c = [NSCalendar currentCalendar]; NSDateComponents *mc = [c components:NSCalendarUnitYear | NSCalendarUnitMonth | NSCalendarUnitWeekday fromDate:_month];
    _title.text = [NSString stringWithFormat:@"%ld年%ld月", (long)mc.year, (long)mc.month];
    [_grid.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)];
    NSArray *wd = @[@"日", @"一", @"二", @"三", @"四", @"五", @"六"]; const CGFloat w = 62, h = 78;
    for (int i = 0; i < 7; i++) { UILabel *l = SMLabel(14, UIFontWeightSemibold, 0.6); l.text = wd[i]; l.textAlignment = NSTextAlignmentCenter; l.frame = CGRectMake(i * w, 0, w, 24); [_grid addSubview:l]; }
    NSInteger lead = mc.weekday - 1, days = [c rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:_month].length;
    for (NSInteger i = 0; i < days; i++) {
        NSDate *d = [self from:_month unit:NSCalendarUnitDay add:i]; NSInteger s = i + lead;
        BOOL sel = [d isEqual:_day], now = [c isDateInToday:d];
        SMPress *b = [[SMPress alloc] initWithFrame:CGRectMake((s % 7) * w, 30 + (s / 7) * h, w, h - 2)]; b.tag = i;
        [b addTarget:self action:@selector(pick:) forControlEvents:UIControlEventTouchUpInside];
        UILabel *l = SMLabel(21, now || sel ? UIFontWeightBold : UIFontWeightMedium, s % 7 == 0 || s % 7 == 6 ? 0.75 : 1); l.text = [NSString stringWithFormat:@"%ld", (long)i + 1]; l.textAlignment = NSTextAlignmentCenter;
        l.frame = CGRectMake(11, 5, 40, 40); l.layer.cornerRadius = 20; l.clipsToBounds = YES;
        if (sel) { l.backgroundColor = now ? RGB(255, 69, 58) : [UIColor whiteColor]; l.textColor = now ? [UIColor whiteColor] : [UIColor blackColor]; } else if (now) l.textColor = RGB(255, 105, 97);
        [b addSubview:l]; b.isAccessibilityElement = YES; b.accessibilityLabel = [NSString stringWithFormat:@"%ld日，%lu 個行程", (long)i + 1, (unsigned long)_map[d].count];
        NSUInteger n = MIN((NSUInteger)3, _map[d].count);
        for (NSUInteger k = 0; k < n; k++) { UIView *o = [[UIView alloc] initWithFrame:CGRectMake(w / 2 - n * 4.5 + 1.5 + k * 9, 53, 6, 6)]; o.layer.cornerRadius = 3; o.backgroundColor = _map[d][k].color; [b addSubview:o]; }
        [_grid addSubview:b];
    }
    NSDateFormatter *f = [[NSDateFormatter alloc] init]; f.locale = [NSLocale localeWithLocaleIdentifier:@"zh_HK"]; f.dateFormat = @"M月d日 EEEE"; _dayT.text = [f stringFromDate:_day];
    _none.text = !SMFeed() && !SMEKOK() ? @"到 iPad 的「設定 › 隱私權 › 行事曆」\n允許 miniDuo" : _map[_day].count ? @"" : @"沒有行程";
    [_table reloadData];
}
- (NSString *)when:(SMEv *)e {
    NSCalendar *c = [NSCalendar currentCalendar]; NSDate *last = [e.end dateByAddingTimeInterval:e.end.timeIntervalSince1970 > e.start.timeIntervalSince1970 ? -1 : 0]; BOOL one = [c isDate:e.start inSameDayAsDate:last];
    NSDateFormatter *f = [[NSDateFormatter alloc] init]; f.dateFormat = e.all ? @"M/d" : one ? @"HH:mm" : @"M/d HH:mm";
    if (e.all) return one ? @"整天" : [NSString stringWithFormat:@"%@–%@ 整天", [f stringFromDate:e.start], [f stringFromDate:last]];
    return [NSString stringWithFormat:@"%@–%@", [f stringFromDate:e.start], [f stringFromDate:e.end]];
}
- (void)pick:(UIView *)b { _day = [self from:_month unit:NSCalendarUnitDay add:b.tag]; [self paint]; }
- (void)go:(NSInteger)n { _month = [self from:_month unit:NSCalendarUnitMonth add:n]; _day = _month; [self load]; }
- (void)prev { [self go:-1]; }
- (void)next { [self go:1]; }
- (void)today { NSCalendar *c = [NSCalendar currentCalendar]; _day = [c startOfDayForDate:[NSDate date]]; _month = [c dateFromComponents:[c components:NSCalendarUnitYear | NSCalendarUnitMonth fromDate:_day]]; [self load]; }
- (void)edit:(EKEvent *)e {
    if (!SMEKOK()) return;
    EKEventEditViewController *v = [[EKEventEditViewController alloc] init]; v.eventStore = _store; v.event = e; v.editViewDelegate = self; v.modalPresentationStyle = UIModalPresentationFormSheet;
    [self presentViewController:v animated:YES completion:nil];
}
- (void)add { EKEvent *e = [EKEvent eventWithEventStore:_store]; NSInteger h = [[NSCalendar currentCalendar] component:NSCalendarUnitHour fromDate:[NSDate date]]; e.startDate = [_day dateByAddingTimeInterval:3600 * MIN(23, h + 1)]; e.endDate = [e.startDate dateByAddingTimeInterval:3600]; [self edit:e]; }
- (void)eventEditViewController:(EKEventEditViewController *)v didCompleteWithAction:(EKEventEditViewAction)a { [v dismissViewControllerAnimated:YES completion:^{ [self load]; }]; }
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return _map[_day].count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { return 76; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    UITableViewCell *c = SMCell(t); SMEv *e = _map[_day][p.row]; c.textLabel.text = e.title.length ? e.title : @"（沒有標題）";
    NSMutableArray *w = [NSMutableArray arrayWithObject:[self when:e]]; if (e.cal.length) [w addObject:e.cal]; if (e.loc.length) [w addObject:e.loc];
    c.detailTextLabel.text = [w componentsJoinedByString:@"　"]; c.imageView.image = SMDotImage(e.color, 12, NO); return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p {
    [t deselectRowAtIndexPath:p animated:YES]; SMEv *e = _map[_day][p.row]; if (e.ek) { [self edit:e.ek]; return; }
    NSMutableArray *w = [NSMutableArray arrayWithObject:[self when:e]]; for (NSString *x in @[e.cal ?: @"", e.loc ?: @""]) if (x.length) [w addObject:x];
    if (e.note.length) [w addObject:[@"\n" stringByAppendingString:e.note]];
    UIAlertController *a = [UIAlertController alertControllerWithTitle:e.title message:[w componentsJoinedByString:@"\n"] preferredStyle:UIAlertControllerStyleAlert];
    [a addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleDefault handler:nil]]; [self presentViewController:a animated:YES completion:nil];
}
@end

// ---- 提醒事項：列出還沒完成的，點一下打勾，上面可以新增 ----
@interface SMTodoVC : SMPageVC <UITableViewDataSource, UITableViewDelegate, UITextFieldDelegate>
@end
@implementation SMTodoVC { EKEventStore *_store; NSArray<EKReminder *> *_list; NSMutableSet *_done; UITableView *_table; UILabel *_none; UITextField *_in; BOOL _ok; }
- (void)viewDidLoad {
    self.head = @"提醒事項"; [super viewDidLoad];
    UIView *top = [self box:CGRectMake(53, 108, 821, 60)], *b = [self box:CGRectMake(53, 184, 821, 529)];
    _in = [[UITextField alloc] initWithFrame:CGRectMake(24, 0, 773, 60)]; _in.textColor = [UIColor whiteColor]; _in.font = [UIFont systemFontOfSize:19 weight:UIFontWeightMedium];
    _in.attributedPlaceholder = [[NSAttributedString alloc] initWithString:@"新增一件事，按換行存起來" attributes:@{ NSForegroundColorAttributeName: WHITE(0.5) }];
    _in.returnKeyType = UIReturnKeyDone; _in.keyboardAppearance = UIKeyboardAppearanceDark; _in.delegate = self; [top addSubview:_in];
    _table = SMTable(b.bounds, self); [b addSubview:_table]; _none = [self note:@"" in:b]; _done = [NSMutableSet set];
    _store = [[EKEventStore alloc] init];
#ifdef SM_SHOT
    NSMutableArray *a = [NSMutableArray array]; for (NSString *t in @[@"測試提醒一", @"測試提醒二", @"測試提醒三"]) { EKReminder *r = [EKReminder reminderWithEventStore:_store]; r.title = t; [a addObject:r]; } _list = a; _ok = YES; [_table reloadData]; return;
#endif
    [_store requestAccessToEntityType:EKEntityTypeReminder completion:^(BOOL ok, NSError *e) { dispatch_async(dispatch_get_main_queue(), ^{ self->_ok = ok; [self load]; }); }];
}
- (void)load {
    if (!_ok) { _none.text = @"到 iPad 的「設定 › 隱私權 › 提醒事項」允許 miniDuo"; return; }
    [_store fetchRemindersMatchingPredicate:[_store predicateForIncompleteRemindersWithDueDateStarting:nil ending:nil calendars:nil] completion:^(NSArray<EKReminder *> *r) {
        NSArray *s = [r sortedArrayUsingComparator:^NSComparisonResult(EKReminder *x, EKReminder *y) {
            NSDate *p = [self due:x] ?: [NSDate distantFuture], *q = [self due:y] ?: [NSDate distantFuture]; return [p compare:q]; }];
        dispatch_async(dispatch_get_main_queue(), ^{ self->_list = s; [self->_done removeAllObjects]; self->_none.text = s.count ? @"" : @"都做完了"; [self->_table reloadData]; });
    }];
}
- (NSDate *)due:(EKReminder *)r { return r.dueDateComponents ? [[NSCalendar currentCalendar] dateFromComponents:r.dueDateComponents] : nil; }
- (BOOL)textFieldShouldReturn:(UITextField *)f {
    NSString *t = [f.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
    if (!t.length || !_ok) { [f resignFirstResponder]; return YES; }
    EKReminder *r = [EKReminder reminderWithEventStore:_store]; r.title = t; r.calendar = [_store defaultCalendarForNewReminders];
    if (r.calendar && [_store saveReminder:r commit:YES error:nil]) { f.text = @""; [self load]; } else _none.text = @"沒有存成功";
    return YES;
}
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return _list.count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { return 66; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    UITableViewCell *c = SMCell(t); EKReminder *r = _list[p.row]; BOOL d = [_done containsObject:r]; NSDate *u = [self due:r];
    c.textLabel.text = r.title; c.textLabel.alpha = d ? 0.45 : 1; c.imageView.image = SMDotImage(d ? RGB(48, 209, 88) : WHITE(0.7), 26, !d);
    NSDateFormatter *f = [[NSDateFormatter alloc] init]; f.dateFormat = r.dueDateComponents.hour == NSDateComponentUndefined ? @"M月d日" : @"M月d日 HH:mm";
    c.detailTextLabel.text = u ? [f stringFromDate:u] : r.calendar.title ?: @""; return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p {
    [t deselectRowAtIndexPath:p animated:YES]; EKReminder *r = _list[p.row]; BOOL d = ![_done containsObject:r];   // 再點一次就取消打勾
    r.completed = d; if (![_store saveReminder:r commit:YES error:nil]) { r.completed = !d; return; }
    if (d) [_done addObject:r]; else [_done removeObject:r];
    [t reloadRowsAtIndexPaths:@[p] withRowAnimation:UITableViewRowAnimationFade];
}
@end

// ---- 照片：縮圖牆；點一張放大，左右滑看下一張，影片點一下播放。只看不刪 ----
@interface SMPicCell : UICollectionViewCell
@property (nonatomic, strong) UIImageView *iv; @property (nonatomic, strong) UILabel *len; @property (nonatomic) PHImageRequestID req;
@end
@implementation SMPicCell
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _iv = [[UIImageView alloc] initWithFrame:self.bounds]; _iv.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight; _iv.clipsToBounds = YES; [self.contentView addSubview:_iv];
        _len = SMLabel(13, UIFontWeightSemibold, 1); _len.textAlignment = NSTextAlignmentRight; _len.layer.shadowOpacity = 0.6; _len.layer.shadowRadius = 2; _len.layer.shadowOffset = CGSizeZero; [self.contentView addSubview:_len];
    }
    return self;
}
- (void)layoutSubviews { [super layoutSubviews]; CGSize s = self.bounds.size; _len.frame = s.width > 400 ? CGRectMake(0, s.height - 60, s.width, 30) : CGRectMake(6, s.height - 24, s.width - 14, 18); if (s.width > 400) _len.textAlignment = NSTextAlignmentCenter; }
- (void)prepareForReuse { [super prepareForReuse]; [[PHImageManager defaultManager] cancelImageRequest:_req]; _iv.image = nil; _len.text = @""; }
@end
@interface SMPhotosVC : SMPageVC <UICollectionViewDataSource, UICollectionViewDelegate>
@end
@implementation SMPhotosVC { PHFetchResult<PHAsset *> *_all; UICollectionView *_wall, *_big; UIView *_viewer; UILabel *_none; }
- (UICollectionView *)grid:(CGRect)f item:(CGSize)z gap:(CGFloat)g page:(BOOL)pg {
    UICollectionViewFlowLayout *l = [[UICollectionViewFlowLayout alloc] init]; l.itemSize = z; l.minimumLineSpacing = g; l.minimumInteritemSpacing = g; if (pg) l.scrollDirection = UICollectionViewScrollDirectionHorizontal;
    UICollectionView *c = [[UICollectionView alloc] initWithFrame:f collectionViewLayout:l]; c.pagingEnabled = pg; c.backgroundColor = [UIColor clearColor]; c.dataSource = self; c.delegate = self; c.indicatorStyle = UIScrollViewIndicatorStyleWhite; c.showsHorizontalScrollIndicator = NO;
    c.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever; [c registerClass:[SMPicCell class] forCellWithReuseIdentifier:@"p"]; return c;
}
- (void)viewDidLoad {
    self.head = @"照片"; [super viewDidLoad];
    UIView *b = [self box:CGRectMake(53, 108, 821, 605)]; _none = [self note:@"" in:b];
    _wall = [self grid:b.bounds item:CGSizeMake(162, 162) gap:2.75 page:NO]; [b addSubview:_wall];
#ifndef SM_SHOT
    [PHPhotoLibrary requestAuthorization:^(PHAuthorizationStatus s) { dispatch_async(dispatch_get_main_queue(), ^{
        if (s != PHAuthorizationStatusAuthorized) { self->_none.text = @"到 iPad 的「設定 › 隱私權 › 照片」允許 miniDuo"; return; }
        PHFetchOptions *o = [[PHFetchOptions alloc] init]; o.sortDescriptors = @[[NSSortDescriptor sortDescriptorWithKey:@"creationDate" ascending:NO]];
        self->_all = [PHAsset fetchAssetsWithOptions:o]; self->_none.text = self->_all.count ? @"" : @"沒有照片"; [self->_wall reloadData];
    }); }];
#endif
}
- (NSInteger)collectionView:(UICollectionView *)c numberOfItemsInSection:(NSInteger)s {
#ifdef SM_SHOT
    return 28;
#endif
    return _all.count;
}
- (UICollectionViewCell *)collectionView:(UICollectionView *)c cellForItemAtIndexPath:(NSIndexPath *)p {
    SMPicCell *x = [c dequeueReusableCellWithReuseIdentifier:@"p" forIndexPath:p]; BOOL big = c == _big; x.iv.contentMode = big ? UIViewContentModeScaleAspectFit : UIViewContentModeScaleAspectFill;
#ifdef SM_SHOT
    x.iv.backgroundColor = [UIColor colorWithHue:p.item / 28.0 saturation:0.35 brightness:0.7 alpha:1]; x.len.text = p.item % 5 ? @"" : @"0:12"; return x;
#endif
    PHAsset *a = _all[p.item]; BOOL v = a.mediaType == PHAssetMediaTypeVideo;
    x.len.text = !v ? @"" : big ? @"點一下播放" : [NSString stringWithFormat:@"%d:%02d", (int)a.duration / 60, (int)a.duration % 60];
    PHImageRequestOptions *o = [[PHImageRequestOptions alloc] init]; o.networkAccessAllowed = YES; o.deliveryMode = PHImageRequestOptionsDeliveryModeOpportunistic; o.resizeMode = PHImageRequestOptionsResizeModeFast;
    x.req = [[PHImageManager defaultManager] requestImageForAsset:a targetSize:big ? CGSizeMake(2048, 1536) : CGSizeMake(324, 324) contentMode:big ? PHImageContentModeAspectFit : PHImageContentModeAspectFill options:o resultHandler:^(UIImage *i, NSDictionary *d) { if (i) x.iv.image = i; }];
    return x;
}
- (void)collectionView:(UICollectionView *)c didSelectItemAtIndexPath:(NSIndexPath *)p {
    if (c == _big) {
        PHAsset *a = _all[p.item]; if (a.mediaType != PHAssetMediaTypeVideo) return;
        PHVideoRequestOptions *o = [[PHVideoRequestOptions alloc] init]; o.networkAccessAllowed = YES;
        [[PHImageManager defaultManager] requestPlayerItemForVideo:a options:o resultHandler:^(AVPlayerItem *i, NSDictionary *d) { if (i) dispatch_async(dispatch_get_main_queue(), ^{
            AVPlayerViewController *v = [[AVPlayerViewController alloc] init]; v.player = [AVPlayer playerWithPlayerItem:i]; [self presentViewController:v animated:YES completion:^{ [v.player play]; }]; }); }];
        return;
    }
    if (_viewer) return;   // 連點兩下只開一層
    _viewer = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 1024, 768)]; _viewer.backgroundColor = [UIColor blackColor]; _viewer.alpha = 0;
    _big = [self grid:_viewer.bounds item:CGSizeMake(1024, 768) gap:0 page:YES]; [_viewer addSubview:_big];
    SMRoundBtn *b = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"回照片" target:self action:@selector(shut)]; b.idle = [UIColor colorWithWhite:0.2 alpha:0.6]; b.frame = CGRectMake(kRailX - 27, 136, 54, 54); [_viewer addSubview:b];
    [self.view addSubview:_viewer]; [_big layoutIfNeeded]; [_big scrollToItemAtIndexPath:p atScrollPosition:UICollectionViewScrollPositionCenteredHorizontally animated:NO];
    [UIView animateWithDuration:0.2 animations:^{ self->_viewer.alpha = 1; }];
}
- (void)shut { UIView *v = _viewer; _viewer = nil; _big = nil; [UIView animateWithDuration:0.2 animations:^{ v.alpha = 0; } completion:^(BOOL f) { [v removeFromSuperview]; }]; }
@end

// ---- 網頁：有網址列的瀏覽器；bare 是只放一頁（充電上限用） ----
@interface SMWebVC : SMPageVC <UITextFieldDelegate, WKNavigationDelegate, WKUIDelegate>
@property (nonatomic, copy) NSString *start; @property (nonatomic, assign) BOOL bare;
@end
@implementation SMWebVC { WKWebView *_web; UITextField *_url; UIView *_bar; }
- (void)viewDidLoad {
    if (_bare) self.head = @"充電上限";
    [super viewDidLoad];
    CGFloat y = _bare ? 108 : 92;
    UIView *b = [self box:CGRectMake(53, y, 821, 713 - y)];
    _web = [[WKWebView alloc] initWithFrame:b.bounds]; _web.navigationDelegate = self; _web.UIDelegate = self; _web.allowsBackForwardNavigationGestures = !_bare; [b addSubview:_web];
    if (!_bare) {
        SMRoundBtn *k = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"上一頁" target:_web action:@selector(goBack)], *n = [SMRoundBtn glyph:SMGlyphBack scale:0.42 name:@"下一頁" target:_web action:@selector(goForward)];
        k.frame = CGRectMake(53, 34, 46, 46); n.frame = CGRectMake(107, 34, 46, 46); n.transform = CGAffineTransformMakeScale(-1, 1); [self.view addSubview:k]; [self.view addSubview:n];
        UIView *f = [self box:CGRectMake(165, 34, 709, 46)]; SMRound(f.layer, 23);
        _url = [[UITextField alloc] initWithFrame:CGRectMake(20, 0, 669, 46)]; _url.textColor = [UIColor whiteColor]; _url.font = [UIFont systemFontOfSize:17 weight:UIFontWeightMedium];
        _url.keyboardType = UIKeyboardTypeWebSearch; _url.returnKeyType = UIReturnKeyGo; _url.keyboardAppearance = UIKeyboardAppearanceDark; _url.autocorrectionType = UITextAutocorrectionTypeNo; _url.autocapitalizationType = UITextAutocapitalizationTypeNone;
        _url.clearButtonMode = UITextFieldViewModeWhileEditing; _url.delegate = self; [f addSubview:_url];
        _bar = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 0, 3)]; _bar.backgroundColor = RGB(10, 132, 255); [b addSubview:_bar];
    }
    [_web addObserver:self forKeyPath:@"URL" options:0 context:nil]; [_web addObserver:self forKeyPath:@"estimatedProgress" options:0 context:nil];
    [_web loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:_start]]];
}
- (void)dealloc { [_web removeObserver:self forKeyPath:@"URL"]; [_web removeObserver:self forKeyPath:@"estimatedProgress"]; }
- (void)observeValueForKeyPath:(NSString *)k ofObject:(id)o change:(NSDictionary *)c context:(void *)x {
    if ([k isEqualToString:@"URL"]) { if (!_url.isFirstResponder && _web.URL) _url.text = _web.URL.absoluteString; return; }
    double p = _web.estimatedProgress; _bar.alpha = p < 1; _bar.frame = CGRectMake(0, 0, p < 1 ? 821 * p : 0, 3);
}
- (void)textFieldDidBeginEditing:(UITextField *)f { dispatch_async(dispatch_get_main_queue(), ^{ [f selectAll:nil]; }); }
- (BOOL)textFieldShouldReturn:(UITextField *)f {
    NSString *t = [f.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]]; [f resignFirstResponder]; if (!t.length) return YES;
    BOOL site = ![t containsString:@" "] && ([t hasPrefix:@"http://"] || [t hasPrefix:@"https://"] || [t containsString:@"."]);
    NSURL *u = site ? [NSURL URLWithString:[t containsString:@"://"] ? t : [@"https://" stringByAppendingString:t]] : nil;
    if (!u) { NSURLComponents *g = [NSURLComponents componentsWithString:@"https://www.google.com/search"]; g.queryItems = @[[NSURLQueryItem queryItemWithName:@"q" value:t]]; u = g.URL; }
    [_web loadRequest:[NSURLRequest requestWithURL:u]]; return YES;
}
- (WKWebView *)webView:(WKWebView *)w createWebViewWithConfiguration:(WKWebViewConfiguration *)c forNavigationAction:(WKNavigationAction *)a windowFeatures:(WKWindowFeatures *)f { if (a.request.URL) [w loadRequest:a.request]; return nil; }   // 開新分頁的連結留在同一頁
- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void (^)(WKNavigationActionPolicy))ok {
    NSString *s = a.request.URL.scheme.lowercaseString; BOOL web = [@[@"http", @"https", @"about", @"data", @"blob"] containsObject:s ?: @""];
    ok(web ? (WKNavigationActionPolicy)(WKNavigationActionPolicyAllow + 2) : WKNavigationActionPolicyCancel);   // +2：網站不准自動跳去它的 App
}
- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)n withError:(NSError *)e {
    if (e.code == NSURLErrorCancelled || [e.domain isEqualToString:@"WebKitErrorDomain"]) return;
    [w loadHTMLString:@"<meta name=viewport content='width=device-width'><body style='background:#1c1c1e;color:#fff;font:20px -apple-system;text-align:center;padding-top:38vh'>打不開這一頁" baseURL:nil];
}
@end

// ============================================================================
// 小工具疊放：一格可以放好幾張，上下滑切換；按住進編輯（加、移除、換順序）
// ============================================================================
// ---- 一格 ----
@interface SMStackScroll : UIScrollView
@end
@implementation SMStackScroll
- (BOOL)touchesShouldCancelInContentView:(UIView *)v { return YES; }   // 從按鈕上開始也滑得動
@end
@interface SMStack : UIView <UIScrollViewDelegate>
@property (nonatomic, readonly) NSInteger at;
@property (nonatomic, readonly) CGFloat dotAlpha;
@property (nonatomic, copy) void (^moved)(SMStack *s);
- (void)setCards:(NSArray<UIView *> *)c;
- (void)goTo:(NSInteger)i;
@end
@implementation SMStack { SMStackScroll *_sc; NSMutableArray<UIView *> *_dots; NSArray<UIView *> *_cards; UILabel *_empty; UIView *_dotBox; NSInteger _dotID; }
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _sc = [[SMStackScroll alloc] init]; _sc.pagingEnabled = YES; _sc.showsVerticalScrollIndicator = NO; _sc.delegate = self; _sc.delaysContentTouches = NO; _sc.scrollsToTop = NO;
        _sc.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever; SMRound(_sc.layer, 26); _sc.clipsToBounds = YES; [self addSubview:_sc];
        _empty = SMLabel(15, UIFontWeightMedium, 0.8); _empty.text = @"按住加小工具"; _empty.textAlignment = NSTextAlignmentCenter; _empty.backgroundColor = WHITE(0.14); [_sc addSubview:_empty];
        _dots = [NSMutableArray array]; _dotBox = [[UIView alloc] init]; _dotBox.userInteractionEnabled = NO; _dotBox.alpha = 0; [self addSubview:_dotBox];
    }
    return self;
}
- (void)setCards:(NSArray<UIView *> *)c {
    for (UIView *v in _cards) if (v.superview == _sc) [v removeFromSuperview];
    _cards = [c copy]; for (UIView *v in c) [_sc addSubview:v];
    [_dots makeObjectsPerformSelector:@selector(removeFromSuperview)]; [_dots removeAllObjects];
    for (NSUInteger i = 0; c.count > 1 && i < c.count; i++) { UIView *d = [UIView new]; d.backgroundColor = [UIColor whiteColor]; d.layer.cornerRadius = 3; [_dotBox addSubview:d]; [_dots addObject:d]; }
    _empty.hidden = c.count > 0; _at = MIN(_at, MAX(0, (NSInteger)c.count - 1)); [self setNeedsLayout]; [self layoutIfNeeded]; [self mark]; [self flash:2.5];
}
- (CGFloat)dotAlpha { return _dotBox.alpha; }
- (void)flash:(double)sec {   // 圓點出現，停一下再淡掉
    NSInteger me = ++_dotID; [UIView animateWithDuration:0.15 animations:^{ self->_dotBox.alpha = 1; }]; if (sec <= 0) return;
    __weak SMStack *w = self; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(sec * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ SMStack *q = w; if (q && q->_dotID == me) [UIView animateWithDuration:0.3 animations:^{ q->_dotBox.alpha = 0; }]; });
}
- (void)scrollViewWillBeginDragging:(UIScrollView *)s { [self flash:0]; }
- (void)scrollViewDidEndDragging:(UIScrollView *)s willDecelerate:(BOOL)d { if (!d) [self flash:1.2]; }
- (void)scrollViewDidEndDecelerating:(UIScrollView *)s { [self flash:1.2]; }
- (void)layoutSubviews {
    [super layoutSubviews]; CGFloat w = self.bounds.size.width, h = self.bounds.size.height;
    if (!CGSizeEqualToSize(_sc.bounds.size, self.bounds.size)) _sc.frame = self.bounds;
    _empty.frame = _sc.bounds;
    [_cards enumerateObjectsUsingBlock:^(UIView *v, NSUInteger i, BOOL *s) { v.frame = CGRectMake(0, i * h, w, h); }];
    _sc.contentSize = CGSizeMake(w, h * MAX((NSUInteger)1, _cards.count)); _sc.scrollEnabled = _cards.count > 1;
    if (!_sc.dragging && !_sc.decelerating) _sc.contentOffset = CGPointMake(0, _at * h);
    CGFloat y = h / 2 - (_dots.count * 11.0 - 5) / 2; for (NSUInteger i = 0; i < _dots.count; i++) _dots[i].frame = CGRectMake(w + 7, y + i * 11, 6, 6);   // 點放在卡片外面，跟 iPhone 一樣
}
- (void)mark { for (NSUInteger i = 0; i < _dots.count; i++) _dots[i].alpha = (NSInteger)i == _at ? 1 : 0.4; if (_moved) _moved(self); }
- (void)goTo:(NSInteger)i { if (i < 0 || i >= (NSInteger)_cards.count) return; _at = i; _sc.contentOffset = CGPointMake(0, i * self.bounds.size.height); [self mark]; }
- (void)scrollViewDidScroll:(UIScrollView *)s { if (!s.dragging && !s.decelerating) return; CGFloat h = s.bounds.size.height; if (h <= 0) return; NSInteger n = MAX(0, MIN((NSInteger)_cards.count - 1, (NSInteger)lround(s.contentOffset.y / h))); if (n != _at) { _at = n; [self mark]; } }
@end

// ---- 編輯一格：上半是這一疊（拖右邊換順序、紅色減號拿掉），下半是可以加的 ----
@interface SMStackEditVC : SMPageVC <UITableViewDataSource, UITableViewDelegate>
@property (nonatomic, strong) NSMutableArray<NSString *> *mine, *others;
@property (nonatomic, copy) NSDictionary<NSString *, NSString *> *names, *used;   // used：已經放在哪一格
@property (nonatomic, copy) void (^done)(NSArray<NSString *> *ids);
@end
@implementation SMStackEditVC
- (void)viewDidLoad {
    self.head = @"編輯堆疊"; [super viewDidLoad];
    UIView *b = [self box:CGRectMake(53, 108, 821, 605)]; UITableView *t = SMTable(b.bounds, self); t.editing = YES; [b addSubview:t];
}
- (void)viewWillDisappear:(BOOL)a { [super viewWillDisappear:a]; if (_done) _done(_mine); _done = nil; }
- (NSInteger)numberOfSectionsInTableView:(UITableView *)t { return 2; }
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return s ? _others.count : _mine.count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { return 58; }
- (CGFloat)tableView:(UITableView *)t heightForHeaderInSection:(NSInteger)s { return 40; }
- (UIView *)tableView:(UITableView *)t viewForHeaderInSection:(NSInteger)s {
    UIView *v = [UIView new]; v.backgroundColor = [UIColor colorWithWhite:0 alpha:0.18]; UILabel *l = SMLabel(14, UIFontWeightSemibold, 0.7); l.text = s ? @"可以加的" : @"這一疊（由上往下滑的順序）"; l.frame = CGRectMake(20, 0, 600, 40); [v addSubview:l]; return v;
}
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    UITableViewCell *c = SMCell(t); NSString *k = (p.section ? _others : _mine)[p.row]; c.textLabel.text = _names[k]; NSString *u = p.section ? _used[k] : nil; c.detailTextLabel.text = u ? @"已經放在別格，加了會搬過來" : @""; return c;
}
- (UITableViewCellEditingStyle)tableView:(UITableView *)t editingStyleForRowAtIndexPath:(NSIndexPath *)p { return p.section ? UITableViewCellEditingStyleInsert : UITableViewCellEditingStyleDelete; }
- (NSString *)tableView:(UITableView *)t titleForDeleteConfirmationButtonForRowAtIndexPath:(NSIndexPath *)p { return @"拿掉"; }
- (void)tableView:(UITableView *)t commitEditingStyle:(UITableViewCellEditingStyle)e forRowAtIndexPath:(NSIndexPath *)p {
    NSMutableArray *a = p.section ? _others : _mine, *b = p.section ? _mine : _others; NSString *k = a[p.row]; [a removeObjectAtIndex:p.row]; [b addObject:k];
    [t moveRowAtIndexPath:p toIndexPath:[NSIndexPath indexPathForRow:b.count - 1 inSection:!p.section]];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.35 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [t reloadData]; });
}
- (BOOL)tableView:(UITableView *)t canMoveRowAtIndexPath:(NSIndexPath *)p { return p.section == 0; }
- (NSIndexPath *)tableView:(UITableView *)t targetIndexPathForMoveFromRowAtIndexPath:(NSIndexPath *)a toProposedIndexPath:(NSIndexPath *)b { return b.section ? [NSIndexPath indexPathForRow:_mine.count - 1 inSection:0] : b; }
- (void)tableView:(UITableView *)t moveRowAtIndexPath:(NSIndexPath *)a toIndexPath:(NSIndexPath *)b { NSString *k = _mine[a.row]; [_mine removeObjectAtIndex:a.row]; [_mine insertObject:k atIndex:b.row]; }
@end
