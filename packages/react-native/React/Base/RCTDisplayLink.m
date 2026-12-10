/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTDisplayLink.h"

#import <Foundation/Foundation.h>
#import <QuartzCore/CADisplayLink.h>

#import "RCTAssert.h"
#import "RCTFrameUpdate.h"

#define RCTAssertRunLoop() \
  RCTAssert(_runLoop == [NSRunLoop currentRunLoop], @"This method must be called on the CADisplayLink run loop")

@implementation RCTDisplayLink {
  CADisplayLink *_displayLink;
  id<RCTFrameUpdateObserver> _frameUpdateObserver;
  NSRunLoop *_runLoop;
  BOOL _invalidated;
}

- (instancetype)initWithFrameUpdateObserver:(id<RCTFrameUpdateObserver>)observer
{
  if ((self = [super init])) {
    _frameUpdateObserver = observer;
    _displayLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(_displayLinkDidFire:)];

    __weak typeof(self) weakSelf = self;
    observer.pauseCallback = ^{
      typeof(self) strongSelf = weakSelf;
      if (!strongSelf) {
        return;
      }

      CFRunLoopRef cfRunLoop = [strongSelf->_runLoop getCFRunLoop];
      if (!cfRunLoop) {
        return;
      }

      if ([NSRunLoop currentRunLoop] == strongSelf->_runLoop) {
        [weakSelf updateDisplayLinkState];
      } else {
        // Common modes, so that a timer created while the main run loop tracks
        // a scroll still resumes the display link when it runs there.
        CFRunLoopPerformBlock(cfRunLoop, kCFRunLoopCommonModes, ^{
          @autoreleasepool {
            [weakSelf updateDisplayLinkState];
          }
        });
        CFRunLoopWakeUp(cfRunLoop);
      }
    };
  }

  return self;
}

- (void)addToRunLoop:(NSRunLoop *)runLoop
{
  if (_invalidated) {
    // The instance was torn down before the display link was scheduled.
    return;
  }
  _runLoop = runLoop;
  [_displayLink addToRunLoop:runLoop forMode:NSRunLoopCommonModes];
}

- (void)dealloc
{
  [self invalidate];
}

- (void)invalidate
{
  _invalidated = YES;
  // ensure the observer callback does not hold a reference to weak self via pauseCallback
  [_frameUpdateObserver setPauseCallback:nil];
  _frameUpdateObserver = nil;

  [_displayLink invalidate];
}

- (void)_displayLinkDidFire:(CADisplayLink *)displayLink
{
  RCTAssertRunLoop();

  // This runs on the run loop the display link was added to: the JS thread's,
  // or the main thread's with `enableTimersOnMainThreadIOS`. RCTTiming, the
  // frame update observer, handles frames on either.
  RCTFrameUpdate *frameUpdate = [[RCTFrameUpdate alloc] initWithDisplayLink:displayLink];
  if (!_frameUpdateObserver.paused) {
    [_frameUpdateObserver didUpdateFrame:frameUpdate];
  }

  [self updateDisplayLinkState];
}

- (void)updateDisplayLinkState
{
  RCTAssertRunLoop();

  _displayLink.paused = _frameUpdateObserver == nil || _frameUpdateObserver.paused;
}

@end
