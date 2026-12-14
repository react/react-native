/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTAccessibilityElement : UIAccessibilityElement

/*
 * Frame of the accessibility element in parent coordinate system.
 * Set to `CGRectZero` to use size of the container.
 *
 * Default value: `CGRectZero`.
 */
@property (nonatomic, assign) CGRect frameInContainerSpace;

/*
 * A URL that activating the element opens, such as one that `dataDetectorType` found.
 *
 * Default value: `nil`.
 */
@property (nonatomic, copy, nullable) NSURL *activationURL;
@end

NS_ASSUME_NONNULL_END
