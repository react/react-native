/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "Transform.h"

#include <cmath>
#include <type_traits>

// MSVC declares its NEON intrinsics in <arm64_neon.h> and does not define
// __aarch64__, so it uses the scalar code
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

#include <glog/logging.h>
#include <react/debug/react_native_assert.h>
#include <react/utils/FloatComparison.h>

namespace facebook::react {

namespace {

template <typename T>
inline bool matricesEqualImpl(
    const std::array<T, 16>& a,
    const std::array<T, 16>& b) noexcept {
#if defined(__aarch64__)
  if constexpr (std::is_same_v<T, float>) {
    uint32x4_t c0 = vceqq_f32(vld1q_f32(a.data() + 0), vld1q_f32(b.data() + 0));
    uint32x4_t c1 = vceqq_f32(vld1q_f32(a.data() + 4), vld1q_f32(b.data() + 4));
    uint32x4_t c2 = vceqq_f32(vld1q_f32(a.data() + 8), vld1q_f32(b.data() + 8));
    uint32x4_t c3 =
        vceqq_f32(vld1q_f32(a.data() + 12), vld1q_f32(b.data() + 12));
    uint32x4_t all = vandq_u32(vandq_u32(c0, c1), vandq_u32(c2, c3));
    return vminvq_u32(all) != 0;
  } else if constexpr (std::is_same_v<T, double>) {
    uint64x2_t acc = vceqq_f64(vld1q_f64(a.data()), vld1q_f64(b.data()));
    for (size_t i = 2; i < 16; i += 2) {
      acc = vandq_u64(
          acc, vceqq_f64(vld1q_f64(a.data() + i), vld1q_f64(b.data() + i)));
    }
    return vminvq_u32(vreinterpretq_u32_u64(acc)) != 0;
  }
#endif
  for (size_t i = 0; i < 16; i++) {
    if (a[i] != b[i]) {
      return false;
    }
  }
  return true;
}

template <typename T>
inline void multiplyMatrix4x4(
    const std::array<T, 16>& lhs,
    const std::array<T, 16>& rhs,
    std::array<T, 16>& out) noexcept {
#if defined(__aarch64__)
  if constexpr (std::is_same_v<T, float>) {
    const float32x4_t c0 = vld1q_f32(lhs.data() + 0);
    const float32x4_t c1 = vld1q_f32(lhs.data() + 4);
    const float32x4_t c2 = vld1q_f32(lhs.data() + 8);
    const float32x4_t c3 = vld1q_f32(lhs.data() + 12);

    for (size_t col = 0; col < 16; col += 4) {
      const float32x4_t r = vld1q_f32(rhs.data() + col);
      float32x4_t res = vmulq_laneq_f32(c0, r, 0);
      res = vfmaq_laneq_f32(res, c1, r, 1);
      res = vfmaq_laneq_f32(res, c2, r, 2);
      res = vfmaq_laneq_f32(res, c3, r, 3);
      vst1q_f32(out.data() + col, res);
    }
    return;
  } else if constexpr (std::is_same_v<T, double>) {
    const float64x2_t c0Lo = vld1q_f64(lhs.data() + 0);
    const float64x2_t c0Hi = vld1q_f64(lhs.data() + 2);
    const float64x2_t c1Lo = vld1q_f64(lhs.data() + 4);
    const float64x2_t c1Hi = vld1q_f64(lhs.data() + 6);
    const float64x2_t c2Lo = vld1q_f64(lhs.data() + 8);
    const float64x2_t c2Hi = vld1q_f64(lhs.data() + 10);
    const float64x2_t c3Lo = vld1q_f64(lhs.data() + 12);
    const float64x2_t c3Hi = vld1q_f64(lhs.data() + 14);

    for (size_t col = 0; col < 16; col += 4) {
      const float64x2_t rLo = vld1q_f64(rhs.data() + col);
      const float64x2_t rHi = vld1q_f64(rhs.data() + col + 2);
      float64x2_t resLo = vmulq_laneq_f64(c0Lo, rLo, 0);
      resLo = vfmaq_laneq_f64(resLo, c1Lo, rLo, 1);
      resLo = vfmaq_laneq_f64(resLo, c2Lo, rHi, 0);
      resLo = vfmaq_laneq_f64(resLo, c3Lo, rHi, 1);
      float64x2_t resHi = vmulq_laneq_f64(c0Hi, rLo, 0);
      resHi = vfmaq_laneq_f64(resHi, c1Hi, rLo, 1);
      resHi = vfmaq_laneq_f64(resHi, c2Hi, rHi, 0);
      resHi = vfmaq_laneq_f64(resHi, c3Hi, rHi, 1);
      vst1q_f64(out.data() + col, resLo);
      vst1q_f64(out.data() + col + 2, resHi);
    }
    return;
  }
#endif
  const auto lhs00 = lhs[0], lhs01 = lhs[1], lhs02 = lhs[2], lhs03 = lhs[3];
  const auto lhs10 = lhs[4], lhs11 = lhs[5], lhs12 = lhs[6], lhs13 = lhs[7];
  const auto lhs20 = lhs[8], lhs21 = lhs[9], lhs22 = lhs[10], lhs23 = lhs[11];
  const auto lhs30 = lhs[12], lhs31 = lhs[13], lhs32 = lhs[14], lhs33 = lhs[15];
  for (size_t col = 0; col < 16; col += 4) {
    const auto r0 = rhs[col + 0];
    const auto r1 = rhs[col + 1];
    const auto r2 = rhs[col + 2];
    const auto r3 = rhs[col + 3];
    out[col + 0] = r0 * lhs00 + r1 * lhs10 + r2 * lhs20 + r3 * lhs30;
    out[col + 1] = r0 * lhs01 + r1 * lhs11 + r2 * lhs21 + r3 * lhs31;
    out[col + 2] = r0 * lhs02 + r1 * lhs12 + r2 * lhs22 + r3 * lhs32;
    out[col + 3] = r0 * lhs03 + r1 * lhs13 + r2 * lhs23 + r3 * lhs33;
  }
}

} // namespace

/* static */ Transform Transform::Identity() noexcept {
  return {};
}

/* static */ Transform Transform::VerticalInversion() noexcept {
  return Transform::Scale(1, -1, 1);
}

/* static */ Transform Transform::HorizontalInversion() noexcept {
  return Transform::Scale(-1, 1, 1);
}

/* static */ Transform Transform::Perspective(Float perspective) noexcept {
  auto transform = Transform{};
  auto Zero = ValueUnit(0, UnitType::Point);
  transform.operations.push_back(
      TransformOperation{
          .type = TransformOperationType::Perspective,
          .x = ValueUnit(perspective, UnitType::Point),
          .y = Zero,
          .z = Zero});
  transform.matrix[11] = -1 / perspective;
  return transform;
}

/* static */ Transform Transform::Scale(Float x, Float y, Float z) noexcept {
  auto transform = Transform{};
  Float xprime = isZero(x) ? 0 : x;
  Float yprime = isZero(y) ? 0 : y;
  Float zprime = isZero(z) ? 0 : z;
  if (xprime != 1 || yprime != 1 || zprime != 1) {
    transform.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Scale,
            .x = ValueUnit(xprime, UnitType::Point),
            .y = ValueUnit(yprime, UnitType::Point),
            .z = ValueUnit(zprime, UnitType::Point)});
    transform.matrix[0] = xprime;
    transform.matrix[5] = yprime;
    transform.matrix[10] = zprime;
  }
  return transform;
}

/* static */ Transform
Transform::Translate(Float x, Float y, Float z) noexcept {
  auto transform = Transform{};
  Float xprime = isZero(x) ? 0 : x;
  Float yprime = isZero(y) ? 0 : y;
  Float zprime = isZero(z) ? 0 : z;
  if (xprime != 0 || yprime != 0 || zprime != 0) {
    transform.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Translate,
            .x = ValueUnit(xprime, UnitType::Point),
            .y = ValueUnit(yprime, UnitType::Point),
            .z = ValueUnit(zprime, UnitType::Point)});
    transform.matrix[12] = xprime;
    transform.matrix[13] = yprime;
    transform.matrix[14] = zprime;
  }
  return transform;
}

/* static */ Transform Transform::Skew(Float x, Float y) noexcept {
  auto transform = Transform{};
  Float xprime = isZero(x) ? 0 : x;
  Float yprime = isZero(y) ? 0 : y;
  transform.operations.push_back(
      TransformOperation{
          .type = TransformOperationType::Skew,
          .x = ValueUnit(xprime, UnitType::Point),
          .y = ValueUnit(yprime, UnitType::Point),
          .z = ValueUnit(0, UnitType::Point)});
  transform.matrix[4] = std::tan(xprime);
  transform.matrix[1] = std::tan(yprime);
  return transform;
}

/* static */ Transform Transform::RotateX(Float radians) noexcept {
  auto transform = Transform{};
  if (!isZero(radians)) {
    auto Zero = ValueUnit(0, UnitType::Point);
    transform.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Rotate,
            .x = ValueUnit(radians, UnitType::Point),
            .y = Zero,
            .z = Zero});
    transform.matrix[5] = std::cos(radians);
    transform.matrix[6] = std::sin(radians);
    transform.matrix[9] = -std::sin(radians);
    transform.matrix[10] = std::cos(radians);
  }
  return transform;
}

/* static */ Transform Transform::RotateY(Float radians) noexcept {
  auto transform = Transform{};
  if (!isZero(radians)) {
    auto Zero = ValueUnit(0, UnitType::Point);
    transform.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Rotate,
            .x = Zero,
            .y = ValueUnit(radians, UnitType::Point),
            .z = Zero});
    transform.matrix[0] = std::cos(radians);
    transform.matrix[2] = -std::sin(radians);
    transform.matrix[8] = std::sin(radians);
    transform.matrix[10] = std::cos(radians);
  }
  return transform;
}

/* static */ Transform Transform::RotateZ(Float radians) noexcept {
  auto transform = Transform{};
  if (!isZero(radians)) {
    auto Zero = ValueUnit(0, UnitType::Point);
    transform.operations.push_back(
        TransformOperation{
            .type = TransformOperationType::Rotate,
            .x = Zero,
            .y = Zero,
            .z = ValueUnit(radians, UnitType::Point)});
    transform.matrix[0] = std::cos(radians);
    transform.matrix[1] = std::sin(radians);
    transform.matrix[4] = -std::sin(radians);
    transform.matrix[5] = std::cos(radians);
  }
  return transform;
}

/* static */ Transform Transform::Rotate(Float x, Float y, Float z) noexcept {
  auto transform = Transform{};
  if (!isZero(x)) {
    transform = transform * Transform::RotateX(x);
  }
  if (!isZero(y)) {
    transform = transform * Transform::RotateY(y);
  }
  if (!isZero(z)) {
    transform = transform * Transform::RotateZ(z);
  }
  return transform;
}

/* static */ Transform Transform::FromTransformOperation(
    TransformOperation transformOperation,
    const Size& size,
    const Transform& transform) {
  if (transformOperation.type == TransformOperationType::Perspective) {
    return Transform::Perspective(transformOperation.x.resolve(0));
  }
  if (transformOperation.type == TransformOperationType::Scale) {
    return Transform::Scale(
        transformOperation.x.resolve(0),
        transformOperation.y.resolve(0),
        transformOperation.z.resolve(0));
  }
  if (transformOperation.type == TransformOperationType::Translate) {
    auto translateX = transformOperation.x.resolve(size.width);
    auto translateY = transformOperation.y.resolve(size.height);

    return Transform::Translate(
        translateX, translateY, transformOperation.z.resolve(0));
  }
  if (transformOperation.type == TransformOperationType::Skew) {
    return Transform::Skew(
        transformOperation.x.resolve(0), transformOperation.y.resolve(0));
  }
  if (transformOperation.type == TransformOperationType::Rotate) {
    return Transform::Rotate(
        transformOperation.x.resolve(0),
        transformOperation.y.resolve(0),
        transformOperation.z.resolve(0));
  }
  // when using arbitrary transform, the caller is responsible for applying the
  // value
  if (transformOperation.type == TransformOperationType::Arbitrary) {
    auto arbitraryTransform = Transform{};
    arbitraryTransform.operations.push_back(transformOperation);
    arbitraryTransform.matrix = transform.matrix;
    return arbitraryTransform;
  }

  // Identity
  return Transform::Identity();
}

/* static */ TransformOperation Transform::DefaultTransformOperation(
    TransformOperationType type) {
  auto Zero = ValueUnit{0, UnitType::Point};
  auto One = ValueUnit{1, UnitType::Point};
  switch (type) {
    case TransformOperationType::Arbitrary:
      return TransformOperation{
          .type = TransformOperationType::Arbitrary,
          .x = Zero,
          .y = Zero,
          .z = Zero};
    case TransformOperationType::Perspective:
      return TransformOperation{
          .type = TransformOperationType::Perspective,
          .x = Zero,
          .y = Zero,
          .z = Zero};
    case TransformOperationType::Scale:
      return TransformOperation{
          .type = TransformOperationType::Scale, .x = One, .y = One, .z = One};
    case TransformOperationType::Translate:
      return TransformOperation{
          .type = TransformOperationType::Translate,
          .x = Zero,
          .y = Zero,
          .z = Zero};
    case TransformOperationType::Rotate:
      return TransformOperation{
          .type = TransformOperationType::Rotate,
          .x = Zero,
          .y = Zero,
          .z = Zero};
    case TransformOperationType::Skew:
      return TransformOperation{
          .type = TransformOperationType::Skew,
          .x = Zero,
          .y = Zero,
          .z = Zero};
    default:
    case TransformOperationType::Identity:
      return TransformOperation{
          .type = TransformOperationType::Identity,
          .x = Zero,
          .y = Zero,
          .z = Zero};
  }
}

/* static */ Transform Transform::Interpolate(
    Float animationProgress,
    const Transform& lhs,
    const Transform& rhs,
    const Size& size) {
  // Iterate through operations and reconstruct an interpolated resulting
  // transform If at any point we hit an "Arbitrary" Transform, return at that
  // point
  Transform result = Transform::Identity();
  for (size_t i = 0, j = 0;
       i < lhs.operations.size() || j < rhs.operations.size();) {
    bool haveLHS = i < lhs.operations.size();
    bool haveRHS = j < rhs.operations.size();

    if ((haveLHS &&
         lhs.operations[i].type == TransformOperationType::Arbitrary) ||
        (haveRHS &&
         rhs.operations[j].type == TransformOperationType::Arbitrary)) {
      return result;
    }
    if (haveLHS && lhs.operations[i].type == TransformOperationType::Identity) {
      i++;
      continue;
    }
    if (haveRHS && rhs.operations[j].type == TransformOperationType::Identity) {
      j++;
      continue;
    }

    // Here we either set:
    // 1. lhs = next left op, rhs = next right op (when types are identical and
    // both exist)
    // 2. lhs = next left op, rhs = default of type (if types unequal, or rhs
    // doesn't exist)
    // 3. lhs = default of type, rhs = next right op (if types unequal, or rhs
    // doesn't exist) This guarantees that the types of both sides are equal,
    // and that one or both indices moves forward.
    TransformOperationType type =
        (haveLHS ? lhs.operations[i] : rhs.operations[j]).type;
    TransformOperation lhsOp =
        (haveLHS ? lhs.operations[i++]
                 : Transform::DefaultTransformOperation(type));
    TransformOperation rhsOp =
        (haveRHS && rhs.operations[j].type == type
             ? rhs.operations[j++]
             : Transform::DefaultTransformOperation(type));
    react_native_assert(type == lhsOp.type);
    react_native_assert(type == rhsOp.type);

    result = result *
        Transform::FromTransformOperation(
                 TransformOperation{
                     .type = type,
                     .x = ValueUnit(
                         lhsOp.x.resolve(size.width) +
                             (rhsOp.x.resolve(size.width) -
                              lhsOp.x.resolve(size.width)) *
                                 animationProgress,
                         UnitType::Point),
                     .y = ValueUnit(
                         lhsOp.y.resolve(size.height) +
                             (rhsOp.y.resolve(size.height) -
                              lhsOp.y.resolve(size.height)) *
                                 animationProgress,
                         UnitType::Point),
                     .z = ValueUnit(
                         lhsOp.z.resolve(0) +
                             (rhsOp.z.resolve(0) - lhsOp.z.resolve(0)) *
                                 animationProgress,
                         UnitType::Point)},
                 size);
  }

  return result;
}

/* static */ bool Transform::isVerticalInversion(
    const Transform& transform) noexcept {
  return floatEquality(transform.at(1, 1), static_cast<Float>(-1.0f));
}

/* static */ bool Transform::isHorizontalInversion(
    const Transform& transform) noexcept {
  return floatEquality(transform.at(0, 0), static_cast<Float>(-1.0f));
}

bool Transform::operator==(const Transform& rhs) const noexcept {
  if (this->operations.size() != rhs.operations.size()) {
    return false;
  }
  if (!matricesEqualImpl(matrix, rhs.matrix)) {
    return false;
  }
  if (this->operations.empty()) {
    return true;
  }
  for (size_t i = 0; i < this->operations.size(); i++) {
    if (this->operations[i] != rhs.operations[i]) {
      return false;
    }
  }
  return true;
}

Transform Transform::operator*(const Transform& rhs) const {
  // An identity operand returns the other one unchanged, including infinite
  // entries that multiplying would turn into NaN (0 * infinity)
  if (*this == Transform::Identity()) {
    return rhs;
  }
  if (rhs == Transform::Identity()) {
    return *this;
  }

  auto result = Transform{};
  result.operations.reserve(this->operations.size() + rhs.operations.size());
  for (const auto& op : this->operations) {
    if (op.type == TransformOperationType::Identity &&
        !result.operations.empty()) {
      continue;
    }
    result.operations.push_back(op);
  }
  for (const auto& op : rhs.operations) {
    if (op.type == TransformOperationType::Identity &&
        !result.operations.empty()) {
      continue;
    }
    result.operations.push_back(op);
  }

  multiplyMatrix4x4(this->matrix, rhs.matrix, result.matrix);
  return result;
}

Float& Transform::at(int i, int j) noexcept {
  return matrix[(i * 4) + j];
}

const Float& Transform::at(int i, int j) const noexcept {
  return matrix[(i * 4) + j];
}

Point operator*(const Point& point, const Transform& transform) {
  if (transform == Transform::Identity()) {
    return point;
  }

  auto result = transform * Vector{.x = point.x, .y = point.y, .z = 0, .w = 1};

  return {.x = result.x, .y = result.y};
}

Rect operator*(const Rect& rect, const Transform& transform) {
  auto center = rect.getCenter();
  return transform.applyWithCenter(rect, center);
}

Rect Transform::applyWithCenter(const Rect& rect, const Point& center) const {
  auto a = Point{.x = rect.origin.x, .y = rect.origin.y} - center;
  auto b = Point{.x = rect.getMaxX(), .y = rect.origin.y} - center;
  auto c = Point{.x = rect.getMaxX(), .y = rect.getMaxY()} - center;
  auto d = Point{.x = rect.origin.x, .y = rect.getMaxY()} - center;

  auto vectorA = *this * Vector{.x = a.x, .y = a.y, .z = 0, .w = 1};
  auto vectorB = *this * Vector{.x = b.x, .y = b.y, .z = 0, .w = 1};
  auto vectorC = *this * Vector{.x = c.x, .y = c.y, .z = 0, .w = 1};
  auto vectorD = *this * Vector{.x = d.x, .y = d.y, .z = 0, .w = 1};

  Point transformedA{.x = vectorA.x + center.x, .y = vectorA.y + center.y};
  Point transformedB{.x = vectorB.x + center.x, .y = vectorB.y + center.y};
  Point transformedC{.x = vectorC.x + center.x, .y = vectorC.y + center.y};
  Point transformedD{.x = vectorD.x + center.x, .y = vectorD.y + center.y};

  return Rect::boundingRect(
      transformedA, transformedB, transformedC, transformedD);
}

EdgeInsets operator*(const EdgeInsets& edgeInsets, const Transform& transform) {
  return EdgeInsets{
      edgeInsets.left * transform.matrix[0],
      edgeInsets.top * transform.matrix[5],
      edgeInsets.right * transform.matrix[0],
      edgeInsets.bottom * transform.matrix[5]};
}

Vector operator*(const Transform& transform, const Vector& vector) {
  return {
      .x = vector.x * transform.at(0, 0) + vector.y * transform.at(1, 0) +
          vector.z * transform.at(2, 0) + vector.w * transform.at(3, 0),
      .y = vector.x * transform.at(0, 1) + vector.y * transform.at(1, 1) +
          vector.z * transform.at(2, 1) + vector.w * transform.at(3, 1),
      .z = vector.x * transform.at(0, 2) + vector.y * transform.at(1, 2) +
          vector.z * transform.at(2, 2) + vector.w * transform.at(3, 2),
      .w = vector.x * transform.at(0, 3) + vector.y * transform.at(1, 3) +
          vector.z * transform.at(2, 3) + vector.w * transform.at(3, 3),
  };
}

Size operator*(const Size& size, const Transform& transform) {
  if (transform == Transform::Identity()) {
    return size;
  }

  auto result = Size{};
  result.width = std::abs(transform.at(0, 0) * size.width);
  result.height = std::abs(transform.at(1, 1) * size.height);

  return result;
}

} // namespace facebook::react
