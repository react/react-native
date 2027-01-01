/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>

// A private drawing view that notifies its Fabric parent if it stops being a leaf.
@interface RCTClippingAwareLeafView : UIView
@end
