/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <fbjni/fbjni.h>
#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/css/CSSCornerShape.h>
#include <react/renderer/graphics/CornerShape.h>

namespace facebook::react {

class CornerShapeBinding : public jni::JavaClass<CornerShapeBinding> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/uimanager/style/CornerShapeBinding;";

  static void registerNatives()
  {
    javaClassStatic()->registerNatives({
        makeNativeMethod("resolve", CornerShapeBinding::resolve),
        makeNativeMethod("scale", CornerShapeBinding::scale),
        makeNativeMethod("contour", CornerShapeBinding::contour),
    });
  }

 private:
  using Floats = jni::alias_ref<jni::JArrayFloat>;
  static jni::local_ref<jni::JArrayFloat>
  resolve(jni::alias_ref<jclass>, jni::alias_ref<jni::JArrayClass<jobject>> values, jboolean rtl, jboolean swapPhysical)
  {
    CornerShapeDeclarations declarations;
    if (values->size() != declarations.values.size())
      return {};
    for (size_t i = 0; i < declarations.values.size(); ++i) {
      auto value = values->getElement(i);
      if (!value) {
        continue;
      }
      if (value->isInstanceOf(jni::JArrayFloat::javaClassStatic())) {
        auto numbers = jni::static_ref_cast<jni::JArrayFloat>(value);
        const auto count = numbers->size();
        if (count > 0 && count <= CornerShapeDeclarations::limit(i)) {
          CornerShapeParameters parameters{};
          numbers->getRegion(0, count, parameters.data());
          declarations.values[i] = expandCornerShape(parameters, count);
        }
      } else if (value->isInstanceOf(jni::JString::javaClassStatic())) {
        declarations.values[i] = jni::static_ref_cast<jni::JString>(value)->toStdString();
      }
    }
    auto parameters = declarations.resolve(rtl, swapPhysical);
    if (!parameters)
      return {};
    auto result = jni::JArrayFloat::newArray(4);
    result->setRegion(0, 4, parameters->data());
    return result;
  }

  template <size_t N>
  static std::array<float, N> read(Floats value)
  {
    std::array<float, N> result{};
    value->getRegion(0, N, result.data());
    return result;
  }

  static jfloat scale(jni::alias_ref<jclass>, jfloat width, jfloat height, Floats radii, Floats parameters)
  {
    return cornerShape::radiusScale({width, height}, read<8>(radii), read<4>(parameters));
  }

  static jni::local_ref<jni::JArrayFloat> contour(
      jni::alias_ref<jclass>,
      jfloat width,
      jfloat height,
      Floats radii,
      Floats parameters,
      Floats insets,
      jfloat outerWidth,
      jfloat outerHeight,
      jfloat outerInset,
      Floats output)
  {
    const auto r = read<8>(radii);
    const auto k = read<4>(parameters);
    const auto points = cornerShape::contour({width, height}, r, k, insets ? read<4>(insets) : std::array<float, 4>{});
    const auto outer =
        cornerShape::contour({outerWidth, outerHeight}, r, k, {outerInset, outerInset, outerInset, outerInset});
    // Store both end offsets before the coordinates so the array can be reused across frames.
    const size_t end = 2 + points.size() * 2;
    const size_t total = end + outer.size() * 2;
    auto result = output->size() >= total ? jni::make_local(output) : jni::JArrayFloat::newArray(total + total / 2);
    auto coords = result->pin();
    coords[0] = static_cast<float>(end);
    coords[1] = static_cast<float>(total);
    size_t index = 2;
    for (const auto *contour : {&points, &outer}) {
      for (const auto &point : *contour) {
        coords[index++] = point.x;
        coords[index++] = point.y;
      }
    }
    return result;
  }
};

} // namespace facebook::react
