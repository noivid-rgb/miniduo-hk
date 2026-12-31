// 天氣用的位置：只抓粗略位置（約十公里一格），抓不到就用上次的，沒抓過或沒允許就用 config.json 的
#import <CoreLocation/CoreLocation.h>

static double gLat = 22.32, gLon = 114.17;  // 香港（尖沙咀一帶）預設座標
static NSString *gCity = @"香港";
static void SMHome(void) { gLat = SMConfigNum(@"lat", 22.32); gLon = SMConfigNum(@"lon", 114.17); gCity = SMConfigText(@"city", @"香港"); }
// ---- 資料過期：超過時間沒拿到新的，才標出是什麼時候的資料 ----
static NSDate *gWxAt;   // 上次天氣更新成功
static BOOL gWxBad;     // 最近一次天氣沒抓到
static NSString *SMOldText(NSDate *d) {
    NSDateFormatter *f = [[NSDateFormatter alloc] init]; f.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; f.dateFormat = [[NSCalendar currentCalendar] isDateInToday:d] ? @"H:mm" : @"M/d H:mm";
    return [[f stringFromDate:d] stringByAppendingString:@" 的資料"];
}
static BOOL SMWxOld(void) { return gWxAt && -gWxAt.timeIntervalSinceNow > 45 * 60; }   // 平常 15 分鐘一次，漏三次才算

@interface SMPlace : NSObject <CLLocationManagerDelegate>
@property (nonatomic, copy) void (^changed)(void);
- (void)refresh;
@end
@implementation SMPlace { CLLocationManager *_m; CLGeocoder *_g; BOOL _asked; NSInteger _n; }
- (instancetype)init {
    if ((self = [super init])) {
        SMHome();
        _g = [CLGeocoder new]; _m = [CLLocationManager new]; _m.desiredAccuracy = kCLLocationAccuracyKilometer;
        NSDictionary *d = [self allowed] ? [[NSUserDefaults standardUserDefaults] dictionaryForKey:@"place1"] : nil;
        if ([d[@"lat"] isKindOfClass:[NSNumber class]] && [d[@"lon"] isKindOfClass:[NSNumber class]] && [d[@"city"] isKindOfClass:[NSString class]]) { gLat = [d[@"lat"] doubleValue]; gLon = [d[@"lon"] doubleValue]; gCity = d[@"city"]; }
        _m.delegate = self;
    }
    return self;
}
- (BOOL)allowed { CLAuthorizationStatus s = [CLLocationManager authorizationStatus]; return s == kCLAuthorizationStatusAuthorizedWhenInUse || s == kCLAuthorizationStatusAuthorizedAlways; }
- (void)refresh {
    if ([self allowed]) {   // 第一次常常要等一下才有，所以開著等，最多三分鐘
        NSInteger me = ++_n; [_m startUpdatingLocation];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(180 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (me == self->_n) [self->_m stopUpdatingLocation]; });
    }
    else if (!_asked && [CLLocationManager authorizationStatus] == kCLAuthorizationStatusNotDetermined) { _asked = YES; [_m requestWhenInUseAuthorization]; }
}
- (void)use:(double)lat lon:(double)lon city:(NSString *)city {
    if (fabs(lat - gLat) < 0.01 && fabs(lon - gLon) < 0.01 && [city isEqualToString:gCity]) return;
    gLat = lat; gLon = lon; gCity = city; if (self.changed) self.changed();
}
- (void)locationManager:(CLLocationManager *)m didChangeAuthorizationStatus:(CLAuthorizationStatus)s {
    if ([self allowed]) [self refresh];
    else if (s != kCLAuthorizationStatusNotDetermined) { [[NSUserDefaults standardUserDefaults] removeObjectForKey:@"place1"]; [self use:SMConfigNum(@"lat", 22.32) lon:SMConfigNum(@"lon", 114.17) city:SMConfigText(@"city", @"香港")]; }
}
- (void)locationManager:(CLLocationManager *)m didFailWithError:(NSError *)e {}   // 沿用上次的，十五分鐘後跟著天氣再試
- (void)locationManager:(CLLocationManager *)m didUpdateLocations:(NSArray<CLLocation *> *)a {
    CLLocation *l = a.lastObject; if (!l || l.horizontalAccuracy < 0) return; [_m stopUpdatingLocation];
    double lat = round(l.coordinate.latitude * 10) / 10, lon = round(l.coordinate.longitude * 10) / 10;
    [_g cancelGeocode];
    [_g reverseGeocodeLocation:l preferredLocale:[NSLocale localeWithLocaleIdentifier:@"zh_HK"] completionHandler:^(NSArray<CLPlacemark *> *p, NSError *e) {
        NSString *c = p.firstObject.administrativeArea ?: p.firstObject.subAdministrativeArea ?: p.firstObject.locality;
        if (!c.length) return;   // 城市名查不到就先不換，免得名字和氣溫對不上
        c = [c stringByReplacingOccurrencesOfString:@"臺" withString:@"台"];
        if (c.length > 2 && ([c hasSuffix:@"市"] || [c hasSuffix:@"縣"])) c = [c substringToIndex:c.length - 1];
        [[NSUserDefaults standardUserDefaults] setObject:@{ @"lat": @(lat), @"lon": @(lon), @"city": c } forKey:@"place1"];
        [self use:lat lon:lon city:c];
    }];
}
@end
