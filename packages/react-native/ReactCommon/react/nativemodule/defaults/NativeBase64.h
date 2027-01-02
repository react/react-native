/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#if __has_include("FBReactNativeSpecJSI.h") // CocoaPod headers on Apple
#include "FBReactNativeSpecJSI.h"
#else
#include <FBReactNativeSpec/FBReactNativeSpecJSI.h>
#endif

namespace facebook::react {

class NativeBase64 : public NativeBase64CxxSpec<NativeBase64> {
 public:
  explicit NativeBase64(std::shared_ptr<CallInvoker> jsInvoker);

  jsi::String encode(jsi::Runtime &runtime, jsi::ArrayBuffer data, double byteOffset, double byteLength);

  void decode(jsi::Runtime &runtime, jsi::String text, jsi::ArrayBuffer output);
};

} // namespace facebook::react
