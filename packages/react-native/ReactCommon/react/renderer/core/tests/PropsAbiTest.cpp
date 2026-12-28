/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/core/Props.h>

#include <cstddef>
#include <functional>
#include <string>
#include <type_traits>

#ifdef RN_SERIALIZABLE_STATE
#include <folly/dynamic.h>
#endif

// Libraries compiled against an earlier React Native read `Props` fields at
// fixed offsets and import its out-of-line members by mangled name. These
// compile-time checks fail when a change moves either, even when
// `sizeof(Props)` stays the same. If a change here is intended, it breaks those
// libraries: update the reference below in the same change and call out the
// break in the changelog. The reference shares the bases of `Props`, so a
// change to `Sealable`, `DebugStringConvertible` or the member types moves both
// and is not caught here.

using namespace facebook::react;

namespace {

// The layout libraries compiled against the current React Native expect:
// the same bases and data members, in the same order, as `Props`. The
// compiler lays out both, so nothing here depends on the platform's sizes.
class PropsLayoutReference : public virtual Sealable,
                             public virtual DebugStringConvertible {
 public:
#if RN_DEBUG_STRING_CONVERTIBLE
  ~PropsLayoutReference() override = default;

  // `Props` overrides this, which can add hidden members under the Microsoft
  // ABI.
  SharedDebugStringConvertibleList getDebugProps() const override {
    return {};
  }
#else
  virtual ~PropsLayoutReference() = default;
#endif

  std::string nativeId;

#ifdef RN_SERIALIZABLE_STATE
  folly::dynamic rawProps;
#endif
};

// What a library's own `Props` subclass adds lands after the `Props` part.
class LibraryProps : public Props {
 public:
  int libraryField{0};
};

class LibraryPropsReference : public PropsLayoutReference {
 public:
  int libraryField{0};
};

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif

static_assert(
    sizeof(Props) == sizeof(PropsLayoutReference),
    "sizeof(Props) changed: libraries compiled against an earlier React Native allocate and copy it at the old size.");
static_assert(
    offsetof(Props, nativeId) == offsetof(PropsLayoutReference, nativeId),
    "Props::nativeId moved: libraries compiled against an earlier React Native read it at the old offset.");
#ifdef RN_SERIALIZABLE_STATE
static_assert(
    offsetof(Props, rawProps) == offsetof(PropsLayoutReference, rawProps),
    "Props::rawProps moved: libraries compiled against an earlier React Native read it at the old offset.");
#endif
static_assert(
    offsetof(LibraryProps, libraryField) ==
        offsetof(LibraryPropsReference, libraryField),
    "Fields of Props subclasses moved: libraries compiled against an earlier React Native read them at the old offsets.");

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#ifdef RN_SERIALIZABLE_STATE
// A member's mangled name comes from the class that declares it and its
// signature. Declaring one of these in another class, even a base of `Props`,
// renames the symbol libraries import, and they fail to load.
static_assert(
    std::is_same_v<
        decltype(&Props::getDiffPropsImplementationTarget),
        ComponentName (Props::*)() const>,
    "Props::getDiffPropsImplementationTarget() const must stay declared in Props with this signature.");
static_assert(
    std::is_same_v<
        decltype(&Props::initializeDynamicProps),
        void (Props::*)(
            const Props&,
            const RawProps&,
            const std::function<bool(const std::string&)>&)>,
    "Props::initializeDynamicProps must stay declared in Props with this signature.");
static_assert(
    std::is_same_v<
        decltype(&Props::getDiffProps),
        folly::dynamic (Props::*)(const Props*) const>,
    "Props::getDiffProps must stay declared in Props with this signature.");
#endif

} // namespace
