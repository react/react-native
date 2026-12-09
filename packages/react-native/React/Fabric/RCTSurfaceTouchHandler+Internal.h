/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTSurfaceTouchHandler.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTSurfaceTouchHandler (Internal)

/*
 * Cancels the touches that began inside `view`. JavaScript receives
 * `touchcancel` for them, and `pointercancel` when W3C pointer events are on,
 * and no further events for those touches. Until they have all ended,
 * JavaScript receives no events either for a touch that begins inside
 * `view`. Touches outside `view` are not affected. A native view that takes
 * a gesture away from JavaScript calls this.
 */
- (void)cancelTouchesInView:(UIView *)view;
- (void)cancelSceneTouches:(NSSet<UITouch *> *)touches;

@end

NS_ASSUME_NONNULL_END
