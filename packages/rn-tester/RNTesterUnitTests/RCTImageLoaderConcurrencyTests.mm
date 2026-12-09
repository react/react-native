/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTBridgeModule.h>
#import <React/RCTImageLoader.h>
#import <React/RCTNetworking.h>
#import <React/RCTURLRequestHandler.h>

@interface RCTImageLoader (Testing)
- (double)maxConcurrentImageLoadsFeatureFlag;
@end

// An image loader with a given value of the `maxConcurrentImageLoadsIOS` feature flag.
@interface RCTImageLoadsTestImageLoader : RCTImageLoader
@property (nonatomic, assign) double flagLoads;
@end

@implementation RCTImageLoadsTestImageLoader

- (double)maxConcurrentImageLoadsFeatureFlag
{
  return _flagLoads;
}

@end

// Records every request it is asked to send and completes them on demand.
@interface RCTImageLoadsTestHandler : NSObject
@property (nonatomic, readonly) NSMutableArray<NSURLRequest *> *startedRequests;
@property (nonatomic, readonly) NSMutableArray<id<RCTURLRequestDelegate>> *delegates;
@property (nonatomic, readonly) NSMutableArray<NSString *> *tokens;
@property (nonatomic, readonly) NSMutableSet<NSString *> *finishedTokens;
@end

@implementation RCTImageLoadsTestHandler

- (instancetype)init
{
  if (self = [super init]) {
    _startedRequests = [NSMutableArray new];
    _delegates = [NSMutableArray new];
    _tokens = [NSMutableArray new];
    _finishedTokens = [NSMutableSet new];
  }
  return self;
}

- (BOOL)canHandleRequest:(NSURLRequest *)request
{
  return [request.URL.scheme hasPrefix:@"http"];
}

- (id)sendRequest:(NSURLRequest *)request withDelegate:(id<RCTURLRequestDelegate>)delegate
{
  @synchronized(self) {
    NSString *token = [[NSUUID UUID] UUIDString];
    [_startedRequests addObject:request];
    [_delegates addObject:delegate];
    [_tokens addObject:token];
    return token;
  }
}

- (void)cancelRequest:(id)requestToken
{
  @synchronized(self) {
    [_finishedTokens addObject:requestToken];
  }
}

- (NSUInteger)inFlightCountForHost:(NSString *)host
{
  @synchronized(self) {
    NSUInteger count = 0;
    for (NSUInteger i = 0; i < _startedRequests.count; i++) {
      if ([_startedRequests[i].URL.host isEqualToString:host] && ![_finishedTokens containsObject:_tokens[i]]) {
        count++;
      }
    }
    return count;
  }
}

- (NSUInteger)startedCountForHost:(NSString *)host
{
  @synchronized(self) {
    NSUInteger count = 0;
    for (NSURLRequest *request in _startedRequests) {
      if ([request.URL.host isEqualToString:host]) {
        count++;
      }
    }
    return count;
  }
}

// Finds the oldest unfinished request for `host`. Must hold the lock.
- (NSUInteger)nextIndexForHost:(NSString *)host
{
  for (NSUInteger i = 0; i < _startedRequests.count; i++) {
    if ([_startedRequests[i].URL.host isEqualToString:host] && ![_finishedTokens containsObject:_tokens[i]]) {
      return i;
    }
  }
  return NSNotFound;
}

// Completes the oldest unfinished request for `host` with a response of `bytes` bytes.
- (void)completeNextRequestForHost:(NSString *)host statusCode:(NSInteger)statusCode bytes:(NSUInteger)bytes
{
  NSURLRequest *request = nil;
  id<RCTURLRequestDelegate> delegate = nil;
  NSString *token = nil;
  @synchronized(self) {
    NSUInteger index = [self nextIndexForHost:host];
    NSAssert(index != NSNotFound, @"No unfinished request for %@", host);
    request = _startedRequests[index];
    delegate = _delegates[index];
    token = _tokens[index];
    [_finishedTokens addObject:token];
  }
  NSHTTPURLResponse *response = [[NSHTTPURLResponse alloc]
       initWithURL:request.URL
        statusCode:statusCode
       HTTPVersion:@"HTTP/1.1"
      headerFields:@{@"Content-Length" : [NSString stringWithFormat:@"%lu", (unsigned long)bytes]}];
  [delegate URLRequest:token didReceiveResponse:response];
  [delegate URLRequest:token didReceiveData:[NSMutableData dataWithLength:bytes]];
  [delegate URLRequest:token didCompleteWithError:nil];
}

// Completes the oldest unfinished request for `host` with a 200 response.
- (void)completeNextRequestForHost:(NSString *)host
{
  [self completeNextRequestForHost:host statusCode:200 bytes:1024];
}

@end

// Returns the networking module to the image loader.
@interface RCTImageLoadsTestModuleRegistry : RCTModuleRegistry
@property (nonatomic, strong) RCTNetworking *networking;
@end

@implementation RCTImageLoadsTestModuleRegistry

- (id)moduleForName:(const char *)moduleName
{
  return strcmp(moduleName, "Networking") == 0 ? _networking : nil;
}

- (id)moduleForName:(const char *)moduleName lazilyLoadIfNecessary:(BOOL)lazilyLoad
{
  return [self moduleForName:moduleName];
}

@end

@interface RCTImageLoaderConcurrencyTests : XCTestCase
@end

@implementation RCTImageLoaderConcurrencyTests {
  RCTImageLoadsTestHandler *_handler;
  RCTImageLoadsTestModuleRegistry *_registry;
  RCTImageLoader *_loader;
  NSMutableArray<RCTImageLoaderCancellationBlock> *_cancellations;
  NSUInteger _loadCount;
}

- (void)tearDown
{
  for (RCTImageLoaderCancellationBlock cancel in _cancellations) {
    cancel();
  }
  _cancellations = nil;
  _loader = nil;
  _registry = nil;
  _handler = nil;
  [super tearDown];
}

- (void)setUpWithLoads:(double)loads
{
  _cancellations = [NSMutableArray new];
  _handler = [RCTImageLoadsTestHandler new];
  RCTImageLoadsTestHandler *handler = _handler;
  RCTNetworking *networking =
      [[RCTNetworking alloc] initWithHandlersProvider:^NSArray<id<RCTURLRequestHandler>> *(RCTModuleRegistry *) {
        return @[ (id<RCTURLRequestHandler>)handler ];
      }];
  [networking setValue:dispatch_queue_create("RCTImageLoaderConcurrencyTests.networking", DISPATCH_QUEUE_SERIAL)
                forKey:@"methodQueue"];

  _registry = [RCTImageLoadsTestModuleRegistry new];
  _registry.networking = networking;
  [networking setValue:_registry forKey:@"moduleRegistry"];

  RCTImageLoadsTestImageLoader *loader = [[RCTImageLoadsTestImageLoader alloc] initWithRedirectDelegate:nil
      loadersProvider:^NSArray<id<RCTImageURLLoader>> *(RCTModuleRegistry *) {
        return @[];
      }
      decodersProvider:^NSArray<id<RCTImageDataDecoder>> *(RCTModuleRegistry *) {
        return @[];
      }];
  loader.flagLoads = loads;
  [loader setValue:_registry forKey:@"moduleRegistry"];
  _loader = loader;
}

// Loads `count` images for views of `viewSize` points (CGSizeZero: no view size, like a prefetch).
- (NSArray<RCTImageLoaderCancellationBlock> *)loadImages:(NSUInteger)count viewSize:(CGSize)viewSize
{
  NSMutableArray<RCTImageLoaderCancellationBlock> *cancellations = [NSMutableArray new];
  for (NSUInteger i = 0; i < count; i++) {
    NSURL *url = [NSURL URLWithString:[NSString stringWithFormat:@"https://a.example/image%lu-%lu.jpg",
                                                                 (unsigned long)_loadCount++,
                                                                 (unsigned long)i]];
    RCTImageLoaderCancellationBlock cancel = [_loader loadImageWithURLRequest:[NSURLRequest requestWithURL:url]
                                                                         size:viewSize
                                                                        scale:3
                                                                      clipped:NO
                                                                   resizeMode:RCTResizeModeCover
                                                                progressBlock:nil
                                                             partialLoadBlock:nil
                                                              completionBlock:^(NSError *error, UIImage *image){
                                                              }];
    if (cancel) {
      [cancellations addObject:cancel];
      [_cancellations addObject:cancel];
    }
  }
  return cancellations;
}

- (NSUInteger)inFlight
{
  return [_handler inFlightCountForHost:@"a.example"];
}

- (NSUInteger)started
{
  return [_handler startedCountForHost:@"a.example"];
}

// Waits until `condition` holds or 10 s pass. The loader works on background queues.
- (BOOL)waitFor:(BOOL (^)(void))condition
{
  NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:10];
  while (!condition() && [deadline timeIntervalSinceNow] > 0) {
    [NSThread sleepForTimeInterval:0.01];
  }
  return condition();
}

// Waits for the loader's queues to process completed loads, then checks that `condition` holds.
- (BOOL)settleAndCheck:(BOOL (^)(void))condition
{
  [NSThread sleepForTimeInterval:0.3];
  return condition();
}

static const CGSize kThumbnail = {80, 80};
static const CGSize kGalleryPhoto = {390, 520};

- (void)testDefaultLimitIsFour
{
  [self setUpWithLoads:4];
  [self loadImages:12 viewSize:kThumbnail];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);
  [_handler completeNextRequestForHost:@"a.example"];

  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 4;
  }]);
}

- (void)testSmallViewsLoadUpToTheLimit
{
  [self setUpWithLoads:8];
  [self loadImages:12 viewSize:kThumbnail];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 8;
  }]);
}

- (void)testLargeViewsKeepTheDefaultLimit
{
  [self setUpWithLoads:8];
  [self loadImages:12 viewSize:kGalleryPhoto];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 4;
  }]);
}

- (void)testLoadsWithoutViewSizeCountAsLarge
{
  [self setUpWithLoads:8];
  [self loadImages:12 viewSize:CGSizeZero];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 4;
  }]);
}

- (void)testSmallAndLargeLoadsShareTheBudget
{
  [self setUpWithLoads:8];
  // Two large loads take 4 of the 8 slots, leaving 4 for thumbnails.
  [self loadImages:2 viewSize:kGalleryPhoto];
  [self loadImages:10 viewSize:kThumbnail];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 6;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 6;
  }]);
}

- (void)testLoadsStartInOrder
{
  [self setUpWithLoads:8];
  [self loadImages:8 viewSize:kThumbnail];
  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 8;
  }]);
  [self loadImages:1 viewSize:kGalleryPhoto];
  [self loadImages:4 viewSize:kThumbnail];

  // One slot frees up: the queued large load needs two, and the thumbnails behind it wait too.
  [_handler completeNextRequestForHost:@"a.example"];
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self started] == 8;
  }]);

  // A second slot frees up and the large load starts.
  [_handler completeNextRequestForHost:@"a.example"];
  XCTAssertTrue([self waitFor:^BOOL {
    return [self started] == 9;
  }]);
}

- (void)testCancelledLoadFreesItsBudget
{
  [self setUpWithLoads:8];
  NSArray<RCTImageLoaderCancellationBlock> *large = [self loadImages:6 viewSize:kGalleryPhoto];
  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);

  large[0]();

  XCTAssertTrue([self waitFor:^BOOL {
    return [self started] == 5;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self started] == 5;
  }]);
}

- (void)testAppSetLimitIsKept
{
  [self setUpWithLoads:8];
  _loader.maxConcurrentLoadingTasks = 2;
  [self loadImages:6 viewSize:kThumbnail];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 2;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 2;
  }]);
}

- (void)testNonMultipleOfFourKeepsFourLargeLoads
{
  [self setUpWithLoads:5];
  [self loadImages:8 viewSize:kGalleryPhoto];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 4;
  }]);
}

- (void)testNonMultipleOfFourLoadsThatManySmallImages
{
  [self setUpWithLoads:5];
  [self loadImages:8 viewSize:kThumbnail];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 5;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 5;
  }]);
}

- (void)testAppChangingLimitAfterSetupUsesItsLimit
{
  [self setUpWithLoads:8];
  [self loadImages:1 viewSize:kThumbnail];
  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 1;
  }]);

  _loader.maxConcurrentLoadingTasks = 2;
  [self loadImages:6 viewSize:kGalleryPhoto];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 2;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 2;
  }]);
}

- (void)testCancellingQueuedLoadLetsLaterLoadsStart
{
  [self setUpWithLoads:8];
  [self loadImages:4 viewSize:kGalleryPhoto];
  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);
  NSArray<RCTImageLoaderCancellationBlock> *queuedLarge = [self loadImages:1 viewSize:kGalleryPhoto];
  [self loadImages:1 viewSize:kGalleryPhoto];

  // The cancelled load never started, so the budget is unchanged: freeing one slot starts the load
  // behind it.
  queuedLarge[0]();
  [_handler completeNextRequestForHost:@"a.example"];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self started] == 5;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self started] == 5;
  }]);
}

- (void)testFailedLoadFreesItsBudget
{
  [self setUpWithLoads:8];
  [self loadImages:6 viewSize:kGalleryPhoto];
  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 4;
  }]);

  [_handler completeNextRequestForHost:@"a.example" statusCode:404 bytes:1024];

  XCTAssertTrue([self waitFor:^BOOL {
    return [self started] == 5;
  }]);
}

- (void)testViewSizeBoundaries
{
  [self setUpWithLoads:8];
  // 300 x 300 pt and a wide, thin 1000 x 50 pt view count as small; a view with no height as large.
  [self loadImages:3 viewSize:CGSizeMake(300, 300)];
  [self loadImages:3 viewSize:CGSizeMake(1000, 50)];
  [self loadImages:1 viewSize:CGSizeMake(100, 0)];
  [self loadImages:4 viewSize:CGSizeMake(301, 300)];

  // 6 small (6 x 4 units) and 1 large (8 units) fill the 32 units.
  XCTAssertTrue([self waitFor:^BOOL {
    return [self inFlight] == 7;
  }]);
  XCTAssertTrue([self settleAndCheck:^BOOL {
    return [self inFlight] == 7;
  }]);
}

@end
