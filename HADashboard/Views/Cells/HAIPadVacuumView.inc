// Native iOS 9-compatible vacuum page; included after HAIPadPanelView.inc.
#import "HAAuthManager.h"
#import <QuartzCore/QuartzCore.h>

@interface HAVacuumMapOverlay : UIView
@property(nonatomic,copy) NSArray<NSValue *> *zones;
@end
@implementation HAVacuumMapOverlay
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx=UIGraphicsGetCurrentContext(); if(!ctx)return;
    CGFloat w=self.bounds.size.width,h=self.bounds.size.height;
    UIColor *color=Color(@"#60DCCA",[UIColor cyanColor]);
    CGContextSetLineWidth(ctx,2);
    NSUInteger i=0;
    for(NSValue *val in self.zones){
        CGRect n=[val CGRectValue],r=CGRectMake(n.origin.x*w,n.origin.y*h,n.size.width*w,n.size.height*h);
        CGContextSetFillColorWithColor(ctx,[color colorWithAlphaComponent:.23].CGColor);CGContextFillRect(ctx,r);
        CGContextSetStrokeColorWithColor(ctx,color.CGColor);CGContextStrokeRect(ctx,r);
        CGContextSetFillColorWithColor(ctx,color.CGColor);
        for(int j=0;j<4;j++){CGFloat x=(j&1)?CGRectGetMaxX(r):CGRectGetMinX(r),y=(j&2)?CGRectGetMaxY(r):CGRectGetMinY(r); CGContextFillEllipseInRect(ctx,CGRectMake(x-5,y-5,10,10));}
        NSString *label=[NSString stringWithFormat:@"%lu",(unsigned long)++i];
        [label drawAtPoint:CGPointMake(r.origin.x+5,r.origin.y+4) withAttributes:@{NSFontAttributeName:[UIFont boldSystemFontOfSize:17],NSForegroundColorAttributeName:[UIColor whiteColor]}];
    }
}
@end

// Never follow a redirected authenticated map request to any other endpoint.
@interface HAVacuumMapSessionDelegate : NSObject <NSURLSessionTaskDelegate>
@end
@implementation HAVacuumMapSessionDelegate
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task willPerformHTTPRedirection:(NSHTTPURLResponse *)response newRequest:(NSURLRequest *)request completionHandler:(void (^)(NSURLRequest *))completionHandler { completionHandler(nil); }
@end

@interface HAIPadVacuumView : UIView
@property(nonatomic,copy) NSDictionary *config;
@property(nonatomic,strong) UIImageView *mapImage;
@property(nonatomic,strong) HAVacuumMapOverlay *overlay;
@property(nonatomic,strong) UIPanGestureRecognizer *zonePan;
@property(nonatomic,strong) UIView *chrome;
@property(nonatomic,weak) UIScrollView *parameterScroll;
@property(nonatomic,strong) NSMutableArray<NSValue *> *zones;
@property(nonatomic,copy) NSArray<NSDictionary *> *rooms;
@property(nonatomic,strong) NSMutableOrderedSet<NSString *> *selectedRooms;
@property(nonatomic,copy) NSString *mode;
@property(nonatomic,copy) NSString *statusMessage;
@property(nonatomic,copy) NSDictionary *frameCalibration;
@property(nonatomic,strong) NSDate *mapUpdated;
@property(nonatomic,strong) NSURLSession *session;
@property(nonatomic,strong) NSURLSessionDataTask *mapTask;
@property(nonatomic,assign) BOOL polling;
@property(nonatomic,assign) BOOL visible;
@property(nonatomic,assign) BOOL dirty;
@property(nonatomic,assign) BOOL expanded;
@property(nonatomic,assign) BOOL commandPending;
@property(nonatomic,assign) NSUInteger commandSerial;
@property(nonatomic,assign) BOOL roomsRequested;
@property(nonatomic,assign) BOOL editing;
@property(nonatomic,assign) NSInteger editIndex;
@property(nonatomic,assign) NSInteger editCorner;
@property(nonatomic,assign) CGPoint touchStart;
@property(nonatomic,assign) CGRect editRect;
@property(nonatomic,assign) CGSize oldSize;
@property(nonatomic,strong) NSDate *lastRoomRequest;
@property(nonatomic,copy) NSString *resolvedZoneEntity;
@property(nonatomic,strong) NSDate *lastFetchAttempt;
@end

@implementation HAIPadVacuumView
- (instancetype)initWithFrame:(CGRect)frame {
    if((self=[super initWithFrame:frame])){
        _zones=[NSMutableArray array];_selectedRooms=[NSMutableOrderedSet orderedSet];_rooms=@[];_mode=@"all";_dirty=YES;
        _mapImage=[UIImageView new];_mapImage.contentMode=UIViewContentModeScaleAspectFit;_mapImage.clipsToBounds=YES;[self addSubview:_mapImage];
        _overlay=[HAVacuumMapOverlay new];_overlay.backgroundColor=[UIColor clearColor];_overlay.opaque=NO;_overlay.clipsToBounds=YES;
        _overlay.accessibilityIdentifier=@"ipad-vacuum-zone-map";[self addSubview:_overlay];
        _zonePan=[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(editZone:)];
        _zonePan.maximumNumberOfTouches=1;_zonePan.enabled=NO;[_overlay addGestureRecognizer:_zonePan];
        _chrome=[UIView new];[self addSubview:_chrome];
        // Overlay must receive touches above the chrome except when zoning is disabled.
        [self bringSubviewToFront:_overlay];
        NSURLSessionConfiguration *sc=[NSURLSessionConfiguration ephemeralSessionConfiguration];
        sc.requestCachePolicy=NSURLRequestReloadIgnoringLocalCacheData;sc.timeoutIntervalForRequest=12;sc.timeoutIntervalForResource=15;sc.URLCache=nil;
        _session=[NSURLSession sessionWithConfiguration:sc delegate:[HAVacuumMapSessionDelegate new] delegateQueue:nil];
    }return self;
}
- (void)dealloc { [_mapTask cancel];[_session invalidateAndCancel]; }
- (HAEntity *)robot { HAEntity *e=PLive(PString(self.config[@"entity"]));return [e.domain isEqual:@"vacuum"]?e:nil; }
- (NSDictionary *)appearance {return PDict(self.config[@"appearance"]);}
- (void)refresh {self.dirty=YES;[self setNeedsLayout];}
- (void)update:(NSDictionary *)config {
    if(![self.config isEqual:config]){
        [self.mapTask cancel];self.mapTask=nil;self.mapImage.image=nil;self.mapUpdated=nil;self.lastFetchAttempt=nil;self.frameCalibration=nil;
        [self.zones removeAllObjects];[self.selectedRooms removeAllObjects];self.mode=@"all";self.roomsRequested=NO;self.rooms=@[];self.lastRoomRequest=nil;
        self.statusMessage=nil;self.resolvedZoneEntity=nil;
    }
    self.config=config;[self refresh];[self startPolling];
}
- (void)setPageVisible:(BOOL)visible {
    self.visible=visible;
    if(visible){[self refresh];[self startPolling];}
    else { [self.mapTask cancel];self.mapTask=nil;self.mapUpdated=nil;self.lastFetchAttempt=nil;self.frameCalibration=nil;self.mapImage.image=nil;[self.zones removeAllObjects];self.mode=@"all";[self.selectedRooms removeAllObjects];self.editing=NO;self.zonePan.enabled=NO;self.overlay.userInteractionEnabled=NO; }
}
- (void)didMoveToWindow {
    [super didMoveToWindow];
    if(self.window){[self setPageVisible:YES];}
    else [self setPageVisible:NO];
}
- (BOOL)isActuallyVisible {
    if(!self.visible || !self.window || [UIApplication sharedApplication].applicationState!=UIApplicationStateActive)return NO;
    for(UIView *v=self;v;v=v.superview)if(v.hidden || v.alpha<.01)return NO;
    return YES;
}
- (void)startPolling {
    if(self.polling || !self.visible || !self.window)return;
    self.polling=YES;[self poll];
}
- (void)poll {
    if(!self.visible || !self.window){self.polling=NO;return;}
    if([self isActuallyVisible]){
        [self fetchMap];
        [self loadRooms];
        [self resolveZoneEntity];
        [self refresh];
    }
    __weak typeof(self) weak=self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(1*NSEC_PER_SEC)),dispatch_get_main_queue(),^{[weak poll];});
}
- (void)loadRooms {
    NSArray *manual=PArray(self.config[@"rooms"]); if(manual.count){self.rooms=manual;return;}
    HAConnectionManager *conn=[HAConnectionManager sharedManager]; HAEntity *e=[self robot];
    if(!e || !(e.supportedFeatures&16384) || self.roomsRequested || (self.lastRoomRequest && -self.lastRoomRequest.timeIntervalSinceNow<30))return;
    self.roomsRequested=YES;self.lastRoomRequest=[NSDate date];
    NSDictionary *config=self.config;__weak typeof(self) weak=self;
    [conn sendCommand:@{@"type":@"config/entity_registry/get",@"entity_id":e.entityId} completion:^(id result,NSError *error){
        HAIPadVacuumView *s=weak;if(!s || ![s.config isEqual:config])return;s.roomsRequested=NO;
        if(error)return;
        NSDictionary *mapping=PDict(PDict(PDict(PDict(result)[@"options"])[@"vacuum"])[@"area_mapping"]);
        NSMutableArray *rooms=[NSMutableArray array];
        NSArray *keys=[mapping.allKeys sortedArrayUsingSelector:@selector(localizedStandardCompare:)];
        for(NSString *key in keys)if(PArray(mapping[key]).count && PString(key).length){
            [rooms addObject:@{@"id":key,@"name":conn.areaNamesByAreaId[key] ?: key}];
        }
        s.rooms=rooms;
        NSMutableSet *valid=[NSMutableSet set];for(NSDictionary *r in rooms)[valid addObject:r[@"id"]];
        for(NSString *rid in s.selectedRooms.array)if(![valid containsObject:rid])[s.selectedRooms removeObject:rid];
        [s refresh];
    }];
}
- (NSString *)zoneEntity {
    return PString(self.config[@"zone_entity"]).length?self.config[@"zone_entity"]:self.resolvedZoneEntity;
}
- (void)resolveZoneEntity {
    if(PString(self.config[@"zone_entity"]).length)return;
    HAConnectionManager *m=[HAConnectionManager sharedManager];
    NSString *map=PString(self.config[@"map_entity"]),*device=m.entityDeviceMapping[map ?: @""];
    if(!device.length){self.resolvedZoneEntity=nil;return;}
    NSMutableArray *matches=[NSMutableArray array];
    for(NSDictionary *entry in m.entityRegistryEntries){
        NSString *eid=PString(entry[@"entity_id"]);
        if([eid hasPrefix:@"vacuum."] && [entry[@"platform"] isEqual:@"dreame_vacuum"] && [m.entityDeviceMapping[eid] isEqual:device] && ![eid isEqual:self.config[@"entity"]]) [matches addObject:eid];
    }
    self.resolvedZoneEntity=matches.count==1?matches.firstObject:nil;
}
- (NSDictionary *)calibrationForMap:(HAEntity *)map {
    if(!map.isAvailable)return nil;
    NSArray *points=PArray(map.attributes[PString(self.config[@"calibration_attribute"]) ?: @"calibration_points"]);
    if(points.count<3)return nil;
    NSMutableDictionary *r=[@{@"points":points,@"entity":map.entityId} mutableCopy];
    for(NSString *k in @[@"map_id",@"saved_map_id",@"selected_map_id",@"rotation",@"map_name"]) if(map.attributes[k])r[k]=map.attributes[k];
    return r;
}
- (void)fetchMap {
    if(self.mapTask || self.editing)return;
    NSString *eid=PString(self.config[@"map_entity"]);HAEntity *map=PLive(eid);
    if(!map || !([map.domain isEqual:@"camera"] || [map.domain isEqual:@"image"]))return;
    CGFloat interval=PSize([self appearance],self.expanded?@"active_refresh_seconds":@"idle_refresh_seconds",self.expanded?2:15,1,120);
    if(self.lastFetchAttempt && -self.lastFetchAttempt.timeIntervalSinceNow<interval)return;
    self.lastFetchAttempt=[NSDate date];
    NSString *server=[[HAAuthManager sharedManager] serverURL],*token=[[HAAuthManager sharedManager] accessToken];
    NSURL *base=[NSURL URLWithString:server ?: @""];
    if(!base.host.length || !token.length || ![@[@"http",@"https"] containsObject:base.scheme.lowercaseString])return;
    NSString *path=[NSString stringWithFormat:@"/api/%@_proxy/%@",map.domain,eid];
    NSURL *url=[NSURL URLWithString:path relativeToURL:base].absoluteURL;if(!url)return;
    NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:12];
    [req setValue:[NSString stringWithFormat:@"Bearer %@",token] forHTTPHeaderField:@"Authorization"];
    NSDictionary *before=[self calibrationForMap:map],*config=self.config;
    __weak typeof(self) weak=self;
    __block __weak NSURLSessionDataTask *weakTask=nil;
    NSURLSessionDataTask *task=[self.session dataTaskWithRequest:req completionHandler:^(NSData *data,NSURLResponse *resp,NSError *error){
        UIImage *im=(!error && [resp isKindOfClass:[NSHTTPURLResponse class]] && [(NSHTTPURLResponse *)resp statusCode]==200 && data.length<=20*1024*1024)?[UIImage imageWithData:data]:nil;
        dispatch_async(dispatch_get_main_queue(),^{
            HAIPadVacuumView *s=weak; if(!s || s.mapTask!=weakTask)return;s.mapTask=nil;
            if(![s.config isEqual:config] || ![s isActuallyVisible] || s.editing || !im || !PLive(eid))return;
            NSDictionary *after=[s calibrationForMap:PLive(eid)];
            NSDictionary *cal=before && [before isEqual:after]?before:nil;
            if(s.zones.count && (!cal || ![s.frameCalibration isEqual:cal] || !CGSizeEqualToSize(s.mapImage.image.size,im.size))){
                [s.zones removeAllObjects];s.statusMessage=@"Карта изменилась. Выберите зоны заново.";
            }
            s.frameCalibration=cal;s.mapImage.image=im;s.mapUpdated=[NSDate date];[s refresh];
        });
    }];weakTask=task;self.mapTask=task;[task resume];
}
- (BOOL)mapFresh {
    CGFloat interval=PSize([self appearance],self.expanded?@"active_refresh_seconds":@"idle_refresh_seconds",self.expanded?2:15,1,120);
    return self.mapUpdated && -self.mapUpdated.timeIntervalSinceNow<MAX(15,interval*3) && PLive(PString(self.config[@"map_entity"]));
}
- (NSArray *)zoneData {
    if(![self mapFresh] || !self.frameCalibration || ![self.frameCalibration isEqual:[self calibrationForMap:PLive(PString(self.config[@"map_entity"]))]])return nil;
    UIImage *im=self.mapImage.image;if(!im || !im.CGImage || im.imageOrientation!=UIImageOrientationUp)return nil;
    NSMutableArray *rects=[NSMutableArray array];for(NSValue *v in self.zones){CGRect r=v.CGRectValue;[rects addObject:@[@(CGRectGetMinX(r)),@(CGRectGetMinY(r)),@(CGRectGetMaxX(r)),@(CGRectGetMaxY(r))]];}
    return [HAIPadTableConfig vacuumZonesForRects:rects calibration:self.frameCalibration[@"points"] imageWidth:CGImageGetWidth(im.CGImage) imageHeight:CGImageGetHeight(im.CGImage)];
}
- (BOOL)canZone {
    UIImage *im=self.mapImage.image;if(!im.CGImage || im.imageOrientation!=UIImageOrientationUp)return NO;
    return [PLive([self zoneEntity]).domain isEqual:@"vacuum"] && [self mapFresh] && self.frameCalibration && [self.frameCalibration isEqual:[self calibrationForMap:PLive(PString(self.config[@"map_entity"]))]] && [HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.1,@0.9,@0.9]] calibration:self.frameCalibration[@"points"] imageWidth:CGImageGetWidth(im.CGImage) imageHeight:CGImageGetHeight(im.CGImage)].count>0;
}
- (void)sendDomain:(NSString *)domain service:(NSString *)service entity:(NSString *)eid data:(NSDictionary *)data {
    if(!PLive(eid) || self.commandPending || ![self isActuallyVisible])return;
    self.commandPending=YES;NSUInteger serial=++self.commandSerial;self.statusMessage=@"Передача команды…";[self refresh];
    __weak typeof(self) weak=self;
    [[HAConnectionManager sharedManager] sendCommand:@{@"type":@"call_service",@"domain":domain,@"service":service,@"target":@{@"entity_id":eid},@"service_data":data ?: @{}} completion:^(id result,NSError *error){
        HAIPadVacuumView *s=weak;if(!s || s.commandSerial!=serial)return;s.commandPending=NO;s.statusMessage=error?@"Home Assistant отклонил команду":nil;[s refresh];
    }];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(15*NSEC_PER_SEC)),dispatch_get_main_queue(),^{
        HAIPadVacuumView *s=weak;if(!s || !s.commandPending || s.commandSerial!=serial)return;
        s.commandPending=NO;s.statusMessage=@"Нет ответа HA. Проверьте состояние пылесоса.";[s refresh];
    });
}
- (void)chooseRooms {
    NSMutableArray *names=[NSMutableArray array],*ids=[NSMutableArray array];NSMutableIndexSet *selected=[NSMutableIndexSet indexSet];
    for(id raw in self.rooms){NSDictionary *r=PDict(raw);NSString *eid=PString(r[@"id"]);if(!eid.length || [ids containsObject:eid])continue; if([self.selectedRooms containsObject:eid])[selected addIndex:ids.count];[ids addObject:eid];[names addObject:PString(r[@"name"]) ?: eid];}
    if(!names.count){self.statusMessage=@"Нет сопоставленных комнат Matter. Проверьте настройки сущности HA.";[self refresh];return;}
    __weak typeof(self) weak=self;
    [HAIPadDetails chooseMultipleFrom:self title:@"Комнаты уборки" choices:names selected:selected action:^(NSIndexSet *indices){
        HAIPadVacuumView *s=weak;if(!s || ![s robot] || s.expanded || [HAIPadTableConfig vacuumUsesExpandedMap:s.config state:[s robot].state])return;
        [s.selectedRooms removeAllObjects];[indices enumerateIndexesUsingBlock:^(NSUInteger idx,BOOL *stop){if(idx<ids.count)[s.selectedRooms addObject:ids[idx]];}];
        [s.zones removeAllObjects];s.mode=@"rooms";s.statusMessage=nil;[s refresh];
    }];
}
- (NSString *)lastCleaning {
    NSString *eid=PString(self.config[@"last_cleaning_entity"]); HAEntity *e=PLive(eid);
    NSDate *date=e?PDate(e.state,[NSTimeZone timeZoneWithName:PString(self.config[@"time_zone"]) ?: @"Europe/Moscow"]):nil;
    BOOL hasHistory=NO; double latest=0;
    for(id raw in e.attributes.allValues){
        NSDictionary *entry=PDict(raw); NSNumber *stamp=PNumber(entry[@"timestamp"]),*completed=PNumber(entry[@"completed"]);
        if(stamp && completed){hasHistory=YES;if(completed.boolValue && stamp.doubleValue>latest)latest=stamp.doubleValue;}
    }
    if(hasHistory)date=latest>0?[NSDate dateWithTimeIntervalSince1970:latest]:nil;
    if(!date)return @"Последняя уборка: —";
    NSCalendar *cal=[NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];cal.timeZone=[NSTimeZone timeZoneWithName:PString(self.config[@"time_zone"]) ?: @"Europe/Moscow"] ?: [NSTimeZone localTimeZone];
    NSInteger days=[[cal components:NSCalendarUnitDay fromDate:[cal startOfDayForDate:date] toDate:[cal startOfDayForDate:[NSDate date]] options:0] day];
    NSString *age=days<0?@"—":days==0?@"сегодня":days==1?@"вчера":[NSString stringWithFormat:@"%ld %@ назад",(long)days,(days%10==1 && days%100!=11)?@"день":(days%10>=2 && days%10<=4 && !(days%100>=12&&days%100<=14))?@"дня":@"дней"];
    return [@"Последняя уборка: " stringByAppendingString:age];
}
- (void)action:(NSString *)kind {
    HAEntity *robot=[self robot];if(!robot || self.commandPending)return;
    NSString *state=robot.state,*mode=self.mode;
    NSString *domain=@"vacuum",*service=@"start",*eid=robot.entityId,*title=@"Начать уборку?",*button=@"Старт",*message=@"Уборка всей квартиры.";NSDictionary *data=@{};
    if([kind isEqual:@"pause"]){if(![state isEqual:@"cleaning"])return;service=@"pause";title=@"Приостановить уборку?";button=@"Пауза";message=@"Пылесос остановит уборку.";}
    else if([kind isEqual:@"dock"]){if([state isEqual:@"docked"]||[state isEqual:@"returning"])return;service=@"return_to_base";title=@"Вернуть пылесос на базу?";button=@"На базу";message=@"Текущая уборка будет завершена.";}
    else if([state isEqual:@"paused"]){title=@"Продолжить уборку?";button=@"Продолжить";message=@"Продолжить текущую программу.";}
    else if([@[@"docked",@"idle"] containsObject:state]){
        if([mode isEqual:@"rooms"]){if(!self.selectedRooms.count)return;service=@"clean_area";data=@{@"cleaning_area_id":self.selectedRooms.array};message=[NSString stringWithFormat:@"Выбрано комнат: %lu",(unsigned long)self.selectedRooms.count];}
        else if([mode isEqual:@"zones"]){NSArray *z=[self zoneData];if(!z.count || ![self canZone])return;domain=PString(self.config[@"zone_domain"]) ?: @"dreame_vacuum";service=PString(self.config[@"zone_service"]) ?: @"vacuum_clean_zone";eid=[self zoneEntity];data=@{PString(self.config[@"zone_data_key"]) ?: @"zone":z};message=[NSString stringWithFormat:@"Выбрано зон: %lu",(unsigned long)z.count];}
    }else return;
    if(!eid.length)return;
    NSString *expectedState=[state copy],*expectedMode=[mode copy];NSDictionary *config=self.config;
    NSDictionary *cal=self.frameCalibration;NSArray *zones=[self.zones copy];NSArray *rooms=self.selectedRooms.array;
    __weak typeof(self) weak=self;
    void (^commit)(void)=^{
        HAIPadVacuumView *s=weak;HAEntity *live=[s robot];
        if(!s || ![s.config isEqual:config] || ![live.state isEqual:expectedState] || ![s.mode isEqual:expectedMode] || !PLive(eid))return;
        if([service isEqual:@"clean_area"] && ![s.selectedRooms.array isEqual:rooms])return;
        if([expectedMode isEqual:@"zones"] && [kind isEqual:@"start"] && ![expectedState isEqual:@"paused"] && (![s.zones isEqual:zones] || ![s.frameCalibration isEqual:cal] || ![s canZone] || ![[s zoneData] isEqual:data[PString(config[@"zone_data_key"]) ?: @"zone"]]))return;
        [s sendDomain:domain service:service entity:eid data:data];
    };
    if(PFlag(PDict(self.config[@"confirmations"]),kind,YES))[HAIPadDetails confirmFrom:self title:title message:message button:button appearance:[self appearance] action:commit];else commit();
}
- (void)applyParameter:(NSDictionary *)p value:(id)value {
    NSString *eid=PString(p[@"entity"]);HAEntity *e=PLive(eid);if(!e || self.expanded || [HAIPadTableConfig vacuumUsesExpandedMap:self.config state:[self robot].state])return;
    if([e.domain isEqual:@"select"] && [PArray(e.attributes[@"options"]) containsObject:value]) [self sendDomain:e.domain service:@"select_option" entity:eid data:@{@"option":value}];
    else if([e.domain isEqual:@"switch"] && [value isKindOfClass:[NSNumber class]]) [self sendDomain:e.domain service:[value boolValue]?@"turn_on":@"turn_off" entity:eid data:@{}];
    else if([e.domain isEqual:@"number"]){
        NSNumber *n=PNumber(value),*lo=PNumber(e.attributes[@"min"]),*hi=PNumber(e.attributes[@"max"]),*step=PNumber(e.attributes[@"step"]);
        if(n && lo && hi && step.doubleValue>0 && n.doubleValue>=lo.doubleValue && n.doubleValue<=hi.doubleValue){
            double target=MAX(lo.doubleValue,MIN(hi.doubleValue,lo.doubleValue+round((n.doubleValue-lo.doubleValue)/step.doubleValue)*step.doubleValue));
            [self sendDomain:e.domain service:@"set_value" entity:eid data:@{@"value":@(target)}];
        }
    }
}
- (void)parameter:(NSDictionary *)p in:(UIView *)v frame:(CGRect)r {
    NSString *eid=PString(p[@"entity"]);HAEntity *e=PLive(eid);UIColor *fg=[HATheme primaryTextColor],*muted=[HATheme secondaryTextColor];
    UIView *row=[[UIView alloc] initWithFrame:r];row.backgroundColor=PColor([self appearance],@"control_color",Color(@"#353E4B",fg));row.layer.cornerRadius=9;[v addSubview:row];
    CGFloat font=PSize([self appearance],@"font_size",19,12,30),w=r.size.width,h=r.size.height;
    PLabel(row,PString(p[@"title"]) ?: eid,CGRectMake(10,2,w-20,h*.43),font*.83,muted,NSTextAlignmentLeft);
    __weak typeof(self) weak=self;BOOL enabled=e && !self.commandPending;
    NSString *state=PState(e,p);
    if([e.domain isEqual:@"switch"]){
        PLabel(row,[e.state isEqual:@"on"]?@"Вкл.":@"Выкл.",CGRectMake(10,h*.43,w-85,h*.53),font,fg,NSTextAlignmentLeft);
        HAPanelSwitch *sw=PSwitch(row,CGRectMake(w-75,0,70,h),[e.state isEqual:@"on"],enabled,^(BOOL on){[weak applyParameter:p value:@(on)];}); sw.transform=CGAffineTransformMakeScale(.9,.9);
    }else if([e.domain isEqual:@"number"]){
        NSNumber *min=PNumber(e.attributes[@"min"]),*max=PNumber(e.attributes[@"max"]),*current=PNumber(e.state),*step=PNumber(e.attributes[@"step"]);
        UILabel *value=PLabel(row,state,CGRectMake(w-74,1,64,h*.43),font,fg,NSTextAlignmentRight);
        HAPanelSlider *sl=[[HAPanelSlider alloc] initWithFrame:CGRectMake(10,h*.43,w-20,h*.55)];sl.minimumValue=min.floatValue;sl.maximumValue=max.floatValue;sl.value=current.floatValue;sl.enabled=enabled && min && max && current && max.doubleValue>min.doubleValue && step.doubleValue>0;sl.valueLabel=value;sl.handler=^(float n){[weak applyParameter:p value:@(n)];};[sl addTarget:sl action:@selector(preview) forControlEvents:UIControlEventValueChanged];[sl addTarget:sl action:@selector(commit) forControlEvents:UIControlEventTouchUpInside|UIControlEventTouchUpOutside];[row addSubview:sl];
    }else{
        NSArray *options=PArray(e.attributes[@"options"]);HAPanelButton *b=PButton(row,[NSString stringWithFormat:@"%@  ▾",state],CGRectMake(6,h*.43,w-12,h*.52),fg,enabled&&options.count,^{HAIPadVacuumView *s=weak;if(!s)return;NSMutableArray *labels=[NSMutableArray array];for(NSString *o in options){NSString *label=PString(PDict(p[@"state_labels"])[o]) ?: o;if([labels containsObject:label])label=[NSString stringWithFormat:@"%@ (%@)",label,o];[labels addObject:label];}[HAIPadDetails chooseFrom:s title:PString(p[@"title"]) ?: @"" choices:labels action:^(NSString *label){NSUInteger i=[labels indexOfObject:label];if(i<options.count)[weak applyParameter:p value:options[i]];}];});b.titleLabel.font=[UIFont systemFontOfSize:font weight:UIFontWeightMedium];
    }
}
- (BOOL)trackingIn:(UIView *)v {if([v isKindOfClass:[UIControl class]] && [(UIControl *)v isTracking])return YES;if([v isKindOfClass:[UIScrollView class]] && ([(UIScrollView *)v isDragging] || [(UIScrollView *)v isDecelerating]))return YES;for(UIView *sub in v.subviews)if([self trackingIn:sub])return YES;return NO;}
- (void)layoutSubviews {
    [super layoutSubviews];CGSize size=self.bounds.size;if(self.editing || [self trackingIn:self.chrome])return;
    if(!self.dirty && CGSizeEqualToSize(self.oldSize,size))return;self.dirty=NO;self.oldSize=size;
    HAEntity *e=[self robot];NSString *state=e.state ?: @"unavailable";
    BOOL expanded=[HAIPadTableConfig vacuumUsesExpandedMap:self.config state:state];
    if(expanded && !self.expanded){[self.zones removeAllObjects];[self.selectedRooms removeAllObjects];self.mode=@"all";}
    self.expanded=expanded;NSDictionary *a=[self appearance];CGFloat pad=PSize(a,@"padding",12,4,30),gap=PSize(a,@"gap",8,4,20),font=PSize(a,@"font_size",19,12,30),w=size.width-2*pad,h=size.height-2*pad;
    if(w<120||h<180)return;
    CGPoint oldOffset=self.parameterScroll.contentOffset;self.chrome.frame=self.bounds;for(UIView *sub in self.chrome.subviews)[sub removeFromSuperview];
    UIColor *fg=[HATheme primaryTextColor],*muted=[HATheme secondaryTextColor],*blue=Color(@"#60A5FA",fg);
    self.backgroundColor=PColor(a,@"background_color",Color(@"#232A35",[UIColor darkGrayColor]));
    PLabel(self.chrome,PString(self.config[@"title"]) ?: @"Пылесос",CGRectMake(pad,pad,w*(expanded?.30:.56),34),font*1.35,fg,NSTextAlignmentLeft);
    NSDictionary *defaults=@{@"docked":@"На базе",@"cleaning":@"Уборка",@"returning":@"Возвращается",@"paused":@"Пауза",@"idle":@"Ожидает",@"error":@"Ошибка",@"unavailable":@"Недоступен"};
    NSNumber *battery=PNumber(PLive(PString(self.config[@"battery_entity"])).state) ?: e.vacuumBatteryLevel;
    NSString *status=PString(PDict(self.config[@"state_labels"])[state]) ?: defaults[state] ?: state;
    if(battery)status=[NSString stringWithFormat:@"%@ · %@%%",status,PFormat(battery,0,@"")];
    PLabel(self.chrome,status,CGRectMake(pad+w*.56,pad,w*.44,34),font,expanded?PGreen():muted,NSTextAlignmentRight);
    if(expanded){
        NSMutableArray *metrics=[NSMutableArray array];
        for(NSString *key in @[@"cleaning_time_entity",@"cleaned_area_entity"]){
            HAEntity *metric=PLive(PString(self.config[key]));if(metric){NSString *unit=metric.unitOfMeasurement ?: @"";[metrics addObject:[NSString stringWithFormat:@"%@ %@",metric.state,unit]];}
        }
        if(metrics.count)PLabel(self.chrome,[metrics componentsJoinedByString:@" · "],CGRectMake(pad+w*.30,pad,w*.30,34),font*.9,muted,NSTextAlignmentCenter);
    }
    CGFloat header=42,buttonHeight=PSize(a,@"button_height",56,42,90),footer=buttonHeight+gap+25;
    CGFloat mainH=MAX(60,h-header-footer),leftW=expanded?0:w*PSize(a,@"parameters_width_percent",40,28,58)/100;
    CGFloat mapX=pad+(expanded?0:leftW+gap),mapW=w-(expanded?0:leftW+gap),mapY=pad+header;
    __weak typeof(self) weak=self;
    if(!expanded){
        UIView *left=[[UIView alloc] initWithFrame:CGRectMake(pad,mapY,leftW,mainH)];[self.chrome addSubview:left];
        NSArray *parameters=PArray(self.config[@"parameters"]);CGFloat rowH=MAX(44,MIN(PSize(a,@"parameter_height",64,44,100),(mainH-gap*(parameters.count))/(parameters.count+1)));
        UIScrollView *scroll=[[UIScrollView alloc] initWithFrame:left.bounds];[left addSubview:scroll];scroll.alwaysBounceVertical=NO;self.parameterScroll=scroll;
        NSString *modeLabel=[self.mode isEqual:@"zones"]?[NSString stringWithFormat:@"Зоны: %lu",(unsigned long)self.zones.count]:[self.mode isEqual:@"rooms"]?[NSString stringWithFormat:@"Комнаты: %lu",(unsigned long)self.selectedRooms.count]:@"Вся квартира";
        PLabel(scroll,@"Уборка",CGRectMake(8,0,leftW-16,rowH*.4),font*.85,muted,NSTextAlignmentLeft);
        PButton(scroll,modeLabel,CGRectMake(0,rowH*.4,leftW*.62-3,rowH*.6),fg,e!=nil,^{[weak chooseRooms];});
        PButton(scroll,@"Вся",CGRectMake(leftW*.62,rowH*.4,leftW*.38,rowH*.6),fg,e!=nil,^{HAIPadVacuumView *s=weak;s.mode=@"all";[s.zones removeAllObjects];[s.selectedRooms removeAllObjects];s.statusMessage=nil;[s refresh];});
        CGFloat y=rowH+gap;for(id p in parameters){[self parameter:PDict(p) in:scroll frame:CGRectMake(0,y,leftW,rowH)];y+=rowH+gap;}scroll.contentSize=CGSizeMake(leftW,y);scroll.contentOffset=CGPointMake(0,MAX(0,MIN(oldOffset.y,y-mainH)));
        CGFloat bh=42; PButton(self.chrome,@"Выбрать зону",CGRectMake(mapX,mapY+mainH-bh-28,mapW*.6-3,bh),blue,[self canZone],^{HAIPadVacuumView *s=weak;s.mode=@"zones";[s.selectedRooms removeAllObjects];s.statusMessage=@"Выделите прямоугольник на карте";[s refresh];});
        PButton(self.chrome,@"Сбросить зоны",CGRectMake(mapX+mapW*.6,mapY+mainH-bh-28,mapW*.4,bh),fg,[self.mode isEqual:@"zones"],^{HAIPadVacuumView *s=weak;[s.zones removeAllObjects];s.mode=@"zones";[s refresh];});
        PLabel(self.chrome,[self lastCleaning],CGRectMake(mapX,mapY+mainH-26,mapW,26),font,muted,NSTextAlignmentCenter);
        mainH-=bh+32;
    }
    self.mapImage.frame=CGRectMake(mapX,mapY,mapW,MAX(1,mainH));
    UIImage *im=self.mapImage.image;CGRect imageRect=CGRectZero;
    if(im.size.width>0 && im.size.height>0){CGFloat scale=MIN(mapW/im.size.width,MAX(1,mainH)/im.size.height);CGSize sz=CGSizeMake(im.size.width*scale,im.size.height*scale);imageRect=CGRectMake(mapX+(mapW-sz.width)/2,mapY+(mainH-sz.height)/2,sz.width,sz.height);}
    self.overlay.frame=imageRect;self.overlay.zones=self.zones;[self.overlay setNeedsDisplay];
    BOOL editingAllowed=!expanded && [self.mode isEqual:@"zones"] && [self canZone];
    self.overlay.userInteractionEnabled=editingAllowed;self.zonePan.enabled=editingAllowed;
    self.mapImage.alpha=[self mapFresh]?1:.45;
    if(![self mapFresh]){NSString *notice=PString(self.config[@"map_entity"]).length?@"Ожидание свежей карты Dreame":@"Укажите map_entity в YAML";PLabel(self.chrome,notice,self.mapImage.frame,font,fg,NSTextAlignmentCenter);}
    CGFloat by=pad+h-footer+25,buttonW=(w-2*gap)/3;BOOL live=e && !self.commandPending;
    BOOL startOK=live && (e.supportedFeatures&8192) && ([@[@"idle",@"docked",@"paused"] containsObject:state]);
    if(!expanded && [self.mode isEqual:@"rooms"])startOK=startOK && self.selectedRooms.count && (e.supportedFeatures&16384);
    if(!expanded && [self.mode isEqual:@"zones"])startOK=startOK && [self canZone] && [self zoneData].count;
    NSArray *specs=@[@[@"start",[state isEqual:@"paused"]?@"Продолжить":@"Старт",@(startOK),@"#27664A"],@[@"pause",@"Пауза",@(live && (e.supportedFeatures&4) && [state isEqual:@"cleaning"]),@"#80622A"],@[@"dock",@"На базу",@(live && (e.supportedFeatures&16) && ![@[@"docked",@"returning"] containsObject:state]),@"#315B87"]];
    for(NSUInteger i=0;i<specs.count;i++){NSArray *s=specs[i];HAPanelButton *b=PButton(self.chrome,s[1],CGRectMake(pad+i*(buttonW+gap),by,buttonW,buttonHeight),[UIColor whiteColor],[s[2] boolValue],^{[weak action:s[0]];});b.backgroundColor=[Color(s[3],fg) colorWithAlphaComponent:b.enabled?1:.4];b.titleLabel.font=[UIFont boldSystemFontOfSize:font*1.25];}
    NSString *notice=self.statusMessage;
    if(!notice && !expanded && ![self canZone] && [self mapFresh])notice=@"Для зон нужна калибровка и сущность Dreame";
    HAEntity *water=PLive(PString(self.config[@"water_warning_entity"]));if(!notice && water && [PArray(self.config[@"water_warning_states"]) containsObject:water.state])notice=@"Недостаточно чистой воды";
    PLabel(self.chrome,notice ?: @"",CGRectMake(pad,by-25,w,24),font*.82,PAmber(),NSTextAlignmentCenter);
    [self bringSubviewToFront:self.overlay];
}
- (void)editZone:(UIPanGestureRecognizer *)pan {
    CGSize size=self.overlay.bounds.size;if(size.width<=0 || size.height<=0)return;
    CGPoint p=[pan locationInView:self.overlay];p=CGPointMake(MAX(0,MIN(1,p.x/size.width)),MAX(0,MIN(1,p.y/size.height)));
    if(pan.state==UIGestureRecognizerStateBegan){
        self.editing=YES;self.editIndex=-1;self.editCorner=-1;self.touchStart=p;
        for(NSInteger i=(NSInteger)self.zones.count-1;i>=0;i--){
            CGRect r=[self.zones[i] CGRectValue];for(NSInteger j=0;j<4;j++){CGPoint c=CGPointMake(j&1?CGRectGetMaxX(r):CGRectGetMinX(r),j&2?CGRectGetMaxY(r):CGRectGetMinY(r));if(hypot((c.x-p.x)*size.width,(c.y-p.y)*size.height)<23){self.editIndex=i;self.editCorner=j;break;}}
            if(self.editIndex>=0 || CGRectContainsPoint(r,p)){self.editIndex=i;self.editRect=r;break;}
        }
        if(self.editIndex<0 && self.zones.count<5){self.editIndex=(NSInteger)self.zones.count;self.editCorner=3;self.editRect=CGRectMake(p.x,p.y,0,0);[self.zones addObject:[NSValue valueWithCGRect:self.editRect]];}
    }
    if(self.editIndex>=0 && self.editIndex<(NSInteger)self.zones.count && (pan.state==UIGestureRecognizerStateChanged||pan.state==UIGestureRecognizerStateEnded)){
        CGRect r=self.editRect;
        if(self.editCorner>=0){CGFloat x=self.editCorner&1?CGRectGetMinX(r):CGRectGetMaxX(r),y=self.editCorner&2?CGRectGetMinY(r):CGRectGetMaxY(r);r=CGRectMake(MIN(x,p.x),MIN(y,p.y),fabs(x-p.x),fabs(y-p.y));}
        else {r.origin.x=MAX(0,MIN(1-r.size.width,r.origin.x+p.x-self.touchStart.x));r.origin.y=MAX(0,MIN(1-r.size.height,r.origin.y+p.y-self.touchStart.y));}
        self.zones[self.editIndex]=[NSValue valueWithCGRect:r];self.overlay.zones=self.zones;[self.overlay setNeedsDisplay];
    }
    if(pan.state==UIGestureRecognizerStateEnded||pan.state==UIGestureRecognizerStateCancelled||pan.state==UIGestureRecognizerStateFailed){
        if(self.editIndex>=0 && self.editIndex<(NSInteger)self.zones.count){CGRect r=[self.zones[self.editIndex] CGRectValue];if(r.size.width*size.width<12||r.size.height*size.height<12)[self.zones removeObjectAtIndex:self.editIndex];}
        self.editing=NO;self.statusMessage=nil;[self refresh];[self fetchMap];
    }
}
@end
