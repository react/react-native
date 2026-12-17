/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTReactNativeFactory.h"

NS_ASSUME_NONNULL_BEGIN

@interface RCTReactNativeFactory (Internal)

/**
 * For frameworks only. Applies `featureFlagOverrides`, keyed by `ReactNativeFeatureFlags` name, on top of the
 * flags for `releaseLevel`. An override takes precedence at every release level. The first factory in the process
 * sets the flags, and throws for a value of the wrong type.
 */
- (instancetype)initWithDelegate:(id<RCTReactNativeFactoryDelegate>)delegate
                    releaseLevel:(RCTReleaseLevel)releaseLevel
            featureFlagOverrides:(NSDictionary<NSString *, id> *_Nullable)featureFlagOverrides;

@end

NS_ASSUME_NONNULL_END
