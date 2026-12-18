/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <Foundation/Foundation.h>

@interface RCTPausedInDebuggerOverlayController : NSObject

// Without onResume, for when the main thread is blocked, the banner asks to resume from the debugger, is drawn without
// the main thread and takes no taps.
- (void)showWithMessage:(NSString *)message onResume:(void (^)(void))onResume;
- (void)hide;

@end
