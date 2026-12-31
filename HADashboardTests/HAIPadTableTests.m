#import <XCTest/XCTest.h>
#import "HAIPadTableConfig.h"
#import "HAIPadTableCell.h"
#import "HAEntity.h"
#import "HALovelaceParser.h"
#import "HADashboardConfig.h"
#import "HAEntityCellFactory.h"
#import "HAEntityDisplayHelper.h"
#import "HASensorEntityCell.h"
#import "HAGraphCardCell.h"
#import "HAGraphView.h"
#import "HAWeatherEntityCell.h"
#import "HAStrings.h"
#import "HAHistoryManager.h"
#import "HAIPadDetails.h"
#import "HATheme.h"

@interface HAHistoryManager (Sampling364Testing)
+ (NSArray *)parseHistoryData:(NSData *)data maxPoints:(NSUInteger)maxPoints;
@end

@interface HAWeatherEntityCell (Weather361Testing)
- (void)renderForecast:(NSArray *)forecast entity:(HAEntity *)entity;
- (NSString *)actualTemperatureTextForEntity:(HAEntity *)entity decimals:(NSInteger)decimals;
@end

@interface HAGraphCardCell (PowerPrecisionTesting)
- (void)updateStatsFromPoints:(NSArray *)points;
- (void)renderSingleHistoryWithLivePoint;
@end

@interface HAIPadTableTests : XCTestCase
@end
@implementation HAIPadTableTests
- (void)testSavedFloorsBeforeLiveMapAndSelectorSubscriptions {
    NSDictionary *card=[HAIPadTableConfig normalizeCard:@{
        @"type":@"custom:ipad-vacuum", @"entity":@"vacuum.robot",
        @"map_entity":@"camera.live", @"map_select_entity":@"select.floor",
        @"maps":@[@{@"name":@"First", @"entity":@"camera.first"},
                  @{@"name":@"Second", @"entity":@"image.second"},
                  @{@"name":@"Duplicate", @"entity":@"camera.first"},
                  @{@"name":@"Invalid", @"entity":@"camera.foo/bar"},
                  @{@"name":@"Wrong", @"entity":@"sensor.floor"},
                  @{@"name":@"Live", @"entity":@"camera.live"}, NSNull.null]
    }];
    NSArray *choices=[HAIPadTableConfig vacuumMapChoices:card];
    XCTAssertEqualObjects([choices valueForKey:@"entity"], (@[@"camera.first",@"image.second",@"camera.live"]));
    XCTAssertEqualObjects(choices.firstObject[@"name"], @"First");
    XCTAssertTrue([choices.lastObject[@"live"] boolValue]);
    NSArray *ids=[HAIPadTableConfig entityIds:card];
    for (NSString *eid in @[@"camera.first",@"image.second",@"camera.live",@"select.floor"]) {
        XCTAssertTrue([ids containsObject:eid]);
    }
    XCTAssertFalse([ids containsObject:@"sensor.floor"]);
    XCTAssertEqual([HAIPadTableConfig vacuumMapChoices:@{@"map_entity":@"camera.live"}].count, 1u);
}
- (void)testRoomSelectionOrderAndConfirmation {
    NSArray *ids=@[@"a",@"b",@"c",@"d"];
    NSArray *order=[HAIPadTableConfig roomIndices:@[@"d",@"a",@"c",@"d",@"gone"] available:ids];
    XCTAssertEqualObjects(order,(@[@3,@0,@2]));
    NSArray *names=@[@"Прихожая",@"Гардеробная в прихожей"];
    XCTAssertEqualObjects([HAIPadTableConfig numberedRooms:names],@"1. Прихожая\n2. Гардеробная в прихожей");
    XCTAssertEqualObjects([HAIPadTableConfig numberedRooms:@[]],@"");
}
- (void)testMoscowScheduleAtMidnightAndManualChoice {
    NSDictionary *config=@{@"time_zone":@"Europe/Moscow",@"themes":@{@"linen":@{},@"midnight":@{},@"graphite":@{}},
     @"schedule":@[@{@"from":@"23:00",@"theme":@"midnight"},@{@"from":@"07:00",@"theme":@"linen"},
                   @{@"from":@"18:00",@"theme":@"graphite"},@{@"from":@"25:02",@"theme":@"linen"}]};
    HALovelaceDashboard *dashboard=[[HALovelaceDashboard alloc] initWithDictionary:@{@"appearance":config,@"views":@[]}];
    XCTAssertEqualObjects(dashboard.ipadAppearance,config);
    // 2025-01-01 00:00 UTC
    for(NSArray *test in @[@[@0,@"midnight"],@[@239,@"midnight"],@[@240,@"linen"],@[@900,@"graphite"],@[@1200,@"midnight"],@[@1260,@"midnight"]]){
        NSDate *date=[NSDate dateWithTimeIntervalSince1970:1735689600+[test[0] integerValue]*60];
        XCTAssertEqualObjects([HATheme ipadThemeForConfig:config mode:@"auto" date:date],test[1]);
        XCTAssertEqualObjects([HATheme ipadThemeForConfig:config mode:@"linen" date:date],@"linen");
    }
}

- (HAEntity *)entity:(NSString *)eid state:(NSString *)state unit:(NSString *)unit {
    return [[HAEntity alloc] initWithDictionary:@{@"entity_id": eid, @"state": state, @"attributes": @{@"unit_of_measurement": unit}}];
}
- (NSDictionary *)expenseCard {
    return @{@"type": @"custom:ipad-expenses", @"title": @"Расходы", @"electricity_tariff": @9.32, @"gas_tariff": @9.39,
             @"today": @{@"electricity": @"sensor.ed", @"gas": @"sensor.gd"},
             @"month": @{@"electricity": @"sensor.em", @"gas": @"sensor.gm"}};
}
- (void)testWhConversionAndUnroundedTotal {
    NSDictionary *config = [HAIPadTableConfig normalizeCard:[self expenseCard]];
    NSDictionary *entities = @{@"sensor.ed": [self entity:@"sensor.ed" state:@"8811.25" unit:@"Wh"], @"sensor.gd": [self entity:@"sensor.gd" state:@"10.39" unit:@"m³"]};
    NSArray *rows = config[@"rows"];
    NSDictionary *electric = rows[0][@"cells"][0];
    NSNumber *energy = [HAIPadTableConfig numberForSpec:electric[@"value"] entities:entities];
    XCTAssertEqualWithAccuracy(energy.doubleValue, 8.81125, .00001);
    NSNumber *total = [HAIPadTableConfig numberForSpec:rows[2][@"cells"][0][@"value"] entities:entities];
    XCTAssertEqualWithAccuracy(total.doubleValue, 8.81125*9.32+10.39*9.39, .0001);
    XCTAssertNil([HAIPadTableConfig numberForSpec:rows[2][@"cells"][1][@"value"] entities:entities]);
    XCTAssertEqual([HAIPadTableConfig entityIds:config].count, 4u);
}
- (void)testMissingAndUnsupportedEnergyUnitsDoNotBecomeZero {
    NSDictionary *spec = @{@"entity": @"sensor.x", @"unit": @"kWh"};
    NSDictionary *entities = @{@"sensor.x": [self entity:@"sensor.x" state:@"1234" unit:@"W"]};
    XCTAssertNil([HAIPadTableConfig numberForSpec:spec entities:entities]);
    XCTAssertEqualObjects([HAIPadTableConfig textForSpec:spec entities:entities decimals:0], @"—");
}
- (void)testGenericSecondaryDependenciesAndParserRouting {
    NSDictionary *card = @{@"type": @"custom:ipad-table", @"title": @"Сводка", @"headers": @[@"Now", @"Daily"],
                           @"rows": @[@{@"icon": @"mdi:flash", @"cells": @[@{@"entity": @"sensor.power", @"secondary_entity": @"sensor.cost"}, @"sensor.daily"]}]};
    NSDictionary *t = [HAIPadTableConfig normalizeCard:card];
    XCTAssertEqual([HAIPadTableConfig entityIds:t].count, 3u);
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[card];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    XCTAssertEqual(cfg.items.count, 1u);
    XCTAssertEqualObjects(cfg.items.firstObject.cardType, @"ipad-table");
    XCTAssertNotNil(cfg.sections.firstObject.customProperties[@"ipadTable"]);
    XCTAssertEqualObjects([HAEntityCellFactory reuseIdentifierForEntity:nil cardType:@"ipad-table"], @"HAIPadTableCell");
    XCTAssertGreaterThan([HAIPadTableCell preferredHeightForSection:cfg.sections.firstObject width:600], 70);
}
- (void)testGraphAndCameraTypes {
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"custom:ipad-graph", @"title": @"Power", @"hours_to_show": @1000,
                     @"entities": @[@{@"entity": @"sensor.power", @"color": @"#86EFAC"}]},
                   @{@"type": @"custom:ipad-camera", @"entity": @"camera.front"}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    XCTAssertEqual(cfg.items.count, 2u);
    XCTAssertEqualObjects(cfg.items[0].cardType, @"graph");
    XCTAssertEqualObjects(cfg.sections[0].customProperties[@"hours_to_show"], @168);
    XCTAssertEqualObjects(cfg.items[1].entityId, @"camera.front");
    XCTAssertEqualObjects([HAEntityCellFactory reuseIdentifierForEntity:nil cardType:@"custom:ipad-camera"], @"HACameraEntityCell");
}
- (void)testPowerDisplayPrecision {
    HAEntity *power = [self entity:@"sensor.power" state:@"539.599975585938" unit:@"W"];
    NSInteger decimals = [HAEntityDisplayHelper displayDecimalsForUnit:power.unitOfMeasurement configuredDecimals:nil defaultDecimals:2];
    XCTAssertEqual(decimals, 0);
    XCTAssertEqualObjects([HAEntityDisplayHelper formattedStateForEntity:power decimals:decimals], @"540");
    XCTAssertEqualObjects(power.state, @"539.599975585938");
    XCTAssertEqual([HAEntityDisplayHelper displayDecimalsForUnit:@"Вт" configuredDecimals:nil defaultDecimals:2], 0);
    XCTAssertEqual([HAEntityDisplayHelper displayDecimalsForUnit:@"°C" configuredDecimals:nil defaultDecimals:2], 2);
    XCTAssertEqual([HAEntityDisplayHelper displayDecimalsForUnit:@"kWh" configuredDecimals:nil defaultDecimals:2], 2);
    XCTAssertEqual([HAEntityDisplayHelper displayDecimalsForUnit:@"W" configuredDecimals:@1 defaultDecimals:2], 1);
    XCTAssertEqual([HAEntityDisplayHelper displayDecimalsForUnit:@"W" configuredDecimals:@-5 defaultDecimals:2], 0);
    XCTAssertEqual([HAEntityDisplayHelper displayDecimalsForUnit:@"W" configuredDecimals:@99 defaultDecimals:2], 6);
}

- (void)testGraphAndSensorDisplayWholeWatts {
    HAEntity *power = [self entity:@"sensor.power" state:@"539.599975585938" unit:@"W"];
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"custom:ipad-graph", @"title": @"Power", @"entities": @[@"sensor.power"],
                    @"show": @{@"extrema": @YES, @"average": @YES}},
                   @{@"type": @"sensor", @"entity": @"sensor.power"}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    HAGraphCardCell *graph = [[HAGraphCardCell alloc] initWithFrame:CGRectMake(0, 0, 300, 180)];
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": power}];
    XCTAssertEqualObjects([(UILabel *)[graph valueForKey:@"valueLabel"] text], @"540");
    HAGraphView *graphView = [graph valueForKey:@"graphView"];
    XCTAssertEqualObjects(graphView.displayUnit, @"W");
    NSArray *points = @[@{@"value": @327.4, @"timestamp": @1}, @{@"value": @540.2, @"timestamp": @2}];
    [graph updateStatsFromPoints:points];
    NSString *stats = [(UILabel *)[graph valueForKey:@"statsLabel"] text];
    XCTAssertTrue([stats containsString:@"Min: 327"]);
    XCTAssertTrue([stats containsString:@"Avg: 434"]);
    XCTAssertTrue([stats containsString:@"Max: 540"]);
    XCTAssertEqualObjects(points[0][@"value"], @327.4);
    HASensorEntityCell *sensor = [[HASensorEntityCell alloc] initWithFrame:CGRectMake(0, 0, 300, 100)];
    [sensor configureWithEntity:power configItem:cfg.items.lastObject];
    XCTAssertEqualObjects([(UILabel *)[sensor valueForKey:@"valueLabel"] text], @"540");
    HAEntity *missing = [self entity:@"sensor.power" state:@"unavailable" unit:@"W"];
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": missing}];
    XCTAssertEqualObjects([(UILabel *)[graph valueForKey:@"valueLabel"] text], @"unavailable");
}

- (void)testCardDecimalsOverridePassesThroughParser {
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"custom:ipad-graph", @"entities": @[@"sensor.power"], @"decimals": @0},
                   @{@"type": @"sensor", @"entity": @"sensor.other", @"decimals": @0}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    XCTAssertEqualObjects(cfg.sections.firstObject.customProperties[@"decimals"], @0);
    XCTAssertEqualObjects(cfg.items.lastObject.customProperties[@"decimals"], @0);
}

- (void)testSingleGraphLivePointPreservesHistoryAndRejectsStaleState {
    HAEntity *power = [self entity:@"sensor.power" state:@"539.599975585938" unit:@"W"];
    power.lastChanged = @"2026-12-19T11:30:00+00:00";
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"custom:ipad-graph", @"title": @"Power", @"entities": @[@"sensor.power"],
                    @"time_zone": @"Europe/Moscow", @"show": @{@"extrema": @YES, @"average": @YES}}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    HAGraphCardCell *graph = [[HAGraphCardCell alloc] initWithFrame:CGRectMake(0, 0, 300, 180)];
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": power}];
    HAGraphView *view = [graph valueForKey:@"graphView"];
    XCTAssertEqualObjects(view.displayTimeZone.name, @"Europe/Moscow");
    XCTAssertGreaterThan(view.plotRightInset, 0);
    NSDictionary *live = [graph valueForKey:@"latestSinglePoint"];
    XCTAssertNotNil(live);
    double liveTime = [live[@"timestamp"] doubleValue];
    NSArray *history = @[@{@"value": @300, @"timestamp": @(liveTime - 300)},
                         @{@"value": @2400, @"timestamp": @(liveTime - 60)}];
    [graph setValue:history forKey:@"singleHistoryPoints"];
    [graph renderSingleHistoryWithLivePoint];
    XCTAssertEqual(view.dataPoints.count, 3u);
    XCTAssertEqualWithAccuracy([view.dataPoints.lastObject[@"value"] doubleValue], 539.599975585938, .000001);
    XCTAssertEqual(history.count, 2u);
    power.state = @"600.2";
    power.lastChanged = @"2026-12-19T11:30:25+00:00";
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": power}];
    XCTAssertEqual(view.dataPoints.count, 3u);
    XCTAssertEqualWithAccuracy([view.dataPoints.lastObject[@"value"] doubleValue], 600.2, .000001);
    power.state = @"800";
    power.lastChanged = @"2026-12-19T11:29:00+00:00";
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": power}];
    XCTAssertEqualWithAccuracy([view.dataPoints.lastObject[@"value"] doubleValue], 600.2, .000001);
    power.state = @"unavailable";
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": power}];
    XCTAssertEqualObjects(view.dataPoints, history);
}

- (void)testGraphHeaderStyleAndTimeAxis {
    HAEntity *power = [self entity:@"sensor.power" state:@"539.6" unit:@"W"];
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"custom:ipad-graph", @"entities": @[@"sensor.power"],
                    @"show_title": @NO, @"value_alignment": @"right", @"value_font_size": @36,
                    @"unit_font_size": @18, @"hours_to_show": @24}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    HAGraphCardCell *graph = [[HAGraphCardCell alloc] initWithFrame:CGRectMake(0, 0, 300, 180)];
    [graph configureWithSection:cfg.sections.firstObject entities:@{@"sensor.power": power}];
    XCTAssertTrue([(UILabel *)[graph valueForKey:@"nameLabel"] isHidden]);
    XCTAssertEqualWithAccuracy([(UILabel *)[graph valueForKey:@"valueLabel"] font].pointSize, 36, 0.1);
    XCTAssertEqualWithAccuracy([(UILabel *)[graph valueForKey:@"unitLabel"] font].pointSize, 18, 0.1);
    XCTAssertTrue([(NSLayoutConstraint *)[graph valueForKey:@"valueRight"] isActive]);
    XCTAssertEqualObjects([(HAGraphView *)[graph valueForKey:@"graphView"] axisTimeFormat], @"HH:mm");
    [graph prepareForReuse];
    XCTAssertFalse([(UILabel *)[graph valueForKey:@"nameLabel"] isHidden]);
    XCTAssertFalse([(NSLayoutConstraint *)[graph valueForKey:@"valueRight"] isActive]);
}

- (void)testHourlyWeatherLayoutAndNegativeZero {
    HAEntity *weather = [[HAEntity alloc] initWithDictionary:@{@"entity_id": @"weather.test", @"state": @"cloudy", @"attributes": @{@"temperature": @(-0.3), @"temperature_unit": @"°C"}}];
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"weather-forecast", @"entity": @"weather.test", @"show_forecast": @NO,
                    @"forecast_type": @"hourly", @"forecast_layout": @"horizontal",
                    @"forecast_slots": @3, @"time_zone": @"Europe/Moscow"}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    HAWeatherEntityCell *cell = [[HAWeatherEntityCell alloc] initWithFrame:CGRectMake(0, 0, 300, 200)];
    [cell configureWithEntity:weather configItem:cfg.items.firstObject];
    XCTAssertEqualObjects([(UILabel *)[cell valueForKey:@"tempLabel"] text], @"0°C");
    [cell renderForecast:@[@{@"datetime": @"2026-12-19T15:00:00+03:00", @"temperature": @(-0.3), @"condition": @"cloudy"}] entity:weather];
    UIView *container = [cell valueForKey:@"forecastContainer"];
    UIStackView *strip = (UIStackView *)container.subviews.firstObject;
    XCTAssertEqual(strip.axis, UILayoutConstraintAxisHorizontal);
    UIStackView *slot = (UIStackView *)strip.arrangedSubviews.firstObject;
    XCTAssertEqualObjects([(UILabel *)slot.arrangedSubviews.firstObject text], @"15:00");
    XCTAssertEqualObjects([(UILabel *)slot.arrangedSubviews.lastObject text], @"0°C");
}

- (void)testExtensibleExpensesWaterPlaceholderAndTotal {
    NSDictionary *card = @{@"type": @"custom:ipad-expenses", @"resources": @[
        @{@"name": @"Электричество", @"unit": @"kWh", @"tariff": @9.32, @"today": @"sensor.ed", @"month": @"sensor.em"},
        @{@"name": @"Газ", @"unit": @"m³", @"tariff": @9.39, @"today": @"sensor.gd", @"month": @"sensor.gm"},
        @{@"name": @"Вода", @"unit": @"m³", @"icon": @"mdi:water", @"icon_color": @"#38BDF8"}]};
    NSDictionary *config = [HAIPadTableConfig normalizeCard:card];
    NSArray *rows = config[@"rows"];
    XCTAssertEqual(rows.count, 4u);
    NSDictionary *entities = @{@"sensor.ed": [self entity:@"sensor.ed" state:@"8811.25" unit:@"Wh"], @"sensor.gd": [self entity:@"sensor.gd" state:@"10.39" unit:@"m³"]};
    XCTAssertEqualObjects([HAIPadTableConfig textForSpec:rows[2][@"cells"][0][@"value"] entities:entities decimals:0], @"—");
    XCTAssertEqualObjects([HAIPadTableConfig textForSpec:rows[2][@"cells"][0][@"secondary"] entities:entities decimals:0], @"—");
    NSNumber *total = [HAIPadTableConfig numberForSpec:rows[3][@"cells"][0][@"value"] entities:entities];
    XCTAssertEqualWithAccuracy(total.doubleValue, 8.81125*9.32+10.39*9.39, .0001);
    XCTAssertEqual([HAIPadTableConfig entityIds:config].count, 4u);
}
- (void)testWeatherTrendComparisonAndMissingData {
    NSArray *samples = @[@{@"timestamp": @1000, @"attributes": @{@"pressure": @1020, @"pressure_unit": @"hPa", @"humidity": @90, @"wind_speed": @12, @"wind_speed_unit": @"km/h"}}];
    NSDate *target = [NSDate dateWithTimeIntervalSince1970:1000];
    XCTAssertEqualObjects([HAHistoryManager trendForWeatherAttribute:@"pressure" current:@1022 unit:@"hPa" samples:samples target:target threshold:1], @"↑");
    XCTAssertEqualObjects([HAHistoryManager trendForWeatherAttribute:@"humidity" current:@87 unit:nil samples:samples target:target threshold:2], @"↓");
    XCTAssertEqualObjects([HAHistoryManager trendForWeatherAttribute:@"wind_speed" current:@13 unit:@"km/h" samples:samples target:target threshold:2], @"→");
    XCTAssertNil([HAHistoryManager trendForWeatherAttribute:@"pressure" current:@1022 unit:@"mmHg" samples:samples target:target threshold:1]);
    XCTAssertNil([HAHistoryManager trendForWeatherAttribute:@"pressure" current:@1022 unit:@"hPa" samples:@[] target:target threshold:1]);
}
- (void)testWeatherConfigActualAndCompactDetails {
    HAEntity *weather = [[HAEntity alloc] initWithDictionary:@{@"entity_id": @"weather.test", @"state": @"cloudy", @"attributes": @{@"temperature": @0, @"temperature_unit": @"°C", @"humidity": @90}}];
    HALovelaceView *v = [[HALovelaceView alloc] init];
    v.rawCards = @[@{@"type": @"weather-forecast", @"entity": @"weather.test", @"show_forecast": @NO,
                    @"actual_temperature": @{@"entity": @"sensor.outside", @"label": @"Факт", @"font_size": @36}, @"detail_labels": @{@"humidity": @"Вл."}, @"detail_single_line": @YES, @"detail_font_size": @12}];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    HAWeatherEntityCell *cell = [[HAWeatherEntityCell alloc] initWithFrame:CGRectMake(0, 0, 300, 200)];
    [cell configureWithEntity:weather configItem:cfg.items.firstObject];
    UILabel *details = [cell valueForKey:@"detailsLabel"];
    XCTAssertEqual(details.numberOfLines, 1);
    XCTAssertTrue([details.text containsString:@"Вл."]);
    XCTAssertEqualWithAccuracy(details.font.pointSize, 12, 0.1);
    NSString *actual = [cell actualTemperatureTextForEntity:[self entity:@"sensor.outside" state:@"1.4" unit:@"°C"] decimals:1];
    XCTAssertTrue([actual hasSuffix:@"°C"]);
    XCTAssertTrue([actual containsString:@"1"]);
}

- (void)testMalformedTable {
    NSDictionary *c = [HAIPadTableConfig normalizeCard:@{@"type": @"custom:ipad-table", @"rows": @[[NSNull null]], @"headers": @[@4]}];
    XCTAssertEqual([HAIPadTableConfig entityIds:c].count, 0u);
}
- (void)testPanelDependenciesAndEntitylessPlaceholder {
    NSDictionary *card = @{@"type": @"custom:ipad-panel", @"layout": @[
        @{@"height": @90, @"items": @[@{@"kind": @"thermostat", @"entity": @"climate.room", @"actual_entity": @"sensor.room"}, @{@"kind": @"graph", @"series": @[@{@"entity": @"sensor.supply"}, @{@"entity": @"sensor.return"}]}]},
        @{@"height": @100, @"items": @[@{@"kind": @"doors", @"items": @[@{@"entity": @"binary_sensor.door", @"last_opened_entity": @"input_datetime.last_open"}, @{@"entity": @""}]}, @{@"kind": @"progress", @"entity": @"sensor.dishwasher", @"progress_entity": @"sensor.progress"}]}]};
    NSDictionary *config = [HAIPadTableConfig normalizeCard:card];
    XCTAssertTrue([config[@"panel"] boolValue]);
    XCTAssertEqual([HAIPadTableConfig entityIds:config].count, 8u);
    HALovelaceView *v = [[HALovelaceView alloc] init]; v.rawCards = @[card];
    HADashboardConfig *cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    XCTAssertEqual(cfg.items.count, 1u);
    XCTAssertEqualObjects(cfg.items.firstObject.cardType, @"ipad-table");
    XCTAssertEqualWithAccuracy([HAIPadTableCell preferredHeightForSection:cfg.sections.firstObject width:600],212,0.01);
    v.rawCards = @[@{@"type": @"custom:ipad-panel", @"layout": @[@{@"items": @[@{@"kind": @"light", @"entity": @""}]}]}];
    cfg = [HALovelaceParser dashboardConfigFromView:v columns:3];
    XCTAssertEqual(cfg.items.count,1u);
    XCTAssertEqualObjects(cfg.items.firstObject.cardType,@"ipad-table");
}
- (void)testVacuumCardRoutingAndDependencies {
    NSDictionary *card=@{@"type":@"custom:ipad-vacuum",@"entity":@"vacuum.matter",@"map_entity":@"camera.map",@"zone_entity":@"vacuum.dreame",@"last_cleaning_entity":@"sensor.last",@"parameters":@[@{@"entity":@"select.mode"},@{@"entity":@"number.water"},@{@"entity":@"switch.max"}],@"rooms":@[]};
    NSDictionary *cfg=[HAIPadTableConfig normalizeCard:card];
    XCTAssertTrue([cfg[@"vacuum_page"] boolValue]);
    XCTAssertEqual([HAIPadTableConfig entityIds:cfg].count,7u);
    HALovelaceView *view=[HALovelaceView new];view.rawCards=@[card];
    HADashboardConfig *dashboard=[HALovelaceParser dashboardConfigFromView:view columns:3];
    XCTAssertEqual(dashboard.items.count,1u);
    XCTAssertEqualObjects(dashboard.items.firstObject.cardType,@"ipad-table");
    XCTAssertTrue([HAIPadTableConfig vacuumUsesExpandedMap:cfg state:@"cleaning"]);
    XCTAssertTrue([HAIPadTableConfig vacuumUsesExpandedMap:cfg state:@"returning"]);
    XCTAssertTrue([HAIPadTableConfig vacuumUsesExpandedMap:cfg state:@"paused"]);
    XCTAssertFalse([HAIPadTableConfig vacuumUsesExpandedMap:cfg state:@"docked"]);
    XCTAssertFalse([HAIPadTableConfig vacuumUsesExpandedMap:cfg state:@"unavailable"]);
}
- (void)testVacuumZoneCalibration {
    NSArray *points=@[
        @{@"map":@{@"x":@0,@"y":@0},@"vacuum":@{@"x":@1000,@"y":@2000}},
        @{@"map":@{@"x":@100,@"y":@0},@"vacuum":@{@"x":@2000,@"y":@2000}},
        @{@"map":@{@"x":@0,@"y":@100},@"vacuum":@{@"x":@1000,@"y":@1000}}];
    NSArray *zones=[HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.2,@0.5,@0.6]] calibration:points imageWidth:100 imageHeight:100];
    XCTAssertEqualObjects(zones,(@[@[@1100,@1400,@1500,@1800]]));
    XCTAssertNil(([HAIPadTableConfig vacuumZonesForRects:@[@[@0.5,@0.2,@0.1,@0.6]] calibration:points imageWidth:100 imageHeight:100]));
    XCTAssertNil(([HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.2,@1.5,@0.6]] calibration:points imageWidth:100 imageHeight:100]));
    XCTAssertNil(([HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.2,@0.5,@0.6]] calibration:@[] imageWidth:100 imageHeight:100]));
    NSArray *rotated=@[points[0],@{@"map":@{@"x":@100,@"y":@0},@"vacuum":@{@"x":@1000,@"y":@3000}},@{@"map":@{@"x":@0,@"y":@100},@"vacuum":@{@"x":@2000,@"y":@2000}}];
    XCTAssertEqualObjects(([HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.2,@0.5,@0.6]] calibration:rotated imageWidth:100 imageHeight:100]),(@[@[@1200,@2100,@1600,@2500]]));
    NSArray *skewed=@[points[0],points[1],@{@"map":@{@"x":@0,@"y":@100},@"vacuum":@{@"x":@1100,@"y":@1000}}];
    XCTAssertNil(([HAIPadTableConfig vacuumZonesForRects:@[@[@0.1,@0.2,@0.5,@0.6]] calibration:skewed imageWidth:100 imageHeight:100]));
}
- (void)testDishwasherPhaseAndAdjustableRowWidth {
    NSDictionary *item=@{@"kind":@"progress",@"entity":@"sensor.operation",@"phase_entity":@"sensor.phase",@"progress_entity":@"sensor.progress",@"active_states":@[@"run",@"running"],@"state_labels":@{@"ready":@"Готова",@"run":@"Работает"},@"phase_labels":@{@"cleaning":@"Мойка"},@"value_font_size":@36};
    NSDictionary *card=@{@"type":@"custom:ipad-panel",@"layout":@[@{@"height":@100,@"width_percent":@80,@"items":@[item]},@{@"items":@[item]}]};
    NSDictionary *config=[HAIPadTableConfig normalizeCard:card];
    XCTAssertEqualObjects(config[@"layout"][0][@"width_percent"],@80);
    XCTAssertEqualObjects(config[@"layout"][1][@"width_percent"],@100);
    XCTAssertEqualObjects([HAIPadTableConfig entityIds:config],(@[@"sensor.operation",@"sensor.progress",@"sensor.phase"]));
    HAEntity *operation=[self entity:@"sensor.operation" state:@"run" unit:@""];
    HAEntity *phase=[self entity:@"sensor.phase" state:@"cleaning" unit:@""];
    XCTAssertTrue([HAIPadTableConfig progressIsActive:item operation:operation]);
    XCTAssertEqualObjects([HAIPadTableConfig progressStatus:item operation:operation phase:phase],@"Мойка");
    phase.state=@"unavailable";
    XCTAssertEqualObjects([HAIPadTableConfig progressStatus:item operation:operation phase:phase],@"Работает");
    phase.state=@"cleaning"; operation.state=@"ready";
    XCTAssertFalse([HAIPadTableConfig progressIsActive:item operation:operation]);
    XCTAssertEqualObjects([HAIPadTableConfig progressStatus:item operation:operation phase:phase],@"Готова");
    operation.state=@"unavailable";
    XCTAssertEqualObjects([HAIPadTableConfig progressStatus:item operation:operation phase:phase],@"—");
}
- (void)testPanelThermostatLimitsAndMissingTargets {
    HAEntity *e = [[HAEntity alloc] initWithDictionary:@{@"entity_id": @"climate.room", @"state": @"heat", @"attributes": @{@"temperature": @24, @"min_temp": @10, @"max_temp": @24, @"target_temp_step": @0.5, @"supported_features": @1}}];
    XCTAssertEqualObjects([HAIPadTableConfig temperatureTargetForEntity:e direction:1 step:@2], @24);
    XCTAssertEqualObjects([HAIPadTableConfig temperatureTargetForEntity:e direction:-1 step:@2], @23.5);
    e.state = @"unavailable";
    XCTAssertNil([HAIPadTableConfig temperatureTargetForEntity:e direction:1 step:@1]);
    XCTAssertNil([HAIPadTableConfig temperatureTargetForEntity:[self entity:@"sensor.test" state:@"24" unit:@"°C"] direction:1 step:@1]);
}
- (void)testDoorOpeningDoesNotMistakeStartOfHistoryForOpening {
    NSArray *initiallyOpen = @[@{@"state": @"on", @"start": @100}, @{@"state": @"off", @"start": @200}];
    XCTAssertNil([HAIPadTableConfig lastOpeningInSegments:initiallyOpen]);
    NSArray *segments = @[@{@"state": @"off", @"start": @100}, @{@"state": @"on", @"start": @200}, @{@"state": @"off", @"start": @300}, @{@"state": @"unknown", @"start": @400}, @{@"state": @"on", @"start": @500}];
    XCTAssertEqualObjects([HAIPadTableConfig lastOpeningInSegments:segments], @200);
}
- (void)testHistorySamplingRetainsRecordedPeaks {
    NSMutableArray *states=[NSMutableArray array];
    NSDateFormatter *fmt=[NSDateFormatter new];fmt.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];fmt.timeZone=[NSTimeZone timeZoneForSecondsFromGMT:0];fmt.dateFormat=@"yyyy-MM-dd'T'HH:mm:ss'Z'";
    for(NSInteger i=0;i<60;i++){
        NSString *state=i==17?@"79":(i==43?@"28":@"40");
        [states addObject:@{@"state":state,@"last_changed":[fmt stringFromDate:[NSDate dateWithTimeIntervalSince1970:1700000000+i*60]]}];
    }
    NSData *json=[NSJSONSerialization dataWithJSONObject:@[states] options:0 error:nil];
    NSArray *points=[HAHistoryManager parseHistoryData:json maxPoints:12];
    NSArray *values=[points valueForKey:@"value"];
    XCTAssertTrue([values containsObject:@79]); XCTAssertTrue([values containsObject:@28]); XCTAssertLessThanOrEqual(points.count,12u);
}
- (void)testExpensesMonthlyHistoryConfiguration {
    NSDictionary *card=@{@"type":@"custom:ipad-expenses",@"resources":@[@{@"name":@"Электричество",@"unit":@"kWh",@"month":@"sensor.month",@"history_months":@6,@"tariff":@9.32}]};
    NSDictionary *config=[HAIPadTableConfig normalizeCard:card]; NSDictionary *row=[config[@"rows"] firstObject];
    XCTAssertEqualObjects(row[@"history_entity"],@"sensor.month"); XCTAssertEqualObjects(row[@"history_months"],@6); XCTAssertEqualObjects(row[@"history_tariff"],@9.32);
}
- (void)testHistoryRequestTimestampIsExplicitUTC {
    XCTAssertEqualObjects([HAHistoryManager historyTimestampForDate:[NSDate dateWithTimeIntervalSince1970:0]], @"1970-01-01T00:00:00Z");
}
- (void)testCombinedKitchenLightIncludesNightlightDependency {
    NSDictionary *card=@{@"type":@"custom:ipad-panel",@"layout":@[@{@"height":@100,@"items":@[@{@"kind":@"light",@"entity":@"light.kitchen",@"nightlight_entity":@"light.night"}]}]};
    NSDictionary *config=[HAIPadTableConfig normalizeCard:card];
    XCTAssertEqualObjects([HAIPadTableConfig entityIds:config], (@[@"light.kitchen",@"light.night"]));
}
- (void)testConfirmationBackdropDismissesWithoutCallingCommand {
    HAIPadDetails *d=[HAIPadDetails new];
    [d setValue:@{} forKey:@"confirmation"];
    [d setValue:@"Открыть ворота?" forKey:@"sheetTitle"];
    __block NSUInteger commands=0;
    [d setValue:[^{commands++;} copy] forKey:@"confirmAction"];
    d.view.frame=CGRectMake(0,0,1024,768);
    [d viewDidLayoutSubviews];
    UIView *panel=[d valueForKey:@"panel"];
    XCTAssertEqualWithAccuracy(CGColorGetAlpha(panel.backgroundColor.CGColor),1,0.001);
    UIView *hit=[d.view hitTest:CGPointMake(8,8) withEvent:nil];
    XCTAssertTrue([hit isKindOfClass:[UIButton class]]);
    [(UIButton *)hit sendActionsForControlEvents:UIControlEventTouchUpInside];
    [(UIButton *)[panel viewWithTag:102] sendActionsForControlEvents:UIControlEventTouchUpInside];
    XCTAssertEqual(commands,0u);
}

- (void)testDrawerAppearanceAndViewOrder {
    HALovelaceDashboard *d=[HALovelaceParser parseDashboardFromDictionary:@{
        @"title":@"Дом",@"ipad_menu":@{@"width":@300,@"settings_title":@"Настройки"},
        @"views":@[@{@"title":@"Главная",@"path":@"home",@"icon":@"mdi:home"},
                    @{@"title":@"Камеры",@"path":@"cameras",@"icon":@"mdi:cctv"}]}];
    XCTAssertEqualObjects(d.ipadMenu[@"width"],@300);
    XCTAssertEqualObjects(d.views.firstObject.path,@"home");
    XCTAssertEqualObjects(d.views.lastObject.icon,@"mdi:cctv");
    HALovelaceDashboard *malformed=[[HALovelaceDashboard alloc] initWithDictionary:@{@"ipad_menu":@1}];
    XCTAssertEqual(malformed.ipadMenu.count,0u);
}
- (void)testThermostatSummaryRegistersBothLiveSensors {
    NSDictionary *card=@{@"type":@"custom:ipad-panel",@"layout":@[@{@"height":@140,@"items":@[
        @{@"kind":@"thermostat",@"entity":@"climate.room",@"temperature_history":@{
            @"hours_to_show":@24,@"series":@[@{@"entity":@"sensor.supply"},@{@"entity":@"sensor.return"}]}}]}]};
    NSDictionary *config=[HAIPadTableConfig normalizeCard:card];
    XCTAssertEqualObjects([HAIPadTableConfig entityIds:config],(@[@"climate.room",@"sensor.supply",@"sensor.return"]));
    XCTAssertEqual([config[@"layout"] count],1u);
}
- (void)testPowerDetailOptionsSurviveParsing {
    HALovelaceView *v=[HALovelaceView new];
    v.rawCards=@[@{@"type":@"custom:ipad-graph",@"entities":@[@"sensor.power"],
        @"detail_on_tap":@YES,@"detail_hours":@24,@"detail_title":@"Мощность",
        @"detail_appearance":@{@"axis_font_size":@15,@"detail_width_percent":@92}}];
    HADashboardConfig *cfg=[HALovelaceParser dashboardConfigFromView:v columns:3];
    NSDictionary *props=cfg.sections.firstObject.customProperties;
    XCTAssertEqualObjects(props[@"detail_on_tap"],@YES);
    XCTAssertEqualObjects(props[@"detail_hours"],@24);
    XCTAssertEqualObjects(props[@"detail_appearance"][@"axis_font_size"],@15);
}
- (void)testMonthlyDefaultAndAllExpenseRowTapTargets {
    NSDictionary *card=@{@"type":@"custom:ipad-expenses",@"resources":@[
        @{@"name":@"Газ",@"month":@"sensor.gas",@"unit":@"m³"},
        @{@"name":@"Вода",@"unit":@"m³"}],@"history_appearance":@{@"detail_width_percent":@92}};
    NSDictionary *config=[HAIPadTableConfig normalizeCard:card];NSArray *rows=config[@"rows"];
    XCTAssertEqualObjects(rows[0][@"history_months"],@12);
    XCTAssertEqualObjects(rows[1][@"history_entity"],@"");
    XCTAssertEqualObjects(rows[0][@"history_appearance"][@"detail_width_percent"],@92);
    XCTAssertNil(rows[2][@"history_entity"]);
    HALovelaceView *v=[HALovelaceView new];v.rawCards=@[card];
    HADashboardConfig *cfg=[HALovelaceParser dashboardConfigFromView:v columns:3];
    HADashboardConfigSection *section=cfg.sections.firstObject;
    HAIPadTableCell *cell=[[HAIPadTableCell alloc] initWithFrame:CGRectMake(0,0,320,[HAIPadTableCell preferredHeightForSection:section width:320])];
    [cell configureWithSection:section entities:@{}];[cell layoutSubviews];
    NSUInteger targets=0;
    for(UIView *sub in cell.contentView.subviews){
        if(![sub isKindOfClass:[UIButton class]])continue;
        targets++;
        XCTAssertEqualWithAccuracy(CGRectGetWidth(sub.frame),CGRectGetWidth(cell.contentView.bounds),.1);
        CGPoint farRight=CGPointMake(CGRectGetMaxX(sub.frame)-8,CGRectGetMidY(sub.frame));
        XCTAssertTrue([cell.contentView hitTest:farRight withEvent:nil]==sub);
    }
    XCTAssertEqual(targets,2u);
}
- (void)testChartOverlayUsesConfiguredScreenFraction {
    HAIPadDetails *d=[HAIPadDetails new];[d setValue:@{@"detail_width_percent":@92,@"detail_height_percent":@85} forKey:@"chartAppearance"];
    [d setValue:@"История" forKey:@"sheetTitle"];d.view.frame=CGRectMake(0,0,1024,768);[d viewDidLayoutSubviews];
    UIView *panel=[d valueForKey:@"panel"];
    XCTAssertEqualWithAccuracy(panel.bounds.size.width,1024*.92,1);
    XCTAssertEqualWithAccuracy(panel.bounds.size.height,768*.85,1);
    XCTAssertTrue([[d.view hitTest:CGPointMake(2,2) withEvent:nil] isKindOfClass:[UIButton class]]);
}

- (void)testBuild368FocusUsesRealRoomCoordinates {
    NSArray *points=@[
        @{@"map":@{@"x":@0,@"y":@0},@"vacuum":@{@"x":@1000,@"y":@2000}},
        @{@"map":@{@"x":@100,@"y":@0},@"vacuum":@{@"x":@2000,@"y":@2000}},
        @{@"map":@{@"x":@0,@"y":@100},@"vacuum":@{@"x":@1000,@"y":@1000}}];
    NSDictionary *room=@{@"x0":@1100,@"y0":@1400,@"x1":@1500,@"y1":@1800};
    NSDictionary *map=@{@"rooms":@{@"5":room},@"vacuum_position":@{@"x":@1200,@"y":@1600},@"active_segments":@[@5]};
    NSArray *rect=[HAIPadTableConfig vacuumFocusRectForMap:map calibration:points imageWidth:100 imageHeight:100];
    XCTAssertEqual(rect.count,4u);
    if(rect.count==4){
        XCTAssertEqualWithAccuracy([rect[0] doubleValue],.1,.00001);
        XCTAssertEqualWithAccuracy([rect[1] doubleValue],.2,.00001);
        XCTAssertEqualWithAccuracy([rect[2] doubleValue],.4,.00001);
        XCTAssertEqualWithAccuracy([rect[3] doubleValue],.4,.00001);
    }
    NSArray *missing=[HAIPadTableConfig vacuumFocusRectForMap:@{} calibration:points imageWidth:100 imageHeight:100];
    XCTAssertNil(missing);
    NSArray *invalid=[HAIPadTableConfig vacuumFocusRectForMap:map calibration:@[] imageWidth:100 imageHeight:100];
    XCTAssertNil(invalid);
    NSArray *fallback=[HAIPadTableConfig vacuumFocusRectForMap:@{@"rooms":@{@"5":room},@"active_segments":@[@5]} calibration:points imageWidth:100 imageHeight:100];
    XCTAssertEqualObjects(fallback,rect);
    NSDictionary *out=@{@"rooms":@{@"5":@{@"x0":@-10000,@"x1":@-5000,@"y0":@0,@"y1":@100}},@"active_segments":@[@5]};
    NSArray *outside=[HAIPadTableConfig vacuumFocusRectForMap:out calibration:points imageWidth:100 imageHeight:100];
    XCTAssertNil(outside);
}
- (void)testBuild368IndicatorsAndGateDependencies {
    NSDictionary *card=@{@"type":@"custom:ipad-vacuum",@"entity":@"vacuum.test",@"map_entity":@"camera.map",@"indicators":@[@{@"entity":@"sensor.battery"},@{@"entity":@"sensor.area"},@{@"entity":@"sensor.time"},@{@"entity":@"sensor.phase"}]};
    NSDictionary *normalized=[HAIPadTableConfig normalizeCard:card];
    NSArray *ids=[HAIPadTableConfig entityIds:normalized];
    XCTAssertEqual(ids.count,6u);
    XCTAssertTrue([ids containsObject:@"sensor.phase"]);
    NSDictionary *panel=@{@"type":@"custom:ipad-panel",@"layout":@[@{@"height":@100,@"items":@[@{@"kind":@"progress",@"entity":@"sensor.dish"},@{@"kind":@"doors"},@{@"kind":@"action",@"entity":@"switch.gate"},@{@"kind":@"action",@"entity":@"switch.wicket",@"icon_size":@31}]}]};
    NSDictionary *cfg=[HAIPadTableConfig normalizeCard:panel];
    NSArray *items=cfg[@"layout"][0][@"items"];
    XCTAssertEqual(items.count,4u);
    XCTAssertEqualObjects(items[3][@"icon_size"],@31);
    XCTAssertTrue([[HAIPadTableConfig entityIds:cfg] containsObject:@"switch.wicket"]);
}
@end
