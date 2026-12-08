/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTSurfacePointerHandler.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTSurfacePointerHandler (Internal)

/*
 * Cancels the pointers of the touches that began inside `view`. JavaScript
 * receives `pointercancel` for them and no further events for those touches,
 * nor, until they have all ended, for a touch that begins inside `view`.
 */
- (void)cancelPointersInView:(UIView *)view;
- (void)cancelScenePointers:(NSSet<UITouch *> *)touches;

@end

NS_ASSUME_NONNULL_END
