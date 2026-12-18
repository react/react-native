/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTSurfacePresenter.h>

@interface RCTTerminationSchedulerProbe : NSObject
@property (nonatomic, weak) id delegate;
@property (nonatomic, assign) BOOL stoppedObservingOnMain;
@property (nonatomic, copy) dispatch_block_t onDealloc;
- (void)stopObservingLayoutAnimations;
@end

@implementation RCTTerminationSchedulerProbe
- (void)stopObservingLayoutAnimations
{
  _stoppedObservingOnMain = [NSThread isMainThread];
}

- (void)dealloc
{
  if (_onDealloc) {
    _onDealloc();
  }
}
@end

@interface RCTSurfacePresenter (TerminationTesting)
- (void)_applicationWillTerminate;
@end

@interface RCTSurfacePresenterTerminationTests : XCTestCase
@end

@implementation RCTSurfacePresenterTerminationTests

- (void)testWillTerminateDetachesSchedulerWithoutDestroyingIt
{
  XCTAssertTrue([NSThread isMainThread]);
  RCTSurfacePresenter *presenter = [RCTSurfacePresenter new];
  __block BOOL deallocated = NO;
  __weak RCTTerminationSchedulerProbe *weakScheduler;
  @autoreleasepool {
    RCTTerminationSchedulerProbe *scheduler = [RCTTerminationSchedulerProbe new];
    scheduler.delegate = presenter;
    scheduler.onDealloc = ^{
      deallocated = YES;
    };
    weakScheduler = scheduler;
    [presenter setValue:scheduler forKey:@"scheduler"];
  }

  @autoreleasepool {
    [presenter _applicationWillTerminate];
  }

  XCTAssertNil(presenter.scheduler);
  // Rendering updates still queued on the JS thread may hold the scheduler's delegate by raw pointer.
  XCTAssertFalse(deallocated);
  XCTAssertNotNil(weakScheduler);
  XCTAssertNil(weakScheduler.delegate);
  XCTAssertTrue(weakScheduler.stoppedObservingOnMain);
}

- (void)testWillTerminateWithoutSchedulerDoesNothing
{
  RCTSurfacePresenter *presenter = [RCTSurfacePresenter new];
  [presenter _applicationWillTerminate];
  XCTAssertNil(presenter.scheduler);
}

@end
