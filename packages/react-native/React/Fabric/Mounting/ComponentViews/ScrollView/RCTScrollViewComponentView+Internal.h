/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTScrollViewComponentView.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTScrollViewComponentView (Internal)

/*
 * A view with `removeClippedSubviews` on registers with its nearest ScrollView while it is in a
 * window, and unregisters when it leaves the window, turns the prop off or is recycled. The
 * ScrollView walks its content to clip subviews only while it has registered views.
 */
- (void)registerClippingView:(UIView *)view;
- (void)unregisterClippingView:(UIView *)view;

@end

NS_ASSUME_NONNULL_END
