/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTImageResponseDelegate.h>
#import <UIKit/UIKit.h>
#import <react/renderer/components/view/ViewShadowNode.h>

NS_ASSUME_NONNULL_BEGIN

@protocol RCTMaskImageURLLoaderDelegate <RCTImageResponseDelegate>

- (void)maskImagesDidLoad;

@end

@interface RCTMaskImageURLLoader : NSObject

@property (nonatomic, weak) id<RCTMaskImageURLLoaderDelegate> delegate;

- (void)updateStateWithNewState:(facebook::react::ViewShadowNode::ConcreteState::Shared)state
                       oldState:(facebook::react::ViewShadowNode::ConcreteState::Shared)oldState;
- (nullable UIImage *)loadedImageForUri:(NSString *)uri;
- (void)reset;

@end

NS_ASSUME_NONNULL_END
