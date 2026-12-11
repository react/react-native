/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTParagraphComponentView.h>

NS_ASSUME_NONNULL_BEGIN

#if !TARGET_OS_TV

/*
 * A <Paragraph> view that lets the user select part of selectable text with the system selection UI.
 * The component view factory uses it when `enableIOSPartialTextSelection` is on.
 */
@interface RCTPartialSelectionParagraphComponentView : RCTParagraphComponentView
@end

/*
 * The same view for the <SelectableParagraph> component.
 */
@interface RCTPartialSelectionSelectableParagraphComponentView : RCTPartialSelectionParagraphComponentView
@end

#endif

NS_ASSUME_NONNULL_END
