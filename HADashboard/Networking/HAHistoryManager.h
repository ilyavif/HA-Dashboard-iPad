#import <Foundation/Foundation.h>

/// Shared history data manager, extracted from HAGraphCardCell.
/// Fetches entity history via the HA REST API, parses responses,
/// downsamples to 100 points, and caches results.
@interface HAHistoryManager : NSObject

+ (instancetype)sharedManager;
/// Unambiguous UTC timestamp for REST recorder queries.
+ (NSString *)historyTimestampForDate:(NSDate *)date;

/// Fetch numeric history data points for an entity.
/// Returns array of @{@"value": NSNumber, @"timestamp": NSNumber (epoch)}.
/// Uses cache when available.
- (void)fetchHistoryForEntityId:(NSString *)entityId
                      hoursBack:(NSInteger)hours
                     completion:(void (^)(NSArray *points, NSError *error))completion;

/// Fetch numeric history for explicit date range.
/// maxPoints controls downsample limit (pass 0 for default 100).
- (void)fetchHistoryForEntityId:(NSString *)entityId
                      startDate:(NSDate *)startDate
                        endDate:(NSDate *)endDate
                      maxPoints:(NSUInteger)maxPoints
                     completion:(void (^)(NSArray *points, NSError *error))completion;

/// Fetch state timeline segments for a state-based entity.
/// Returns array of @{@"state": NSString, @"start": NSNumber (epoch), @"end": NSNumber (epoch)}.
- (void)fetchTimelineForEntityId:(NSString *)entityId
                       hoursBack:(NSInteger)hours
                      completion:(void (^)(NSArray *segments, NSError *error))completion;

/// Fetch timeline for explicit date range.
- (void)fetchTimelineForEntityId:(NSString *)entityId
                       startDate:(NSDate *)startDate
                         endDate:(NSDate *)endDate
                      completion:(void (^)(NSArray *segments, NSError *error))completion;

/// Full attribute snapshots for a weather entity from the recorder.
- (void)fetchWeatherAttributeHistoryForEntityId:(NSString *)entityId
                                    minutesBack:(NSInteger)minutes
                                     completion:(void (^)(NSArray *samples, NSError *error))completion;
/// Parse recorder JSON and compare an attribute with the state at/before the target.
+ (NSArray *)parseWeatherAttributeHistoryData:(NSData *)data;
+ (NSString *)trendForWeatherAttribute:(NSString *)attribute
                                  current:(NSNumber *)current
                                     unit:(NSString *)unit
                                  samples:(NSArray *)samples
                                   target:(NSDate *)target
                                threshold:(double)threshold;

/// Clear all cached history data.
- (void)clearCache;

@end
