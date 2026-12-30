// Native, YAML-driven panel blocks. Included by HAIPadTableCell.m.
#import "HAConnectionManager.h"
#import "HAHistoryManager.h"
#import "HAGraphView.h"
#import "HAIPadDetails.h"
#import <math.h>

static NSString *PString(id v) { return [v isKindOfClass:[NSString class]] ? v : nil; }
static NSDictionary *PDict(id v) { return [v isKindOfClass:[NSDictionary class]] ? v : @{}; }
static NSArray *PArray(id v) { return [v isKindOfClass:[NSArray class]] ? v : @[]; }
static NSNumber *PNumber(id v) {
    if ([v isKindOfClass:[NSNumber class]]) return isfinite([v doubleValue]) ? v : nil;
    if (![v isKindOfClass:[NSString class]]) return nil;
    NSScanner *s = [NSScanner scannerWithString:v]; double n = 0;
    return [s scanDouble:&n] && s.isAtEnd && isfinite(n) ? @(n) : nil;
}
static CGFloat PSize(NSDictionary *d, NSString *k, CGFloat def, CGFloat lo, CGFloat hi) {
    NSNumber *n = PNumber(d[k]); return n ? MAX(lo, MIN(hi, n.doubleValue)) : def;
}
static UIColor *PColor(NSDictionary *d, NSString *k, UIColor *fallback) { return Color(PString(d[k]), fallback); }
static UIColor *PGreen(void) { return [HATheme colorFromStringOrNil:@"$success"] ?: Color(@"#86EFAC", [UIColor greenColor]); }
static UIColor *PAmber(void) { return [HATheme colorFromStringOrNil:@"$warning"] ?: Color(@"#FBBF24", [UIColor orangeColor]); }
static NSString *PFormat(NSNumber *n, NSInteger decimals, NSString *unit) {
    if (!n) return @"—";
    NSNumberFormatter *f = [[NSNumberFormatter alloc] init];
    f.locale = [NSLocale localeWithLocaleIdentifier:@"ru_RU"];
    f.numberStyle = NSNumberFormatterDecimalStyle;
    f.minimumFractionDigits = f.maximumFractionDigits = MAX(0, MIN(3, decimals));
    f.usesGroupingSeparator = NO;
    return [NSString stringWithFormat:@"%@%@", [f stringFromNumber:n] ?: @"—", unit.length ? [@" " stringByAppendingString:unit] : @""];
}
static HAEntity *PLive(NSString *eid) {
    if (!eid.length) return nil;
    HAConnectionManager *m = [HAConnectionManager sharedManager];
    if (!m.isConnected || m.showingCachedData) return nil;
    HAEntity *e = [m entityForId:eid];
    return e.isAvailable ? e : nil;
}
static void PService(NSString *eid, NSString *service, NSDictionary *data) {
    HAEntity *e = PLive(eid);
    if (!e || !service.length) return;
    [[HAConnectionManager sharedManager] callService:service inDomain:e.domain withData:data entityId:eid];
}
static UIViewController *PController(UIView *v) {
    UIResponder *r = v;
    while (r && ![r isKindOfClass:[UIViewController class]]) r = r.nextResponder;
    UIViewController *c = (UIViewController *)r;
    while (c.presentedViewController) c = c.presentedViewController;
    return c;
}
static UILabel *PLabel(UIView *v, NSString *text, CGRect r, CGFloat size, UIColor *color, NSTextAlignment alignment) {
    UILabel *l = [[UILabel alloc] initWithFrame:r];
    l.text = text; l.textColor = color; l.font = [UIFont systemFontOfSize:size weight:UIFontWeightSemibold];
    l.textAlignment = alignment; l.adjustsFontSizeToFitWidth = YES; l.minimumScaleFactor = .55;
    l.lineBreakMode = NSLineBreakByTruncatingTail; [v addSubview:l]; return l;
}
static UILabel *PIcon(UIView *v, NSString *name, CGRect r, UIColor *c, CGFloat size) {
    NSString *glyph = [HAIconMapper glyphForIconName:name ?: @"mdi:help"];
    UILabel *l = PLabel(v, glyph ?: @"•", r, size, c, NSTextAlignmentCenter);
    if (glyph.length) l.font = [HAIconMapper mdiFontOfSize:size];
    return l;
}
@interface HAPanelButton : UIButton
@property(nonatomic, copy) void (^handler)(void);
@end
@implementation HAPanelButton
- (void)pressed { if (self.handler) self.handler(); }
@end
static HAPanelButton *PButton(UIView *v, NSString *title, CGRect r, UIColor *c, BOOL enabled, void (^handler)(void)) {
    HAPanelButton *b = [[HAPanelButton alloc] initWithFrame:r];
    b.frame = r; [b setTitle:title forState:UIControlStateNormal]; [b setTitleColor:c forState:UIControlStateNormal]; [b setTitleColor:[c colorWithAlphaComponent:.4] forState:UIControlStateDisabled]; b.tintColor = c;
    b.titleLabel.font = [UIFont systemFontOfSize:18 weight:UIFontWeightSemibold];
    b.titleLabel.adjustsFontSizeToFitWidth = YES;
    b.backgroundColor = [HATheme colorFromStringOrNil:@"$control"] ?: [[UIColor whiteColor] colorWithAlphaComponent:.08];
    b.layer.cornerRadius = [HATheme ipadSize:@"button_radius" fallback:8 min:0 max:32];
    b.enabled = enabled; b.handler = handler;
    [b addTarget:b action:@selector(pressed) forControlEvents:UIControlEventTouchUpInside];
    [v addSubview:b]; return b;
}
@interface HAPanelSwitch : UISwitch
@property(nonatomic, copy) void (^handler)(BOOL);
@end
@implementation HAPanelSwitch
- (void)changed { if (self.handler) self.handler(self.on); }
@end
static HAPanelSwitch *PSwitch(UIView *v, CGRect r, BOOL on, BOOL enabled, void (^handler)(BOOL)) {
    HAPanelSwitch *s = [[HAPanelSwitch alloc] initWithFrame:CGRectZero];
    s.transform = CGAffineTransformMakeScale(.78, .78); s.center = CGPointMake(CGRectGetMidX(r), CGRectGetMidY(r));
    if([HATheme ipadPalette]){
        s.onTintColor=[HATheme switchTintColor];s.tintColor=[HATheme colorFromStringOrNil:@"$switch_off"];
        s.layer.cornerRadius=15.5;s.backgroundColor=s.tintColor;
    }
    s.on = on; s.enabled = enabled; s.handler = handler;
    [s addTarget:s action:@selector(changed) forControlEvents:UIControlEventValueChanged]; [v addSubview:s]; return s;
}
static UIFontWeight PWeight(NSDictionary *d, NSString *key, UIFontWeight fallback) {
    NSString *w=PString(d[key]);if([w isEqual:@"regular"])return UIFontWeightRegular;if([w isEqual:@"medium"])return UIFontWeightMedium;if([w isEqual:@"semibold"])return UIFontWeightSemibold;if([w isEqual:@"bold"])return UIFontWeightBold;return fallback;
}
static UILabel *PStyledLabel(UIView *v, NSString *text, CGRect r, CGFloat size, UIColor *color, NSTextAlignment align, NSDictionary *d, NSString *weightKey) {
    UILabel *label=PLabel(v,text,r,size,color,align);label.font=[UIFont systemFontOfSize:size weight:PWeight(d,weightKey,UIFontWeightSemibold)];return label;
}
static BOOL PFlag(NSDictionary *d, NSString *key, BOOL fallback) {
    NSNumber *n=PNumber(d[key]); return n ? n.boolValue : fallback;
}
static void PScaleSwitch(HAPanelSwitch *control, CGFloat scale) {
    control.transform=CGAffineTransformMakeScale(scale,scale);
}
static BOOL PSwitchDomain(HAEntity *e) {
    return [@[@"switch", @"input_boolean", @"light", @"fan"] containsObject:e.domain ?: @""];
}
static NSString *PState(HAEntity *e, NSDictionary *d) {
    if (!e.isAvailable) return @"—";
    NSString *state = e.state ?: @"";
    return PString(PDict(d[@"state_labels"])[state]) ?: PString(PDict(d[@"state_labels"])[state.lowercaseString]) ?: state;
}
static NSDate *PDate(NSString *s, NSTimeZone *tz) {
    if (!s.length) return nil;
    NSDateFormatter *f = [[NSDateFormatter alloc] init]; f.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; f.timeZone = tz;
    // HA timestamps may have fractional seconds and offset, or a local input_datetime value.
    for (NSString *fmt in @[@"yyyy-MM-dd'T'HH:mm:ss.SSSSSSXXXXX", @"yyyy-MM-dd'T'HH:mm:ss.SSSXXXXX", @"yyyy-MM-dd'T'HH:mm:ssXXXXX", @"yyyy-MM-dd HH:mm:ss", @"yyyy-MM-dd'T'HH:mm:ss"]) {
        f.dateFormat = fmt; NSDate *d = [f dateFromString:s]; if (d) return d;
    }
    return nil;
}
static NSString *PGateService(HAEntity *e) {
    if ([e.domain isEqual:@"button"] || [e.domain isEqual:@"input_button"]) return @"press";
    if ([e.domain isEqual:@"cover"]) return @"open_cover";
    if ([e.domain isEqual:@"script"]) return @"turn_on";
    if ([e.domain isEqual:@"switch"] && [e.state isEqual:@"off"]) return @"turn_on";
    return nil;
}

// The sheet uses the same service/feature model as the existing light cell.
// Sliders commit once when released, never on a dashboard refresh.
@interface HAPanelSlider : UISlider
@property(nonatomic, copy) void (^handler)(float);
@property(nonatomic, weak) UILabel *valueLabel;
@property(nonatomic, copy) NSString *suffix;
@end
@implementation HAPanelSlider
- (void)preview { self.valueLabel.text = [NSString stringWithFormat:@"%ld%@", (long)round(self.value), self.suffix ?: @""]; }
- (void)commit { if (self.handler) self.handler(self.value); }
@end
@interface HALightPanelSheet : UIViewController
@property(nonatomic, copy) NSDictionary *spec;
@property(nonatomic, copy) NSString *entityId;
@property(nonatomic, strong) UIScrollView *scroll;
@property(nonatomic, strong) UIView *sheetPanel;
@property(nonatomic, strong) UILabel *status;
@property(nonatomic, strong) HAPanelSwitch *power;
@property(nonatomic, strong) HAPanelSlider *brightness;
@property(nonatomic, strong) HAPanelSlider *temperature;
@property(nonatomic, strong) HAPanelButton *effects;
@property(nonatomic, assign) CGSize lastSize;
@property(nonatomic,strong) NSNumber *pendingBrightness;
@property(nonatomic,strong) NSDate *brightnessSent;
@property(nonatomic,strong) NSMutableArray *temperatureButtons;
@end
@implementation HALightPanelSheet
- (void)viewDidLoad {
    [super viewDidLoad]; self.view.backgroundColor=[UIColor clearColor]; self.view.accessibilityViewIsModal=YES;
    HAPanelButton *backdrop=PButton(self.view,@"",self.view.bounds,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),YES,^{ });
    __weak typeof(self) weakSelf=self; backdrop.handler=^{[weakSelf dismissViewControllerAnimated:YES completion:nil];};
    backdrop.backgroundColor=[[UIColor blackColor] colorWithAlphaComponent:[HATheme ipadSize:@"dim_opacity" fallback:.60 min:.2 max:.85]];backdrop.layer.cornerRadius=0;
    backdrop.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;backdrop.accessibilityLabel=@"Закрыть окно";
    self.sheetPanel=[UIView new]; self.sheetPanel.backgroundColor=[HATheme colorFromStringOrNil:@"$card"] ?: Color(@"#202630",[UIColor blackColor]); self.sheetPanel.opaque=YES; self.sheetPanel.layer.cornerRadius=[HATheme ipadSize:@"dialog_radius" fallback:14 min:0 max:32]; self.sheetPanel.clipsToBounds=YES;
    [self.view addSubview:self.sheetPanel];
    self.scroll=[[UIScrollView alloc] initWithFrame:self.sheetPanel.bounds]; self.scroll.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    [self.sheetPanel addSubview:self.scroll];
    for (NSString *name in @[HAConnectionManagerEntityDidUpdateNotification, HAConnectionManagerDidConnectNotification, HAConnectionManagerDidDisconnectNotification, HAConnectionManagerDidReceiveAllStatesNotification])
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(stateChanged:) name:name object:nil];
}
- (void)dealloc { [[NSNotificationCenter defaultCenter] removeObserver:self]; }
- (HAPanelSlider *)slider:(NSString *)title y:(CGFloat)y width:(CGFloat)w min:(float)min max:(float)max suffix:(NSString *)suffix handler:(void (^)(float))handler {
    PLabel(self.scroll,title,CGRectMake(20,y,w-110,26),17,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),NSTextAlignmentLeft);
    UILabel *value = PLabel(self.scroll,@"—",CGRectMake(w-100,y,80,26),18,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),NSTextAlignmentRight);
    HAPanelSlider *slider = [[HAPanelSlider alloc] initWithFrame:CGRectMake(20,y+28,w-40,40)];
    slider.minimumValue = min; slider.maximumValue = max; slider.minimumTrackTintColor = PAmber();
    slider.handler = handler; slider.valueLabel = value; slider.suffix = suffix;
    [slider addTarget:slider action:@selector(preview) forControlEvents:UIControlEventValueChanged];
    [slider addTarget:slider action:@selector(commit) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
    [self.scroll addSubview:slider]; return slider;
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews]; CGRect bounds=self.view.bounds;
    CGFloat sw=MAX(0,MIN(bounds.size.width-32,PSize(self.spec,@"detail_width",460,300,800)));
    CGFloat sh=MAX(0,MIN(bounds.size.height-32,PSize(self.spec,@"detail_height",440,240,600)));
    self.sheetPanel.frame=CGRectMake((bounds.size.width-sw)/2,(bounds.size.height-sh)/2,sw,sh);
    self.scroll.frame=self.sheetPanel.bounds; CGSize size = self.scroll.bounds.size;
    if (size.width < 100 || CGSizeEqualToSize(size,self.lastSize)) return;
    self.lastSize = size;
    for (UIView *v in self.scroll.subviews) [v removeFromSuperview];
    self.brightness = nil; self.temperature = nil; self.effects = nil; self.temperatureButtons=[NSMutableArray array];
    CGFloat w = size.width, y = 12; NSString *eid = self.entityId;
    HAEntity *e = [[HAConnectionManager sharedManager] entityForId:eid];
    __weak typeof(self) weakSelf = self;
    PLabel(self.scroll,PString(self.spec[@"title"]) ?: @"Свет",CGRectMake(20,y,w-120,40),24,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),NSTextAlignmentLeft);
    PButton(self.scroll,@"Готово",CGRectMake(w-98,y,78,40),([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),YES,^{ [weakSelf dismissViewControllerAnimated:YES completion:nil]; });
    y += 54;
    BOOL mainSwitch=PFlag(self.spec,@"main_switch",PString(self.spec[@"nightlight_entity"]).length>0);
    BOOL detailPower=PFlag(self.spec,@"show_power_in_detail",!mainSwitch);
    self.status = PLabel(self.scroll,@"",CGRectMake(20,y,w-(detailPower?100:40),38),18,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),NSTextAlignmentLeft);
    self.power=nil;
    if(detailPower){
        HAPanelSwitch *power=PSwitch(self.scroll,CGRectMake(w-80,y,60,38),e.isOn,[PLive(eid).domain isEqual:@"light"],^(BOOL on){
            HAEntity *live=PLive(eid); if (![live.domain isEqual:@"light"] || live.isOn==on) return;
            if(PFlag(weakSelf.spec,@"main_light_confirm",NO)){
                [weakSelf refresh];
                [HAIPadDetails confirmFrom:weakSelf.scroll title:PString(weakSelf.spec[@"title"]) ?: @"Свет" message:on?@"Включить?":@"Выключить?" button:on?@"Включить":@"Выключить" appearance:PDict(weakSelf.spec[@"confirmation_appearance"]) action:^{if([PLive(eid).domain isEqual:@"light"] && PLive(eid).isOn!=on)PService(eid,on?@"turn_on":@"turn_off",nil);}];
            }else PService(eid,on?@"turn_on":@"turn_off",nil);
        });
        PScaleSwitch(power,PSize(self.spec,@"main_switch_scale",.78,.65,1.2)); self.power=power;
    }
    y += 50;
    NSArray *modes = PArray(e.attributes[@"supported_color_modes"]);
    BOOL supportsBrightness = PNumber(e.attributes[@"brightness"]) != nil;
    for (NSString *mode in modes) if ([@[@"brightness",@"color_temp",@"hs",@"xy",@"rgb",@"rgbw",@"rgbww",@"white"] containsObject:mode]) supportsBrightness = YES;
    if (supportsBrightness && ![PNumber(self.spec[@"hide_brightness"]) boolValue]) {
        self.brightness = [self slider:PString(self.spec[@"brightness_label"]) ?: @"Яркость" y:y width:w min:1 max:100 suffix:@"%" handler:^(float value){ if ([PLive(eid).domain isEqual:@"light"]) {
            HALightPanelSheet *s=weakSelf; s.pendingBrightness=@((NSInteger)round(value)); s.brightnessSent=[NSDate date];
            PService(eid,@"turn_on",@{@"brightness_pct":s.pendingBrightness});
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(4*NSEC_PER_SEC)),dispatch_get_main_queue(),^{[weakSelf refresh];});
        } }];
        y += 76;
    }
    NSNumber *lo = [e minColorTempKelvin], *hi = [e maxColorTempKelvin];
    if ([e supportsColorTemp] && lo && hi && lo.floatValue > 0 && hi.floatValue > lo.floatValue && ![PNumber(self.spec[@"hide_temperature"]) boolValue]) {
        PLabel(self.scroll,@"Цветовая температура",CGRectMake(20,y,w-40,25),18,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),NSTextAlignmentLeft);
        NSArray *raw=PArray(self.spec[@"temperature_presets"]); if(raw.count!=4)raw=@[@"min",@4000,@5200,@"max"];
        NSArray *colors=@[@"#FFAD53",@"#FFD4A5",@"#F8F0DE",@"#DFEDFC"]; CGFloat cw=(w-40)/4;
        for(NSUInteger i=0;i<4;i++){
            id val=raw[i]; NSNumber *num=PNumber(val); BOOL min=[val isEqual:@"min"],max=[val isEqual:@"max"];
            NSNumber *kelvin=min?lo:(max?hi:num); CGFloat x=20+i*cw;
            NSString *label=min?@"МИН":(max?@"МАКС":[NSString stringWithFormat:@"%@ K",kelvin ?: @0]);
            BOOL valid=kelvin && kelvin.doubleValue>=lo.doubleValue && kelvin.doubleValue<=hi.doubleValue;
            HAPanelButton *b=PButton(self.scroll,@"",CGRectMake(x+(cw-42)/2,y+30,42,42),([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),valid,^{
                HAEntity *live=PLive(eid); if([live.domain isEqual:@"light"] && [live supportsColorTemp] && kelvin.doubleValue>=[live minColorTempKelvin].doubleValue && kelvin.doubleValue<=[live maxColorTempKelvin].doubleValue)PService(eid,@"turn_on",@{@"color_temp_kelvin":kelvin});
            });
            b.backgroundColor=Color(colors[i],([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor));b.layer.cornerRadius=21;b.accessibilityLabel=label;b.tag=kelvin.integerValue;[self.temperatureButtons addObject:b];
            PLabel(self.scroll,label,CGRectMake(x,y+76,cw,22),13,([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),NSTextAlignmentCenter);
        }
        y+=108;
    }
    if (e.effectList.count && ![PNumber(self.spec[@"hide_effects"]) boolValue]) {
        self.effects = PButton(self.scroll,@"Режимы",CGRectMake(20,y,w-40,44),([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),YES,^{ [weakSelf selectEffect]; }); y += 54;
    }
    NSArray *presets = PArray(self.spec[@"presets"]); NSUInteger n=0;
    for (id raw in presets) {
        if (++n > 10) break; NSDictionary *p = PDict(raw); NSString *name = PString(p[@"name"]);
        if (!name.length) continue;
        PButton(self.scroll,name,CGRectMake(20,y,w-40,42),([HATheme colorFromStringOrNil:@"$text"] ?: UIColor.whiteColor),YES,^{ [weakSelf applyPreset:p]; }); y += 48;
    }
    self.scroll.contentSize = CGSizeMake(w,y+12); [self refresh];
}
- (void)stateChanged:(NSNotification *)n {
    HAEntity *e = n.userInfo[@"entity"];
    if (e && ![e.entityId isEqual:self.entityId]) return;
    dispatch_async(dispatch_get_main_queue(), ^{ [self refresh]; });
}
- (void)refresh {
    HAEntity *e = PLive(self.entityId); BOOL ok = [e.domain isEqual:@"light"];
    self.status.text = ok ? (e.isOn ? @"Включено" : @"Выключено") : @"Нет связи";
    [self.power setOn:e.isOn animated:NO]; self.power.enabled = ok;
    self.brightness.enabled = ok; self.temperature.enabled = ok; self.effects.enabled = ok;
    if(self.pendingBrightness && (!ok || fabs(e.brightnessPercent-self.pendingBrightness.doubleValue)<=2 || -self.brightnessSent.timeIntervalSinceNow>=4)){self.pendingBrightness=nil;self.brightnessSent=nil;}
    if (self.brightness && !self.brightness.tracking) { self.brightness.value = self.pendingBrightness?self.pendingBrightness.floatValue:e.brightnessPercent; [self.brightness preview]; }
    NSNumber *kt=[e colorTempKelvin]; for(HAPanelButton *b in self.temperatureButtons){b.enabled=ok && b.tag>=[e minColorTempKelvin].integerValue && b.tag<=[e maxColorTempKelvin].integerValue;b.layer.borderWidth=kt && fabs(kt.doubleValue-b.tag)<=70?3:0;b.layer.borderColor=Color(@"#5AC1FF",[UIColor blueColor]).CGColor;}
    [self.effects setTitle:[NSString stringWithFormat:@"Режим: %@", e.effect ?: @"Выбрать"] forState:UIControlStateNormal];
}
- (void)selectEffect {
    HAEntity *e = PLive(self.entityId); if (![e.domain isEqual:@"light"]) return;
    NSString *eid = self.entityId; NSMutableArray *effects=[NSMutableArray array];
    for(NSString *effect in e.effectList)if([effect isKindOfClass:[NSString class]])[effects addObject:effect];
    [HAIPadDetails chooseFrom:self.scroll title:@"Режим работы" choices:effects action:^(NSString *effect){
        HAEntity *live=PLive(eid); if([live.domain isEqual:@"light"] && [live.effectList containsObject:effect])PService(eid,@"turn_on",@{@"effect":effect});
    }];
}
- (void)applyPreset:(NSDictionary *)p {
    HAEntity *e = PLive(self.entityId); if (![e.domain isEqual:@"light"]) return;
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    NSNumber *b = PNumber(p[@"brightness_pct"]), *k = PNumber(p[@"color_temp_kelvin"]);
    if (b && self.brightness && b.doubleValue >= 1 && b.doubleValue <= 100) d[@"brightness_pct"] = b;
    if (k && [e supportsColorTemp] && k.doubleValue >= [e minColorTempKelvin].doubleValue && k.doubleValue <= [e maxColorTempKelvin].doubleValue) d[@"color_temp_kelvin"] = k;
    NSString *effect = PString(p[@"effect"]); if (effect && [e.effectList containsObject:effect]) d[@"effect"] = effect;
    if (d.count) PService(self.entityId,@"turn_on",d);
}
@end

@interface HAIPadPanelView : UIView
@property(nonatomic, copy) NSDictionary *config;
@property(nonatomic, copy) NSDictionary *entities;
@property(nonatomic, strong) NSMutableDictionary *history;
@property(nonatomic, strong) NSMutableDictionary *requested;
@property(nonatomic, strong) NSMutableDictionary *openings;
@property(nonatomic, strong) NSMutableDictionary *doorStates;
@property(nonatomic, strong) NSMutableDictionary *pendingTargets;
@property(nonatomic, assign) BOOL dirty;
@property(nonatomic, assign) BOOL retryScheduled;
@property(nonatomic, assign) CGSize oldSize;
+ (CGFloat)height:(NSDictionary *)config;
- (void)update:(NSDictionary *)config entities:(NSDictionary *)entities;
@end
@implementation HAIPadPanelView
+ (CGFloat)height:(NSDictionary *)config {
    NSDictionary *a=PDict(config[@"appearance"]); CGFloat h=2*PSize(a,@"padding",8,0,24), gap=PSize(a,@"gap",6,0,22); NSArray *rows=PArray(config[@"layout"]);
    for (NSDictionary *row in rows) h += [row[@"height"] doubleValue];
    return MAX(44,h+MAX(0,(NSInteger)rows.count-1)*gap);
}
- (instancetype)initWithFrame:(CGRect)r {
    if ((self=[super initWithFrame:r])) { _history=[NSMutableDictionary dictionary]; _requested=[NSMutableDictionary dictionary]; _openings=[NSMutableDictionary dictionary]; _doorStates=[NSMutableDictionary dictionary]; _pendingTargets=[NSMutableDictionary dictionary]; _dirty=YES; }
    return self;
}
- (void)update:(NSDictionary *)config entities:(NSDictionary *)entities {
    if (![self.config isEqual:config]) { [self.history removeAllObjects]; [self.requested removeAllObjects]; [self.openings removeAllObjects]; [self.doorStates removeAllObjects]; [self.pendingTargets removeAllObjects]; }
    self.config=config; self.entities=entities; self.dirty=YES; [self setNeedsLayout];
}
- (HAEntity *)entity:(id)eid { NSString *s=PString(eid); return s.length ? self.entities[s] : nil; }
- (NSTimeZone *)zone:(NSDictionary *)d { return [NSTimeZone timeZoneWithName:PString(d[@"time_zone"]) ?: PString(PDict(self.config[@"appearance"])[@"time_zone"]) ?: @"Europe/Moscow"] ?: [NSTimeZone localTimeZone]; }
- (BOOL)hasTracking:(UIView *)view {
    if ([view isKindOfClass:[UIControl class]] && [(UIControl *)view isTracking]) return YES;
    for (UIView *child in view.subviews) if ([self hasTracking:child]) return YES;
    return NO;
}
- (void)layoutSubviews {
    [super layoutSubviews]; CGSize size=self.bounds.size;
    if ([self hasTracking:self]) {
        if (!self.retryScheduled) {
            self.retryScheduled=YES; __weak typeof(self) weakSelf=self;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(.15*NSEC_PER_SEC)),dispatch_get_main_queue(),^{ weakSelf.retryScheduled=NO; [weakSelf setNeedsLayout]; });
        }
        return;
    }
    if (!self.dirty && CGSizeEqualToSize(size,self.oldSize)) return;
    self.oldSize=size; self.dirty=NO;
    for (UIView *v in self.subviews) [v removeFromSuperview];
    NSDictionary *a=PDict(self.config[@"appearance"]);
    CGFloat pad=PSize(a,@"padding",8,0,24), gap=PSize(a,@"gap",6,0,22), y=pad, width=size.width-2*pad;
    if (width<40) return;
    for (NSDictionary *row in PArray(self.config[@"layout"])) {
        CGFloat h=[row[@"height"] doubleValue]; NSArray *items=PArray(row[@"items"]); CGFloat total=0;
        for (NSDictionary *item in items) total += PSize(item,@"weight",1,.25,8);
        CGFloat rowWidth=width*PSize(row,@"width_percent",100,35,100)/100;
        CGFloat usable=rowWidth-MAX(0,(NSInteger)items.count-1)*gap, x=pad;
        if (usable<=0 || total<=0) continue;
        for (NSDictionary *item in items) {
            CGFloat w=usable*PSize(item,@"weight",1,.25,8)/total;
            UIView *v=[[UIView alloc] initWithFrame:CGRectMake(x,y,w,h)]; v.clipsToBounds=YES; v.layer.cornerRadius=PSize(item,@"corner_radius",[HATheme ipadSize:@"card_radius" fallback:8 min:0 max:36],0,36);
            v.backgroundColor=[PColor(item,@"background_color", [UIColor clearColor]) colorWithAlphaComponent:PSize(item,@"opacity",PString(item[@"background_color"])?1:0,0,1)]; [self addSubview:v]; [self render:item in:v]; x+=w+gap;
        }
        y+=h+gap;
    }
}
- (void)render:(NSDictionary *)d in:(UIView *)v {
    NSString *kind=PString(d[@"kind"]), *eid=PString(d[@"entity"]), *title=PString(d[@"title"]) ?: @"";
    HAEntity *e=[self entity:eid]; CGFloat w=v.bounds.size.width,h=v.bounds.size.height;
    UIColor *fg=PColor(d,@"text_color",[HATheme primaryTextColor]), *muted=PColor(d,@"secondary_color",[HATheme secondaryTextColor]);
    CGFloat fs=PSize(d,@"font_size",15,10,30), vs=PSize(d,@"value_font_size",24,12,48);
    __weak typeof(self) weakSelf=self; __weak UIView *weakV=v;
    if ([kind isEqual:@"header"]) {
        NSString *logo=PString(d[@"logo"]) ?: title; CGFloat lw=MIN(w*.46, PSize(d,@"logo_width",145,60,240));
        UILabel *l=PLabel(v,logo,CGRectMake(3,3,lw,h-6),PSize(d,@"logo_font_size",24,12,42),PColor(d,@"logo_color",[UIColor whiteColor]),NSTextAlignmentCenter);
        l.backgroundColor=PColor(d,@"logo_background",Color(@"#075BAA",fg)); l.layer.cornerRadius=4; l.clipsToBounds=YES;
        HAEntity *ind=[self entity:d[@"indicator_entity"]]; UIView *dot=[[UIView alloc] initWithFrame:CGRectMake(lw+12,(h-12)/2,12,12)]; dot.layer.cornerRadius=6;
        dot.backgroundColor=ind.isAvailable && ind.isOn ? PColor(d,@"indicator_on_color",PGreen()) : PColor(d,@"indicator_off_color",[UIColor grayColor]); [v addSubview:dot];
        dot.isAccessibilityElement=YES; dot.accessibilityLabel=ind.isAvailable?(ind.isOn?@"Горелка включена":@"Горелка выключена"):@"Горелка недоступна";
        UIColor *stateColor=PColor(PDict(d[@"state_colors"]),e.state ?: @"",muted);
        if (e.state.length) stateColor=PColor(PDict(d[@"state_colors"]),e.state.lowercaseString,stateColor);
        PLabel(v,PState(e,d),CGRectMake(lw+29,0,MAX(0,w-lw-33),h),fs,stateColor,NSTextAlignmentRight);
    } else if ([kind isEqual:@"thermostat"]) {
        NSString *unit=PString(d[@"unit"]) ?: @"°C"; HAEntity *actualEntity=[self entity:d[@"actual_entity"]]; NSNumber *actual=(actualEntity.isAvailable?PNumber(actualEntity.state):nil) ?: (e.isAvailable ? PNumber(e.attributes[@"current_temperature"]) : nil);
        NSDictionary *history=PDict(d[@"temperature_history"]); NSArray *specs=PArray(history[@"series"]);
        BOOL hasHistory=specs.count>0 && PFlag(history,@"show_summary",YES);
        CGFloat left=hasHistory?w*PSize(history,@"left_fraction",.5,.4,.65):w;
        NSNumber *target=e.isAvailable ? PNumber(e.attributes[@"temperature"]) : nil; CGFloat by=MAX(47,h-PSize(d,@"button_height",48,32,90)), bh=MAX(0,h-by-2), bw=MIN(w*.29,PSize(d,@"button_width",58,32,100));
        PIcon(v,PString(d[@"icon"]) ?: @"mdi:thermometer",CGRectMake(3,3,28,30),PColor(d,@"icon_color",PAmber()),PSize(d,@"icon_size",23,12,42));
        PLabel(v,title,CGRectMake(34,2,MAX(0,left-37),24),fs,fg,NSTextAlignmentLeft);
        PLabel(v,[NSString stringWithFormat:@"%@ %@",PString(d[@"actual_label"]) ?: @"Факт",PFormat(actual,(NSInteger)PSize(d,@"decimals",1,0,3),unit)],CGRectMake(34,25,MAX(0,left-37),22),fs,muted,NSTextAlignmentLeft);
        if(hasHistory){
            UIView *divider=[[UIView alloc] initWithFrame:CGRectMake(left,5,1,MAX(0,by-10))];divider.backgroundColor=[fg colorWithAlphaComponent:.20];[v addSubview:divider];
            NSMutableArray *details=[NSMutableArray array]; NSUInteger count=MIN((NSUInteger)4,specs.count);
            CGFloat rw=MAX(0,w-left),rh=MAX(0,(by-6)/MAX((NSUInteger)1,count));
            NSString *historyUnit=PString(history[@"unit"]) ?: unit;
            for(NSUInteger i=0;i<count;i++){
                NSDictionary *spec=PDict(specs[i]); NSString *sid=PString(spec[@"entity"]); HAEntity *sensor=[self entity:sid];
                NSString *label=PString(spec[@"title"]) ?: sensor.friendlyName ?: @"—";
                UIColor *color=PColor(spec,@"color",i==0?Color(@"#F87171",[UIColor redColor]):Color(@"#60A5FA",[UIColor blueColor]));
                BOOL match=!sensor.unitOfMeasurement.length || [sensor.unitOfMeasurement isEqual:historyUnit];
                NSNumber *value=(sensor.isAvailable && match)?PNumber(sensor.state):nil;
                PLabel(v,[NSString stringWithFormat:@"%@  %@",label,PFormat(value,(NSInteger)PSize(spec,@"decimals",1,0,3),historyUnit)],CGRectMake(left+6,3+i*rh,MAX(0,rw-12),rh),PSize(history,@"summary_font_size",15,10,26),color,NSTextAlignmentLeft);
                if(sid.length && match)[details addObject:@{@"entity":sid,@"color":color,@"title":label,@"unit":historyUnit}];
            }
            HAPanelButton *tap=PButton(v,@"",CGRectMake(left,0,rw,by),fg,details.count>0,^{
                [HAIPadDetails showHistoryFrom:weakV title:PString(history[@"title"]) ?: @"Отопление · история" series:details hours:(NSInteger)PSize(history,@"hours_to_show",24,1,168) timeZone:[weakSelf zone:history] appearance:history];
            });
            tap.backgroundColor=[UIColor clearColor];tap.accessibilityLabel=@"График подачи и обратки";
        }
        UILabel *targetLabel=PLabel(v,PFormat(target,(NSInteger)PSize(d,@"target_decimals",1,0,3),unit),CGRectMake(bw+2,by,MAX(0,w-2*bw-4),bh),vs,fg,NSTextAlignmentCenter);
        targetLabel.backgroundColor=PColor(d,@"value_background",[HATheme ipadPalette]?UIColor.clearColor:[[UIColor whiteColor] colorWithAlphaComponent:.06]); targetLabel.layer.cornerRadius=7; targetLabel.clipsToBounds=YES;
        NSNumber *step=PNumber(d[@"step"]);
        for (NSNumber *direction in @[@-1,@1]) {
            BOOL plus=direction.integerValue>0; NSNumber *next=[HAIPadTableConfig temperatureTargetForEntity:PLive(eid) direction:direction.integerValue step:step]; BOOL enabled=next && ![next isEqual:target];
            HAPanelButton *button=PButton(v,plus?@"+":@"−",CGRectMake(plus?w-bw:0,by,bw,bh),fg,enabled,^{ [weakSelf adjust:eid direction:direction.integerValue step:step view:weakV]; });
            button.backgroundColor=PColor(d,@"button_color",button.backgroundColor);
            [button setTitleColor:PColor(d,@"button_text_color",fg) forState:UIControlStateNormal];
            button.layer.cornerRadius=PSize(d,@"button_radius",button.layer.cornerRadius,0,45);
            button.titleLabel.font=[UIFont systemFontOfSize:PSize(d,@"button_font_size",30,18,44) weight:UIFontWeightSemibold];
        }
    } else if ([kind isEqual:@"graph"]) {
        [self graph:d in:v];
    } else if ([kind isEqual:@"progress"]) {
        CGFloat pad=PSize(d,@"padding",5,0,16), top=MIN(PSize(d,@"title_height",29,18,42),h*.42), trackHeight=PSize(d,@"progress_bar_height",7,4,12);
        CGFloat trackY=MAX(top,h-trackHeight-5), bodyHeight=MAX(0,trackY-top-3);
        CGFloat valueFraction=PSize(d,@"value_width_percent",43,30,65)/100;
        CGFloat valueWidth=MAX(0,(w-2*pad)*valueFraction), labelWidth=MAX(0,w-2*pad-valueWidth-4);
        CGFloat iconSize=PSize(d,@"icon_size",25,12,42),titleX=pad+iconSize+6;
        PIcon(v,PString(d[@"icon"]) ?: @"mdi:dishwasher",CGRectMake(pad,3,iconSize,MAX(0,top-3)),PColor(d,@"icon_color",fg),iconSize);
        PStyledLabel(v,title,CGRectMake(titleX,2,MAX(0,w-titleX-pad),MAX(0,top-3)),fs,fg,NSTextAlignmentLeft,d,@"font_weight");
        HAEntity *phase=[self entity:d[@"phase_entity"]];
        NSString *status=[HAIPadTableConfig progressStatus:d operation:e phase:phase];
        UILabel *statusLabel=PLabel(v,status,CGRectMake(pad,top,labelWidth,bodyHeight),PSize(d,@"phase_font_size",fs,10,26),muted,NSTextAlignmentLeft);
        statusLabel.numberOfLines=bodyHeight>=34?2:1;
        if(statusLabel.numberOfLines>1) statusLabel.adjustsFontSizeToFitWidth=NO;
        HAEntity *progress=[self entity:d[@"progress_entity"]]; NSNumber *n=progress.isAvailable?PNumber(progress.state):nil;
        if (n && (n.doubleValue<0 || n.doubleValue>100)) n=nil;
        BOOL show=[HAIPadTableConfig progressIsActive:d operation:e];
        // Reserve actual vertical room for the enlarged font, not just a larger font property.
        CGFloat valueSize=MIN(vs,MAX(10,bodyHeight/1.2));
        PStyledLabel(v,show?PFormat(n,0,@"%"):@"",CGRectMake(w-pad-valueWidth,top,valueWidth,bodyHeight),valueSize,PColor(d,@"value_color",PColor(d,@"progress_color",PGreen())),NSTextAlignmentRight,d,@"value_font_weight");
        UIView *track=[[UIView alloc] initWithFrame:CGRectMake(pad,trackY,MAX(0,w-2*pad),trackHeight)]; track.layer.cornerRadius=trackHeight/2; track.clipsToBounds=YES; track.backgroundColor=PColor(d,@"progress_track_color",[[UIColor whiteColor] colorWithAlphaComponent:.12]); [v addSubview:track];
        if (show && n) { UIView *bar=[[UIView alloc] initWithFrame:CGRectMake(0,0,track.bounds.size.width*n.doubleValue/100,trackHeight)]; bar.backgroundColor=PColor(d,@"progress_color",PGreen()); [track addSubview:bar]; }
    } else if ([kind isEqual:@"doors"]) {
        NSArray *items=PArray(d[@"items"]); CGFloat rh=h/MAX(1,MIN(8,items.count)); NSUInteger i=0;
        for (id raw in items) { if(i>=8)break; [self door:PDict(raw) parent:d in:v y:i*rh height:rh]; i++; }
    } else if ([kind isEqual:@"switches"]) {
        CGFloat pad=PSize(d,@"padding",4,0,16),head=PSize(d,@"title_height",20,15,40),space=PSize(d,@"item_gap",0,0,16);
        PStyledLabel(v,title,CGRectMake(pad,0,MAX(0,w-2*pad),head),fs,fg,NSTextAlignmentLeft,d,@"font_weight");NSArray *items=PArray(d[@"items"]);CGFloat count=MAX(1,MIN(8,items.count)),rh=MAX(0,(h-head-pad-space*(count-1))/count);NSUInteger i=0;
        for(id raw in items) {
            if(i>=8)break; NSDictionary *item=PDict(raw); NSString *sid=PString(item[@"entity"]); HAEntity *s=[self entity:sid]; HAEntity *live=PLive(sid); CGFloat yy=head+i*(rh+space),scale=PSize(item,@"switch_scale",PSize(d,@"switch_scale",.78,.5,1.3),.5,1.3),swWidth=MAX(40,52*scale+pad);
            PStyledLabel(v,PString(item[@"title"]) ?: @"",CGRectMake(pad,yy,MAX(0,w-pad-swWidth),rh),PSize(item,@"font_size",12,9,30),PColor(item,@"text_color",fg),NSTextAlignmentLeft,item,@"font_weight");
            HAPanelSwitch *control=PSwitch(v,CGRectMake(MAX(0,w-swWidth),yy,swWidth,rh),s.isOn,live && PSwitchDomain(live),^(BOOL on){
                HAEntity *current=PLive(sid);if(!current || !PSwitchDomain(current))return;
                NSString *name=PString(item[@"title"]) ?: @"Устройство";
                [HAIPadDetails confirmFrom:weakV title:name message:on?@"Включить?":@"Выключить?" button:on?@"Включить":@"Выключить" appearance:PDict(weakSelf.config[@"appearance"]) action:^{HAEntity *now=PLive(sid);if(now && PSwitchDomain(now) && now.isOn!=on)PService(sid,on?@"turn_on":@"turn_off",nil);}];
                weakSelf.dirty=YES; [weakSelf setNeedsLayout];
            });PScaleSwitch(control,scale);control.onTintColor=PColor(item,@"on_color",PColor(d,@"on_color",control.onTintColor));i++;
        }
    } else if ([kind isEqual:@"action"]) {
        CGFloat inset=PSize(d,@"padding",2,0,20);
        BOOL enabled=PGateService(PLive(eid))!=nil;
        UIColor *actionColor=enabled?fg:PColor(d,@"disabled_text_color",fg);
        PIcon(v,PString(d[@"icon"]) ?: @"mdi:gate",CGRectMake(inset,MAX(0,h*.12),MAX(0,w-2*inset),h*.43),PColor(d,@"icon_color",actionColor),PSize(d,@"icon_size",32,12,56));
        PStyledLabel(v,title,CGRectMake(inset,h*.57,MAX(0,w-2*inset),h*.3),fs,actionColor,NSTextAlignmentCenter,d,@"font_weight");
        HAPanelButton *b=PButton(v,@"",v.bounds,fg,PGateService(PLive(eid))!=nil,^{ [weakSelf confirmAction:d view:weakV]; });
        b.backgroundColor=[UIColor clearColor]; b.accessibilityLabel=title;
    } else if ([kind isEqual:@"light"]) {
        NSString *nightId=PString(d[@"nightlight_entity"]); BOOL combined=nightId.length>0;
        CGFloat top=combined?MAX(44,h*PSize(d,@"main_fraction",.59,.4,.7)):h;
        BOOL mainSwitch=PFlag(d,@"main_switch",combined);
        CGFloat scale=PSize(d,@"main_switch_scale",.9,.65,1.2), nightScale=PSize(d,@"nightlight_switch_scale",.78,.65,1.2);
        CGFloat switchWidth=mainSwitch?MAX(48,52*scale+8):0;
        CGFloat contentWidth=MAX(0,w-switchWidth);
        if(combined || mainSwitch){
            PIcon(v,PString(d[@"icon"]) ?: @"mdi:lightbulb",CGRectMake(4,4,36,top-8),e.isAvailable && e.isOn?PColor(d,@"on_color",PAmber()):PColor(d,@"off_color",muted),PSize(d,@"icon_size",26,12,42));
            PLabel(v,title,CGRectMake(44,4,MAX(0,contentWidth-48),top*.48),fs,fg,NSTextAlignmentLeft);
            PLabel(v,e.isAvailable?(e.isOn?(PNumber(e.attributes[@"brightness"])?[NSString stringWithFormat:@"%ld%%",(long)e.brightnessPercent]:@"Включён"):@"Выключен"):@"—",CGRectMake(44,top*.49,MAX(0,contentWidth-48),top*.45),vs*.62,muted,NSTextAlignmentLeft);
        } else {
            PIcon(v,PString(d[@"icon"]) ?: @"mdi:lightbulb",CGRectMake(0,3,w,32), e.isAvailable && e.isOn?PColor(d,@"on_color",PAmber()):muted,28);
            PLabel(v,title,CGRectMake(2,35,w-4,19),fs,fg,NSTextAlignmentCenter);
            PLabel(v,e.isAvailable?(e.isOn?(PNumber(e.attributes[@"brightness"])?[NSString stringWithFormat:@"%ld%%",(long)e.brightnessPercent]:@"Включён"):@"Выключен"):@"—",CGRectMake(2,55,w-4,21),fs,muted,NSTextAlignmentCenter);
        }
        HAPanelButton *b=PButton(v,@"",CGRectMake(0,0,contentWidth,top),fg,[PLive(eid).domain isEqual:@"light"],^{ UIViewController *c=PController(weakV); if(c && !c.presentedViewController && [PLive(eid).domain isEqual:@"light"]) { HALightPanelSheet *sheet=[HALightPanelSheet new]; NSMutableDictionary *sheetSpec=[d mutableCopy]; sheetSpec[@"confirmation_appearance"]=PDict(weakSelf.config[@"appearance"]); sheet.spec=sheetSpec; sheet.entityId=eid; sheet.modalPresentationStyle=UIModalPresentationOverFullScreen; [c presentViewController:sheet animated:YES completion:nil]; } });
        b.backgroundColor=[UIColor clearColor]; b.accessibilityLabel=title;
        if(mainSwitch){
            HAPanelSwitch *power=PSwitch(v,CGRectMake(contentWidth,0,switchWidth,top),e.isOn,[PLive(eid).domain isEqual:@"light"],^(BOOL on){
                HAEntity *live=PLive(eid); if(![live.domain isEqual:@"light"] || live.isOn==on)return;
                if(PFlag(d,@"main_light_confirm",NO)){
                    [HAIPadDetails confirmFrom:weakV title:title message:on?@"Включить?":@"Выключить?" button:on?@"Включить":@"Выключить" appearance:PDict(weakSelf.config[@"appearance"]) action:^{if([PLive(eid).domain isEqual:@"light"] && PLive(eid).isOn!=on)PService(eid,on?@"turn_on":@"turn_off",nil);}];
                    weakSelf.dirty=YES; [weakSelf setNeedsLayout];
                }else PService(eid,on?@"turn_on":@"turn_off",nil);
            });
            PScaleSwitch(power,scale);power.onTintColor=PColor(d,@"switch_on_color",power.onTintColor); power.accessibilityLabel=title;
        }
        if(combined){
            UIView *line=[[UIView alloc] initWithFrame:CGRectMake(6,top,MAX(0,w-12),1)];line.backgroundColor=[fg colorWithAlphaComponent:.20];[v addSubview:line];
            HAEntity *night=[self entity:nightId]; HAEntity *live=PLive(nightId);
            CGFloat nh=MAX(0,h-top-1),nightWidth=MAX(49,52*nightScale+8);
            PIcon(v,PString(d[@"nightlight_icon"]) ?: @"mdi:weather-night",CGRectMake(5,top+1,28,nh),night.isOn?PColor(d,@"nightlight_on_color",PAmber()):muted,PSize(d,@"nightlight_icon_size",22,10,32));
            PLabel(v,PString(d[@"nightlight_label"]) ?: @"Ночник",CGRectMake(36,top+1,MAX(0,w-40-nightWidth),nh),PSize(d,@"nightlight_font_size",15,10,26),fg,NSTextAlignmentLeft);
            HAPanelSwitch *nightSwitch=PSwitch(v,CGRectMake(MAX(0,w-nightWidth),top+1,nightWidth,nh),night.isOn,live && PSwitchDomain(live),^(BOOL on){
                HAEntity *now=PLive(nightId); if(!now || !PSwitchDomain(now) || now.isOn==on)return;
                BOOL confirm=!PNumber(d[@"nightlight_confirm"]) || [PNumber(d[@"nightlight_confirm"]) boolValue];
                if(confirm){
                    [HAIPadDetails confirmFrom:weakV title:PString(d[@"nightlight_label"]) ?: @"Ночник" message:on?@"Включить?":@"Выключить?" button:on?@"Включить":@"Выключить" appearance:PDict(weakSelf.config[@"appearance"]) action:^{HAEntity *current=PLive(nightId);if(current && PSwitchDomain(current) && current.isOn!=on)PService(nightId,on?@"turn_on":@"turn_off",nil);}];
                    weakSelf.dirty=YES;[weakSelf setNeedsLayout];
                } else PService(nightId,on?@"turn_on":@"turn_off",nil);
            });
            PScaleSwitch(nightSwitch,nightScale);nightSwitch.accessibilityLabel=PString(d[@"nightlight_label"]) ?: @"Ночник";
        }
    } else if ([kind isEqual:@"state"]) {
        PIcon(v,PString(d[@"icon"]),CGRectMake(2,2,35,h-4),PColor(d,@"icon_color",fg),PSize(d,@"icon_size",28,12,44));
        PLabel(v,title,CGRectMake(40,2,MAX(0,w-43),h*.42),fs,fg,NSTextAlignmentLeft);
        PLabel(v,PState(e,d),CGRectMake(40,h*.42,MAX(0,w-43),h*.55),vs,PColor(PDict(d[@"state_colors"]),e.state ?: @"",fg),NSTextAlignmentLeft);
    }
}
- (void)adjust:(NSString *)eid direction:(NSInteger)direction step:(NSNumber *)step view:(UIView *)view {
    HAEntity *e=PLive(eid); NSNumber *next=[HAIPadTableConfig temperatureTargetForEntity:e direction:direction step:step];
    if(!next || [next isEqual:e.attributes[@"temperature"]])return;
    // Avoid repeating a command while HA is still reporting the previous target.
    NSDictionary *pending=self.pendingTargets[eid]; if(pending && [pending[@"from"] isEqual:e.attributes[@"temperature"]] && [NSDate date].timeIntervalSince1970-[pending[@"time"] doubleValue]<2) return;
    NSNumber *from=PNumber(e.attributes[@"temperature"]); if(!from)return;
    __weak typeof(self) weakSelf=self;
    [HAIPadDetails confirmFrom:view title:@"Изменить температуру?" message:[NSString stringWithFormat:@"%@ → %@",PFormat(from,1,@"°C"),PFormat(next,1,@"°C")] button:@"Подтвердить" appearance:PDict(self.config[@"appearance"]) action:^{
        HAEntity *live=PLive(eid);NSNumber *safe=[HAIPadTableConfig temperatureTargetForEntity:live direction:direction step:step];
        if(![safe isEqual:next] || ![PNumber(live.attributes[@"temperature"]) isEqual:from])return;
        weakSelf.pendingTargets[eid]=@{@"from":from,@"time":@([NSDate date].timeIntervalSince1970)};
        PService(eid,@"set_temperature",@{@"temperature":next});
    }];
}
- (void)confirmAction:(NSDictionary *)d view:(UIView *)v {
    NSString *eid=PString(d[@"entity"]); HAEntity *e=PLive(eid); if (!PGateService(e)) return;
    // A gate opening is always explicitly confirmed; a relay's ON state is not a gate position.
    [HAIPadDetails confirmFrom:v title:PString(d[@"confirm_title"]) ?: @"Открыть ворота?" message:PString(d[@"confirm_message"]) button:PString(d[@"button_label"]) ?: @"Открыть" appearance:PDict(self.config[@"appearance"]) action:^{NSString *service=PGateService(PLive(eid));if(service)PService(eid,service,nil);}];
}
- (void)door:(NSDictionary *)d parent:(NSDictionary *)parent in:(UIView *)v y:(CGFloat)y height:(CGFloat)h {
    NSString *eid=PString(d[@"entity"]); HAEntity *e=[self entity:eid]; CGFloat w=v.bounds.size.width;
    BOOL valid=e.isAvailable && ([@[@"on",@"off"] containsObject:e.state ?: @""]); BOOL open=valid && e.isOn;
    UIColor *c=valid?(open?PColor(d,@"open_color",PAmber()):PColor(d,@"closed_color",PGreen())):[UIColor grayColor];
    CGFloat iconSize=PSize(d,@"icon_size",26,12,42),pad=PSize(d,@"padding",3,0,14),left=pad+iconSize+9;
    UILabel *icon=PIcon(v,open?(PString(d[@"open_icon"]) ?: @"mdi:door-open"):(PString(d[@"closed_icon"]) ?: @"mdi:door-closed"),CGRectMake(pad,y+1,iconSize+4,h-2),PColor(d,@"icon_color",c),iconSize);
    NSString *old=eid.length?self.doorStates[eid]:nil;
    if(valid && eid.length) {
        if(old && ![old isEqual:e.state] && (![d[@"animate"] isKindOfClass:[NSNumber class]] || [d[@"animate"] boolValue])) {
            icon.transform=CGAffineTransformMakeScale(.65,.92); [UIView animateWithDuration:.22 animations:^{icon.transform=CGAffineTransformIdentity;}];
        }
        self.doorStates[eid]=e.state;
        if(open) { NSDate *date=PDate(e.lastChanged,[self zone:parent]); if(date) self.openings[eid]=@([date timeIntervalSince1970]); }
    }
    NSTimeZone *tz=[self zone:parent]; HAEntity *helper=[self entity:d[@"last_opened_entity"]]; NSDate *fromHelper=helper.isAvailable?PDate(helper.state,tz):nil;
    NSNumber *stamp=fromHelper?@([fromHelper timeIntervalSince1970]):(eid.length?self.openings[eid]:nil);
    if(!fromHelper && eid.length && valid && !open) [self requestDoor:eid hours:(NSInteger)PSize(d,@"history_hours",168,1,720)];
    NSDateFormatter *f=[NSDateFormatter new]; f.locale=[NSLocale localeWithLocaleIdentifier:@"ru_RU"]; f.timeZone=tz; f.dateFormat=PString(d[@"date_format"]) ?: @"dd.MM HH:mm";
    NSDate *opened=stamp?[NSDate dateWithTimeIntervalSince1970:stamp.doubleValue]:nil;
    NSCalendar *calendar=[NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];calendar.timeZone=tz;
    if(opened && [calendar isDate:opened inSameDayAsDate:[NSDate date]])f.dateFormat=PString(d[@"today_date_format"]) ?: @"HH:mm";
    NSString *time=opened?[f stringFromDate:opened]:@"—";
    CGFloat fs=PSize(d,@"font_size",17,9,28);
    PStyledLabel(v,PString(d[@"title"]) ?: @"Дверь",CGRectMake(left,y,MAX(0,w-left-pad),h*.45),fs,PColor(d,@"text_color",PColor(parent,@"text_color",[HATheme primaryTextColor])),NSTextAlignmentLeft,d,@"font_weight");
    NSString *state=valid?(open?@"Открыта":@"Закрыта"):@"—";
    PLabel(v,[NSString stringWithFormat:@"%@ · %@",state,time],CGRectMake(left,y+h*.45,MAX(0,w-left-pad),h*.53),PSize(d,@"detail_font_size",15,8,28),PColor(d,@"detail_color",c),NSTextAlignmentLeft);
}
- (void)requestDoor:(NSString *)eid hours:(NSInteger)hours {
    NSString *key=[@"door:" stringByAppendingString:eid]; NSDate *requested=self.requested[key]; if(!PLive(eid)||(requested && -requested.timeIntervalSinceNow<1800))return;
    self.requested[key]=[NSDate date]; NSDictionary *config=self.config; __weak typeof(self) weakSelf=self;
    [[HAHistoryManager sharedManager] fetchTimelineForEntityId:eid hoursBack:hours completion:^(NSArray *segments,NSError *error){
        dispatch_async(dispatch_get_main_queue(),^{ HAIPadPanelView *s=weakSelf; if(!s || ![s.config isEqual:config])return;
            if(error)return;
            NSNumber *last=[HAIPadTableConfig lastOpeningInSegments:segments]; if(last && last.doubleValue>[s.openings[eid] doubleValue]) s.openings[eid]=last;
            s.dirty=YES; [s setNeedsLayout];
        });
    }];
}
- (void)graph:(NSDictionary *)d in:(UIView *)v {
    CGFloat w=v.bounds.size.width,h=v.bounds.size.height; NSInteger hours=(NSInteger)PSize(d,@"hours_to_show",24,1,168);
    NSArray *specs=PArray(d[@"series"]); NSMutableArray *series=[NSMutableArray array],*detailSeries=[NSMutableArray array]; NSUInteger i=0; NSTimeInterval now=[NSDate date].timeIntervalSince1970;
    NSString *unit=PString(d[@"unit"]) ?: @"°C";
    for (id raw in specs) {
        if(i>=4)break; NSDictionary *spec=PDict(raw); NSString *eid=PString(spec[@"entity"]); HAEntity *e=[self entity:eid];
        UIColor *c=PColor(spec,@"color",i==0?Color(@"#F87171",[UIColor redColor]):Color(@"#60A5FA",[UIColor blueColor]));
        NSString *label=PString(spec[@"title"]) ?: e.friendlyName ?: @"—"; NSString *actualUnit=e.unitOfMeasurement;
        BOOL match=!actualUnit.length || [actualUnit isEqual:unit]; NSNumber *value=e.isAvailable && match?PNumber(e.state):nil;
        CGFloat lw=w/MAX(1,MIN(4,specs.count)); PLabel(v,[NSString stringWithFormat:@"%@  %@",label,PFormat(value,(NSInteger)PSize(spec,@"decimals",1,0,3),unit)],CGRectMake(i*lw+2,0,lw-4,23),PSize(d,@"legend_font_size",13,9,24),c,NSTextAlignmentCenter); i++;
        if(!eid.length || !match)continue;
        [detailSeries addObject:@{@"entity":eid,@"color":c,@"title":label,@"unit":unit}];
        NSString *key=[NSString stringWithFormat:@"graph:%@:%ld",eid,(long)hours];
        NSDate *requested=self.requested[key]; if(PLive(eid) && (!requested || -requested.timeIntervalSinceNow>300)){
            self.requested[key]=[NSDate date]; NSDictionary *config=self.config; __weak typeof(self) weakSelf=self;
            [[HAHistoryManager sharedManager] fetchHistoryForEntityId:eid startDate:[NSDate dateWithTimeIntervalSinceNow:-hours*3600] endDate:[NSDate date] maxPoints:(NSUInteger)PSize(d,@"max_points",1000,100,2000) completion:^(NSArray *points,NSError *error){ dispatch_async(dispatch_get_main_queue(),^{ HAIPadPanelView *s=weakSelf; if(!s || ![s.config isEqual:config])return; if(!error){s.history[key]=points ?: @[];s.dirty=YES;[s setNeedsLayout];} }); }];
        }
        NSMutableArray *points=[NSMutableArray array]; for(NSDictionary *point in PArray(self.history[key])) if([point[@"timestamp"] doubleValue]>=now-hours*3600) [points addObject:point];
        // Use the real sensor timestamp, not the current wall-clock time.
        NSDate *changed=PDate(e.lastChanged,[self zone:d]); double ts=changed.timeIntervalSince1970;
        if(value && PLive(eid) && points.count && changed && ts>[points.lastObject[@"timestamp"] doubleValue] && ts<=now) {
            double gap=ts-[points.lastObject[@"timestamp"] doubleValue];
            [points addObject:@{@"timestamp":@(ts),@"value":value,@"break_before":@(gap>PSize(d,@"max_live_gap_minutes",15,1,120)*60)}];
        }
        if(points.count)[series addObject:@{@"points":points,@"color":c,@"label":label,@"unit":unit}];
    }
    if(!series.count){PLabel(v,@"Нет данных графика",CGRectMake(0,24,w,MAX(0,h-24)),13,[HATheme secondaryTextColor],NSTextAlignmentCenter);return;}
    HAGraphView *graph=[[HAGraphView alloc] initWithFrame:CGRectMake(0,24,w,MAX(0,h-24))];
    graph.backgroundColor=[UIColor clearColor]; graph.showAxisLabels=YES; graph.axisTimeFormat=PString(d[@"time_format"]) ?: @"HH:mm"; graph.displayTimeZone=[self zone:d];
    graph.plotRightInset=PSize(d,@"plot_right_inset",16,0,44); graph.displayDecimals=PNumber(d[@"axis_decimals"]) ?: @0; graph.showsAreaFill=[PNumber(d[@"show_area_fill"]) boolValue]; graph.dataSeries=series; graph.inspectionEnabled=NO; [v addSubview:graph];
    __weak UIView *anchor=v; NSTimeZone *zone=[self zone:d]; HAPanelButton *tap=PButton(v,@"",graph.frame,[UIColor whiteColor],YES,^{[HAIPadDetails showHistoryFrom:anchor title:@"Отопление · история" series:detailSeries hours:hours timeZone:zone appearance:d];});tap.backgroundColor=[UIColor clearColor];tap.accessibilityLabel=@"Подробнее о графике отопления";
}
@end
