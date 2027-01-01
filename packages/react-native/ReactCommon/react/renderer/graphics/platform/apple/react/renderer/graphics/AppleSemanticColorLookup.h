/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#import <Foundation/Foundation.h>

#include <string>
#include <vector>

/*
 * The part of semantic color lookup that the Apple platforms share: the walk
 * over the requested names, where an app asset wins over a system color and
 * the first name that resolves wins. What a name means is up to the platform,
 * through a `Policy` type:
 *
 *   struct Policy {
 *     using ColorType = UIColor;
 *     static ColorType *_Nullable colorNamed(NSString *name);       // app assets
 *     static ColorType *_Nullable systemColorNamed(NSString *name);  // system colors
 *   };
 *
 * The policy owns its table of system colors, how a name maps to a selector,
 * fallbacks, and what a miss turns into.
 */

NS_ASSUME_NONNULL_BEGIN

namespace facebook::react::apple {

template <typename Policy>
typename Policy::ColorType *_Nullable colorFromSemanticItemsOrNil(const std::vector<std::string> &semanticItems)
{
  for (const auto &semanticItem : semanticItems) {
    NSString *name = [NSString stringWithCString:semanticItem.c_str() encoding:NSUTF8StringEncoding];
    if (name == nil) {
      continue;
    }
    if (auto *color = Policy::colorNamed(name)) {
      return color;
    }
    if (auto *color = Policy::systemColorNamed(name)) {
      return color;
    }
  }
  return nil;
}

// Calls a class method that takes no arguments, such as `+[UIColor systemRedColor]`, or returns nil when the
// class doesn't respond to it. The caller checks the type of the result.
inline id _Nullable callClassColorSelector(Class colorClass, NSString *selectorName)
{
  SEL selector = NSSelectorFromString(selectorName);
  if (![colorClass respondsToSelector:selector]) {
    return nil;
  }
  IMP imp = [colorClass methodForSelector:selector];
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): an IMP is called through its real function type.
  auto getColor = reinterpret_cast<id (*)(id, SEL)>(imp);
  return getColor(colorClass, selector);
}

} // namespace facebook::react::apple

NS_ASSUME_NONNULL_END
