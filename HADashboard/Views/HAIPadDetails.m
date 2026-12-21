#import "HAIPadDetails.h"
#import "HAEntity.h"
#import "HATheme.h"
#import "HAIconMapper.h"
#import "HAConnectionManager.h"
#import "HAWeatherHelper.h"
#import "HAHistoryManager.h"
#import "HAGraphView.h"
#import "HADateUtils.h"
#import <math.h>

static UIViewController *DetailPresenter(UIView *view) {
    UIResponder *r=view;
    while (r && ![r isKindOfClass:[UIViewController class]]) r=r.nextResponder;
    UIViewController *c=(UIViewController *)r;
    if (!c.view.window || c.presentedViewController) return nil;
    return c;
}
static CGFloat DetailSize(NSDictionary *d, NSString *key, CGFloat def, CGFloat lo, CGFloat hi) {
    NSNumber *n=[d[key] isKindOfClass:[NSNumber class]] ? d[key] : nil;
    return n && isfinite(n.doubleValue) ? MAX(lo,MIN(hi,n.doubleValue)) : def;
}
static UILabel *DetailLabel(NSString *text, CGFloat size, UIColor *color) {
    UILabel *label=[UILabel new]; label.text=text; label.font=[UIFont systemFontOfSize:size weight:UIFontWeightMedium]; label.textColor=color; label.textAlignment=NSTextAlignmentCenter; label.numberOfLines=0; return label;
}
static NSDate *StatDate(id raw) {
    if ([raw isKindOfClass:[NSNumber class]]) {
        double n=[raw doubleValue]; return [NSDate dateWithTimeIntervalSince1970:n>100000000000.0?n/1000:n];
    }
    return [raw isKindOfClass:[NSString class]] ? [HADateUtils dateFromISO8601String:raw] : nil;
}
@interface HAIPadDetails ()
@property(nonatomic,copy) NSString *sheetTitle;
@property(nonatomic,strong) UIView *panel;
@property(nonatomic,strong) UIView *body;
@property(nonatomic,strong) UILabel *notice;
@property(nonatomic,strong) HAGraphView *graph;
@property(nonatomic,copy) NSArray *monthly;
@property(nonatomic,strong) UIColor *barColor;
@property(nonatomic,copy) NSString *unit;
@property(nonatomic,copy) NSDictionary *confirmation;
@property(nonatomic,copy) NSString *message;
@property(nonatomic,copy) NSString *confirmButton;
@property(nonatomic,copy) void (^confirmAction)(void);
@end
@implementation HAIPadDetails
+ (instancetype)openFrom:(UIView *)view title:(NSString *)title {
    UIViewController *c=DetailPresenter(view); if(!c)return nil;
    HAIPadDetails *d=[self new]; d.sheetTitle=title; d.modalPresentationStyle=UIModalPresentationFormSheet; d.preferredContentSize=CGSizeMake(650,470);
    [c presentViewController:d animated:YES completion:nil]; (void)d.view; return d;
}
- (UIButton *)button:(NSString *)title action:(SEL)action {
    UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem]; [b setTitle:title forState:UIControlStateNormal]; b.titleLabel.font=[UIFont systemFontOfSize:20 weight:UIFontWeightSemibold]; b.backgroundColor=[[HATheme primaryTextColor] colorWithAlphaComponent:.09]; b.layer.cornerRadius=9; [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside]; return b;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor=self.confirmation ? [[UIColor blackColor] colorWithAlphaComponent:.60] : [HATheme cellBackgroundColor];
    self.panel=[UIView new]; self.panel.backgroundColor=[HATheme cellBackgroundColor]; self.panel.layer.cornerRadius=14; self.panel.clipsToBounds=YES; [self.view addSubview:self.panel];
    self.body=[UIView new]; [self.panel addSubview:self.body];
    UILabel *title=DetailLabel(self.sheetTitle, self.confirmation ? DetailSize(self.confirmation,@"confirmation_font_size",24,16,36) : 23,[HATheme primaryTextColor]); title.tag=100; [self.panel addSubview:title];
    if(self.confirmation){
        UILabel *message=DetailLabel(self.message,DetailSize(self.confirmation,@"confirmation_font_size",24,16,36)*.8,[HATheme primaryTextColor]); message.tag=103; [self.body addSubview:message];
        UIButton *cancel=[self button:@"Отмена" action:@selector(close)]; cancel.tag=101; [self.panel addSubview:cancel];
        UIButton *ok=[self button:self.confirmButton ?: @"Подтвердить" action:@selector(confirmed)]; ok.tag=102; [self.panel addSubview:ok];
    } else {
        UIButton *done=[self button:@"Готово" action:@selector(close)]; done.tag=101; [self.panel addSubview:done];
        self.notice=DetailLabel(@"Загрузка…",18,[HATheme secondaryTextColor]); [self.body addSubview:self.notice];
    }
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews]; CGRect b=self.view.bounds;
    if(self.confirmation) {
        CGFloat w=MIN(b.size.width-24,DetailSize(self.confirmation,@"confirmation_width",460,300,800)),h=MIN(b.size.height-24,DetailSize(self.confirmation,@"confirmation_height",240,180,480));
        self.panel.frame=CGRectMake((b.size.width-w)/2,(b.size.height-h)/2,w,h);
        [self.panel viewWithTag:100].frame=CGRectMake(12,10,w-24,54);
        self.body.frame=CGRectMake(16,65,w-32,MAX(10,h-135)); [self.body viewWithTag:103].frame=self.body.bounds;
        CGFloat bw=(w-36)/2; [self.panel viewWithTag:101].frame=CGRectMake(12,h-60,bw,48); [self.panel viewWithTag:102].frame=CGRectMake(24+bw,h-60,bw,48);
        return;
    }
    self.panel.frame=b; CGFloat w=b.size.width; [self.panel viewWithTag:100].frame=CGRectMake(12,10,MAX(0,w-118),50); [self.panel viewWithTag:101].frame=CGRectMake(w-98,12,86,44);
    self.body.frame=CGRectMake(12,68,MAX(0,w-24),MAX(0,b.size.height-80)); self.notice.frame=self.body.bounds; self.graph.frame=self.body.bounds;
    if(self.monthly) [self layoutMonthly];
    UIView *forecast=[self.body viewWithTag:104]; if(forecast) forecast.frame=self.body.bounds;
}
- (void)close { [self dismissViewControllerAnimated:YES completion:nil]; }
- (void)confirmed { void (^a)(void)=self.confirmAction; self.confirmAction=nil; [self dismissViewControllerAnimated:YES completion:^{if(a)a();}]; }
+ (void)confirmFrom:(UIView *)view title:(NSString *)title message:(NSString *)message button:(NSString *)button appearance:(NSDictionary *)appearance action:(void (^)(void))action {
    UIViewController *c=DetailPresenter(view); if(!c)return;
    HAIPadDetails *d=[self new]; d.sheetTitle=title; d.message=message; d.confirmButton=button; d.confirmAction=action; d.confirmation=appearance ?: @{}; d.modalPresentationStyle=UIModalPresentationOverFullScreen; [c presentViewController:d animated:YES completion:nil];
}
+ (void)showForecastFrom:(UIView *)view entity:(HAEntity *)entity days:(NSInteger)days timeZone:(NSTimeZone *)zone {
    if(!entity)return; HAIPadDetails *d=[self openFrom:view title:@"Прогноз погоды"]; if(!d)return;
    d.preferredContentSize=CGSizeMake(580,510);
    [HAWeatherHelper fetchForecastForEntity:entity forecastType:@"daily" completion:^(NSArray *forecast,NSError *error){
        dispatch_async(dispatch_get_main_queue(),^{
            NSInteger count=MIN(MAX(1,MIN(7,days)),(NSInteger)forecast.count);
            if(error || count==0){d.notice.text=@"Прогноз недоступен";return;}
            d.notice.hidden=YES; UIStackView *stack=[UIStackView new]; stack.axis=UILayoutConstraintAxisVertical; stack.distribution=UIStackViewDistributionFillEqually; stack.spacing=6; stack.tag=104;
            NSDateFormatter *f=[NSDateFormatter new]; f.locale=[NSLocale localeWithLocaleIdentifier:@"ru_RU"]; f.timeZone=zone ?: [NSTimeZone localTimeZone]; f.dateFormat=@"EEEE, d MMM";
            for(NSInteger i=0;i<count;i++){
                NSDictionary *p=forecast[i]; if(![p isKindOfClass:[NSDictionary class]])continue;
                NSDate *date=StatDate(p[@"datetime"]); NSString *day=date?[f stringFromDate:date]:@"—"; NSNumber *high=[p[@"temperature"] isKindOfClass:[NSNumber class]]?p[@"temperature"]:nil,*low=[p[@"templow"] isKindOfClass:[NSNumber class]]?p[@"templow"]:nil;
                NSString *temp=high?[NSString stringWithFormat:@"%.0f°",high.doubleValue]:@"—"; if(low)temp=[temp stringByAppendingFormat:@" / %.0f°",low.doubleValue];
                UIStackView *row=[UIStackView new]; row.axis=UILayoutConstraintAxisHorizontal; row.distribution=UIStackViewDistributionFillEqually;
                [row addArrangedSubview:DetailLabel(day,17,[HATheme primaryTextColor])];
                NSString *glyph=[HAIconMapper glyphForIconName:[HAWeatherHelper mdiIconNameForCondition:p[@"condition"]]];
                UILabel *icon=DetailLabel(glyph ?: @"—",26,[HATheme primaryTextColor]); if(glyph.length)icon.font=[HAIconMapper mdiFontOfSize:26]; [row addArrangedSubview:icon];
                [row addArrangedSubview:DetailLabel(temp,22,[HATheme primaryTextColor])]; [stack addArrangedSubview:row];
            }
            if(count<days)[stack addArrangedSubview:DetailLabel([NSString stringWithFormat:@"Доступно дней: %ld",(long)count],14,[HATheme secondaryTextColor])];
            [d.body addSubview:stack]; [d.view setNeedsLayout];
        });
    }];
}
+ (void)showHistoryFrom:(UIView *)view title:(NSString *)title series:(NSArray *)series hours:(NSInteger)hours timeZone:(NSTimeZone *)zone {
    HAIPadDetails *d=[self openFrom:view title:title]; if(!d)return;
    hours=MAX(1,MIN(168,hours)); NSDate *end=[NSDate date],*start=[end dateByAddingTimeInterval:-hours*3600];
    NSMutableArray *results=[NSMutableArray array]; dispatch_group_t group=dispatch_group_create();
    for(NSDictionary *spec in series){
        NSString *eid=spec[@"entity"]; if(![eid isKindOfClass:[NSString class]]||!eid.length)continue;
        dispatch_group_enter(group);
        [[HAHistoryManager sharedManager] fetchHistoryForEntityId:eid startDate:start endDate:end maxPoints:1400 completion:^(NSArray *points,NSError *error){
            dispatch_async(dispatch_get_main_queue(),^{
                if(!error && points.count){[results addObject:@{@"points":points,@"color":spec[@"color"] ?: [UIColor orangeColor],@"label":spec[@"title"] ?: eid,@"unit":spec[@"unit"] ?: @""}];}
                dispatch_group_leave(group);
            });
        }];
    }
    dispatch_group_notify(group,dispatch_get_main_queue(),^{
        if(!results.count){d.notice.text=@"Нет данных за выбранный период";return;}
        d.notice.hidden=YES; d.graph=[[HAGraphView alloc] initWithFrame:d.body.bounds]; d.graph.showAxisLabels=YES; d.graph.inspectionEnabled=YES; d.graph.displayTimeZone=zone; d.graph.axisTimeFormat=hours>24?@"dd.MM HH:mm":@"HH:mm"; d.graph.showsAreaFill=NO; d.graph.dataSeries=results; [d.body addSubview:d.graph]; [d.view setNeedsLayout];
    });
}
+ (void)showMonthlyFrom:(UIView *)view title:(NSString *)title entityId:(NSString *)entityId unit:(NSString *)unit color:(UIColor *)color months:(NSInteger)months timeZone:(NSTimeZone *)zone {
    HAIPadDetails *d=[self openFrom:view title:title]; if(!d)return;
    if(!entityId.length){d.notice.text=@"Датчик ещё не настроен";return;}
    months=MAX(1,MIN(12,months)); NSCalendar *cal=[NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian]; cal.timeZone=zone ?: [NSTimeZone localTimeZone];
    NSDate *now=[NSDate date]; NSDateComponents *c=[cal components:NSCalendarUnitYear|NSCalendarUnitMonth fromDate:now]; c.day=1;
    NSDate *monthStart=[cal dateFromComponents:c]; NSDateComponents *delta=[NSDateComponents new]; delta.month=1-months; NSDate *start=[cal dateByAddingComponents:delta toDate:monthStart options:0];
    NSDateFormatter *iso=[NSDateFormatter new]; iso.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; iso.timeZone=[NSTimeZone timeZoneForSecondsFromGMT:0]; iso.dateFormat=@"yyyy-MM-dd'T'HH:mm:ss'Z'";
    NSDictionary *cmd=@{@"type":@"recorder/statistics_during_period",@"start_time":[iso stringFromDate:start],@"end_time":[iso stringFromDate:now],@"statistic_ids":@[entityId],@"period":@"month",@"types":@[@"change"]};
    [[HAConnectionManager sharedManager] sendCommand:cmd completion:^(id result,NSError *error){
        dispatch_async(dispatch_get_main_queue(),^{
            if(error||![result isKindOfClass:[NSDictionary class]]){d.notice.text=@"Статистика недоступна";return;}
            NSArray *stats=[result[entityId] isKindOfClass:[NSArray class]]?result[entityId]:@[];
            NSDateFormatter *fmt=[NSDateFormatter new]; fmt.locale=[NSLocale localeWithLocaleIdentifier:@"ru_RU"]; fmt.timeZone=cal.timeZone; fmt.dateFormat=@"MMM yy";
            HAEntity *e=[[HAConnectionManager sharedManager] entityForId:entityId]; double scale=([unit isEqual:@"kWh"] && [e.unitOfMeasurement caseInsensitiveCompare:@"Wh"]==NSOrderedSame && e.unitOfMeasurement.length)?0.001:1;
            NSMutableArray *data=[NSMutableArray array]; BOOL any=NO;
            for(NSInteger i=0;i<months;i++){
                NSDateComponents *offset=[NSDateComponents new];offset.month=i;NSDate *a=[cal dateByAddingComponents:offset toDate:start options:0];
                NSDateComponents *next=[NSDateComponents new];next.month=1;NSDate *b=[cal dateByAddingComponents:next toDate:a options:0];
                NSNumber *value=nil;
                for(NSDictionary *row in stats){if(![row isKindOfClass:[NSDictionary class]])continue;NSDate *date=StatDate(row[@"start"]);id change=row[@"change"];if(date && [date compare:a]!=NSOrderedAscending && [date compare:b]==NSOrderedAscending && [change isKindOfClass:[NSNumber class]] && isfinite([change doubleValue]) && [change doubleValue]>=0){value=@([change doubleValue]*scale);break;}}
                if(value)any=YES;[data addObject:@{@"name":[fmt stringFromDate:a],@"value":value ?: [NSNull null]}];
            }
            if(!any){d.notice.text=@"Нет долгосрочной статистики";return;}
            d.unit=[unit isEqual:@"kWh"]?@"кВт·ч":unit; d.barColor=color ?: [UIColor orangeColor];d.monthly=data;d.notice.hidden=YES;[d.view setNeedsLayout];
        });
    }];
}
- (void)layoutMonthly {
    for(UIView *v in self.body.subviews)if(v!=self.notice)[v removeFromSuperview];
    CGFloat w=self.body.bounds.size.width,h=self.body.bounds.size.height; if(w<30||h<80)return; double max=1;
    for(NSDictionary *row in self.monthly)if([row[@"value"] isKindOfClass:[NSNumber class]])max=MAX(max,[row[@"value"] doubleValue]);
    UILabel *unit=DetailLabel(self.unit ?: @"",15,[HATheme secondaryTextColor]); unit.frame=CGRectMake(0,0,w,22); [self.body addSubview:unit];
    CGFloat col=w/MAX(1,self.monthly.count),base=h-45,available=MAX(1,base-64);
    for(NSUInteger i=0;i<self.monthly.count;i++){
        NSDictionary *r=self.monthly[i];NSNumber *n=[r[@"value"] isKindOfClass:[NSNumber class]]?r[@"value"]:nil;CGFloat bh=n?MAX(2,available*n.doubleValue/max):0;
        if(n){UIView *bar=[[UIView alloc] initWithFrame:CGRectMake(i*col+col*.15,base-bh,col*.7,bh)];bar.backgroundColor=self.barColor;bar.layer.cornerRadius=4;[self.body addSubview:bar];}
        UILabel *val=DetailLabel(n?[NSString stringWithFormat:@"%.0f",n.doubleValue]:@"—",16,[HATheme primaryTextColor]);val.adjustsFontSizeToFitWidth=YES;val.frame=CGRectMake(i*col,base-bh-25,col,24);[self.body addSubview:val];
        UILabel *name=DetailLabel(r[@"name"],12,[HATheme secondaryTextColor]);name.frame=CGRectMake(i*col,base+3,col,32);[self.body addSubview:name];
    }
}
@end
