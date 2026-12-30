#import <UIKit/UIKit.h>
@class HAEntity;

@interface HAIPadDetails : UIViewController
+ (void)showForecastFrom:(UIView *)view entity:(HAEntity *)entity days:(NSInteger)days timeZone:(NSTimeZone *)zone;
+ (void)showHistoryFrom:(UIView *)view title:(NSString *)title series:(NSArray *)series hours:(NSInteger)hours timeZone:(NSTimeZone *)zone;
+ (void)showMonthlyFrom:(UIView *)view title:(NSString *)title entityId:(NSString *)entityId unit:(NSString *)unit color:(UIColor *)color tariff:(NSNumber *)tariff costColor:(UIColor *)costColor months:(NSInteger)months timeZone:(NSTimeZone *)zone;
+ (void)showHistoryFrom:(UIView *)view title:(NSString *)title series:(NSArray *)series hours:(NSInteger)hours timeZone:(NSTimeZone *)zone appearance:(NSDictionary *)appearance;
+ (void)showMonthlyFrom:(UIView *)view title:(NSString *)title entityId:(NSString *)entityId unit:(NSString *)unit color:(UIColor *)color tariff:(NSNumber *)tariff costColor:(UIColor *)costColor months:(NSInteger)months timeZone:(NSTimeZone *)zone appearance:(NSDictionary *)appearance;
+ (void)confirmFrom:(UIView *)view title:(NSString *)title message:(NSString *)message button:(NSString *)button appearance:(NSDictionary *)appearance action:(void (^)(void))action;
+ (void)chooseMultipleFrom:(UIView *)view title:(NSString *)title choices:(NSArray<NSString *> *)choices ordered:(NSArray<NSNumber *> *)selected appearance:(NSDictionary *)appearance action:(void (^)(NSArray<NSNumber *> *))action;
+ (void)chooseFrom:(UIView *)view title:(NSString *)title choices:(NSArray<NSString *> *)choices action:(void (^)(NSString *))action;
+ (void)chooseFrom:(UIView *)view title:(NSString *)title choices:(NSArray<NSString *> *)choices icons:(NSArray *)icons selected:(NSUInteger)selected appearance:(NSDictionary *)appearance action:(void (^)(NSString *))action;
@end
