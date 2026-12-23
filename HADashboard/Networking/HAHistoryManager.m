#import "HAHistoryManager.h"
#import "HADateUtils.h"
#import "HALog.h"
#import "HAAuthManager.h"
#import "HADemoDataProvider.h"
#import "NSMutableURLRequest+HAHelpers.h"
#import <math.h>

@interface HAHistoryManager ()
@property (nonatomic, strong) NSCache *cache;
@end

@implementation HAHistoryManager

+ (instancetype)sharedManager {
    static HAHistoryManager *instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        instance = [[HAHistoryManager alloc] init];
    });
    return instance;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _cache = [[NSCache alloc] init];
        _cache.countLimit = 30;
        _cache.totalCostLimit = 2 * 1024 * 1024; // 2MB limit
    }
    return self;
}

#pragma mark - Public API (hoursBack convenience wrappers)

- (void)fetchHistoryForEntityId:(NSString *)entityId
                      hoursBack:(NSInteger)hours
                     completion:(void (^)(NSArray *, NSError *))completion {
    NSDate *endDate = [NSDate date];
    NSDate *startDate = [NSDate dateWithTimeIntervalSinceNow:-hours * 3600];
    [self fetchHistoryForEntityId:entityId
                        startDate:startDate
                          endDate:endDate
                        maxPoints:600
                       completion:completion];
}

- (void)fetchTimelineForEntityId:(NSString *)entityId
                       hoursBack:(NSInteger)hours
                      completion:(void (^)(NSArray *, NSError *))completion {
    NSDate *endDate = [NSDate date];
    NSDate *startDate = [NSDate dateWithTimeIntervalSinceNow:-hours * 3600];
    [self fetchTimelineForEntityId:entityId
                         startDate:startDate
                           endDate:endDate
                        completion:completion];
}

#pragma mark - Public API (absolute date range)

- (void)fetchHistoryForEntityId:(NSString *)entityId
                      startDate:(NSDate *)startDate
                        endDate:(NSDate *)endDate
                      maxPoints:(NSUInteger)maxPoints
                     completion:(void (^)(NSArray *, NSError *))completion {
    if (!entityId || !completion) return;

    // In demo mode, return fake history data
    if ([[HAAuthManager sharedManager] isDemoMode]) {
        NSInteger hours = (NSInteger)([endDate timeIntervalSinceDate:startDate] / 3600.0);
        if (hours < 1) hours = 24;
        NSArray *fakePoints = [[HADemoDataProvider sharedProvider] historyPointsForEntityId:entityId hoursBack:hours];
        ha_dispatchMainCompletion(completion, fakePoints, nil);
        return;
    }

    NSUInteger effectiveMax = (maxPoints == 0) ? 100 : maxPoints;
    long startEpoch = (long)[startDate timeIntervalSince1970];
    long endEpoch = (long)[endDate timeIntervalSince1970];
    NSString *cacheKey = [NSString stringWithFormat:@"%@_%ld_%ld_%lu", entityId, startEpoch, endEpoch,(unsigned long)effectiveMax];

    NSArray *cached = [self.cache objectForKey:cacheKey];
    if (cached) {
        ha_dispatchMainCompletion(completion, cached, nil);
        return;
    }

    NSURLRequest *request = [self requestForEntityId:entityId startDate:startDate endDate:endDate minimal:YES];
    if (!request) {
        ha_dispatchMainCompletion(completion, nil, [self errorWithMessage:@"Not configured"]);
        return;
    }

    NSUInteger capturedMax = effectiveMax;
    NSURLSessionDataTask *task = [[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        if (error || !data) {
            ha_dispatchMainCompletion(completion, nil, error);
            return;
        }

        NSArray *points = [HAHistoryManager parseHistoryData:data maxPoints:capturedMax];
        if (points.count > 0) {
            [self.cache setObject:points forKey:cacheKey];
        }

        ha_dispatchMainCompletion(completion, points, nil);
    }];
    [task resume];
}

- (void)fetchTimelineForEntityId:(NSString *)entityId
                       startDate:(NSDate *)startDate
                         endDate:(NSDate *)endDate
                      completion:(void (^)(NSArray *, NSError *))completion {
    if (!entityId || !completion) return;

    // In demo mode, return fake timeline data
    if ([[HAAuthManager sharedManager] isDemoMode]) {
        NSInteger hours = (NSInteger)([endDate timeIntervalSinceDate:startDate] / 3600.0);
        if (hours < 1) hours = 24;
        NSArray *fakeSegments = [[HADemoDataProvider sharedProvider] timelineSegmentsForEntityId:entityId hoursBack:hours];
        ha_dispatchMainCompletion(completion, fakeSegments, nil);
        return;
    }

    long startEpoch = (long)[startDate timeIntervalSince1970];
    long endEpoch = (long)[endDate timeIntervalSince1970];
    NSString *cacheKey = [NSString stringWithFormat:@"tl_%@_%ld_%ld", entityId, startEpoch, endEpoch];

    NSArray *cached = [self.cache objectForKey:cacheKey];
    if (cached) {
        ha_dispatchMainCompletion(completion, cached, nil);
        return;
    }

    NSURLRequest *request = [self requestForEntityId:entityId startDate:startDate endDate:endDate minimal:NO];
    if (!request) {
        ha_dispatchMainCompletion(completion, nil, [self errorWithMessage:@"Not configured"]);
        return;
    }

    NSURLSessionDataTask *task = [[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        if (error || !data) {
            ha_dispatchMainCompletion(completion, nil, error);
            return;
        }

        NSArray *segments = [HAHistoryManager parseHistoryStateData:data];
        if (segments.count > 0) {
            [self.cache setObject:segments forKey:cacheKey];
        }

        ha_dispatchMainCompletion(completion, segments, nil);
    }];
    [task resume];
}

- (void)fetchWeatherAttributeHistoryForEntityId:(NSString *)entityId
                                    minutesBack:(NSInteger)minutes
                                     completion:(void (^)(NSArray *, NSError *))completion {
    if (!entityId.length || !completion) return;
    if ([[HAAuthManager sharedManager] isDemoMode]) {
        ha_dispatchMainCompletion(completion, @[], nil);
        return;
    }
    NSInteger lookback = MAX(1, MIN(1440, minutes));
    NSDate *now = [NSDate date];
    NSDate *start = [now dateByAddingTimeInterval:-(lookback * 60 + 120)];
    // Full states with attributes, including recorder's initial state.
    NSMutableURLRequest *request = [[self requestForEntityId:entityId startDate:start endDate:now minimal:NO] mutableCopy];
    if (!request) {
        ha_dispatchMainCompletion(completion, nil, [self errorWithMessage:@"Not configured"]);
        return;
    }
    NSURLComponents *parts = [NSURLComponents componentsWithURL:request.URL resolvingAgainstBaseURL:NO];
    NSMutableArray *query = [NSMutableArray array];
    for (NSURLQueryItem *item in parts.queryItems) if (![item.name isEqualToString:@"no_attributes"]) [query addObject:item];
    parts.queryItems = query;
    if (!parts.URL) {
        ha_dispatchMainCompletion(completion, nil, [self errorWithMessage:@"Invalid history URL"]);
        return;
    }
    request.URL = parts.URL;
    request.timeoutInterval = 20;
    NSURLSessionDataTask *task = [[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        if (error || !data || ![response isKindOfClass:[NSHTTPURLResponse class]] || [(NSHTTPURLResponse *)response statusCode] != 200) {
            ha_dispatchMainCompletion(completion, nil, error ?: [self errorWithMessage:@"Weather history unavailable"]);
            return;
        }
        // Do not keep full recorder entries in the cell.
        NSArray *samples = [HAHistoryManager parseWeatherAttributeHistoryData:data];
        ha_dispatchMainCompletion(completion, samples, nil);
    }];
    [task resume];
}

+ (NSArray *)parseWeatherAttributeHistoryData:(NSData *)data {
    if (!data.length) return @[];
    id response = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![response isKindOfClass:[NSArray class]] || ![response count]) return @[];
    id states = [response firstObject];
    if (![states isKindOfClass:[NSArray class]]) return @[];
    NSMutableArray *samples = [NSMutableArray array];
    for (id raw in states) {
        if (![raw isKindOfClass:[NSDictionary class]]) continue;
        NSDictionary *entry = raw;
        NSString *stamp = [entry[@"last_updated"] isKindOfClass:[NSString class]] ? entry[@"last_updated"] : ([entry[@"last_changed"] isKindOfClass:[NSString class]] ? entry[@"last_changed"] : nil);
        NSDate *date = stamp ? [HADateUtils dateFromISO8601String:stamp] : nil;
        if (!date) continue;
        NSString *state = [entry[@"state"] isKindOfClass:[NSString class]] ? entry[@"state"] : nil;
        NSDictionary *attrs = [entry[@"attributes"] isKindOfClass:[NSDictionary class]] && state.length && ![state isEqual:@"unknown"] && ![state isEqual:@"unavailable"] ? entry[@"attributes"] : @{};
        NSMutableDictionary *values = [NSMutableDictionary dictionary];
        for (NSString *key in @[@"humidity", @"wind_speed", @"pressure", @"wind_speed_unit", @"pressure_unit"]) {
            id v = attrs[key];
            if ([v isKindOfClass:[NSNumber class]] || [v isKindOfClass:[NSString class]]) values[key] = v;
        }
        [samples addObject:@{@"timestamp": @([date timeIntervalSince1970]), @"attributes": values}];
    }
    [samples sortUsingComparator:^NSComparisonResult(NSDictionary *a, NSDictionary *b) {
        return [a[@"timestamp"] compare:b[@"timestamp"]];
    }];
    return samples;
}

+ (NSString *)trendForWeatherAttribute:(NSString *)attribute
                                  current:(NSNumber *)current
                                     unit:(NSString *)unit
                                  samples:(NSArray *)samples
                                   target:(NSDate *)target
                                threshold:(double)threshold {
    if (![current isKindOfClass:[NSNumber class]] || !isfinite(current.doubleValue) || !target || !isfinite(threshold) || threshold < 0) return nil;
    // The sample must describe the state at or before the comparison instant.
    // Do not substitute newer data, or cross an unavailable recorder entry.
    NSDictionary *point = nil;
    for (NSDictionary *sample in [samples reverseObjectEnumerator]) {
        if ([sample[@"timestamp"] doubleValue] <= [target timeIntervalSince1970]) { point = sample; break; }
    }
    if (!point) return nil;
    NSDictionary *attrs = point[@"attributes"];
    id previous = attrs[attribute];
    if (![previous isKindOfClass:[NSNumber class]] || !isfinite([previous doubleValue])) return nil;
    NSString *oldUnit = attrs[[attribute stringByAppendingString:@"_unit"]];
    if (unit.length && (![oldUnit isKindOfClass:[NSString class]] || ![oldUnit isEqual:unit])) return nil;
    double delta = current.doubleValue - [previous doubleValue];
    if (delta == 0 || fabs(delta) < threshold) return @"→";
    return delta > 0 ? @"↑" : @"↓";
}

- (void)clearCache {
    [self.cache removeAllObjects];
}

#pragma mark - Request Building

+ (NSString *)historyTimestampForDate:(NSDate *)date {
    NSDateFormatter *fmt = [NSDateFormatter new];
    fmt.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    fmt.timeZone = [NSTimeZone timeZoneForSecondsFromGMT:0];
    fmt.dateFormat = @"yyyy-MM-dd'T'HH:mm:ss'Z'";
    return [fmt stringFromDate:date];
}

- (NSURLRequest *)requestForEntityId:(NSString *)entityId startDate:(NSDate *)startDate endDate:(NSDate *)endDate minimal:(BOOL)minimal {
    NSString *serverURL = [[HAAuthManager sharedManager] serverURL];
    NSString *token = [[HAAuthManager sharedManager] accessToken];
    if (!serverURL || !token) return nil;

    NSString *startStr = [HAHistoryManager historyTimestampForDate:startDate];
    NSString *endStr = [HAHistoryManager historyTimestampForDate:endDate];

    NSString *urlStr;
    if (minimal) {
        urlStr = [NSString stringWithFormat:@"%@/api/history/period/%@?end_time=%@&filter_entity_id=%@&minimal_response&no_attributes",
                  serverURL, startStr, endStr, entityId];
    } else {
        urlStr = [NSString stringWithFormat:@"%@/api/history/period/%@?end_time=%@&filter_entity_id=%@&no_attributes",
                  serverURL, startStr, endStr, entityId];
    }

    NSURL *url = [NSURL URLWithString:urlStr];
    if (!url) return nil;

    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    [request ha_setAuthHeaders:token];
    return request;
}

- (NSError *)errorWithMessage:(NSString *)message {
    return [NSError errorWithDomain:@"HAHistoryManager" code:-1
                           userInfo:@{NSLocalizedDescriptionKey: message}];
}

#pragma mark - Parsing (extracted from HAGraphCardCell)

+ (NSArray *)parseHistoryData:(NSData *)data {
    return [self parseHistoryData:data maxPoints:100];
}

+ (NSArray *)parseHistoryData:(NSData *)data maxPoints:(NSUInteger)maxPoints {
    if (maxPoints == 0) maxPoints = 100;
    if (!data || data.length == 0) return @[];

    NSError *jsonError = nil;
    NSArray *result = nil;
    @try {
        result = [NSJSONSerialization JSONObjectWithData:data options:0 error:&jsonError];
    } @catch (NSException *e) {
        HALogE(@"history", @"JSON parse exception: %@", e.reason);
        return @[];
    }
    if (jsonError || ![result isKindOfClass:[NSArray class]] || result.count == 0) return @[];

    NSArray *states = result.firstObject;
    if (![states isKindOfClass:[NSArray class]]) return @[];

    NSMutableArray *points = [NSMutableArray arrayWithCapacity:states.count];

    BOOL gap=NO;
    for (NSDictionary *entry in states) {
        if (![entry isKindOfClass:[NSDictionary class]]) continue;
        NSString *stateStr = entry[@"state"];
        double value=0;
        if(![stateStr isKindOfClass:[NSString class]]){gap=YES;continue;}
        NSScanner *scanner=[NSScanner scannerWithString:stateStr];
        if(![scanner scanDouble:&value] || !scanner.isAtEnd || !isfinite(value)){gap=YES;continue;}

        id rawTime = entry[@"last_changed"];
        if (![rawTime isKindOfClass:[NSString class]]) rawTime = entry[@"last_updated"];
        NSString *timeStr = [rawTime isKindOfClass:[NSString class]] ? rawTime : nil;
        if (!timeStr) continue;

        NSDate *date = [HADateUtils dateFromISO8601String:timeStr];
        if (!date) continue;

        NSMutableDictionary *point=[@{@"value":@(value),@"timestamp":@([date timeIntervalSince1970])} mutableCopy];
        if(gap)point[@"break_before"]=@YES;
        [points addObject:point];
        gap=NO;
    }

    // Downsample to maxPoints for performance on older devices
    if (points.count > maxPoints) {
        // Preserve actual min/max observations in each window, in time order.
        if(maxPoints<4)return @[points.firstObject,points.lastObject];
        NSMutableIndexSet *indices=[NSMutableIndexSet indexSetWithIndex:0]; [indices addIndex:points.count-1];
        NSUInteger buckets=MAX((NSUInteger)1,(maxPoints-2)/2);
        for(NSUInteger i=0;i<buckets;i++){
            NSUInteger a=1+i*(points.count-2)/buckets,b=1+(i+1)*(points.count-2)/buckets;
            if(a>=b)continue; NSUInteger lo=a,hi=a;
            for(NSUInteger j=a;j<b;j++){
                double v=[points[j][@"value"] doubleValue];
                if(v<[points[lo][@"value"] doubleValue])lo=j;if(v>[points[hi][@"value"] doubleValue])hi=j;
                if([points[j][@"break_before"] boolValue])[indices addIndex:j];
            }
            [indices addIndex:lo];[indices addIndex:hi];
        }
        return [points objectsAtIndexes:indices];
    }

    return [points copy];
}

+ (NSArray *)parseHistoryStateData:(NSData *)data {
    if (!data || data.length == 0) return @[];

    NSError *jsonError = nil;
    NSArray *result = nil;
    @try {
        result = [NSJSONSerialization JSONObjectWithData:data options:0 error:&jsonError];
    } @catch (NSException *e) {
        HALogE(@"history", @"Timeline JSON parse exception: %@", e.reason);
        return @[];
    }
    if (jsonError || ![result isKindOfClass:[NSArray class]] || result.count == 0) return @[];

    NSArray *states = result.firstObject;
    if (![states isKindOfClass:[NSArray class]] || states.count == 0) return @[];

    NSMutableArray *segments = [NSMutableArray array];
    NSString *prevState = nil;
    NSTimeInterval prevTimestamp = 0;

    for (NSDictionary *entry in states) {
        if (![entry isKindOfClass:[NSDictionary class]]) continue;
        NSString *stateStr = entry[@"state"];
        if (!stateStr) continue;

        id rawTime2 = entry[@"last_changed"];
        if (![rawTime2 isKindOfClass:[NSString class]]) rawTime2 = entry[@"last_updated"];
        NSString *timeStr = [rawTime2 isKindOfClass:[NSString class]] ? rawTime2 : nil;
        if (!timeStr) continue;

        NSDate *date = [HADateUtils dateFromISO8601String:timeStr];
        if (!date) continue;

        NSTimeInterval timestamp = [date timeIntervalSince1970];

        if (prevState && prevTimestamp > 0) {
            [segments addObject:@{
                @"state": prevState,
                @"start": @(prevTimestamp),
                @"end": @(timestamp),
            }];
        }

        prevState = stateStr;
        prevTimestamp = timestamp;
    }

    if (prevState && prevTimestamp > 0) {
        [segments addObject:@{
            @"state": prevState,
            @"start": @(prevTimestamp),
            @"end": @([[NSDate date] timeIntervalSince1970]),
        }];
    }

    return [segments copy];
}

@end
