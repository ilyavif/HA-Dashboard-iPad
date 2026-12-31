#import "HAIPadTableConfig.h"
#import "HAEntity.h"
#import <math.h>

static NSDictionary *Dict(id v) { return [v isKindOfClass:[NSDictionary class]] ? v : @{}; }
static NSArray *Array(id v) { return [v isKindOfClass:[NSArray class]] ? v : @[]; }
static NSString *Str(id v) { return [v isKindOfClass:[NSString class]] ? v : nil; }
static NSNumber *Num(id v) { return [v isKindOfClass:[NSNumber class]] && isfinite([v doubleValue]) ? v : nil; }
static NSDictionary *Spec(id entity, NSString *unit, NSNumber *tariff) {
    if (!Str(entity).length) return @{};
    NSMutableDictionary *s = [@{@"entity": entity} mutableCopy];
    if (unit.length) s[@"unit"] = unit;
    if (tariff) s[@"tariff"] = tariff;
    return s;
}
static NSDictionary *GenericSpec(NSDictionary *cell, NSString *prefix) {
    NSString *(^key)(NSString *) = ^NSString *(NSString *k) { return [prefix stringByAppendingString:k]; };
    NSMutableDictionary *s = [Spec(cell[key(@"entity")], Str(cell[key(@"unit")]), nil) mutableCopy];
    if (s.count == 0) return s;
    if (Str(cell[key(@"unit_label")])) s[@"unit_label"] = cell[key(@"unit_label")];
    if (Str(cell[key(@"color")])) s[@"color"] = cell[key(@"color")];
    if (Num(cell[key(@"decimals")])) s[@"decimals"] = cell[key(@"decimals")];
    return s;
}
@implementation HAIPadTableConfig
+ (NSArray<NSNumber *> *)roomIndices:(NSArray *)selection available:(NSArray *)ids {
    NSMutableOrderedSet *ordered=[NSMutableOrderedSet orderedSet];
    for(NSString *rid in selection){
        NSUInteger index=[ids indexOfObject:rid];
        if(index!=NSNotFound)[ordered addObject:@(index)];
    }
    return ordered.array;
}
+ (NSString *)numberedRooms:(NSArray *)names {
    NSMutableArray *lines=[NSMutableArray array];
    for(NSString *name in names)[lines addObject:[NSString stringWithFormat:@"%lu. %@",(unsigned long)lines.count+1,name]];
    return [lines componentsJoinedByString:@"\n"];
}
+ (BOOL)supportsType:(NSString *)type {
    return [type isEqualToString:@"custom:ipad-table"] || [type isEqualToString:@"custom:ipad-expenses"] || [type isEqualToString:@"custom:ipad-panel"] || [type isEqualToString:@"custom:ipad-vacuum"];
}
+ (NSDictionary *)normalizeCard:(NSDictionary *)card {
    card = Dict(card);
    NSDictionary *appearance = Dict(card[@"appearance"]);
    if ([card[@"type"] isEqual:@"custom:ipad-vacuum"]) {
        NSMutableDictionary *v=[card mutableCopy];
        v[@"vacuum_page"]=@YES;
        v[@"appearance"]=appearance;
        return [v copy];
    }
    if ([card[@"type"] isEqual:@"custom:ipad-panel"]) {
        NSMutableArray *layout = [NSMutableArray array];
        for (id raw in Array(card[@"layout"])) {
            if (layout.count >= 12) break;
            NSDictionary *row = Dict(raw);
            NSMutableArray *items = [NSMutableArray array];
            for (id entry in Array(row[@"items"])) {
                if (items.count >= 6) break;
                NSDictionary *item = Dict(entry);
                if ([@[@"header", @"thermostat", @"graph", @"progress", @"doors", @"switches", @"action", @"light", @"state"] containsObject:Str(item[@"kind"]) ?: @""]) [items addObject:item];
            }
            if (items.count) {
                // Width applies to the whole row, independently of the item weights.
                NSNumber *width = Num(row[@"width_percent"]);
                [layout addObject:@{@"height": @(MAX(44, MIN(320, Num(row[@"height"]) ? [row[@"height"] doubleValue] : 96))),
                                    @"width_percent": @(width ? MAX(35, MIN(100, width.doubleValue)) : 100), @"items": items}];
            }
        }
        return @{@"panel": @YES, @"layout": layout, @"appearance": appearance};
    }
    NSMutableDictionary *a = [@{@"decimals": @0, @"show_resource_names": @YES, @"horizontal_dividers": @YES, @"vertical_dividers": @YES, @"icon_size": @36, @"value_font_size": @30, @"unit_font_size": @15, @"value_color": @"#FFFFFF", @"cost_color": @"#86EFAC", @"title_font_size": @17, @"header_font_size": @17, @"resource_name_font_size": @15, @"cost_font_size": @0, @"cost_unit_font_size": @0, @"row_padding": @14, @"background_color": @""} mutableCopy];
    for (NSString *k in a.allKeys) {
        id v = appearance[k];
        if (([a[k] isKindOfClass:[NSNumber class]] && Num(v)) || ([a[k] isKindOfClass:[NSString class]] && Str(v))) a[k] = v;
    }
    NSMutableArray *headers = [NSMutableArray array];
    NSMutableArray *rows = [NSMutableArray array];
    if ([card[@"type"] isEqual:@"custom:ipad-expenses"]) {
        if (!Num(appearance[@"show_resource_names"])) a[@"show_resource_names"] = @NO;
        NSArray *labels = Array(card[@"headers"]);
        [headers addObjectsFromArray:@[labels.count > 0 && Str(labels[0]) ? labels[0] : @"Сегодня", labels.count > 1 && Str(labels[1]) ? labels[1] : @"За месяц"]];
        NSArray *resources = Array(card[@"resources"]);
        if (resources.count > 0) {
            NSArray<NSMutableArray *> *totals = @[[NSMutableArray array], [NSMutableArray array]];
            NSArray *periods = @[@"today", @"month"];
            for (id raw in resources) {
                if (rows.count >= 11) break;
                NSDictionary *r = Dict(raw);
                NSString *name = Str(r[@"name"]) ?: @"";
                NSString *unit = Str(r[@"unit"]);
                NSString *unitLabel = Str(r[@"unit_label"]) ?: unit;
                NSNumber *tariff = Num(r[@"tariff"]);
                BOOL include = !Num(r[@"include_in_total"]) || [r[@"include_in_total"] boolValue];
                NSMutableArray *cells = [NSMutableArray array];
                for (NSUInteger i = 0; i < periods.count; i++) {
                    id entry = r[periods[i]];
                    NSDictionary *d = Dict(entry);
                    NSString *eid = Str(entry) ?: Str(d[@"entity"]);
                    NSString *costId = Str(d[@"cost_entity"]);
                    NSMutableDictionary *value = [Spec(eid, unit, nil) mutableCopy];
                    if (value.count && unitLabel.length) value[@"unit_label"] = unitLabel;
                    if (Num(r[@"decimals"])) value[@"decimals"] = r[@"decimals"];
                    NSMutableDictionary *cost = [(costId.length ? Spec(costId, @"₽", nil) : (tariff ? Spec(eid, unit, tariff) : @{})) mutableCopy];
                    // Empty, unconfigured resources (e.g. water) do not affect the total.
                    // A configured cost that becomes unavailable makes the total unavailable,
                    // rather than silently presenting an incomplete bill.
                    if (include && cost.count) [totals[i] addObject:[cost copy]];
                    cost[@"color"] = Str(r[@"cost_color"]) ?: a[@"cost_color"];
                    if (Num(r[@"cost_decimals"])) cost[@"decimals"] = r[@"cost_decimals"];
                    if (Str(r[@"value_color"])) value[@"color"] = r[@"value_color"];
                    [cells addObject:@{@"value": value, @"secondary": cost}];
                }
                NSString *historyId=Str(r[@"statistics_entity"]) ?: Str(r[@"month"]) ?: Str(Dict(r[@"month"])[@"entity"]) ?: @"";
                [rows addObject:@{@"name": name, @"icon": Str(r[@"icon"]) ?: @"", @"icon_color": Str(r[@"icon_color"]) ?: @"#FFFFFF", @"cells": cells, @"history_entity":historyId, @"history_unit":unit ?: @"", @"history_months":Num(r[@"history_months"]) ?: @12, @"history_tariff":tariff ?: [NSNull null], @"history_cost_color":Str(r[@"cost_color"]) ?: a[@"cost_color"], @"history_appearance":Dict(r[@"history_appearance"]).count ? Dict(r[@"history_appearance"]) : Dict(card[@"history_appearance"])}];
            }
            NSMutableArray *totalCells = [NSMutableArray array];
            for (NSUInteger i = 0; i < periods.count; i++) {
                NSString *totalId = Str(Dict(card[periods[i]])[@"total"]);
                NSMutableDictionary *total = [(totalId.length ? Spec(totalId, @"₽", nil) : @{@"sum": totals[i], @"unit": @"₽"}) mutableCopy];
                total[@"color"] = Str(appearance[@"total_color"]) ?: a[@"cost_color"];
                [totalCells addObject:@{@"value": total}];
            }
            if (!Num(card[@"show_total"]) || [card[@"show_total"] boolValue]) {
                [rows addObject:@{@"name": Str(card[@"total_label"]) ?: @"Итого", @"always_name": @YES, @"cells": totalCells}];
            }
            return @{@"title": Str(card[@"title"]) ?: @"", @"headers": headers, @"rows": rows, @"appearance": a};
        }
        NSMutableArray *electric = [NSMutableArray array], *gas = [NSMutableArray array], *total = [NSMutableArray array];
        for (NSString *period in @[@"today", @"month"]) {
            NSDictionary *d = Dict(card[period]);
            NSDictionary *ev = Spec(d[@"electricity"], @"kWh", nil);
            NSDictionary *gv = Spec(d[@"gas"], @"m³", nil);
            NSNumber *et = Num(card[@"electricity_tariff"]), *gt = Num(card[@"gas_tariff"]);
            NSDictionary *ec = Str(d[@"electricity_cost"]).length ? Spec(d[@"electricity_cost"], @"₽", nil) : (et ? Spec(d[@"electricity"], @"kWh", et) : @{});
            NSDictionary *gc = Str(d[@"gas_cost"]).length ? Spec(d[@"gas_cost"], @"₽", nil) : (gt ? Spec(d[@"gas"], @"m³", gt) : @{});
            NSDictionary *tc = Str(d[@"total"]).length ? Spec(d[@"total"], @"₽", nil) : @{@"sum": @[ec, gc], @"unit": @"₽"};
            NSMutableDictionary *e = [ev mutableCopy], *g = [gv mutableCopy];
            if (e.count) e[@"unit_label"] = @"кВт·ч";
            NSMutableDictionary *eCost = [ec mutableCopy], *gCost = [gc mutableCopy], *tCost = [tc mutableCopy];
            eCost[@"color"] = a[@"cost_color"]; gCost[@"color"] = a[@"cost_color"]; tCost[@"color"] = a[@"cost_color"];
            [electric addObject:@{@"value": e, @"secondary": eCost}];
            [gas addObject:@{@"value": g, @"secondary": gCost}];
            [total addObject:@{@"value": tCost}];
        }
        [rows addObjectsFromArray:@[
            @{@"name": @"Электричество", @"icon": Str(appearance[@"electricity_icon"]) ?: @"mdi:flash", @"icon_color": Str(appearance[@"electricity_icon_color"]) ?: @"#FBBF24", @"cells": electric},
            @{@"name": @"Газ", @"icon": Str(appearance[@"gas_icon"]) ?: @"mdi:fire", @"icon_color": Str(appearance[@"gas_icon_color"]) ?: @"#FB923C", @"cells": gas},
            @{@"name": Str(card[@"total_label"]) ?: @"Итого", @"always_name": @YES, @"cells": total}
        ]];
    } else {
        for (id v in Array(card[@"headers"])) {
            if (headers.count == 4) break;
            if (Str(v)) [headers addObject:v];
        }
        for (id raw in Array(card[@"rows"])) {
            if (rows.count == 12) break;
            NSDictionary *r = Dict(raw);
            NSMutableArray *cells = [NSMutableArray array];
            for (id item in Array(r[@"cells"])) {
                if (cells.count == headers.count) break;
                NSDictionary *c = Str(item) ? @{@"entity": item} : Dict(item);
                [cells addObject:@{@"value": GenericSpec(c, @""), @"secondary": GenericSpec(c, @"secondary_")}];
            }
            if (!cells.count) continue;
            [rows addObject:@{@"name": Str(r[@"name"]) ?: @"", @"icon": Str(r[@"icon"]) ?: @"", @"icon_color": Str(r[@"icon_color"]) ?: @"#FFFFFF", @"cells": cells}];
        }
    }
    return @{@"title": Str(card[@"title"]) ?: @"", @"headers": headers, @"rows": rows, @"appearance": a};
}
+ (void)collect:(NSDictionary *)spec ids:(NSMutableOrderedSet *)ids {
    NSString *eid = Str(spec[@"entity"]);
    if (eid.length) [ids addObject:eid];
    for (NSDictionary *part in Array(spec[@"sum"])) [self collect:Dict(part) ids:ids];
}
+ (void)collectPanel:(NSDictionary *)item ids:(NSMutableOrderedSet *)ids {
    for (NSString *key in @[@"entity", @"actual_entity", @"indicator_entity", @"progress_entity", @"phase_entity", @"last_opened_entity", @"nightlight_entity"]) {
        NSString *eid = Str(item[key]);
        if (eid.length && [eid rangeOfString:@"."].location != NSNotFound) [ids addObject:eid];
    }
    for (NSString *key in @[@"items", @"series"]) {
        NSUInteger count = 0;
        for (id child in Array(item[key])) {
            if (++count > 8) break;
            // Only one nested level is supported; do not recurse into user data.
            for (NSString *field in @[@"entity", @"actual_entity", @"last_opened_entity"]) {
                NSString *eid = Str(Dict(child)[field]);
                if (eid.length && [eid rangeOfString:@"."].location != NSNotFound) [ids addObject:eid];
            }
        }
    }
    for (id child in Array(Dict(item[@"temperature_history"])[@"series"])) {
        NSString *eid=Str(Dict(child)[@"entity"]);
        if (eid.length && [eid rangeOfString:@"."].location != NSNotFound) [ids addObject:eid];
    }
}
// Keep operation state separate from the phase, including when a phase is unavailable.
+ (BOOL)progressIsActive:(NSDictionary *)config operation:(HAEntity *)operation {
    if (!operation.isAvailable) return NO;
    NSArray *active = Array(config[@"active_states"]);
    if (!active.count) return YES;
    NSString *state = operation.state.lowercaseString ?: @"";
    for (id value in active) if ([Str(value).lowercaseString isEqualToString:state]) return YES;
    return NO;
}
+ (NSString *)progressStatus:(NSDictionary *)config operation:(HAEntity *)operation phase:(HAEntity *)phase {
    if (!operation.isAvailable) return @"—";
    if ([self progressIsActive:config operation:operation] && phase.isAvailable && phase.state.length) {
        NSString *state = phase.state;
        NSDictionary *labels = Dict(config[@"phase_labels"]);
        return Str(labels[state]) ?: Str(labels[state.lowercaseString]) ?: state;
    }
    NSString *state = operation.state ?: @"";
    NSDictionary *labels = Dict(config[@"state_labels"]);
    return Str(labels[state]) ?: Str(labels[state.lowercaseString]) ?: state;
}
+ (NSNumber *)temperatureTargetForEntity:(HAEntity *)entity direction:(NSInteger)direction step:(NSNumber *)configuredStep {
    if (!entity.isAvailable || ![@[@"climate", @"water_heater"] containsObject:entity.domain ?: @""]) return nil;
    NSDictionary *a = entity.attributes;
    NSNumber *features = Num(a[@"supported_features"]);
    if (features && !(features.integerValue & 1)) return nil;
    NSNumber *target = Num(a[@"temperature"]), *lo = Num(a[@"min_temp"]), *hi = Num(a[@"max_temp"]);
    NSNumber *step = Num(a[@"target_temp_step"]) ?: Num(configuredStep);
    if (!target || !lo || !hi || lo.doubleValue >= hi.doubleValue || target.doubleValue < lo.doubleValue || target.doubleValue > hi.doubleValue || direction == 0) return nil;
    double delta = step ? step.doubleValue : ([entity.domain isEqual:@"climate"] ? .5 : 1);
    if (delta <= 0 || !isfinite(delta)) return nil;
    double next = MAX(lo.doubleValue, MIN(hi.doubleValue, target.doubleValue + (direction > 0 ? delta : -delta)));
    return @(round(next * 1000) / 1000);
}
+ (NSNumber *)lastOpeningInSegments:(NSArray *)segments {
    NSNumber *last = nil;
    NSString *previous = nil;
    for (id value in segments) {
        NSDictionary *s = Dict(value);
        NSString *state = Str(s[@"state"]);
        NSNumber *start = Num(s[@"start"]);
        if ([previous isEqual:@"off"] && [state isEqual:@"on"] && start && start.doubleValue > 0) last = start;
        previous = state;
    }
    return last;
}
// Order is intentional. The first saved floor is the initial preview.
// The live camera is always last and is used while the robot is working.
+ (NSArray<NSDictionary *> *)vacuumMapChoices:(NSDictionary *)config {
    NSString *live = Str(config[@"map_entity"]);
    NSMutableSet *seen = [NSMutableSet set];
    NSMutableArray *choices = [NSMutableArray array];
    for (id raw in Array(config[@"maps"])) {
        NSDictionary *entry = Dict(raw);
        NSString *name = Str(entry[@"name"]), *eid = Str(entry[@"entity"]);
        if (!name.length || [eid isEqual:live] || [seen containsObject:eid ?: @""]) continue;
        if (![eid hasPrefix:@"camera."] && ![eid hasPrefix:@"image."]) continue;
        if ([eid rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"abcdefghijklmnopqrstuvwxyz0123456789_."] invertedSet]].location != NSNotFound) continue;
        if ([eid componentsSeparatedByString:@"."].count != 2 || [eid hasSuffix:@"."]) continue;
        [seen addObject:eid];
        [choices addObject:@{@"name":name, @"entity":eid}];
        if (choices.count == 6) break;
    }
    if (live.length) [choices addObject:@{@"name":@"Текущая", @"entity":live, @"live":@YES}];
    return [choices copy];
}

+ (NSArray<NSString *> *)entityIds:(NSDictionary *)config {
    NSMutableOrderedSet *ids = [NSMutableOrderedSet orderedSet];
    if ([config[@"vacuum_page"] boolValue]) {
        for (NSString *key in @[@"entity",@"map_entity",@"map_select_entity",@"zone_entity",@"last_cleaning_entity",@"battery_entity",@"cleaning_time_entity",@"cleaned_area_entity",@"water_warning_entity"]) {
            NSString *eid=Str(config[key]); if(eid.length) [ids addObject:eid];
        }
        for (NSDictionary *map in [self vacuumMapChoices:config]) [ids addObject:map[@"entity"]];
        for (id param in [Array(config[@"parameters"]) arrayByAddingObjectsFromArray:Array(config[@"indicators"])]) {
            NSString *eid=Str(Dict(param)[@"entity"]); if(eid.length) [ids addObject:eid];
        }
        return ids.array;
    }
    if ([config[@"panel"] boolValue]) {
        for (NSDictionary *row in Array(config[@"layout"])) for (NSDictionary *item in Array(row[@"items"])) [self collectPanel:item ids:ids];
        return ids.array;
    }
    for (NSDictionary *row in Array(config[@"rows"])) for (NSDictionary *cell in Array(row[@"cells"])) {
        [self collect:Dict(cell[@"value"]) ids:ids]; [self collect:Dict(cell[@"secondary"]) ids:ids];
    }
    return ids.array;
}
+ (BOOL)vacuumUsesExpandedMap:(NSDictionary *)config state:(NSString *)state {
    NSArray *states=Array(config[@"expanded_states"]);
    if (!states.count) states=@[@"cleaning",@"paused",@"returning"];
    return [states containsObject:state ?: @""];
}
// Rectangle in normalized image coordinates. Find the actual room from robot
// position, preferring active segments if bounding boxes overlap. A lone active
// segment is sufficient when position is missing. Never infer from image colors.
+ (NSArray *)vacuumFocusRectForMap:(NSDictionary *)attributes calibration:(NSArray *)points imageWidth:(double)width imageHeight:(double)height {
    if(points.count<3 || !isfinite(width) || !isfinite(height) || width<=0 || height<=0)return nil;
    double v[3][2],m[3][2];
    for(NSInteger i=0;i<3;i++){
        NSDictionary *p=Dict(points[i]),*vp=Dict(p[@"vacuum"]),*mp=Dict(p[@"map"]);
        for(NSInteger j=0;j<2;j++){NSString *k=j?@"y":@"x"; NSNumber *a=Num(vp[k]),*b=Num(mp[k]);if(!a||!b)return nil;v[i][j]=a.doubleValue;m[i][j]=b.doubleValue;}
    }
    double dx1=v[1][0]-v[0][0],dy1=v[1][1]-v[0][1],dx2=v[2][0]-v[0][0],dy2=v[2][1]-v[0][1],det=dx1*dy2-dx2*dy1;
    if(!isfinite(det)||fabs(det)<1e-8)return nil;
    NSDictionary *pos=Dict(attributes[@"vacuum_position"]);
    if(!pos.count)pos=Dict(attributes[@"robot_position"]);
    NSNumber *px=Num(pos[@"x"]),*py=Num(pos[@"y"]);
    NSArray *active=Array(attributes[@"active_segments"]);
    NSMutableSet *activeIDs=[NSMutableSet set];
    for(id n in active)if([n isKindOfClass:[NSNumber class]]||[n isKindOfClass:[NSString class]])[activeIDs addObject:[n description]];
    NSDictionary *rooms=Dict(attributes[@"rooms"]); NSDictionary *best=nil; double bestScore=INFINITY;
    for(id key in rooms){
        NSDictionary *room=Dict(rooms[key]);
        NSNumber *x0=Num(room[@"x0"]),*x1=Num(room[@"x1"]),*y0=Num(room[@"y0"]),*y1=Num(room[@"y1"]);
        if(!x0||!x1||!y0||!y1)continue;
        double l=MIN(x0.doubleValue,x1.doubleValue),r=MAX(x0.doubleValue,x1.doubleValue),t=MIN(y0.doubleValue,y1.doubleValue),b=MAX(y0.doubleValue,y1.doubleValue);
        BOOL selected=[activeIDs containsObject:[key description]];
        BOOL contains=px&&py&&px.doubleValue>=l&&px.doubleValue<=r&&py.doubleValue>=t&&py.doubleValue<=b;
        if(!contains && !(selected&&activeIDs.count==1))continue;
        double area=(r-l)*(b-t);if(!isfinite(area)||area<=0)continue;
        double score=(contains?0:1e15)+(selected?0:1e12)+area;
        if(score<bestScore){bestScore=score;best=room;}
    }
    if(!best)return nil;
    double lo[2]={INFINITY,INFINITY},hi[2]={-INFINITY,-INFINITY};
    for(NSInteger i=0;i<4;i++){
        double x=[best[(i&1)?@"x1":@"x0"] doubleValue],y=[best[(i&2)?@"y1":@"y0"] doubleValue];
        double u=((x-v[0][0])*dy2-(y-v[0][1])*dx2)/det,z=(dx1*(y-v[0][1])-dy1*(x-v[0][0]))/det;
        for(NSInteger j=0;j<2;j++){double p=(m[0][j]+u*(m[1][j]-m[0][j])+z*(m[2][j]-m[0][j]))/(j?height:width);if(!isfinite(p))return nil;lo[j]=MIN(lo[j],p);hi[j]=MAX(hi[j],p);}
    }
    if(lo[0]<-.05||lo[1]<-.05||hi[0]>1.05||hi[1]>1.05)return nil;
    for(NSInteger j=0;j<2;j++){lo[j]=MAX(0,lo[j]);hi[j]=MIN(1,hi[j]);if(hi[j]-lo[j]<.005)return nil;}
    return @[@(lo[0]),@(lo[1]),@(hi[0]-lo[0]),@(hi[1]-lo[1])];
}
+ (NSArray *)vacuumZonesForRects:(NSArray *)rects calibration:(NSArray *)points imageWidth:(double)width imageHeight:(double)height {
    if (points.count<3 || !isfinite(width) || !isfinite(height) || width<=0 || height<=0 || !rects.count || rects.count>5) return nil;
    double m[3][2],v[3][2];
    for (NSInteger i=0;i<3;i++) {
        NSDictionary *p=Dict(points[i]), *mp=Dict(p[@"map"]), *vp=Dict(p[@"vacuum"]);
        for (NSInteger j=0;j<2;j++) {
            NSString *k=j==0?@"x":@"y"; NSNumber *a=Num(mp[k]), *b=Num(vp[k]);
            if(!a || !b) return nil; m[i][j]=a.doubleValue; v[i][j]=b.doubleValue;
        }
    }
    double dx1=m[1][0]-m[0][0],dy1=m[1][1]-m[0][1],dx2=m[2][0]-m[0][0],dy2=m[2][1]-m[0][1];
    double det=dx1*dy2-dx2*dy1; if(!isfinite(det)||fabs(det)<1e-8)return nil;
    double a[2],b[2];
    for(NSInteger j=0;j<2;j++){
        a[j]=((v[1][j]-v[0][j])*dy2-(v[2][j]-v[0][j])*dy1)/det;
        b[j]=(dx1*(v[2][j]-v[0][j])-dx2*(v[1][j]-v[0][j]))/det;
        if(!isfinite(a[j])||!isfinite(b[j]))return nil;
    }
    // Zone service uses axis-aligned rectangles, never approximate a rotated polygon by its bounding box.
    double eps=1e-6*MAX(MAX(fabs(a[0]),fabs(a[1])),MAX(fabs(b[0]),fabs(b[1])));
    BOOL straight=fabs(a[1])<=eps && fabs(b[0])<=eps && fabs(a[0])>eps && fabs(b[1])>eps;
    BOOL rotated=fabs(a[0])<=eps && fabs(b[1])<=eps && fabs(a[1])>eps && fabs(b[0])>eps;
    if(!straight && !rotated)return nil;
    NSMutableArray *out=[NSMutableArray array];
    for(id raw in rects){
        NSArray *r=Array(raw); if(r.count!=4)return nil;
        for(id n in r) if(!Num(n)||[n doubleValue]<0||[n doubleValue]>1)return nil;
        double x0=[r[0] doubleValue],y0=[r[1] doubleValue],x1=[r[2] doubleValue],y1=[r[3] doubleValue];
        if(x1<=x0||y1<=y0)return nil;
        double lo[2]={INFINITY,INFINITY},hi[2]={-INFINITY,-INFINITY};
        for(NSInteger i=0;i<4;i++){
            double x=(i&1?x1:x0)*width,y=(i&2?y1:y0)*height;
            for(NSInteger j=0;j<2;j++){
                double n=v[0][j]+a[j]*(x-m[0][0])+b[j]*(y-m[0][1]);
                if(!isfinite(n)||fabs(n)>10000000)return nil;
                lo[j]=MIN(lo[j],n);hi[j]=MAX(hi[j],n);
            }
        }
        if(hi[0]-lo[0]<10||hi[1]-lo[1]<10)return nil;
        [out addObject:@[@(llround(lo[0])),@(llround(lo[1])),@(llround(hi[0])),@(llround(hi[1]))]];
    }
    return out;
}
+ (NSNumber *)numberForSpec:(NSDictionary *)spec entities:(NSDictionary<NSString *,HAEntity *> *)entities {
    NSArray *sum = Array(spec[@"sum"]);
    if (sum.count) {
        double result = 0;
        for (NSDictionary *part in sum) {
            NSNumber *n = [self numberForSpec:Dict(part) entities:entities];
            if (!n) return nil;
            result += n.doubleValue;
        }
        return isfinite(result) ? @(result) : nil;
    }
    HAEntity *e = entities[Str(spec[@"entity"]) ?: @""];
    if (!e || !e.isAvailable || !e.state.length) return nil;
    NSScanner *scanner = [NSScanner scannerWithString:e.state];
    double v = 0;
    if (![scanner scanDouble:&v] || !scanner.isAtEnd || !isfinite(v)) return nil;
    NSString *from = e.unitOfMeasurement ?: @"";
    NSString *to = Str(spec[@"unit"]);
    if (to.length && ![from isEqualToString:to]) {
        if ([to isEqualToString:@"kWh"] && ([from isEqualToString:@"Wh"] || [from isEqualToString:@"Вт·ч"])) v /= 1000.0;
        else if ([to isEqualToString:@"Wh"] && [from isEqualToString:@"kWh"]) v *= 1000.0;
        else if ([to isEqualToString:@"kWh"] && [from isEqualToString:@"MWh"]) v *= 1000.0;
        else if ([to isEqualToString:@"kWh"] && ([from isEqualToString:@"кВт·ч"] || [from isEqualToString:@"кВт⋅ч"])) {}
        else if ([to isEqualToString:@"kWh"] || [to isEqualToString:@"Wh"] || [to isEqualToString:@"m³"]) {
            if (![to isEqualToString:@"m³"] || ![from isEqualToString:@"м³"]) return nil;
        }
    }
    NSNumber *tariff = Num(spec[@"tariff"]);
    if (tariff) v *= tariff.doubleValue;
    return isfinite(v) ? @(v) : nil;
}
+ (NSString *)textForSpec:(NSDictionary *)spec entities:(NSDictionary<NSString *,HAEntity *> *)entities decimals:(NSInteger)decimals {
    NSNumber *n = [self numberForSpec:spec entities:entities];
    if (!n) {
        HAEntity *e = entities[Str(spec[@"entity"]) ?: @""];
        if (e.isAvailable && e.state.length && !spec[@"unit"] && !spec[@"tariff"]) return e.state;
        return @"—";
    }
    NSNumberFormatter *f = [[NSNumberFormatter alloc] init];
    f.numberStyle = NSNumberFormatterDecimalStyle;
    NSInteger places = MAX(0, MIN(4, [(Num(spec[@"decimals"]) ?: @(decimals)) integerValue]));
    f.maximumFractionDigits = places;
    f.minimumFractionDigits = places;
    return [f stringFromNumber:n] ?: @"—";
}
+ (NSString *)unitForSpec:(NSDictionary *)spec entities:(NSDictionary<NSString *,HAEntity *> *)entities {
    if (Num(spec[@"tariff"])) return @"₽";
    return Str(spec[@"unit_label"]) ?: Str(spec[@"unit"]) ?: [entities[Str(spec[@"entity"]) ?: @""] unitOfMeasurement] ?: @"";
}
@end
