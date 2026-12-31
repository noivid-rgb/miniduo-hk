// 設定檔。先讀 iPad 上的 /var/mobile/Library/miniDuo/config.json，沒有才用 App 裡附的那份（專案根目錄的 config.json）。
// 改完重開 App 就生效，不用重新編譯。欄位說明在 README。
static NSString *const kDataDir = @"/var/mobile/Library/miniDuo";
static NSDictionary *SMConfig(void) {
    static NSDictionary *c; static dispatch_once_t o;
    dispatch_once(&o, ^{
        for (NSString *p in @[[kDataDir stringByAppendingPathComponent:@"config.json"], [[NSBundle mainBundle] pathForResource:@"config" ofType:@"json"] ?: @""]) {
            NSData *d = [NSData dataWithContentsOfFile:p]; id j = d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
            if ([j isKindOfClass:[NSDictionary class]]) { c = j; break; }
        }
        if (!c) c = @{};
    });
    return c;
}
static NSString *SMServer(void) {   // 例：http://192.0.2.10:8787，結尾不要斜線；沒設定就是空字串，App 只用本機功能
    static NSString *s; static dispatch_once_t o;
    dispatch_once(&o, ^{ id v = SMConfig()[@"server"]; s = [v isKindOfClass:[NSString class]] ? v : @""; while ([s hasSuffix:@"/"]) s = [s substringToIndex:s.length - 1]; });
    return s;
}
static NSArray<NSDictionary *> *SMConfigPages(void) {   // 主畫面上要放哪些自己伺服器的網頁
    id a = SMConfig()[@"pages"]; NSMutableArray *m = [NSMutableArray array];
    if ([a isKindOfClass:[NSArray class]] && SMServer().length) for (NSDictionary *d in a) if ([d isKindOfClass:[NSDictionary class]] && [d[@"title"] isKindOfClass:[NSString class]] && [d[@"path"] isKindOfClass:[NSString class]]) [m addObject:d];
    return m;
}
static UIColor *SMHexColor(id v, UIColor *other) {   // "#0A84FF"
    if (![v isKindOfClass:[NSString class]] || [v length] != 7) return other;
    unsigned x = 0; if (![[NSScanner scannerWithString:[v substringFromIndex:1]] scanHexInt:&x]) return other;
    return [UIColor colorWithRed:((x >> 16) & 255) / 255.0 green:((x >> 8) & 255) / 255.0 blue:(x & 255) / 255.0 alpha:1];
}
static double SMConfigNum(NSString *k, double other) { id v = SMConfig()[k]; return [v isKindOfClass:[NSNumber class]] ? [v doubleValue] : other; }
static NSString *SMConfigText(NSString *k, NSString *other) { id v = SMConfig()[k]; return [v isKindOfClass:[NSString class]] && [v length] ? v : other; }
