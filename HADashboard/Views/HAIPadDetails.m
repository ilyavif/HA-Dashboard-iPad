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
static UIColor *DetailBackground(void) { return [HATheme colorFromStringOrNil:@"$card"] ?: [UIColor colorWithRed:.13 green:.16 blue:.20 alpha:1]; }
static UIColor *DetailForeground(void) { return [HATheme colorFromStringOrNil:@"$text"] ?: [UIColor colorWithWhite:.96 alpha:1]; }
static UIColor *DetailMuted(void) { return [HATheme colorFromStringOrNil:@"$secondary"] ?: [UIColor colorWithRed:.74 green:.79 blue:.86 alpha:1]; }
static UIColor *DetailGreen(void) { return [HATheme colorFromStringOrNil:@"$success"] ?: [UIColor colorWithRed:.53 green:.94 blue:.67 alpha:1]; }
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
@property(nonatomic,copy) NSArray<NSString *> *choices;
@property(nonatomic,copy) NSDictionary *choiceAppearance;
@property(nonatomic,copy) void (^choiceAction)(NSString *);
@property(nonatomic,strong) NSMutableOrderedSet<NSNumber *> *multipleSelection;
@property(nonatomic,copy) void (^multipleAction)(NSArray<NSNumber *> *);
@property(nonatomic,assign) BOOL closing;
@property(nonatomic,strong) NSNumber *tariff;
@property(nonatomic,strong) UIColor *costColor;
@property(nonatomic,assign) BOOL firstMonthPartial;
@property(nonatomic,copy) NSDictionary *chartAppearance;
@end
@implementation HAIPadDetails
+ (instancetype)openFrom:(UIView *)view title:(NSString *)title {
    UIViewController *c=DetailPresenter(view); if(!c)return nil;
    HAIPadDetails *d=[self new]; d.sheetTitle=title; d.modalPresentationStyle=UIModalPresentationOverFullScreen; d.preferredContentSize=CGSizeMake(650,470);
    [c presentViewController:d animated:YES completion:nil]; (void)d.view; return d;
}
- (UIButton *)button:(NSString *)title action:(SEL)action {
    UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem]; [b setTitle:title forState:UIControlStateNormal]; b.titleLabel.font=[UIFont systemFontOfSize:20 weight:UIFontWeightSemibold]; b.backgroundColor=[HATheme colorFromStringOrNil:@"$control"] ?: [UIColor colorWithRed:.23 green:.28 blue:.35 alpha:1]; [b setTitleColor:DetailForeground() forState:UIControlStateNormal]; b.layer.cornerRadius=[HATheme ipadSize:@"button_radius" fallback:9 min:0 max:30]; [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside]; return b;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor=[UIColor clearColor];
    self.view.accessibilityViewIsModal=YES;
    UIButton *backdrop=[UIButton buttonWithType:UIButtonTypeCustom]; backdrop.frame=self.view.bounds;
    backdrop.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    backdrop.backgroundColor=[[UIColor blackColor] colorWithAlphaComponent:[HATheme ipadSize:@"dim_opacity" fallback:.60 min:.2 max:.85]];
    backdrop.accessibilityLabel=@"Закрыть окно";
    [backdrop addTarget:self action:@selector(close) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:backdrop];
    self.panel=[UIView new]; self.panel.backgroundColor=DetailBackground(); self.panel.opaque=YES;
    self.panel.layer.cornerRadius=[HATheme ipadSize:@"dialog_radius" fallback:14 min:0 max:32]; self.panel.clipsToBounds=YES; [self.view addSubview:self.panel];
    self.body=[UIView new]; [self.panel addSubview:self.body];
    UILabel *title=DetailLabel(self.sheetTitle, self.confirmation ? DetailSize(self.confirmation,@"confirmation_font_size",24,16,36) : 23,DetailForeground()); title.tag=100; [self.panel addSubview:title];
    if(self.confirmation){
        UILabel *message=DetailLabel(self.message,DetailSize(self.confirmation,@"confirmation_font_size",24,16,36)*.8,DetailForeground()); if([self.message hasPrefix:@"1. "])message.textAlignment=NSTextAlignmentLeft;message.tag=103; UIScrollView *messageScroll=[UIScrollView new];messageScroll.tag=106;messageScroll.alwaysBounceVertical=NO;[messageScroll addSubview:message];[self.body addSubview:messageScroll];
        UIButton *cancel=[self button:@"Отмена" action:@selector(close)]; cancel.tag=101; [self.panel addSubview:cancel];
        UIButton *ok=[self button:self.confirmButton ?: @"Подтвердить" action:@selector(confirmed)]; [ok setTitleColor:[HATheme colorFromStringOrNil:@"$on_accent"] ?: UIColor.whiteColor forState:UIControlStateNormal];ok.backgroundColor=[HATheme colorFromStringOrNil:@"$accent"] ?: [UIColor colorWithRed:.10 green:.38 blue:.68 alpha:1]; ok.tag=102; [self.panel addSubview:ok];
    } else {
        UIButton *done=[self button:@"Готово" action:@selector(close)]; done.tag=101; [self.panel addSubview:done];
        self.notice=DetailLabel(@"Загрузка…",18,DetailMuted()); [self.body addSubview:self.notice];
    }
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews]; CGRect b=self.view.bounds;
    if(self.confirmation) {
        CGFloat w=MIN(b.size.width-24,DetailSize(self.confirmation,@"confirmation_width",520,300,800)),h=MIN(b.size.height-24,DetailSize(self.confirmation,@"confirmation_height",270,180,480));
        self.panel.frame=CGRectMake((b.size.width-w)/2,(b.size.height-h)/2,w,h);
        [self.panel viewWithTag:100].frame=CGRectMake(12,10,w-24,54);
        self.body.frame=CGRectMake(16,65,w-32,MAX(10,h-135)); UIScrollView *messageScroll=(UIScrollView *)[self.body viewWithTag:106];messageScroll.frame=self.body.bounds; UILabel *msg=(UILabel *)[messageScroll viewWithTag:103]; CGFloat messageH=MAX(self.body.bounds.size.height,[msg sizeThatFits:CGSizeMake(self.body.bounds.size.width,CGFLOAT_MAX)].height+12);msg.frame=CGRectMake(0,0,self.body.bounds.size.width,messageH);messageScroll.contentSize=msg.frame.size;
        CGFloat bw=(w-36)/2; [self.panel viewWithTag:101].frame=CGRectMake(12,h-60,bw,48); [self.panel viewWithTag:102].frame=CGRectMake(24+bw,h-60,bw,48);
        return;
    }
    CGSize preferred=self.preferredContentSize;
    CGFloat w=MAX(0,MIN(b.size.width-32,preferred.width>0?preferred.width:650));
    CGFloat h=MAX(0,MIN(b.size.height-32,preferred.height>0?preferred.height:470));
    if(self.chartAppearance){
        w=MAX(0,MIN(b.size.width-24,b.size.width*DetailSize(self.chartAppearance,@"detail_width_percent",92,50,97)/100));
        h=MAX(0,MIN(b.size.height-24,b.size.height*DetailSize(self.chartAppearance,@"detail_height_percent",85,50,97)/100));
    }
    self.panel.frame=CGRectMake((b.size.width-w)/2,(b.size.height-h)/2,w,h); [self.panel viewWithTag:100].frame=CGRectMake(12,10,MAX(0,w-118),50); [self.panel viewWithTag:101].frame=CGRectMake(w-98,12,86,44);
    self.body.frame=CGRectMake(12,68,MAX(0,w-24),MAX(0,h-80)); self.notice.frame=self.body.bounds; self.graph.frame=self.body.bounds;
    if(self.monthly) [self layoutMonthly];
    UIView *forecast=[self.body viewWithTag:104]; if(forecast) forecast.frame=self.body.bounds;
    UIScrollView *choices=(UIScrollView *)[self.body viewWithTag:105]; if(choices){
        choices.frame=self.body.bounds;
        CGFloat rh=DetailSize(self.choiceAppearance,@"choice_row_height",46,42,90),gap=DetailSize(self.choiceAppearance,@"choice_gap",6,2,16);
        CGFloat y=0; for(UIView *button in choices.subviews) if([button isKindOfClass:[UIButton class]]){button.frame=CGRectMake(4,y,MAX(0,choices.bounds.size.width-8),rh);y+=rh+gap;}
        choices.contentSize=CGSizeMake(choices.bounds.size.width,y);
    }
}
- (void)close {
    if(self.closing)return; self.closing=YES; self.confirmAction=nil; self.choiceAction=nil; self.multipleAction=nil;
    [self dismissViewControllerAnimated:YES completion:nil];
}
- (void)confirmed {
    if(self.closing)return; self.closing=YES;
    void (^a)(void)=self.confirmAction; self.confirmAction=nil;
    [self dismissViewControllerAnimated:YES completion:^{if(a)a();}];
}
- (void)choose:(UIButton *)sender {
    if(self.closing || sender.tag<0 || (NSUInteger)sender.tag>=self.choices.count)return;
    self.closing=YES; NSString *choice=self.choices[sender.tag];
    void (^action)(NSString *)=self.choiceAction; self.choiceAction=nil;
    [self dismissViewControllerAnimated:YES completion:^{if(action)action(choice);}];
}
- (void)refreshRoomRows {
    UIScrollView *list=(UIScrollView *)[self.body viewWithTag:105];
    NSDictionary *a=self.choiceAppearance;
    NSMutableOrderedSet *order=[self.multipleSelection mutableCopy];
    for(NSUInteger i=0;i<self.choices.count;i++)[order addObject:@(i)];
    NSMutableDictionary *buttons=[NSMutableDictionary dictionary];
    for(UIView *v in list.subviews)if([v isKindOfClass:UIButton.class])buttons[@(v.tag)]=v;
    for(NSNumber *n in order){
        UIButton *row=buttons[n]; if(!row)continue;
        NSUInteger pos=[self.multipleSelection indexOfObject:n];
        BOOL chosen=pos!=NSNotFound;
        row.contentHorizontalAlignment=UIControlContentHorizontalAlignmentLeft;
        row.contentEdgeInsets=UIEdgeInsetsMake(0,55,0,10);
        row.titleLabel.font=[UIFont systemFontOfSize:DetailSize(a,@"choice_font_size",19,12,30) weight:UIFontWeightMedium];
        row.titleLabel.adjustsFontSizeToFitWidth=YES;
        row.titleLabel.minimumScaleFactor=.6;
        row.backgroundColor=chosen?([HATheme colorFromStringOrNil:a[@"choice_selected_color"]] ?: [HATheme accentColor]):[HATheme controlBackgroundColor];
        UIColor *fg=chosen?([HATheme colorFromStringOrNil:a[@"choice_selected_text_color"]] ?: UIColor.whiteColor):DetailForeground();
        [row setTitleColor:fg forState:UIControlStateNormal];
        UILabel *badge=(UILabel *)[row viewWithTag:9001];
        badge.text=chosen?[NSString stringWithFormat:@"%lu",(unsigned long)pos+1]:@"";
        badge.textColor=[HATheme colorFromStringOrNil:a[@"number_color"]] ?: fg;
        row.accessibilityValue=badge.text;
        row.accessibilityTraits=UIAccessibilityTraitButton|(chosen?UIAccessibilityTraitSelected:0);
        [list bringSubviewToFront:row];
    }
    [self.view setNeedsLayout];
}
- (void)toggleMultiple:(UIButton *)sender {
    if(sender.tag<0 || (NSUInteger)sender.tag>=self.choices.count)return;
    NSNumber *n=@(sender.tag);
    if([self.multipleSelection containsObject:n])[self.multipleSelection removeObject:n];
    else [self.multipleSelection addObject:n];
    [self refreshRoomRows];
}
- (void)finishMultiple {
    if(self.closing)return; self.closing=YES;
    NSArray *indices=self.multipleSelection.array; void (^action)(NSArray<NSNumber *> *)=self.multipleAction;self.multipleAction=nil;
    [self dismissViewControllerAnimated:YES completion:^{if(action)action(indices);}];
}
+ (void)chooseMultipleFrom:(UIView *)view title:(NSString *)title choices:(NSArray<NSString *> *)choices ordered:(NSArray<NSNumber *> *)selected appearance:(NSDictionary *)appearance action:(void (^)(NSArray<NSNumber *> *))action {
    HAIPadDetails *d=[self openFrom:view title:title];if(!d)return;
    d.choices=[choices copy];d.choiceAppearance=appearance;d.multipleSelection=[NSMutableOrderedSet orderedSetWithArray:selected];d.multipleAction=action;d.notice.hidden=YES;
    d.preferredContentSize=CGSizeMake(DetailSize(appearance,@"width",540,320,820),MIN(640,MAX(240,100+(DetailSize(appearance,@"choice_row_height",46,42,90)+DetailSize(appearance,@"choice_gap",6,2,16))*choices.count)));
    UIButton *done=(UIButton *)[d.panel viewWithTag:101];
    [done removeTarget:d action:@selector(close) forControlEvents:UIControlEventTouchUpInside];
    [done addTarget:d action:@selector(finishMultiple) forControlEvents:UIControlEventTouchUpInside];
    UIScrollView *list=[UIScrollView new];list.tag=105;
    for(NSUInteger i=0;i<choices.count;i++){
        UIButton *b=[d button:choices[i] action:@selector(toggleMultiple:)];b.tag=(NSInteger)i;[list addSubview:b];
        UILabel *badge=DetailLabel(@"",DetailSize(appearance,@"number_font_size",22,13,32),DetailForeground());
        badge.frame=CGRectMake(4,0,46,DetailSize(appearance,@"choice_row_height",46,42,90));
        badge.tag=9001;badge.userInteractionEnabled=NO;[b addSubview:badge];
    }
    [d.body addSubview:list];[d refreshRoomRows];
}
+ (void)chooseFrom:(UIView *)view title:(NSString *)title choices:(NSArray<NSString *> *)choices action:(void (^)(NSString *))action {
    HAIPadDetails *d=[self openFrom:view title:title]; if(!d)return;
    d.choices=[choices copy]; d.choiceAction=action; d.notice.hidden=YES;
    d.preferredContentSize=CGSizeMake(460,MIN(510,MAX(220,100+52*choices.count)));
    UIScrollView *list=[UIScrollView new]; list.tag=105;
    for(NSUInteger i=0;i<choices.count;i++){UIButton *b=[d button:choices[i] action:@selector(choose:)];b.tag=(NSInteger)i;[list addSubview:b];}
    [d.body addSubview:list]; [d.view setNeedsLayout];
}
+ (void)chooseFrom:(UIView *)view title:(NSString *)title choices:(NSArray<NSString *> *)choices icons:(NSArray *)icons selected:(NSUInteger)selected appearance:(NSDictionary *)appearance action:(void (^)(NSString *))action {
    HAIPadDetails *d=[self openFrom:view title:title];if(!d)return;
    d.choices=[choices copy];d.choiceAction=action;d.choiceAppearance=appearance;d.notice.hidden=YES;
    CGFloat rh=DetailSize(appearance,@"choice_row_height",58,42,90),gap=DetailSize(appearance,@"choice_gap",6,2,16);
    d.preferredContentSize=CGSizeMake(DetailSize(appearance,@"choice_width",500,280,800),MIN(650,MAX(240,90+(rh+gap)*choices.count)));
    UIScrollView *list=[UIScrollView new];list.tag=105;
    UIColor *normal=[HATheme colorFromStringOrNil:appearance[@"choice_text_color"]] ?: DetailForeground();
    UIColor *accent=[HATheme colorFromStringOrNil:appearance[@"choice_selected_text_color"]] ?: [UIColor colorWithRed:.55 green:.84 blue:1 alpha:1];
    for(NSUInteger i=0;i<choices.count;i++){
        UIButton *b=[d button:i==selected?[choices[i] stringByAppendingString:@"   ✓"]:choices[i] action:@selector(choose:)];b.tag=(NSInteger)i;
        [b setTitleColor:i==selected?accent:normal forState:UIControlStateNormal];
        b.titleLabel.font=[UIFont systemFontOfSize:DetailSize(appearance,@"choice_font_size",20,12,32) weight:UIFontWeightSemibold];
        if(i==selected){b.backgroundColor=[HATheme colorFromStringOrNil:appearance[@"choice_selected_color"]] ?: [UIColor colorWithRed:.13 green:.32 blue:.49 alpha:1];b.accessibilityTraits|=UIAccessibilityTraitSelected;}
        else if([appearance[@"choice_color"] isKindOfClass:[NSString class]])b.backgroundColor=[HATheme colorFromStringOrNil:appearance[@"choice_color"]] ?: b.backgroundColor;
        if(i<icons.count && [icons[i] isKindOfClass:[UIImage class]]){[b setImage:icons[i] forState:UIControlStateNormal];b.titleEdgeInsets=UIEdgeInsetsMake(0,14,0,0);b.contentEdgeInsets=UIEdgeInsetsMake(0,18,0,18);}
        b.contentHorizontalAlignment=UIControlContentHorizontalAlignmentLeft;[list addSubview:b];
    }
    [d.body addSubview:list];[d.view setNeedsLayout];
}
+ (void)confirmFrom:(UIView *)view title:(NSString *)title message:(NSString *)message button:(NSString *)button appearance:(NSDictionary *)appearance action:(void (^)(void))action {
    UIViewController *c=DetailPresenter(view); if(!c)return;
    HAIPadDetails *d=[self new]; d.sheetTitle=title; d.message=message; d.confirmButton=button; d.confirmAction=action; d.confirmation=appearance ?: @{}; d.modalPresentationStyle=UIModalPresentationOverFullScreen; [c presentViewController:d animated:YES completion:nil];
}
+ (void)showForecastFrom:(UIView *)view entity:(HAEntity *)entity days:(NSInteger)days timeZone:(NSTimeZone *)zone {
    if(!entity)return; HAIPadDetails *d=[self openFrom:view title:@"Прогноз погоды"]; if(!d)return;
    d.preferredContentSize=CGSizeMake(580,510); [d.view setNeedsLayout];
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
                [row addArrangedSubview:DetailLabel(day,17,DetailForeground())];
                NSString *glyph=[HAIconMapper glyphForIconName:[HAWeatherHelper mdiIconNameForCondition:p[@"condition"]]];
                UILabel *icon=DetailLabel(glyph ?: @"—",26,DetailForeground()); if(glyph.length)icon.font=[HAIconMapper mdiFontOfSize:26]; [row addArrangedSubview:icon];
                [row addArrangedSubview:DetailLabel(temp,22,DetailForeground())]; [stack addArrangedSubview:row];
            }
            if(count<days)[stack addArrangedSubview:DetailLabel([NSString stringWithFormat:@"Доступно дней: %ld",(long)count],14,DetailMuted())];
            [d.body addSubview:stack]; [d.view setNeedsLayout];
        });
    }];
}
+ (void)showHistoryFrom:(UIView *)view title:(NSString *)title series:(NSArray *)series hours:(NSInteger)hours timeZone:(NSTimeZone *)zone {
    [self showHistoryFrom:view title:title series:series hours:hours timeZone:zone appearance:@{}];
}
+ (void)showHistoryFrom:(UIView *)view title:(NSString *)title series:(NSArray *)series hours:(NSInteger)hours timeZone:(NSTimeZone *)zone appearance:(NSDictionary *)appearance {
    HAIPadDetails *d=[self openFrom:view title:title]; if(!d)return;
    d.chartAppearance=appearance ?: @{}; [d.view setNeedsLayout];
    hours=MAX(1,MIN(168,hours)); NSDate *end=[NSDate date],*start=[end dateByAddingTimeInterval:-hours*3600];
    NSMutableArray *results=[NSMutableArray array]; dispatch_group_t group=dispatch_group_create();
    for(NSDictionary *spec in series){
        NSString *eid=spec[@"entity"]; if(![eid isKindOfClass:[NSString class]]||!eid.length)continue;
        NSUInteger index=results.count;[results addObject:[NSNull null]];
        dispatch_group_enter(group);
        [[HAHistoryManager sharedManager] fetchHistoryForEntityId:eid startDate:start endDate:end maxPoints:(NSUInteger)DetailSize(appearance,@"max_points",1800,100,3000) completion:^(NSArray *points,NSError *error){
            dispatch_async(dispatch_get_main_queue(),^{
                if(!error && points.count){results[index]=@{@"points":points,@"color":spec[@"color"] ?: [UIColor orangeColor],@"label":spec[@"title"] ?: eid,@"unit":spec[@"unit"] ?: @""};}
                dispatch_group_leave(group);
            });
        }];
    }
    dispatch_group_notify(group,dispatch_get_main_queue(),^{
        [results removeObject:[NSNull null]];
        if(d.closing)return;
        if(!results.count){d.notice.text=@"Нет данных за выбранный период";return;}
        d.notice.hidden=YES; d.graph=[[HAGraphView alloc] initWithFrame:d.body.bounds]; d.graph.showAxisLabels=YES; d.graph.axisTextColor=DetailMuted(); d.graph.inspectionEnabled=YES; d.graph.displayTimeZone=zone; d.graph.axisTimeFormat=hours>24?@"dd.MM HH:mm":@"HH:mm"; d.graph.showsAreaFill=NO;
        d.graph.plotRightInset=DetailSize(appearance,@"plot_right_inset",28,0,90);
        d.graph.axisFontSize=DetailSize(appearance,@"axis_font_size",15,9,22);
        d.graph.graphLineWidth=DetailSize(appearance,@"line_width",1.3,.5,4);
        d.graph.legendFontSize=DetailSize(appearance,@"legend_font_size",15,10,22);
        NSNumber *decimals=[appearance[@"axis_decimals"] isKindOfClass:[NSNumber class]]?appearance[@"axis_decimals"]:nil;
        d.graph.displayDecimals=decimals;
        d.graph.requestedStartTime=start.timeIntervalSince1970;
        d.graph.requestedEndTime=end.timeIntervalSince1970;
        d.graph.dataSeries=results; [d.body addSubview:d.graph]; [d.view setNeedsLayout];
    });
}
+ (void)showMonthlyFrom:(UIView *)view title:(NSString *)title entityId:(NSString *)entityId unit:(NSString *)unit color:(UIColor *)color tariff:(NSNumber *)tariff costColor:(UIColor *)costColor months:(NSInteger)months timeZone:(NSTimeZone *)zone {
    [self showMonthlyFrom:view title:title entityId:entityId unit:unit color:color tariff:tariff costColor:costColor months:months timeZone:zone appearance:@{}];
}
+ (void)showMonthlyFrom:(UIView *)view title:(NSString *)title entityId:(NSString *)entityId unit:(NSString *)unit color:(UIColor *)color tariff:(NSNumber *)tariff costColor:(UIColor *)costColor months:(NSInteger)months timeZone:(NSTimeZone *)zone appearance:(NSDictionary *)appearance {
    HAIPadDetails *d=[self openFrom:view title:title]; if(!d)return;
    d.chartAppearance=appearance ?: @{}; [d.view setNeedsLayout];
    if(!entityId.length){d.notice.text=@"Датчик ещё не настроен";return;}
    months=MAX(1,MIN(12,months)); NSCalendar *cal=[NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian]; cal.timeZone=zone ?: [NSTimeZone localTimeZone];
    NSDate *now=[NSDate date]; NSDateComponents *c=[cal components:NSCalendarUnitYear|NSCalendarUnitMonth fromDate:now]; c.day=1;
    NSDate *monthStart=[cal dateFromComponents:c]; NSDateComponents *delta=[NSDateComponents new]; delta.month=1-months; NSDate *start=[cal dateByAddingComponents:delta toDate:monthStart options:0];
    NSDateFormatter *iso=[NSDateFormatter new]; iso.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; iso.timeZone=[NSTimeZone timeZoneForSecondsFromGMT:0]; iso.dateFormat=@"yyyy-MM-dd'T'HH:mm:ss'Z'";
    // Ask HA to convert its stored statistics, not the current entity's live unit.
    // The returned values are never rescaled based on the magnitude of an outlier.
    NSMutableDictionary *cmd=[@{@"type":@"recorder/statistics_during_period",@"start_time":[iso stringFromDate:start],@"end_time":[iso stringFromDate:now],@"statistic_ids":@[entityId],@"period":@"month",@"types":@[@"change"]} mutableCopy];
    if([unit isEqual:@"kWh"])cmd[@"units"]=@{@"energy":@"kWh"};
    if([unit isEqual:@"m³"])cmd[@"units"]=@{@"volume":@"m³"};
    d.tariff=([tariff isKindOfClass:[NSNumber class]] && isfinite(tariff.doubleValue) && tariff.doubleValue>=0)?tariff:nil;
    d.costColor=costColor ?: DetailGreen();
    [[HAConnectionManager sharedManager] sendCommand:cmd completion:^(id result,NSError *error){
        dispatch_async(dispatch_get_main_queue(),^{
            if(error||![result isKindOfClass:[NSDictionary class]]){d.notice.text=@"Статистика недоступна";return;}
            NSArray *stats=[result[entityId] isKindOfClass:[NSArray class]]?result[entityId]:@[];
            NSDateFormatter *fmt=[NSDateFormatter new]; fmt.locale=[NSLocale localeWithLocaleIdentifier:@"ru_RU"]; fmt.timeZone=cal.timeZone; fmt.dateFormat=months>8?@"LLL":@"MMM yy";
            // HA returned the requested target unit. No second Wh conversion.
            NSMutableArray *data=[NSMutableArray array]; BOOL any=NO;
            for(NSInteger i=0;i<months;i++){
                NSDateComponents *offset=[NSDateComponents new];offset.month=i;NSDate *a=[cal dateByAddingComponents:offset toDate:start options:0];
                NSDateComponents *next=[NSDateComponents new];next.month=1;NSDate *b=[cal dateByAddingComponents:next toDate:a options:0];
                NSNumber *value=nil;
                for(NSDictionary *row in stats){if(![row isKindOfClass:[NSDictionary class]])continue;NSDate *date=StatDate(row[@"start"]);id change=row[@"change"];if(date && [date compare:a]!=NSOrderedAscending && [date compare:b]==NSOrderedAscending && [change isKindOfClass:[NSNumber class]] && isfinite([change doubleValue]) && [change doubleValue]>=0){value=change;break;}}
                if(value && !any && i>0) d.firstMonthPartial=YES;
                if(value)any=YES;
                [data addObject:@{@"name":months>8?[NSString stringWithFormat:@"%@ %02ld",[fmt stringFromDate:a],(long)([cal component:NSCalendarUnitYear fromDate:a]%100)]:[fmt stringFromDate:a],@"value":value ?: [NSNull null],@"current":@(i==months-1)}];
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
    NSString *hint=self.tariff ? @"Расход · стоимость по текущему тарифу" : @"Расход";
    UILabel *unit=DetailLabel([NSString stringWithFormat:@"%@, %@",hint,self.unit ?: @""],15,DetailMuted()); unit.frame=CGRectMake(0,0,w,25); [self.body addSubview:unit];
    NSNumberFormatter *number=[NSNumberFormatter new]; number.locale=[NSLocale localeWithLocaleIdentifier:@"ru_RU"]; number.numberStyle=NSNumberFormatterDecimalStyle; number.maximumFractionDigits=0;
    CGFloat col=w/MAX(1,self.monthly.count),base=h-96,available=MAX(1,base-60);
    UIView *baseline=[[UIView alloc] initWithFrame:CGRectMake(0,base,w,1)]; baseline.backgroundColor=[DetailMuted() colorWithAlphaComponent:.25]; [self.body addSubview:baseline];
    for(NSUInteger i=0;i<self.monthly.count;i++){
        NSDictionary *r=self.monthly[i]; NSNumber *n=[r[@"value"] isKindOfClass:[NSNumber class]]?r[@"value"]:nil;
        BOOL current=[r[@"current"] boolValue]; CGFloat bh=n && n.doubleValue>0?MAX(2,available*n.doubleValue/max):0;
        if(current){UIView *bg=[[UIView alloc] initWithFrame:CGRectMake(i*col+2,29,MAX(0,col-4),MAX(0,h-57))]; bg.backgroundColor=[self.barColor colorWithAlphaComponent:.09];bg.layer.cornerRadius=8;[self.body insertSubview:bg atIndex:0];}
        if(bh>0){UIView *bar=[[UIView alloc] initWithFrame:CGRectMake(i*col+col*.15,base-bh,col*.7,bh)];bar.backgroundColor=current?[self.barColor colorWithAlphaComponent:.70]:self.barColor;bar.layer.cornerRadius=4;if(current){bar.layer.borderWidth=1.5;bar.layer.borderColor=self.barColor.CGColor;}[self.body addSubview:bar];}
        UILabel *val=DetailLabel(n?[number stringFromNumber:n]:@"—",DetailSize(self.chartAppearance,@"monthly_value_font_size",MAX(14,MIN(23,col*.23)),10,30),DetailForeground()); val.adjustsFontSizeToFitWidth=YES; val.minimumScaleFactor=.6; val.numberOfLines=1; val.frame=CGRectMake(i*col+1,base-bh-28,MAX(0,col-2),26);[self.body addSubview:val];
        NSString *cost=(n && self.tariff && isfinite(n.doubleValue*self.tariff.doubleValue))?[NSString stringWithFormat:@"%@ ₽",[number stringFromNumber:@(n.doubleValue*self.tariff.doubleValue)]]:@"—";
        if(self.tariff){UILabel *money=DetailLabel(cost,DetailSize(self.chartAppearance,@"monthly_cost_font_size",MAX(12,MIN(18,col*.19)),9,26),self.costColor ?: DetailGreen());money.numberOfLines=1;money.adjustsFontSizeToFitWidth=YES;money.minimumScaleFactor=.6;money.frame=CGRectMake(i*col+1,base+5,MAX(0,col-2),25);[self.body addSubview:money];}
        UILabel *name=DetailLabel(current?[r[@"name"] stringByAppendingString:@" *"]:r[@"name"],DetailSize(self.chartAppearance,@"monthly_month_font_size",MAX(12,MIN(16,col*.17)),9,24),current?self.barColor:DetailMuted()); name.numberOfLines=1;name.adjustsFontSizeToFitWidth=YES;name.frame=CGRectMake(i*col+1,base+34,MAX(0,col-2),24);[self.body addSubview:name];
    }
    NSString *footer=self.firstMonthPartial?@"* Текущий месяц · — нет данных. Первый доступный месяц проверьте на стартовые показания.":@"* Текущий месяц (не завершён) · — нет данных";
    UILabel *foot=DetailLabel(footer,13,DetailMuted()); foot.frame=CGRectMake(0,h-28,w,28);[self.body addSubview:foot];
}
@end
