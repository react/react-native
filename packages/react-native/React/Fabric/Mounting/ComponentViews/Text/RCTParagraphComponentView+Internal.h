/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTParagraphComponentView.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTParagraphComponentView ()

/*
 * The frame, in the coordinates of the view, that the text is laid out and drawn in.
 */
@property (nonatomic, readonly) CGRect textLayoutFrame;

/*
 * Called when the `selectable` prop changes. Subclasses can replace the default context menu.
 */
- (void)enableContextMenu;
- (void)disableContextMenu;

@end

NS_ASSUME_NONNULL_END
