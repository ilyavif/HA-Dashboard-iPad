// Native iOS 9-compatible vacuum page; included after HAIPadPanelView.inc.
#import "HAAuthManager.h"
#import <QuartzCore/QuartzCore.h>

@interface HAVacuumMapOverlay : UIView
@property(nonatomic) NSInteger activeZone;
@property(nonatomic) CGFloat mapZoom;
@property(nonatomic,strong) UIColor *highlight;
@property(nonatomic,copy) NSArray<NSValue *> *zones;
@end
@implementation HAVacuumMapOverlay
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx=UIGraphicsGetCurrentContext(); if(!ctx)return;
    CGFloat w=self.bounds.size.width,h=self.bounds.size.height;
    CGFloat zoom=MAX(1,self.mapZoom);
    CGContextSetLineWidth(ctx,2/zoom);
    NSInteger i=0;
    for(NSValue *val in self.zones){
        CGRect n=val.CGRectValue,r=CGRectMake(n.origin.x*w,n.origin.y*h,n.size.width*w,n.size.height*h);
        BOOL active=i==self.activeZone;
        UIColor *color=active?(self.highlight ?: UIColor.cyanColor):UIColor.whiteColor;
        CGContextSetFillColorWithColor(ctx,[color colorWithAlphaComponent:active?.28:.12].CGColor);
        CGContextFillRect(ctx,r);
        CGContextSetStrokeColorWithColor(ctx,color.CGColor);CGContextStrokeRect(ctx,r);
        CGContextSetFillColorWithColor(ctx,color.CGColor);
        if(active)for(int j=0;j<4;j++){
            CGFloat x=(j&1)?CGRectGetMaxX(r):CGRectGetMinX(r),y=(j&2)?CGRectGetMaxY(r):CGRectGetMinY(r);
            CGContextFillEllipseInRect(ctx,CGRectMake(x-7/zoom,y-7/zoom,14/zoom,14/zoom));
        }
        NSString *label=[NSString stringWithFormat:@"%ld",(long)++i];
        NSDictionary *attrs=@{NSFontAttributeName:[UIFont boldSystemFontOfSize:16/zoom],NSForegroundColorAttributeName:UIColor.whiteColor};
        CGSize sz=[label sizeWithAttributes:attrs];
        CGContextSetFillColorWithColor(ctx,[UIColor colorWithWhite:0 alpha:.65].CGColor);
        CGContextFillEllipseInRect(ctx,CGRectMake(CGRectGetMidX(r)-11/zoom,CGRectGetMidY(r)-11/zoom,22/zoom,22/zoom));
        [label drawAtPoint:CGPointMake(CGRectGetMidX(r)-sz.width/2,CGRectGetMidY(r)-sz.height/2) withAttributes:attrs];
    }
}
@end

// Never follow a redirected authenticated map request to any other endpoint.
@interface HAVacuumMapSessionDelegate : NSObject <NSURLSessionTaskDelegate>
@end
@implementation HAVacuumMapSessionDelegate
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task willPerformHTTPRedirection:(NSHTTPURLResponse *)response newRequest:(NSURLRequest *)request completionHandler:(void (^)(NSURLRequest *))completionHandler { completionHandler(nil); }
@end

// Distinct, locally drawn schematic paths. YAML may override with mdi:* glyphs.
static UIImage *VRouteIcon(NSString *kind, CGFloat size, UIColor *color) {
    if(!kind.length || size<=0)return nil;
    UIGraphicsBeginImageContextWithOptions(CGSizeMake(size,size),NO,0);
    CGContextRef ctx=UIGraphicsGetCurrentContext();
    if([kind hasPrefix:@"mdi:"]){
        NSString *glyph=[HAIconMapper glyphForIconName:kind];
        if(glyph.length)[glyph drawInRect:CGRectMake(0,0,size,size) withAttributes:@{NSFontAttributeName:[HAIconMapper mdiFontOfSize:size*.90],NSForegroundColorAttributeName:color}];
    }else{
        NSInteger lanes=[kind isEqual:@"route-fast"]?2:[kind isEqual:@"route-standard"]?3:4;
        if(![@[@"route-fast",@"route-standard",@"route-intensive",@"route-deep"] containsObject:kind]){UIGraphicsEndImageContext();return nil;}
        CGContextScaleCTM(ctx,size/40,size/40);CGContextSetStrokeColorWithColor(ctx,color.CGColor);CGContextSetLineWidth(ctx,2.4);CGContextSetLineCap(ctx,kCGLineCapRound);CGContextSetLineJoin(ctx,kCGLineJoinRound);
        CGFloat left=7,right=33,top=6,bottom=34,step=(right-left)/(lanes-1);
        CGContextMoveToPoint(ctx,left,top);
        for(NSInteger lane=0;lane<lanes;lane++){
            CGFloat x=left+step*lane,y=lane%2?top:bottom;
            CGContextAddLineToPoint(ctx,x,y);
            if(lane+1<lanes)CGContextAddLineToPoint(ctx,x+step,y);
        }
        CGContextStrokePath(ctx);
        if([kind isEqual:@"route-deep"]){CGContextSetLineWidth(ctx,1.7);CGContextMoveToPoint(ctx,5,20);CGContextAddLineToPoint(ctx,35,20);CGContextAddLineToPoint(ctx,30,16);CGContextMoveToPoint(ctx,35,20);CGContextAddLineToPoint(ctx,30,24);CGContextStrokePath(ctx);}
    }
    UIImage *im=UIGraphicsGetImageFromCurrentImageContext();UIGraphicsEndImageContext();return [im imageWithRenderingMode:UIImageRenderingModeAlwaysOriginal];
}

@interface HAIPadVacuumView : UIView <UIScrollViewDelegate>
@property(nonatomic,copy) NSDictionary *config;
@property(nonatomic,strong) UIImageView *mapImage;
@property(nonatomic,copy) NSArray<NSDictionary *> *mapChoices;
@property(nonatomic,assign) NSUInteger mapIndex;
@property(nonatomic,copy) NSString *lastActiveFloor;
@property(nonatomic,assign) NSUInteger mapGeneration;
@property(nonatomic,strong) UIScrollView *mapScroll;
@property(nonatomic,strong) UIView *mapCanvas;
@property(nonatomic,assign) CGSize canvasImageSize;
@property(nonatomic,assign) BOOL manualMap;
@property(nonatomic,assign) BOOL zoneEditMode;
@property(nonatomic,copy) NSArray *lastFocus;
@property(nonatomic,copy) NSDictionary *focusAttributes;
@property(nonatomic,assign) BOOL resetMap;
@property(nonatomic,copy) NSDictionary *focusCalibration;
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
@property(nonatomic,assign) NSInteger priorZone;
@property(nonatomic,assign) NSInteger activeZone;
@property(nonatomic,assign) NSInteger editCorner;
@property(nonatomic,assign) CGPoint touchStart;
@property(nonatomic,assign) CGRect editRect;
@property(nonatomic,assign) BOOL newZone;
@property(nonatomic,assign) CGSize oldSize;
@property(nonatomic,strong) NSDate *lastRoomRequest;
@property(nonatomic,copy) NSString *resolvedZoneEntity;
@property(nonatomic,strong) NSDate *lastFetchAttempt;
@end

@implementation HAIPadVacuumView
- (instancetype)initWithFrame:(CGRect)frame {
    if((self=[super initWithFrame:frame])){
        _activeZone=-1;_zones=[NSMutableArray array];_selectedRooms=[NSMutableOrderedSet orderedSet];_rooms=@[];_mode=@"all";_dirty=YES;
        _mapScroll=[UIScrollView new];_mapScroll.delegate=self;_mapScroll.clipsToBounds=YES;_mapScroll.minimumZoomScale=1;_mapScroll.maximumZoomScale=8;_mapScroll.bouncesZoom=YES;_mapScroll.showsHorizontalScrollIndicator=NO;_mapScroll.showsVerticalScrollIndicator=NO;_mapScroll.accessibilityIdentifier=@"ipad-vacuum-map-scroll";
        if(@available(iOS 11.0,*))_mapScroll.contentInsetAdjustmentBehavior=UIScrollViewContentInsetAdjustmentNever;
        [self addSubview:_mapScroll];_mapCanvas=[UIView new];[_mapScroll addSubview:_mapCanvas];
        _mapImage=[UIImageView new];_mapImage.contentMode=UIViewContentModeScaleToFill;_mapImage.clipsToBounds=YES;[_mapCanvas addSubview:_mapImage];
        _overlay=[HAVacuumMapOverlay new];_overlay.backgroundColor=[UIColor clearColor];_overlay.opaque=NO;_overlay.clipsToBounds=YES;
        _overlay.accessibilityIdentifier=@"ipad-vacuum-zone-map";[_mapCanvas addSubview:_overlay];
        _zonePan=[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(editZone:)];
        _zonePan.maximumNumberOfTouches=1;_zonePan.enabled=NO;[_overlay addGestureRecognizer:_zonePan];
        _chrome=[UIView new];[self addSubview:_chrome];
        [self bringSubviewToFront:_mapScroll];
        UITapGestureRecognizer *doubleTap=[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(fitMap:)];doubleTap.numberOfTapsRequired=2;[_mapScroll addGestureRecognizer:doubleTap];
        UITapGestureRecognizer *pick=[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(pickZone:)];
        [pick requireGestureRecognizerToFail:doubleTap];
        [_overlay addGestureRecognizer:pick];
        _resetMap=YES;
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
        self.mapChoices=[HAIPadTableConfig vacuumMapChoices:config];
        self.mapIndex=0;
        self.lastActiveFloor=nil;
        self.mapGeneration++;
        [self.mapTask cancel];self.mapTask=nil;self.mapImage.image=nil;self.mapUpdated=nil;self.lastFetchAttempt=nil;self.frameCalibration=nil;
        [self.zones removeAllObjects];[self.selectedRooms removeAllObjects];self.mode=@"all";self.roomsRequested=NO;self.rooms=@[];self.lastRoomRequest=nil;
        self.statusMessage=nil;self.resolvedZoneEntity=nil;self.manualMap=NO;self.resetMap=YES;self.lastFocus=nil;self.focusAttributes=nil;self.zoneEditMode=NO;
    }
    self.config=config;[self refresh];[self startPolling];
}
- (void)setPageVisible:(BOOL)visible {
    self.visible=visible;
    if(visible){[self refresh];[self startPolling];}
    else { self.mapIndex=0;self.mapGeneration++;[self.mapTask cancel];self.mapTask=nil;self.mapUpdated=nil;self.lastFetchAttempt=nil;self.frameCalibration=nil;self.mapImage.image=nil;[self.zones removeAllObjects];self.mode=@"all";[self.selectedRooms removeAllObjects];self.editing=NO;self.zonePan.enabled=NO;self.overlay.userInteractionEnabled=NO;self.manualMap=NO;self.resetMap=YES;self.lastFocus=nil;self.focusAttributes=nil;self.zoneEditMode=NO; }
}
- (void)didMoveToWindow {
    [super didMoveToWindow];
    if(self.window){
        for(UIView *v=self.superview;v;v=v.superview)for(UIGestureRecognizer *g in v.gestureRecognizers)if([g isKindOfClass:[UIScreenEdgePanGestureRecognizer class]] && [(UIScreenEdgePanGestureRecognizer *)g edges]==UIRectEdgeLeft){
            [self.mapScroll.panGestureRecognizer requireGestureRecognizerToFail:g];[self.zonePan requireGestureRecognizerToFail:g];
        }
        [self setPageVisible:YES];
    }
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
- (NSDictionary *)selectedMapChoice {
    if (self.expanded || self.mapIndex >= self.mapChoices.count) return nil;
    return self.mapChoices[self.mapIndex];
}
- (NSString *)displayedMapID {
    return [self selectedMapChoice][@"entity"] ?: PString(self.config[@"map_entity"]);
}
- (NSString *)previewFloor {
    NSDictionary *choice = [self selectedMapChoice];
    return [choice[@"live"] boolValue] ? nil : choice[@"name"];
}
- (BOOL)floorMatchesRobot {
    NSString *floorName = [self previewFloor];
    if (!floorName.length) return YES;
    return [PLive(PString(self.config[@"map_select_entity"])).state isEqual:floorName];
}
- (void)discardMapFrame {
    self.mapGeneration++;
    [self.mapTask cancel];
    self.mapTask=nil;
    self.mapImage.image=nil;
    self.mapUpdated=nil;
    self.lastFetchAttempt=nil;
    self.frameCalibration=nil;
    self.focusAttributes=nil;
    self.focusCalibration=nil;
    self.lastFocus=nil;
    self.manualMap=NO;
    self.resetMap=YES;
    self.editing=NO;
    self.zoneEditMode=NO;
    self.activeZone=-1;
    [self.zones removeAllObjects];
    [self.selectedRooms removeAllObjects];
    self.mode=@"all";
    self.statusMessage=nil;
}
- (void)fetchMap {
    if(self.mapTask || self.editing)return;
    NSString *eid=[self displayedMapID];HAEntity *map=PLive(eid);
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
    NSUInteger generation = self.mapGeneration;
    NSDictionary *before=[self calibrationForMap:map],*config=self.config;
    __weak typeof(self) weak=self;
    __block __weak NSURLSessionDataTask *weakTask=nil;
    NSURLSessionDataTask *task=[self.session dataTaskWithRequest:req completionHandler:^(NSData *data,NSURLResponse *resp,NSError *error){
        UIImage *im=(!error && [resp isKindOfClass:[NSHTTPURLResponse class]] && [(NSHTTPURLResponse *)resp statusCode]==200 && data.length<=20*1024*1024)?[UIImage imageWithData:data]:nil;
        dispatch_async(dispatch_get_main_queue(),^{
            HAIPadVacuumView *s=weak; if(!s || s.mapGeneration!=generation || !weakTask || s.mapTask!=weakTask || ![[s displayedMapID] isEqual:eid])return;s.mapTask=nil;
            if(![s.config isEqual:config] || ![s isActuallyVisible] || s.editing || !im || !PLive(eid))return;
            NSDictionary *after=[s calibrationForMap:PLive(eid)];
            NSDictionary *cal=before && [before isEqual:after]?before:nil;
            if(s.zones.count && (!cal || ![s.frameCalibration isEqual:cal] || !CGSizeEqualToSize(s.mapImage.image.size,im.size))){
                [s.zones removeAllObjects];s.statusMessage=@"Карта изменилась. Выберите зоны заново.";
            }
            s.frameCalibration=cal;s.focusAttributes=cal?[PLive(eid).attributes copy]:nil;
            s.mapImage.image=im;s.mapUpdated=[NSDate date];[s refresh];
        });
    }];weakTask=task;self.mapTask=task;[task resume];
}
- (BOOL)mapFresh {
    CGFloat interval=PSize([self appearance],self.expanded?@"active_refresh_seconds":@"idle_refresh_seconds",self.expanded?2:15,1,120);
    return self.mapUpdated && -self.mapUpdated.timeIntervalSinceNow<MAX(15,interval*3) && PLive([self displayedMapID]);
}
- (NSArray *)zoneData {
    if(![self mapFresh] || !self.frameCalibration || ![self.frameCalibration isEqual:[self calibrationForMap:PLive([self displayedMapID])]])return nil;
    UIImage *im=self.mapImage.image;if(!im || !im.CGImage || im.imageOrientation!=UIImageOrientationUp)return nil;
    NSMutableArray *rects=[NSMutableArray array];for(NSValue *v in self.zones){CGRect r=v.CGRectValue;[rects addObject:@[@(CGRectGetMinX(r)),@(CGRectGetMinY(r)),@(CGRectGetMaxX(r)),@(CGRectGetMaxY(r))]];}
    return [HAIPadTableConfig vacuumZonesForRects:rects calibration:self.frameCalibration[@"points"] imageWidth:CGImageGetWidth(im.CGImage) imageHeight:CGImageGetHeight(im.CGImage)];
}
- (BOOL)canZone {
    if (![self floorMatchesRobot]) return NO;
    UIImage *im=self.mapImage.image;if(!im.CGImage || im.imageOrientation!=UIImageOrientationUp)return NO;
    return [PLive([self zoneEntity]).domain isEqual:@"vacuum"] && [self mapFresh] && self.frameCalibration && [self.frameCalibration isEqual:[self calibrationForMap:PLive([self displayedMapID])]] && [HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.1,@0.9,@0.9]] calibration:self.frameCalibration[@"points"] imageWidth:CGImageGetWidth(im.CGImage) imageHeight:CGImageGetHeight(im.CGImage)].count>0;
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
- (NSArray<NSString *> *)selectedRoomNames {
    NSMutableArray *names=[NSMutableArray array];
    for(NSString *rid in self.selectedRooms){
        NSString *name=nil;for(id raw in self.rooms){NSDictionary *r=PDict(raw);if([r[@"id"] isEqual:rid]){name=PString(r[@"name"]);break;}}
        [names addObject:name.length?name:rid];
    }
    return names;
}
- (void)chooseRooms {
    NSMutableArray *names=[NSMutableArray array],*ids=[NSMutableArray array];
    for(id raw in self.rooms){NSDictionary *r=PDict(raw);NSString *eid=PString(r[@"id"]);if(!eid.length || [ids containsObject:eid])continue; [ids addObject:eid];[names addObject:PString(r[@"name"]) ?: eid];}
    if(!names.count){self.statusMessage=@"Нет сопоставленных комнат Matter. Проверьте настройки сущности HA.";[self refresh];return;}
    __weak typeof(self) weak=self;
    [HAIPadDetails chooseMultipleFrom:self title:@"Комнаты уборки" choices:names ordered:[HAIPadTableConfig roomIndices:self.selectedRooms.array available:ids] appearance:PDict(self.config[@"room_picker"]) action:^(NSArray<NSNumber *> *indices){
        HAIPadVacuumView *s=weak;if(!s || ![s robot] || s.expanded || [HAIPadTableConfig vacuumUsesExpandedMap:s.config state:[s robot].state])return;
        [s.selectedRooms removeAllObjects];for(NSNumber *idx in indices)if(idx.unsignedIntegerValue<ids.count)[s.selectedRooms addObject:ids[idx.unsignedIntegerValue]];
        [s.zones removeAllObjects];s.mode=@"rooms";s.zoneEditMode=NO;s.statusMessage=nil;[s refresh];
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
    NSUInteger generation=self.mapGeneration;
    if ([kind isEqual:@"start"] && ![self floorMatchesRobot]) return;
    HAEntity *robot=[self robot];if(!robot || self.commandPending)return;
    NSString *state=robot.state,*mode=self.mode;
    NSString *domain=@"vacuum",*service=@"start",*eid=robot.entityId,*title=@"Начать уборку?",*button=@"Старт",*message=@"Уборка всей квартиры.";NSDictionary *data=@{};
    if([kind isEqual:@"pause"]){if(![state isEqual:@"cleaning"])return;service=@"pause";title=@"Приостановить уборку?";button=@"Пауза";message=@"Пылесос остановит уборку.";}
    else if([kind isEqual:@"dock"]){if([state isEqual:@"docked"]||[state isEqual:@"returning"])return;service=@"return_to_base";title=@"Вернуть пылесос на базу?";button=@"На базу";message=@"Текущая уборка будет завершена.";}
    else if([state isEqual:@"paused"]){title=@"Продолжить уборку?";button=@"Продолжить";message=@"Продолжить текущую программу.";}
    else if([@[@"docked",@"idle"] containsObject:state]){
        if([mode isEqual:@"rooms"]){if(!self.selectedRooms.count)return;service=@"clean_area";data=@{@"cleaning_area_id":self.selectedRooms.array};message=[HAIPadTableConfig numberedRooms:[self selectedRoomNames]];}
        else if([mode isEqual:@"zones"]){if(self.editing)return;NSArray *z=[self zoneData];if(!z.count || ![self canZone])return;domain=PString(self.config[@"zone_domain"]) ?: @"dreame_vacuum";service=PString(self.config[@"zone_service"]) ?: @"vacuum_clean_zone";eid=[self zoneEntity];data=@{PString(self.config[@"zone_data_key"]) ?: @"zone":z};message=[NSString stringWithFormat:@"Выбрано зон: %lu",(unsigned long)z.count];}
    }else return;
    if(!eid.length)return;
    NSString *expectedState=[state copy],*expectedMode=[mode copy];NSDictionary *config=self.config;
    NSDictionary *cal=self.frameCalibration;NSArray *zones=[self.zones copy];NSArray *rooms=self.selectedRooms.array;
    __weak typeof(self) weak=self;
    void (^commit)(void)=^{
        HAIPadVacuumView *s=weak;HAEntity *live=[s robot];
        if(!s || ![s.config isEqual:config] || ![live.state isEqual:expectedState] || ![s.mode isEqual:expectedMode] || !PLive(eid))return;
        if([kind isEqual:@"start"] && (generation!=s.mapGeneration || ![s floorMatchesRobot]))return;
        if([service isEqual:@"clean_area"] && ![s.selectedRooms.array isEqual:rooms])return;
        if(s.editing)return;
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
- (void)activatePreviewFloor {
    NSString *name = [self previewFloor];
    NSString *eid = PString(self.config[@"map_select_entity"]);
    if (!name.length || !eid.length || [self floorMatchesRobot] || self.commandPending) return;
    if (![@[@"idle",@"docked"] containsObject:[self robot].state ?: @""]) return;
    NSUInteger generation = self.mapGeneration;
    __weak typeof(self) weak = self;
    [HAIPadDetails confirmFrom:self title:@"Сменить карту пылесоса?"
        message:[NSString stringWithFormat:@"Выбрать «%@» в Dreame? Уборка не запустится.", name]
        button:@"Выбрать" appearance:[self appearance] action:^{
            HAIPadVacuumView *panel = weak;
            if (!panel || generation != panel.mapGeneration || ![[panel previewFloor] isEqual:name] || [panel floorMatchesRobot]) return;
            if (![@[@"idle",@"docked"] containsObject:[panel robot].state ?: @""]) return;
            [panel applyParameter:@{@"entity":eid} value:name];
        }];
}
- (UIImage *)routeIconFor:(NSDictionary *)p state:(NSString *)state {
    if(!state.length)return nil;
    NSString *kind=PString(PDict(p[@"option_icons"])[state]) ?: PString(PDict(p[@"option_icons"])[state.lowercaseString]);
    if(!kind && PFlag(p,@"route_icons",NO)){
        NSDictionary *icons=@{@"quick":@"route-fast",@"fast":@"route-fast",@"standard":@"route-standard",@"intensive":@"route-intensive",@"deep":@"route-deep",@"deep_cleaning":@"route-deep"};
        kind=icons[state.lowercaseString];
    }
    return VRouteIcon(kind,PSize(p,@"icon_size",30,14,54),PColor(p,@"icon_color",Color(@"#83CAFF",[UIColor whiteColor])));
}
- (void)parameter:(NSDictionary *)p in:(UIView *)v frame:(CGRect)r {
    NSString *eid=PString(p[@"entity"]);HAEntity *e=PLive(eid);UIColor *fg=[HATheme primaryTextColor],*muted=[HATheme secondaryTextColor];
    UIView *row=[[UIView alloc] initWithFrame:r];row.backgroundColor=PColor(p,@"background_color",PColor([self appearance],@"control_color",Color(@"#353E4B",fg)));row.layer.cornerRadius=PSize(p,@"corner_radius",9,0,20);[v addSubview:row];
    CGFloat font=PSize(p,@"font_size",PSize([self appearance],@"font_size",19,12,30),12,36),w=r.size.width,h=r.size.height;
    fg=PColor(p,@"text_color",fg);muted=PColor(p,@"name_color",muted);
    PLabel(row,PString(p[@"title"]) ?: eid,CGRectMake(10,2,w-20,h*.43),PSize(p,@"name_font_size",font*.83,10,30),muted,NSTextAlignmentLeft);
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
        NSArray *options=PArray(e.attributes[@"options"]);
        HAPanelButton *b=PButton(row,[NSString stringWithFormat:@"%@  ▾",state],CGRectMake(6,h*.43,w-12,h*.52),fg,enabled&&options.count,^{
            HAIPadVacuumView *s=weak;if(!s)return;NSMutableArray *labels=[NSMutableArray array],*icons=[NSMutableArray array];
            for(NSString *o in options){
                NSString *label=PString(PDict(p[@"state_labels"])[o]) ?: o;
                if([labels containsObject:label])label=[NSString stringWithFormat:@"%@ (%@)",label,o];
                [labels addObject:label];[icons addObject:[s routeIconFor:p state:o] ?: (id)[NSNull null]];
            }
            void (^choice)(NSString *)=^(NSString *label){NSUInteger i=[labels indexOfObject:label];if(i<options.count)[weak applyParameter:p value:options[i]];};
            if(PFlag(p,@"route_icons",NO)||PDict(p[@"option_icons"]).count)[HAIPadDetails chooseFrom:s title:PString(p[@"title"]) ?: @"" choices:labels icons:icons selected:[options indexOfObject:e.state] appearance:p action:choice];
            else [HAIPadDetails chooseFrom:s title:PString(p[@"title"]) ?: @"" choices:labels action:choice];
        });
        b.titleLabel.font=[UIFont systemFontOfSize:font weight:UIFontWeightMedium];
        UIImage *im=[self routeIconFor:p state:e.state];if(im){[b setImage:im forState:UIControlStateNormal];b.titleEdgeInsets=UIEdgeInsetsMake(0,8,0,0);b.contentEdgeInsets=UIEdgeInsetsMake(0,10,0,10);}

    }
}
- (UIView *)viewForZoomingInScrollView:(UIScrollView *)scrollView {return scrollView==self.mapScroll?self.mapCanvas:nil;}
- (void)centerMapInsets {
    CGSize vp=self.mapScroll.bounds.size,content=self.mapScroll.contentSize;
    CGFloat x=MAX(0,(vp.width-content.width)/2),y=MAX(0,(vp.height-content.height)/2);
    UIEdgeInsets inset=UIEdgeInsetsMake(y,x,y,x);
    if(!UIEdgeInsetsEqualToEdgeInsets(self.mapScroll.contentInset,inset))self.mapScroll.contentInset=inset;
}
- (void)scrollViewDidZoom:(UIScrollView *)scrollView {if(scrollView==self.mapScroll){[self centerMapInsets];self.overlay.mapZoom=scrollView.zoomScale;[self.overlay setNeedsDisplay];}}
- (void)scrollViewWillBeginDragging:(UIScrollView *)scrollView {if(scrollView==self.mapScroll)self.manualMap=YES;}
- (void)scrollViewWillBeginZooming:(UIScrollView *)scrollView withView:(UIView *)view {if(scrollView==self.mapScroll && scrollView.pinchGestureRecognizer.numberOfTouches>=2)self.manualMap=YES;}
- (void)fitMap:(UITapGestureRecognizer *)gesture {self.manualMap=YES;self.lastFocus=nil;[self.mapScroll setZoomScale:1 animated:YES];}
- (void)resumeFollow {self.manualMap=NO;self.lastFocus=nil;[self refresh];}
- (void)layoutMap:(CGRect)frame {
    UIImage *im=self.mapImage.image;CGSize image=im.size;
    UIScrollView *scroll=self.mapScroll;CGSize oldVP=scroll.bounds.size;
    CGFloat oldZoom=MAX(1,scroll.zoomScale);
    // Store center in image fractions, so changing viewport or bitmap dimensions does not jump.
    CGPoint center=CGPointMake(.5,.5);
    if(scroll.contentSize.width>0 && scroll.contentSize.height>0){
        center.x=MAX(0,MIN(1,(scroll.contentOffset.x+oldVP.width/2)/scroll.contentSize.width));
        center.y=MAX(0,MIN(1,(scroll.contentOffset.y+oldVP.height/2)/scroll.contentSize.height));
    }
    BOOL geometry=self.resetMap || !CGSizeEqualToSize(oldVP,frame.size) || !CGSizeEqualToSize(self.canvasImageSize,image);
    scroll.frame=frame;
    scroll.maximumZoomScale=PSize([self appearance],@"map_max_zoom",8,2,16);
    if(geometry){
        [scroll setZoomScale:1 animated:NO];scroll.contentInset=UIEdgeInsetsZero;
        CGFloat scale=image.width>0&&image.height>0?MIN(frame.size.width/image.width,frame.size.height/image.height):0;
        CGSize fit=scale>0?CGSizeMake(image.width*scale,image.height*scale):frame.size;
        self.mapCanvas.frame=CGRectMake(0,0,MAX(1,fit.width),MAX(1,fit.height));self.mapImage.frame=self.mapCanvas.bounds;self.overlay.frame=self.mapCanvas.bounds;
        scroll.contentSize=self.mapCanvas.bounds.size;self.canvasImageSize=image;
        [scroll setZoomScale:self.resetMap?1:MIN(oldZoom,scroll.maximumZoomScale) animated:NO];[self centerMapInsets];
        CGPoint off=CGPointMake(center.x*scroll.contentSize.width-frame.size.width/2,center.y*scroll.contentSize.height-frame.size.height/2);UIEdgeInsets in=scroll.contentInset;
        off.x=MAX(-in.left,MIN(MAX(-in.left,scroll.contentSize.width-frame.size.width+in.right),off.x));off.y=MAX(-in.top,MIN(MAX(-in.top,scroll.contentSize.height-frame.size.height+in.bottom),off.y));
        scroll.contentOffset=off;self.resetMap=NO;self.lastFocus=nil;
    }
    if(self.expanded && [[self robot].state isEqual:@"cleaning"] && !self.manualMap && PFlag([self appearance],@"map_auto_focus",YES) && [self mapFresh] && im.CGImage && im.imageOrientation==UIImageOrientationUp && self.frameCalibration){
        NSArray *focus=[HAIPadTableConfig vacuumFocusRectForMap:self.focusAttributes calibration:self.frameCalibration[@"points"] imageWidth:CGImageGetWidth(im.CGImage) imageHeight:CGImageGetHeight(im.CGImage)];
        if(focus.count==4 && (![focus isEqual:self.lastFocus] || ![self.focusCalibration isEqual:self.frameCalibration])){
            CGSize fit=self.mapCanvas.bounds.size;
            CGRect r=CGRectMake([focus[0] doubleValue]*fit.width,[focus[1] doubleValue]*fit.height,[focus[2] doubleValue]*fit.width,[focus[3] doubleValue]*fit.height);
            CGFloat margin=PSize([self appearance],@"map_focus_margin",.12,0,.4);
            CGFloat zoom=MAX(1,MIN(scroll.maximumZoomScale,MIN(frame.size.width/(r.size.width*(1+2*margin)),frame.size.height/(r.size.height*(1+2*margin)))));
            CGSize target=CGSizeMake(frame.size.width/zoom,frame.size.height/zoom);
            CGRect visible=CGRectMake(CGRectGetMidX(r)-target.width/2,CGRectGetMidY(r)-target.height/2,target.width,target.height);
            [scroll zoomToRect:visible animated:NO];self.lastFocus=focus;self.focusCalibration=self.frameCalibration;
        }
    }
    self.overlay.zones=self.zones;[self.overlay setNeedsDisplay];
    BOOL editingAllowed=!self.expanded && self.zoneEditMode && [self.mode isEqual:@"zones"] && [self canZone];
    self.overlay.activeZone=editingAllowed?self.activeZone:-1;
    self.overlay.mapZoom=scroll.zoomScale;
    self.overlay.highlight=PColor([self appearance],@"zone_color",Color(@"#60DCCA",UIColor.cyanColor));
    self.overlay.userInteractionEnabled=editingAllowed || (!self.expanded && self.zones.count && [self.mode isEqual:@"zones"]);self.zonePan.enabled=editingAllowed;
    scroll.panGestureRecognizer.minimumNumberOfTouches=editingAllowed?2:1;
    self.mapImage.alpha=[self mapFresh]?1:.45;
}
- (void)renderIndicators:(NSArray *)specs frame:(CGRect)frame {
    if(!specs.count || frame.size.width<20)return;
    UIScrollView *list=[[UIScrollView alloc] initWithFrame:frame];list.showsVerticalScrollIndicator=NO;[self.chrome addSubview:list];
    NSDictionary *a=[self appearance];CGFloat gap=PSize(a,@"indicator_gap",9,0,28),y=0,w=frame.size.width;
    for(id raw in specs){
        NSDictionary *p=PDict(raw);if(!PFlag(p,@"visible",YES)||!PString(p[@"entity"]).length)continue;
        HAEntity *e=PLive(PString(p[@"entity"]));NSNumber *n=PNumber(e.state);
        CGFloat fs=PSize(p,@"font_size",22,10,48),ns=PSize(p,@"name_font_size",13,8,30),is=PSize(p,@"icon_size",24,10,48);
        UIColor *fg=PColor(p,@"color",[HATheme primaryTextColor]);
        if(e){fg=PColor(PDict(p[@"state_colors"]),e.state ?: @"",fg);
            double best=-INFINITY;for(id rawThreshold in PArray(p[@"color_thresholds"])){NSDictionary *threshold=PDict(rawThreshold);NSNumber *v=PNumber(threshold[@"value"]);if(n&&v&&v.doubleValue<=n.doubleValue&&v.doubleValue>=best){best=v.doubleValue;fg=PColor(threshold,@"color",fg);}}
        }else fg=PColor(p,@"unavailable_color",[UIColor grayColor]);
        NSString *name=PString(p[@"name"]) ?: e.friendlyName ?: PString(p[@"entity"]);
        BOOL showName=PFlag(p,@"show_name",NO),showIcon=PFlag(p,@"show_icon",YES)&&PString(p[@"icon"]).length;
        NSString *unit=PString(p[@"unit"]) ?: e.unitOfMeasurement ?: @"";
        NSString *value=e?(n?PFormat(n,(NSInteger)PSize(p,@"decimals",0,0,3),unit):PState(e,p)):@"—";
        CGFloat rh=PSize(p,@"height",MAX(is,fs+5)+(showName?ns+3:0)+4,22,150);
        UIView *row=[[UIView alloc] initWithFrame:CGRectMake(0,y,w,rh)];row.backgroundColor=PColor(p,@"background_color",[UIColor clearColor]);row.layer.cornerRadius=PSize(p,@"corner_radius",6,0,20);[list addSubview:row];
        CGFloat pad=PSize(p,@"padding",3,0,12),left=pad;
        if(showIcon){PIcon(row,PString(p[@"icon"]),CGRectMake(pad,0,is+3,rh),PColor(p,@"icon_color",fg),is);left+=is+7;}
        CGFloat nameH=showName?ns+3:0;
        if(showName)PStyledLabel(row,name,CGRectMake(left,pad,MAX(0,w-left-pad),nameH),ns,PColor(p,@"name_color",[HATheme secondaryTextColor]),NSTextAlignmentLeft,p,@"name_font_weight");
        UILabel *label=PStyledLabel(row,value,CGRectMake(left,pad+nameH,MAX(0,w-left-pad),MAX(0,rh-pad*2-nameH)),fs,fg,NSTextAlignmentLeft,p,@"font_weight");label.numberOfLines=2;
        y+=rh+gap;
    }
    list.contentSize=CGSizeMake(w,y);
}
- (BOOL)trackingIn:(UIView *)v {if([v isKindOfClass:[UIControl class]] && [(UIControl *)v isTracking])return YES;if([v isKindOfClass:[UIScrollView class]] && ([(UIScrollView *)v isDragging] || [(UIScrollView *)v isDecelerating]))return YES;for(UIView *sub in v.subviews)if([self trackingIn:sub])return YES;return NO;}
- (void)layoutSubviews {
    [super layoutSubviews];CGSize size=self.bounds.size;if(self.editing || [self trackingIn:self.chrome] || self.mapScroll.isDragging || self.mapScroll.isDecelerating || self.mapScroll.isZooming || self.mapScroll.isTracking)return;
    if(!self.dirty && CGSizeEqualToSize(self.oldSize,size))return;self.dirty=NO;self.oldSize=size;
    HAEntity *e=[self robot];NSString *state=e.state ?: @"unavailable";
    BOOL expanded=[HAIPadTableConfig vacuumUsesExpandedMap:self.config state:state];
    NSString *activeFloor=PLive(PString(self.config[@"map_select_entity"])).state ?: @"";
    BOOL changedFloor=self.lastActiveFloor && ![self.lastActiveFloor isEqual:activeFloor];
    self.lastActiveFloor=activeFloor;
    if(expanded!=self.expanded || changedFloor){
        self.expanded=expanded;
        [self discardMapFrame];
        if([self isActuallyVisible])[self fetchMap];
    }
    self.expanded=expanded;NSDictionary *a=[self appearance];CGFloat pad=PSize(a,@"padding",12,4,30),gap=PSize(a,@"gap",8,4,20),font=PSize(a,@"font_size",19,12,30),w=size.width-2*pad,h=size.height-2*pad;
    if(w<120||h<180)return;
    CGPoint oldOffset=self.parameterScroll.contentOffset;self.chrome.frame=self.bounds;for(UIView *sub in self.chrome.subviews)[sub removeFromSuperview];
    UIColor *fg=[HATheme primaryTextColor],*muted=[HATheme secondaryTextColor],*blue=[HATheme colorFromStringOrNil:@"$accent"] ?: Color(@"#60A5FA",fg);
    self.backgroundColor=PColor(a,@"background_color",Color(@"#232A35",[UIColor darkGrayColor]));
    PLabel(self.chrome,PString(self.config[@"title"]) ?: @"Пылесос",CGRectMake(pad,pad,w*(expanded?.30:.56),34),font*1.35,fg,NSTextAlignmentLeft);
    NSDictionary *defaults=@{@"docked":@"На базе",@"cleaning":@"Уборка",@"returning":@"Возвращается",@"paused":@"Пауза",@"idle":@"Ожидает",@"error":@"Ошибка",@"unavailable":@"Недоступен"};
    NSNumber *battery=PNumber(PLive(PString(self.config[@"battery_entity"])).state) ?: e.vacuumBatteryLevel;
    NSString *status=PString(PDict(self.config[@"state_labels"])[state]) ?: defaults[state] ?: state;
    if(battery && !PArray(self.config[@"indicators"]).count)status=[NSString stringWithFormat:@"%@ · %@%%",status,PFormat(battery,0,@"")];
    if(!expanded || !PArray(self.config[@"indicators"]).count)PLabel(self.chrome,status,CGRectMake(pad+w*.56,pad,w*.44,34),font,expanded?PGreen():muted,NSTextAlignmentRight);
    if(expanded && !PArray(self.config[@"indicators"]).count){
        NSMutableArray *metrics=[NSMutableArray array];
        for(NSString *key in @[@"cleaning_time_entity",@"cleaned_area_entity"]){
            HAEntity *metric=PLive(PString(self.config[key]));if(metric){NSString *unit=metric.unitOfMeasurement ?: @"";[metrics addObject:[NSString stringWithFormat:@"%@ %@",metric.state,unit]];}
        }
        if(metrics.count)PLabel(self.chrome,[metrics componentsJoinedByString:@" · "],CGRectMake(pad+w*.30,pad,w*.30,34),font*.9,muted,NSTextAlignmentCenter);
    }
    CGFloat header=42,buttonHeight=PSize(a,@"button_height",56,42,90),footer=buttonHeight+gap+25;
    NSArray *indicators=PArray(self.config[@"indicators"]);
    CGFloat mainH=MAX(60,h-header-footer),leftW=expanded?(indicators.count?MIN(w*.34,PSize(a,@"indicator_width",150,65,300)):0):w*PSize(a,@"parameters_width_percent",40,28,58)/100;
    CGFloat mapX=pad+(leftW>0?leftW+gap:0),mapW=w-(leftW>0?leftW+gap:0),mapY=pad+header;
    if(expanded && indicators.count)[self renderIndicators:indicators frame:CGRectMake(pad,mapY,leftW,MAX(0,mainH-46))];
    __weak typeof(self) weak=self;
    if(!expanded){
        UIView *left=[[UIView alloc] initWithFrame:CGRectMake(pad,mapY,leftW,mainH)];[self.chrome addSubview:left];
        NSArray *parameters=PArray(self.config[@"parameters"]);CGFloat rowH=MAX(44,MIN(PSize(a,@"parameter_height",64,44,100),(mainH-gap*(parameters.count))/(parameters.count+1)));
        UIScrollView *scroll=[[UIScrollView alloc] initWithFrame:left.bounds];[left addSubview:scroll];scroll.alwaysBounceVertical=NO;self.parameterScroll=scroll;
        for(UIView *parent=self.superview;parent;parent=parent.superview)for(UIGestureRecognizer *g in parent.gestureRecognizers)
            if([g isKindOfClass:UIScreenEdgePanGestureRecognizer.class] || ([parent.accessibilityIdentifier isEqual:@"ipad-dashboard-root"] && [g isKindOfClass:UIPanGestureRecognizer.class]))[scroll.panGestureRecognizer requireGestureRecognizerToFail:g];
        NSString *modeLabel=[self.mode isEqual:@"zones"]?[NSString stringWithFormat:@"Зоны: %lu",(unsigned long)self.zones.count]:[self.mode isEqual:@"rooms"]?(self.selectedRooms.count?[[self selectedRoomNames] componentsJoinedByString:@", "]:@"Выбрать комнаты"):@"Выбрать комнаты";
        PLabel(scroll,@"Уборка",CGRectMake(8,0,leftW-16,rowH*.4),font*.85,muted,NSTextAlignmentLeft);
        CGFloat roomW=leftW*.74-3,roomFont=PSize(a,@"room_font_size",font,12,28);
        CGFloat labelsHeight=MAX(rowH*.6,ceil([modeLabel boundingRectWithSize:CGSizeMake(MAX(10,roomW-12),CGFLOAT_MAX) options:NSStringDrawingUsesLineFragmentOrigin attributes:@{NSFontAttributeName:[UIFont systemFontOfSize:roomFont weight:UIFontWeightSemibold]} context:nil].size.height)+12);
        HAPanelButton *roomsButton=PButton(scroll,modeLabel,CGRectMake(0,rowH*.4,roomW,labelsHeight),fg,e!=nil && [self floorMatchesRobot],^{[weak chooseRooms];});
        roomsButton.titleLabel.font=[UIFont systemFontOfSize:roomFont weight:UIFontWeightSemibold];roomsButton.titleLabel.numberOfLines=0;roomsButton.titleLabel.textAlignment=NSTextAlignmentCenter;roomsButton.titleLabel.adjustsFontSizeToFitWidth=NO;roomsButton.contentEdgeInsets=UIEdgeInsetsMake(4,6,4,6);
        HAPanelButton *allButton=PButton(scroll,@"Вся",CGRectMake(leftW*.74,rowH*.4,leftW*.26,labelsHeight),fg,e!=nil,^{HAIPadVacuumView *s=weak;s.mode=@"all";s.zoneEditMode=NO;[s.zones removeAllObjects];[s.selectedRooms removeAllObjects];s.statusMessage=nil;[s refresh];});
        UIColor *selectionColor=PColor(a,@"selected_control_color",Color(@"#215F91",blue));if([self.mode isEqual:@"all"])allButton.backgroundColor=selectionColor;else if([self.mode isEqual:@"rooms"]&&self.selectedRooms.count)roomsButton.backgroundColor=selectionColor;
        CGFloat y=rowH*.4+labelsHeight+gap;for(id p in parameters){CGFloat ph=PSize(PDict(p),@"height",rowH,44,130);[self parameter:PDict(p) in:scroll frame:CGRectMake(0,y,leftW,ph)];y+=ph+gap;}scroll.contentSize=CGSizeMake(leftW,y);scroll.contentOffset=CGPointMake(0,MAX(0,MIN(oldOffset.y,y-mainH)));
        NSUInteger count=self.mapChoices.count;
        if (count>1) {
            CGFloat width=(mapW-gap*(count-1))/count;
            for (NSUInteger i=0; i<count; i++) {
                NSDictionary *choice=self.mapChoices[i];
                BOOL current=i==self.mapIndex;
                HAPanelButton *tab=PButton(self.chrome,choice[@"name"],CGRectMake(mapX+i*(width+gap),mapY,width,44),fg,!self.commandPending,^{
                    HAIPadVacuumView *panel=weak;
                    if(!panel || panel.expanded || panel.editing || panel.commandPending || panel.mapIndex==i || i>=panel.mapChoices.count)return;
                    panel.mapIndex=i;
                    [panel discardMapFrame];
                    [panel refresh];
                    [panel fetchMap];
                });
                if(current){
                    tab.backgroundColor=selectionColor;
                    tab.accessibilityTraits |= UIAccessibilityTraitSelected;
                }
            }
            mapY+=44+gap;
            mainH-=44+gap;
        }
        CGFloat bh=44,zoneY=mapY+mainH-bh-28;
        BOOL hasZones=self.zones.count>0 && [self.mode isEqual:@"zones"];
        if(!hasZones)self.activeZone=-1;
        BOOL selected=hasZones && self.activeZone>=0 && self.activeZone<(NSInteger)self.zones.count;
        CGFloat first=hasZones?mapW*.39:mapW;
        if (![self floorMatchesRobot]) {
            HAEntity *selector=PLive(PString(self.config[@"map_select_entity"]));
            BOOL canSwitch=[selector.domain isEqual:@"select"] && [PArray(selector.attributes[@"options"]) containsObject:[self previewFloor]]
                && !self.commandPending && [@[@"idle",@"docked"] containsObject:state];
            NSString *caption=canSwitch ? [NSString stringWithFormat:@"Выбрать «%@» в Dreame",[self previewFloor]] : @"Только просмотр";
            PButton(self.chrome,caption,CGRectMake(mapX,zoneY,mapW,bh),blue,canSwitch,^{[weak activatePreviewFloor];});
        } else PButton(self.chrome,self.zoneEditMode?@"Готово":(hasZones?@"Изменить зоны":@"Выбрать зону"),CGRectMake(mapX,zoneY,first-4,bh),blue,[self canZone],^{
            HAIPadVacuumView *s=weak;s.mode=@"zones";s.zoneEditMode=!s.zoneEditMode;[s.selectedRooms removeAllObjects];
            s.statusMessage=s.zoneEditMode?@"Один палец — зона, два — карта":nil;[s refresh];
        });
        if(hasZones){
            NSString *del=selected?[NSString stringWithFormat:@"× Удалить %ld",(long)self.activeZone+1]:@"Удалить";
            PButton(self.chrome,del,CGRectMake(mapX+first,zoneY,mapW*.32-4,bh),[HATheme destructiveColor],selected && self.zoneEditMode,^{
                HAIPadVacuumView *s=weak;
                if(!s || s.editing || s.activeZone<0 || s.activeZone>=(NSInteger)s.zones.count)return;
                [s.zones removeObjectAtIndex:s.activeZone];s.activeZone=-1;s.statusMessage=nil;[s refresh];
            });
            PButton(self.chrome,@"Сбросить все",CGRectMake(mapX+mapW*.71,zoneY,mapW*.29,bh),fg,YES,^{
                HAIPadVacuumView *s=weak;if(s.editing)return;[s.zones removeAllObjects];s.activeZone=-1;s.zoneEditMode=YES;[s refresh];
            });
        }
        PLabel(self.chrome,[self lastCleaning],CGRectMake(mapX,mapY+mainH-26,mapW,26),font,muted,NSTextAlignmentCenter);
        mainH-=bh+32;
    }
    [self layoutMap:CGRectMake(mapX,mapY,mapW,MAX(1,mainH))];
    
    if(expanded && PFlag(a,@"map_auto_focus",YES)){
        HAPanelButton *follow=PButton(self.chrome,self.manualMap?@"К пылесосу":@"Вся карта",(leftW>0?CGRectMake(pad,mapY+MAX(0,mainH-42),leftW,38):CGRectMake(pad+w*.35,pad,w*.2,34)),blue,YES,^{HAIPadVacuumView *s=weak;if(s.manualMap)[s resumeFollow];else{[s fitMap:nil];[s refresh];}});
        follow.titleLabel.font=[UIFont systemFontOfSize:15 weight:UIFontWeightSemibold];
    }
    CGFloat by=pad+h-footer+25,buttonW=(w-2*gap)/3;BOOL live=e && !self.commandPending;
    BOOL startOK=live && [self floorMatchesRobot] && (e.supportedFeatures&8192) && ([@[@"idle",@"docked",@"paused"] containsObject:state]);
    if(!expanded && [self.mode isEqual:@"rooms"])startOK=startOK && self.selectedRooms.count && (e.supportedFeatures&16384);
    if(!expanded && [self.mode isEqual:@"zones"])startOK=startOK && [self canZone] && [self zoneData].count;
    NSArray *specs=@[@[@"start",[state isEqual:@"paused"]?@"Продолжить":@"Старт",@(startOK),@"#27664A"],@[@"pause",@"Пауза",@(live && (e.supportedFeatures&4) && [state isEqual:@"cleaning"]),@"#80622A"],@[@"dock",@"На базу",@(live && (e.supportedFeatures&16) && ![@[@"docked",@"returning"] containsObject:state]),@"#315B87"]];
    for(NSUInteger i=0;i<specs.count;i++){
        NSArray *s=specs[i];NSDictionary *style=PDict(PDict(self.config[@"buttons"])[s[0]]);BOOL available=[s[2] boolValue];
        UIColor *textColor=PColor(style,@"text_color",[UIColor whiteColor]),*disabled=PColor(a,@"disabled_text_color",Color(@"#858C97",[UIColor grayColor]));
        NSString *label=PString(style[[state isEqual:@"paused"]&&i==0?@"resume_label":@"label"]) ?: s[1];
        HAPanelButton *b=PButton(self.chrome,label,CGRectMake(pad+i*(buttonW+gap),by,buttonW,buttonHeight),textColor,available,^{[weak action:s[0]];});
        b.backgroundColor=available?PColor(style,@"background_color",Color(s[3],fg)):PColor(a,@"disabled_button_color",Color(@"#41464E",[UIColor darkGrayColor]));
        [b setTitleColor:disabled forState:UIControlStateDisabled];b.titleLabel.font=[UIFont boldSystemFontOfSize:PSize(style,@"font_size",font*1.25,12,42)];b.layer.cornerRadius=PSize(style,@"corner_radius",8,0,24);
    }

    NSString *notice=self.statusMessage;
    if(!notice && ![self floorMatchesRobot])notice=@"Для старта выберите активную карту пылесоса";
    if(!notice && ![self mapFresh])notice=@"Ожидание свежей карты Dreame";
    if(!notice && self.expanded && !self.manualMap && PFlag(a,@"map_auto_focus",YES) && !self.lastFocus && [state isEqual:@"cleaning"])notice=@"Нет границ комнаты — доступен ручной масштаб";
    if(!notice && !expanded && ![self canZone] && [self mapFresh])notice=@"Для зон нужна калибровка и сущность Dreame";
    HAEntity *water=PLive(PString(self.config[@"water_warning_entity"]));if(!notice && water && [PArray(self.config[@"water_warning_states"]) containsObject:water.state])notice=@"Недостаточно чистой воды";
    PLabel(self.chrome,notice ?: @"",CGRectMake(pad,by-25,w,24),font*.82,PAmber(),NSTextAlignmentCenter);
    [self bringSubviewToFront:self.mapScroll];
    
}
- (void)pickZone:(UITapGestureRecognizer *)tap {
    if(self.expanded || self.editing || ![self canZone] || !self.zones.count)return;
    CGSize size=self.overlay.bounds.size;if(size.width<=0 || size.height<=0)return;
    CGPoint p=[tap locationInView:self.overlay];p.x/=size.width;p.y/=size.height;
    // Cycle through overlapping rectangles without disturbing drawing order.
    NSInteger count=(NSInteger)self.zones.count;
    for(NSInteger n=1;n<=count;n++){
        NSInteger i=(self.activeZone+n)%count;
        if(!CGRectContainsPoint(self.zones[i].CGRectValue,p))continue;
        self.activeZone=i;self.zoneEditMode=YES;self.statusMessage=nil;[self refresh];return;
    }
}
- (void)editZone:(UIPanGestureRecognizer *)pan {
    CGSize size=self.overlay.bounds.size;if(size.width<=0 || size.height<=0)return;
    CGPoint p=[pan locationInView:self.overlay];
    if(pan.state==UIGestureRecognizerStateBegan){
        if(![self canZone] || !self.zoneEditMode){self.editIndex=-1;return;}
        CGPoint delta=[pan translationInView:self.overlay];p.x-=delta.x;p.y-=delta.y;
    }
    p=CGPointMake(MAX(0,MIN(1,p.x/size.width)),MAX(0,MIN(1,p.y/size.height)));
    if(pan.state==UIGestureRecognizerStateBegan){
        self.priorZone=self.activeZone;self.editing=YES;self.editIndex=-1;self.editCorner=-1;self.newZone=NO;self.touchStart=p;
        CGFloat zoom=MAX(1,self.mapScroll.zoomScale);
        for(NSInteger pass=-1;pass<(NSInteger)self.zones.count;pass++){
            NSInteger i=pass<0?self.activeZone:(NSInteger)self.zones.count-1-pass;
            if(i<0 || i>=(NSInteger)self.zones.count || (pass>=0 && i==self.activeZone))continue;
            CGRect r=self.zones[i].CGRectValue;
            CGFloat best=PSize([self appearance],@"zone_hit_radius",25,16,40);
            BOOL center=CGRectContainsPoint(r,p) && hypot((p.x-CGRectGetMidX(r))*size.width,(p.y-CGRectGetMidY(r))*size.height)*zoom<MIN(12,MIN(r.size.width*size.width,r.size.height*size.height)*zoom*.38);
            if(!center && i==self.activeZone)for(NSInteger j=0;j<4;j++){
                CGFloat x=j&1?CGRectGetMaxX(r):CGRectGetMinX(r),y=j&2?CGRectGetMaxY(r):CGRectGetMinY(r);
                CGFloat dist=hypot((x-p.x)*size.width,(y-p.y)*size.height)*zoom;
                if(dist<best){best=dist;self.editCorner=j;}
            }
            if(self.editCorner>=0 || CGRectContainsPoint(r,p)){self.editIndex=i;self.editRect=r;break;}
        }
        if(self.editIndex<0 && self.zones.count<5){self.newZone=YES;self.editIndex=(NSInteger)self.zones.count;self.editCorner=3;self.editRect=CGRectMake(p.x,p.y,0,0);[self.zones addObject:[NSValue valueWithCGRect:self.editRect]];}
        if(self.editIndex>=0)self.overlay.activeZone=self.activeZone=self.editIndex;
        [self.overlay setNeedsDisplay];
    }
    if(!self.editing)return;
    if(self.editIndex>=0 && self.editIndex<(NSInteger)self.zones.count && (pan.state==UIGestureRecognizerStateChanged||pan.state==UIGestureRecognizerStateEnded)){
        CGRect r=self.editRect;
        if(self.editCorner>=0){
            if(!self.newZone){
                CGFloat cx=self.editCorner&1?CGRectGetMaxX(r):CGRectGetMinX(r),cy=self.editCorner&2?CGRectGetMaxY(r):CGRectGetMinY(r);
                p.x=MAX(0,MIN(1,cx+p.x-self.touchStart.x));p.y=MAX(0,MIN(1,cy+p.y-self.touchStart.y));
            }
            CGFloat x=self.editCorner&1?CGRectGetMinX(r):CGRectGetMaxX(r),y=self.editCorner&2?CGRectGetMinY(r):CGRectGetMaxY(r);r=CGRectMake(MIN(x,p.x),MIN(y,p.y),fabs(x-p.x),fabs(y-p.y));}
        else {r.origin.x=MAX(0,MIN(1-r.size.width,r.origin.x+p.x-self.touchStart.x));r.origin.y=MAX(0,MIN(1-r.size.height,r.origin.y+p.y-self.touchStart.y));}
        self.zones[self.editIndex]=[NSValue valueWithCGRect:r];self.overlay.zones=self.zones;[self.overlay setNeedsDisplay];
    }
    if(pan.state==UIGestureRecognizerStateEnded||pan.state==UIGestureRecognizerStateCancelled||pan.state==UIGestureRecognizerStateFailed){
        if(self.editIndex>=0 && self.editIndex<(NSInteger)self.zones.count){
            CGRect r=[self.zones[self.editIndex] CGRectValue];
            if(pan.state!=UIGestureRecognizerStateEnded || r.size.width*size.width*self.mapScroll.zoomScale<12 || r.size.height*size.height*self.mapScroll.zoomScale<12){self.activeZone=self.priorZone;if(self.newZone)[self.zones removeObjectAtIndex:self.editIndex];else self.zones[self.editIndex]=[NSValue valueWithCGRect:self.editRect];}

        }
        self.editing=NO;self.statusMessage=nil;[self refresh];[self fetchMap];
    }
}
@end
