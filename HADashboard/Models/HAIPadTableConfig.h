#import <Foundation/Foundation.h>
@class HAEntity;

@interface HAIPadTableConfig : NSObject
+ (NSArray<NSNumber *> *)roomIndices:(NSArray *)selection available:(NSArray *)ids;
+ (NSString *)numberedRooms:(NSArray *)names;
+ (BOOL)supportsType:(NSString *)type;
+ (NSDictionary *)normalizeCard:(NSDictionary *)card;
+ (NSArray<NSString *> *)entityIds:(NSDictionary *)config;
+ (NSNumber *)numberForSpec:(NSDictionary *)spec entities:(NSDictionary<NSString *, HAEntity *> *)entities;
+ (NSString *)textForSpec:(NSDictionary *)spec entities:(NSDictionary<NSString *, HAEntity *> *)entities decimals:(NSInteger)decimals;
+ (NSString *)unitForSpec:(NSDictionary *)spec entities:(NSDictionary<NSString *, HAEntity *> *)entities;
// Returns vendor rectangles only for a valid axis-aligned affine calibration.
+ (NSArray *)vacuumZonesForRects:(NSArray *)rects calibration:(NSArray *)points imageWidth:(double)width imageHeight:(double)height;
+ (NSArray *)vacuumFocusRectForMap:(NSDictionary *)attributes calibration:(NSArray *)points imageWidth:(double)width imageHeight:(double)height;
+ (NSArray<NSDictionary *> *)vacuumMapChoices:(NSDictionary *)config;
+ (BOOL)vacuumUsesExpandedMap:(NSDictionary *)config state:(NSString *)state;
+ (BOOL)progressIsActive:(NSDictionary *)config operation:(HAEntity *)operation;
+ (NSString *)progressStatus:(NSDictionary *)config operation:(HAEntity *)operation phase:(HAEntity *)phase;
+ (NSNumber *)temperatureTargetForEntity:(HAEntity *)entity direction:(NSInteger)direction step:(NSNumber *)configuredStep;
+ (NSNumber *)lastOpeningInSegments:(NSArray *)segments;
@end
