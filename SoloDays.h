// 日期倒數：存在 iPad 上（days1），點小工具可以新增、修改、刪除（由 miniDuo.m 引入）
static NSCalendar *SMGreg(void) { static NSCalendar *c; static dispatch_once_t o; dispatch_once(&o, ^{ c = [[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian]; }); return c; }
static NSDateFormatter *SMYmd(void) { static NSDateFormatter *f; static dispatch_once_t o; dispatch_once(&o, ^{ f = [[NSDateFormatter alloc] init]; f.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; f.calendar = SMGreg(); f.dateFormat = @"yyyy-MM-dd"; }); return f; }
static NSInteger SMDaysTo(NSString *d) {   // 還有幾天；過了是負的
    NSDate *t = [SMYmd() dateFromString:d]; if (!t) return -99999; NSCalendar *c = SMGreg();
    return [c components:NSCalendarUnitDay fromDate:[c startOfDayForDate:[NSDate date]] toDate:[c startOfDayForDate:t] options:0].day;
}
static NSArray<NSDictionary *> *SMDays(void) {   // 近的在前面，已經過的排最後
    NSArray *a = [[NSUserDefaults standardUserDefaults] arrayForKey:@"days1"] ?: @[]; NSMutableArray *ok = [NSMutableArray array];
    for (NSDictionary *x in a) if ([x isKindOfClass:[NSDictionary class]] && [x[@"n"] isKindOfClass:[NSString class]] && [x[@"d"] isKindOfClass:[NSString class]] && SMDaysTo(x[@"d"]) > -99999) [ok addObject:x];
    return [ok sortedArrayUsingComparator:^NSComparisonResult(NSDictionary *x, NSDictionary *y) { NSInteger p = SMDaysTo(x[@"d"]), q = SMDaysTo(y[@"d"]); if ((p < 0) != (q < 0)) return p < 0 ? NSOrderedDescending : NSOrderedAscending; return p == q ? NSOrderedSame : (p < q) == (p >= 0) ? NSOrderedAscending : NSOrderedDescending; }];
}
static NSString *SMDaysSay(NSInteger n) { return n == 0 ? @"今天" : n > 0 ? [NSString stringWithFormat:@"還有 %ld 天", (long)n] : [NSString stringWithFormat:@"過了 %ld 天", (long)-n]; }
static NSString *SMDaysDate(NSString *d) { static NSDateFormatter *f; static dispatch_once_t o; dispatch_once(&o, ^{ f = [[NSDateFormatter alloc] init]; f.locale = [NSLocale localeWithLocaleIdentifier:@"zh_HK"]; f.calendar = SMGreg(); f.dateFormat = @"yyyy年M月d日 EEEE"; }); NSDate *t = [SMYmd() dateFromString:d]; return t ? [f stringFromDate:t] : @""; }

@interface SMDaysVC : SMPageVC <UITableViewDataSource, UITableViewDelegate, UITextFieldDelegate>
@property (nonatomic, copy) void (^changed)(void);
@end
@implementation SMDaysVC { NSMutableArray<NSDictionary *> *_all; NSDictionary *_pick; UITableView *_table; UITextField *_name; UIDatePicker *_date; UILabel *_none, *_title; SMRoundBtn *_ok, *_del; }
- (void)viewDidLoad {
    self.head = @"日期倒數"; [super viewDidLoad]; _all = [SMDays() mutableCopy];
    UIView *l = [self box:CGRectMake(53, 108, 400, 605)], *r = [self box:CGRectMake(469, 108, 405, 605)];
    _table = SMTable(l.bounds, self); [l addSubview:_table]; _none = [self note:@"" in:l];
    _title = SMLabel(20, UIFontWeightBold, 1); _title.frame = CGRectMake(24, 20, 357, 28); [r addSubview:_title];
    UIView *b = [[UIView alloc] initWithFrame:CGRectMake(20, 62, 365, 54)]; b.backgroundColor = WHITE(0.14); b.layer.cornerRadius = 14; [r addSubview:b];
    _name = [[UITextField alloc] initWithFrame:CGRectMake(16, 0, 333, 54)]; _name.textColor = [UIColor whiteColor]; _name.font = [UIFont systemFontOfSize:19 weight:UIFontWeightMedium]; _name.returnKeyType = UIReturnKeyDone; _name.keyboardAppearance = UIKeyboardAppearanceDark; _name.delegate = self; _name.clearButtonMode = UITextFieldViewModeWhileEditing;
    _name.attributedPlaceholder = [[NSAttributedString alloc] initWithString:@"名稱，例如：旅行" attributes:@{ NSForegroundColorAttributeName: WHITE(0.5) }]; [b addSubview:_name];
    _date = [[UIDatePicker alloc] initWithFrame:CGRectMake(12, 134, 381, 216)]; _date.datePickerMode = UIDatePickerModeDate; _date.locale = [NSLocale localeWithLocaleIdentifier:@"zh_HK"]; _date.calendar = SMGreg();
    [r addSubview:_date]; @try { [_date setValue:@NO forKey:@"highlightsToday"]; [_date setValue:[UIColor whiteColor] forKey:@"textColor"]; } @catch (NSException *e) {}   // 轉盤預設黑字，深底看不到
    _ok = [SMRoundBtn glyph:SMGlyphNone scale:0 name:@"加入" target:self action:@selector(save)]; _ok.backgroundColor = RGB(0, 122, 255); _ok.frame = CGRectMake(20, 372, 365, 52); [r addSubview:_ok];
    _del = [SMRoundBtn glyph:SMGlyphNone scale:0 name:@"刪除這個日期" target:self action:@selector(cut)]; _del.word = @"刪除這個日期"; _del.backgroundColor = RGBA(255, 69, 58, 0.62); _del.frame = CGRectMake(20, 436, 365, 52); [r addSubview:_del];
    [self form:nil]; [self show];
}
- (void)form:(NSDictionary *)d {
    _pick = d; _title.text = d ? @"修改日期" : @"新增日期"; _name.text = d[@"n"] ?: @""; _date.date = [SMYmd() dateFromString:d[@"d"] ?: @""] ?: [NSDate date]; _ok.word = d ? @"儲存" : @"加入"; _ok.accessibilityLabel = _ok.word; _del.hidden = !d;
}
- (void)show { _none.text = _all.count ? @"" : @"還沒有日期"; [_table reloadData]; }
- (void)keep {
#ifndef SM_SHOT
    [[NSUserDefaults standardUserDefaults] setObject:_all forKey:@"days1"];
    _all = [SMDays() mutableCopy];
#endif
    [_name resignFirstResponder]; [self form:nil]; [self show]; if (_changed) _changed();
}
- (void)save {
    NSString *n = [_name.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]]; if (!n.length) { [_name becomeFirstResponder]; return; }
    NSDictionary *d = @{ @"n": n, @"d": [SMYmd() stringFromDate:_date.date] }; NSUInteger i = _pick ? [_all indexOfObjectIdenticalTo:_pick] : NSNotFound; if (i == NSNotFound) [_all addObject:d]; else _all[i] = d; [self keep];
}
- (void)cut { if (_pick) [_all removeObjectIdenticalTo:_pick]; [self keep]; }
- (BOOL)textFieldShouldReturn:(UITextField *)f { [f resignFirstResponder]; return NO; }
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return _all.count; }
- (CGFloat)tableView:(UITableView *)t heightForRowAtIndexPath:(NSIndexPath *)p { return 70; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
    UITableViewCell *c = SMCell(t); NSDictionary *d = _all[p.row]; NSInteger n = SMDaysTo(d[@"d"]); c.textLabel.text = [NSString stringWithFormat:@"%@　%@", d[@"n"], SMDaysSay(n)]; c.textLabel.alpha = n < 0 ? 0.5 : 1; c.detailTextLabel.text = SMDaysDate(d[@"d"]); return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p { NSDictionary *d = _all[p.row]; if (d == _pick) { [t deselectRowAtIndexPath:p animated:YES]; [self form:nil]; } else [self form:d]; }   // 再點一次就回到新增
@end
