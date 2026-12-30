/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

/*
 * A view adopts this protocol when a touch that begins in it can become a drag
 * that the view handles itself, as a slider's does. With
 * `enableNativeGestureRecognizers` on, an enclosing `RCTScrollViewComponentView`
 * does not cancel the touches of a view that answers YES, so its pan does not
 * take the drag away from the view.
 *
 * The scroll view asks only about touches it has already delivered to its
 * content. A drag that moves along the scrollable axis before the scroll view's
 * content touch delay ends becomes a scroll without the view being asked. The
 * answer governs whether the scroll view cancels the view's touches, so it
 * matters for views that track touches themselves; a drag that the view's own
 * gesture recognizer claims is not affected by it.
 */
@protocol RCTDragGestureOwnership <NSObject>

/*
 * Whether the view handles a drag that began in it. The scroll view asks when
 * its pan begins, so the answer can depend on the view's state at that moment.
 */
- (BOOL)ownsDragGesture;

@end

NS_ASSUME_NONNULL_END
