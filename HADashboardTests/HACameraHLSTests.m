#import <XCTest/XCTest.h>
#import <AVFoundation/AVFoundation.h>
#import <objc/runtime.h>
#import "HACameraEntityCell.h"
#import "HAConnectionManager.h"
#import "HAEntity.h"
#import "HADashboardConfig.h"
#import "HALovelaceParser.h"

// -----------------------------------------------------------------------
// Issue #10: crash after pressing Home on iOS 10.
//
// Returning to the foreground rebuilds the dashboard twice. The second
// rebuild stopped the camera cell and started a second camera/stream
// request while the first was pending, so both responses reached
// playHLSURL:. The second call released the first AVPlayerLayer while it
// was still KVO-observed, which throws on iOS 10.
// -----------------------------------------------------------------------

typedef void (^HACommandCompletion)(id result, NSError *error);

@interface HACameraEntityCell (HLSTestAccess)
@property (nonatomic, copy) NSString *currentEntityId;
@property (nonatomic, strong) AVPlayer *hlsPlayer;
@property (nonatomic, strong) AVPlayerLayer *hlsPlayerLayer;
@property (nonatomic, assign) BOOL tabletGrid;
@property (nonatomic, assign) BOOL fullscreenPlayback;
@property (nonatomic, strong) HAEntity *previewCamera;
@property (nonatomic, strong) NSTimer *refreshTimer;
- (HAEntity *)liveCamera;
- (void)startHLSStream;
- (void)playHLSURL:(NSURL *)url;
- (void)stopRefresh;
- (void)stopHLSPlayer;
@end

@interface HACameraHLSTests : XCTestCase
@property (nonatomic, strong) HACameraEntityCell *cell;
@property (nonatomic, strong) HAEntity *entity;
@property (nonatomic, strong) NSMutableArray<HACommandCompletion> *capturedCompletions;
@property (nonatomic, assign) IMP originalSendCommand;
@property (nonatomic, strong) NSMutableArray<NSString *> *requestedIds;
@end

@implementation HACameraHLSTests

- (void)setUp {
    [super setUp];
    self.entity = [[HAEntity alloc] initWithDictionary:@{
        @"entity_id": @"camera.front_door", @"state": @"idle",
        @"attributes": @{@"supported_features": @3}
    }];
    self.cell = [[HACameraEntityCell alloc] initWithFrame:CGRectMake(0, 0, 320, 200)];
    self.cell.entity = self.entity;
    self.cell.currentEntityId = self.entity.entityId;

    // Capture camera/stream completions instead of sending them over the WebSocket.
    self.capturedCompletions = [NSMutableArray array];
    NSMutableArray *captured = self.capturedCompletions;
    self.requestedIds = [NSMutableArray array];
    NSMutableArray *ids = self.requestedIds;
    Method method = class_getInstanceMethod([HAConnectionManager class], @selector(sendCommand:completion:));
    self.originalSendCommand = method_setImplementation(method, imp_implementationWithBlock(
        ^(id manager, NSDictionary *command, HACommandCompletion completion) {
            [ids addObject:command[@"entity_id"] ?: @""];
            [captured addObject:[completion copy]];
        }));
}

- (void)tearDown {
    [self.cell stopRefresh];
    Method method = class_getInstanceMethod([HAConnectionManager class], @selector(sendCommand:completion:));
    method_setImplementation(method, self.originalSendCommand);
    self.cell = nil;
    [super tearDown];
}

- (void)testPreviewRoutingAndReturn {
    self.cell.tabletGrid = YES;
    self.cell.previewCamera = [[HAEntity alloc] initWithDictionary:@{
        @"entity_id": @"camera.preview", @"state": @"idle",
        @"attributes": @{@"supported_features": @2}
    }];
    [self.cell startHLSStream];
    XCTAssertEqualObjects(self.requestedIds.lastObject, @"camera.preview");
    [self.cell cancelLoading];
    HACameraEntityCell *viewer = [[HACameraEntityCell alloc] initWithFrame:CGRectMake(0,0,640,480)];
    viewer.fullscreenPlayback = YES;
    [viewer configureWithEntity:self.entity configItem:[[HADashboardConfigItem alloc] init]];
    [viewer startHLSStream];
    XCTAssertEqualObjects(self.requestedIds.lastObject, @"camera.front_door");
    [viewer cancelLoading];
    [self.cell startHLSStream];
    XCTAssertEqualObjects(self.requestedIds.lastObject, @"camera.preview");
    XCTAssertEqual(self.requestedIds.count, 3u);
}

- (void)testGridDoesNotStartMainStreamWithoutPreview {
    HADashboardConfigItem *card = [[HADashboardConfigItem alloc] init];
    card.cardType = @"custom:ipad-camera";
    card.entityId = self.entity.entityId;
    [self.cell configureWithEntity:self.entity configItem:card];
    [self.cell beginLoading];
    XCTAssertNil(self.cell.liveCamera);
    XCTAssertNotNil(self.cell.refreshTimer);
    XCTAssertEqual(self.requestedIds.count, 0u);
    [self.cell cancelLoading];
    XCTAssertNil(self.cell.refreshTimer);
}

- (void)testPreviewConfiguration {
    for (NSString *candidate in @[@"camera.garden_low", @"camera.garden", @"sensor.garden", @"camera.a/b"]) {
        NSDictionary *card = @{@"type":@"custom:ipad-camera", @"entity":@"camera.garden",
                                 @"preview_entity":candidate};
        HALovelaceDashboard *dashboard = [HALovelaceParser parseDashboardFromDictionary:
            @{@"views":@[@{@"title":@"Cameras", @"cards":@[card]}]}];
        HADashboardConfig *config = [HALovelaceParser dashboardConfigFromView:dashboard.views.firstObject columns:3];
        HADashboardConfigItem *item = config.items.firstObject;
        XCTAssertEqualObjects(item.entityId, @"camera.garden");
        if ([candidate isEqualToString:@"camera.garden_low"]) {
            XCTAssertEqualObjects(item.customProperties[@"preview_entity"], candidate);
        } else {
            XCTAssertNil(item.customProperties[@"preview_entity"]);
        }
    }
}

- (NSURL *)streamURL {
    return [NSURL URLWithString:@"http://127.0.0.1:9/api/hls/test/master_playlist.m3u8"];
}

- (void)testSecondPlayReleasesFirstPlayerObservers {
    [self.cell playHLSURL:[self streamURL]];
    AVPlayerLayer *firstLayer = self.cell.hlsPlayerLayer;
    AVPlayerItem *firstItem = self.cell.hlsPlayer.currentItem;
    XCTAssertNotNil(firstLayer);
    XCTAssertNotNil(firstItem);

    [self.cell playHLSURL:[self streamURL]];

    XCTAssertNotEqual(self.cell.hlsPlayerLayer, firstLayer, @"Second play should create a new layer");
    // Removing an observer that is not registered throws, so these only pass
    // once the cell has already detached from the replaced player.
    XCTAssertThrows([firstLayer removeObserver:self.cell forKeyPath:@"readyForDisplay"],
                    @"Cell must stop observing the first AVPlayerLayer when it is replaced");
    XCTAssertThrows([firstItem removeObserver:self.cell forKeyPath:@"status"],
                    @"Cell must stop observing the first AVPlayerItem when it is replaced");
}

- (void)testStaleStreamResponseIgnoredAfterStopRefresh {
    [self.cell startHLSStream];
    XCTAssertEqual(self.capturedCompletions.count, 1u);

    // Dashboard reload: the cell is stopped and immediately reloaded.
    [self.cell stopRefresh];
    [self.cell startHLSStream];
    XCTAssertEqual(self.capturedCompletions.count, 2u, @"Reload should issue a second request");

    NSDictionary *response = @{@"url": [self streamURL].absoluteString};
    self.capturedCompletions[0](response, nil);
    XCTAssertNil(self.cell.hlsPlayer, @"Response to the cancelled request must not start playback");

    self.capturedCompletions[1](response, nil);
    XCTAssertNotNil(self.cell.hlsPlayer, @"Response to the current request should start playback");
}

- (void)testStreamResponseAfterStopRefreshDoesNotPlay {
    [self.cell startHLSStream];
    [self.cell stopRefresh];

    self.capturedCompletions[0](@{@"url": [self streamURL].absoluteString}, nil);
    XCTAssertNil(self.cell.hlsPlayer, @"A stopped cell must not start playback");
}

@end
