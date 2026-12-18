/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTReactNativeFactory.h"

#ifdef __cplusplus

#import <memory>

namespace facebook::react {
class ReactNativeFeatureFlagsProvider;
}

NS_ASSUME_NONNULL_BEGIN

@interface RCTReactNativeFactory (Internal)

/**
 * For frameworks only. Sets `featureFlagsProvider` as the app's `ReactNativeFeatureFlags`, in place of the flags
 * for a release level. The first factory in the process sets the flags.
 */
- (instancetype)initWithDelegate:(id<RCTReactNativeFactoryDelegate>)delegate
            featureFlagsProvider:
                (std::unique_ptr<facebook::react::ReactNativeFeatureFlagsProvider>)featureFlagsProvider;

@end

NS_ASSUME_NONNULL_END

#endif
