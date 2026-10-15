/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/core/BinaryPropsDebug.h>

#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/components/view/DynamicPropsSink.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <yoga/enums/Overflow.h>

namespace facebook::react {

// BinaryPropsTest.kt reads these ints: both pin the format.
TEST(BinaryPropsWriterTest, writesTheTokenLayoutJavaReads) {
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  writer.set(ViewPropId::Opacity, 0.5f);
  writer.setEnum(ViewPropId::Overflow, yoga::Overflow::Hidden);
  writer.set(ViewPropId::NativeId, std::string("\xC3\xA9\xF0\x9F\x98\x80"));
  writer.set(ViewPropId::ZIndex, std::optional<int>{});
  writer.set(
      ViewPropId::HitSlop,
      EdgeInsets{.left = 1, .top = 2, .right = 3, .bottom = 4});
  writer.set(ViewPropId::AccessibilityOrder, std::vector<std::string>{"a"});
  writer.setPercent(ViewPropId::BorderRadius, 50);

  EXPECT_EQ(
      ints,
      (std::vector<int32_t>{
          9 << 8 | 3,
          0x3f000000, // opacity: Float
          36 << 8 | 2,
          1, // overflow: Int of the enum value "hidden"
          33 << 8 | 6,
          2,
          0xe9,
          0x1f600, // nativeID: String
          23 << 8 | 0, // zIndex: Null
          32 << 8 | 11,
          5, // hitSlop: CompactStruct of 5 ints
          0b1111, // left, top, right and bottom are present
          0x3f800000, // left: 1
          0x40000000, // top: 2
          0x40400000, // right: 3
          0x40800000, // bottom: 4
          106 << 8 | 7,
          1,
          3,
          6,
          1,
          'a', // Array
          88 << 8 | 5,
          0x42480000, // borderRadius: Percent 50
      }));
}

namespace {

BinaryPropName propWithGeometry(int32_t propId) {
  switch (static_cast<ViewPropId>(propId)) {
    case ViewPropId::HitSlop:
      return {"hitSlop", {}, &edgeInsetsValue};
    case ViewPropId::ShadowOffset:
      return {"shadowOffset", {}, &sizeValue};
    default:
      return viewPropName(propId);
  }
}

} // namespace

// Both sinks get the fields of a struct from writeFields.
TEST(BinaryPropsWriterTest, structsDecodeToTheMapPayload) {
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  folly::dynamic expected = folly::dynamic::object();
  DynamicPropsSink sink{expected};
  EdgeInsets hitSlop{.left = 1, .top = 2, .right = 3, .bottom = 4};
  Size shadowOffset{.width = 5, .height = 6};
  writer.set(ViewPropId::HitSlop, hitSlop);
  writer.set(ViewPropId::ShadowOffset, shadowOffset);
  sink.set(ViewPropId::HitSlop, hitSlop);
  sink.set(ViewPropId::ShadowOffset, shadowOffset);

  EXPECT_EQ(
      expected,
      folly::dynamic(
          folly::dynamic::object(
              "hitSlop",
              folly::dynamic::object("left", 1.0)("top", 2.0)("right", 3.0)(
                  "bottom", 4.0))(
              "shadowOffset",
              folly::dynamic::object("width", 5.0)("height", 6.0))));
  EXPECT_TRUE(binaryPropsMatch(
      writer.ints(), 0, ints.size(), expected, propWithGeometry));
}

// A Raw record carries the length of its ints, so readers skip it, and the
// check against the map payload leaves its prop out.
TEST(BinaryPropsWriterTest, rawRecordsAreSkipped) {
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  writer.set(ViewPropId::Opacity, 0.5f);
  auto section = writer.beginRaw(ViewPropId::Transform);
  section.ints().insert(section.ints().end(), {7, 8, 9});
  writer.end(section);
  writer.set(ViewPropId::ZIndex, 2);

  EXPECT_EQ(
      ints,
      (std::vector<int32_t>{
          9 << 8 | 3,
          0x3f000000,
          101 << 8 | 10,
          3,
          7,
          8,
          9,
          23 << 8 | 2,
          2,
      }));
  EXPECT_EQ(binaryTokenSize(ints.data(), 2), 5u);
  folly::dynamic withoutRaw =
      folly::dynamic::object("opacity", 0.5)("zIndex", 2);
  EXPECT_EQ(
      decodeBinaryPropsForDebug(writer.ints(), 0, ints.size(), viewPropName),
      withoutRaw);
  folly::dynamic withRaw = withoutRaw;
  withRaw["transform"] = folly::dynamic::array(1);
  EXPECT_TRUE(
      binaryPropsMatch(writer.ints(), 0, ints.size(), withRaw, viewPropName));
  EXPECT_TRUE(binaryPropsMatch(
      writer.ints(), 0, ints.size(), withoutRaw, viewPropName));
  withRaw["zIndex"] = 3;
  EXPECT_FALSE(
      binaryPropsMatch(writer.ints(), 0, ints.size(), withRaw, viewPropName));
}

// BinaryPropsTest.kt reads these ints: a component's own section holding
// records that a second writer wrote, one of them a string as code points. A
// section that ends up empty is discarded.
TEST(BinaryPropsWriterTest, writesAndDiscardsAComponentSection) {
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  writer.set(ViewPropId::Opacity, 0.5f);
  auto section = writer.beginRaw(binaryComponentSectionId);
  BinaryPropsWriter records{section.ints()};
  records.set(1, 2);
  auto label = records.beginRaw(2);
  appendCodePoints(label.ints(), "\xC3\xA9\xF0\x9F\x98\x80");
  records.end(label);
  writer.end(section);

  EXPECT_EQ(
      ints,
      (std::vector<int32_t>{
          9 << 8 | 3,
          0x3f000000,
          0 << 8 | 10,
          7, // the section
          1 << 8 | 2,
          2, // record 1: Int 2
          2 << 8 | 10,
          3, // record 2: Raw
          2,
          0xe9,
          0x1f600, // code points
      }));

  auto empty = writer.beginRaw(binaryComponentSectionId);
  writer.discard(empty);
  EXPECT_EQ(ints.size(), 11u);
}

// The View records of a component whose other records have no name are
// checked; the others are left out.
TEST(BinaryPropsWriterTest, recordsWithoutANameAreSkipped) {
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  writer.set(ViewPropId::Opacity, 0.5f);
  writer.set(512, 3.0f);
  auto section = writer.beginRaw(binaryComponentSectionId);
  section.ints().push_back(7);
  writer.end(section);

  folly::dynamic viewProps = folly::dynamic::object("opacity", 0.5);
  EXPECT_EQ(
      decodeBinaryPropsForDebug(writer.ints(), 0, ints.size(), viewPropName),
      viewProps);
  EXPECT_TRUE(
      binaryPropsMatch(writer.ints(), 0, ints.size(), viewProps, viewPropName));
  viewProps["opacity"] = 0.25;
  EXPECT_FALSE(
      binaryPropsMatch(writer.ints(), 0, ints.size(), viewProps, viewPropName));
}

TEST(BinaryPropsWriterTest, mixedIntegerOutsideInt32MatchesTheMapNumber) {
  std::vector<int32_t> records;
  BinaryPropsWriter writer(records);
  auto value = folly::dynamic(int64_t{2147483648});
  writer.set(512, value);
  auto names = +[](int32_t) -> BinaryPropName { return {"mixed"}; };
  folly::dynamic expected = folly::dynamic::object("mixed", value);
  EXPECT_TRUE(binaryPropsMatch(records, 0, records.size(), expected, names));
  expected["mixed"] = int64_t{2147483649};
  EXPECT_FALSE(binaryPropsMatch(records, 0, records.size(), expected, names));
  EXPECT_FALSE(
      binaryPropsDebug::isSameValue(folly::dynamic(-0.0), folly::dynamic(0)));
}

TEST(BinaryPropsWriterTest, replacesCodePointsAboveUnicodeRange) {
  std::vector<int32_t> ints;
  appendCodePoints(ints, "\xF4\x8F\xBF\xBF\xF4\x90\x80\x80\xF7\xBF\xBF\xBF");
  EXPECT_EQ(ints, (std::vector<int32_t>{3, 0x10ffff, 0xfffd, 0xfffd}));
}

TEST(BinaryPropsWriterTest, compactGeometryHasPresenceAndUntaggedBodies) {
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  writer.setCompact(512, pointValue, Point{1, 2});
  EXPECT_EQ(
      ints,
      (std::vector<int32_t>{512 << 8 | 11, 3, 3, 0x3f800000, 0x40000000}));
  EXPECT_EQ(binaryTokenSize(std::span<const int32_t>{ints}, 0), ints.size());
  EXPECT_EQ(
      decodeBinaryProp(ints.data(), 0, {"point", {}, &pointValue}),
      folly::dynamic(folly::dynamic::object("x", 1.0)("y", 2.0)));
}

TEST(BinaryPropsWriterTest, compactMasksHaveNoFieldCountLimit) {
  for (size_t count : {0, 1, 31, 32, 33, 65}) {
    std::vector<BinaryStructField> fields;
    for (size_t i = 0; i < count; ++i)
      fields.push_back({static_cast<int32_t>(i), "field", binaryInt32, true});
    BinaryStructDescriptor layout{fields};
    BinaryValueDescriptor value{BinaryValueKind::Struct, &layout};
    std::vector<int32_t> ints;
    BinaryPropsWriter writer{ints};
    auto structure = writer.beginCompactStruct(512, layout);
    for (size_t i = 0; i < count; ++i)
      structure.set(i, static_cast<int32_t>(i));
    writer.end(structure);
    EXPECT_EQ(ints.size(), 2 + layout.maskWords() + count);
    EXPECT_EQ(binaryBodySize(ints, 1, value), ints.size() - 1);
    if (count % 32) {
      ints[1 + layout.maskWords()] |=
          std::bit_cast<int32_t>(uint32_t{1} << (count % 32));
      EXPECT_THROW(binaryBodySize(ints, 1, value), std::invalid_argument);
    }
  }
}

TEST(
    BinaryPropsWriterTest,
    compactOrderUsesDescriptorOrdinalsAndKeepsLegacyIds) {
  std::array<BinaryStructField, 3> fields{
      {{4, "checked", binaryBool},
       {2, "busy", binaryBool},
       {3, "expanded", binaryBool}}};
  BinaryStructDescriptor layout{fields};
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  auto structure = writer.beginCompactStruct(512, layout);
  structure.set(4, true);
  structure.set(2, false);
  structure.set(3, true);
  writer.end(structure);
  EXPECT_EQ(ints, (std::vector<int32_t>{512 << 8 | 11, 4, 7, 1, 0, 1}));
  EXPECT_THROW(structure.set(4, true), std::invalid_argument);
}

TEST(
    BinaryPropsWriterTest,
    compactUnionsSelectArmsExplicitlyAndRollbackFailedFields) {
  std::array<BinaryValueDescriptor, 2> arms{{binaryFloat32, binaryFloat32}};
  BinaryValueDescriptor choice{BinaryValueKind::Union, nullptr, nullptr, arms};
  std::array<BinaryStructField, 1> fields{{{0, "choice", choice}}};
  BinaryStructDescriptor layout{fields};
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  auto structure = writer.beginCompactStruct(512, layout);
  auto before = ints;
  EXPECT_THROW(structure.set(0, 1.0f), std::invalid_argument);
  EXPECT_EQ(ints, before);
  structure.set(0, binaryUnionArm(1, 2.0f));
  writer.end(structure);
  EXPECT_EQ(ints, (std::vector<int32_t>{512 << 8 | 11, 3, 1, 1, 0x40000000}));
  auto invalid = ints;
  invalid[3] = 2;
  BinaryValueDescriptor value{BinaryValueKind::Struct, &layout};
  EXPECT_THROW(binaryBodySize(invalid, 1, value), std::invalid_argument);
}

struct EmptyBinaryStruct {};

template <typename Sink>
void writeFields(Sink&, const EmptyBinaryStruct&) {}

TEST(
    BinaryPropsWriterTest,
    NullableArraysKeepTheirBodiesInEveryDescriptorContext) {
  auto checkContexts = [&]<typename T>(
                           const BinaryValueDescriptor& array,
                           const std::vector<std::optional<T>>& values,
                           std::vector<int32_t> body,
                           const folly::dynamic& expected) {
    std::vector<int32_t> ints;
    BinaryPropsWriter writer{ints};
    writer.setCompact(512, array, values);
    auto words = std::vector<int32_t>{512 << 8 | 12};
    words.insert(words.end(), body.begin(), body.end());
    EXPECT_EQ(ints, words);
    EXPECT_EQ(
        decodeBinaryProp(ints.data(), 0, {"values", {}, &array}), expected);
    ints.clear();
    std::array<BinaryStructField, 1> fields{{{0, "values", array}}};
    BinaryStructDescriptor layout{fields};
    BinaryValueDescriptor structure{BinaryValueKind::Struct, &layout};
    auto sink = writer.beginCompactStruct(512, layout);
    sink.set(0, values);
    writer.end(sink);
    words = {512 << 8 | 11, static_cast<int32_t>(body.size() + 1), 1};
    words.insert(words.end(), body.begin(), body.end());
    EXPECT_EQ(ints, words);
    EXPECT_EQ(
        decodeBinaryProp(ints.data(), 0, {"parent", {}, &structure})["values"],
        expected);
    ints.clear();
    std::array<BinaryValueDescriptor, 2> unionArms{{binaryNull, array}};
    BinaryValueDescriptor unionValue{
        BinaryValueKind::Union, nullptr, nullptr, unionArms};
    std::array<BinaryStructField, 1> unionFields{{{0, "values", unionValue}}};
    BinaryStructDescriptor unionLayout{unionFields};
    BinaryValueDescriptor unionStructure{BinaryValueKind::Struct, &unionLayout};
    auto unionSink = writer.beginCompactStruct(512, unionLayout);
    unionSink.set(0, binaryUnionArm(1, values));
    writer.end(unionSink);
    words = {512 << 8 | 11, static_cast<int32_t>(body.size() + 2), 1, 1};
    words.insert(words.end(), body.begin(), body.end());
    EXPECT_EQ(ints, words);
    EXPECT_EQ(
        decodeBinaryProp(
            ints.data(), 0, {"parent", {}, &unionStructure})["values"],
        expected);
  };
  std::array<BinaryValueDescriptor, 2> arms{{binaryNull, pointValue}};
  BinaryValueDescriptor nullable{
      BinaryValueKind::Union, nullptr, nullptr, arms};
  BinaryValueDescriptor array{BinaryValueKind::Array, nullptr, &nullable};
  checkContexts(
      array,
      std::vector<std::optional<Point>>{std::nullopt, Point{1, 2}},
      {2, 6, 0, 1, 3, 3, 0x3f800000, 0x40000000},
      folly::dynamic::array(nullptr, folly::dynamic::object("x", 1)("y", 2)));
  BinaryStructDescriptor emptyLayout{};
  BinaryValueDescriptor emptyValue{BinaryValueKind::Struct, &emptyLayout};
  std::array<BinaryValueDescriptor, 2> emptyArms{{binaryNull, emptyValue}};
  BinaryValueDescriptor nullableEmpty{
      BinaryValueKind::Union, nullptr, nullptr, emptyArms};
  BinaryValueDescriptor emptyArray{
      BinaryValueKind::Array, nullptr, &nullableEmpty};
  checkContexts(
      emptyArray,
      std::vector<std::optional<EmptyBinaryStruct>>{
          std::nullopt, EmptyBinaryStruct{}},
      {2, 3, 0, 1, 0},
      folly::dynamic::array(nullptr, folly::dynamic::object()));
}

TEST(
    BinaryPropsWriterTest,
    compactNullableStructArraysUseUnionSelectorsEverywhere) {
  std::array<BinaryValueDescriptor, 2> arms{{binaryNull, pointValue}};
  BinaryValueDescriptor nullable{
      BinaryValueKind::Union, nullptr, nullptr, arms};
  BinaryValueDescriptor array{BinaryValueKind::Array, nullptr, &nullable};
  std::vector<std::optional<Point>> values{std::nullopt, Point{1, 2}};
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  writer.setCompact(512, array, values);
  EXPECT_EQ(
      ints,
      (std::vector<int32_t>{
          512 << 8 | 12, 2, 6, 0, 1, 3, 3, 0x3f800000, 0x40000000}));
  EXPECT_EQ(binaryBodySize(ints, 1, array), ints.size() - 1);
  auto expected = folly::dynamic::array(
      nullptr, folly::dynamic::object("x", 1.0)("y", 2.0));
  EXPECT_EQ(decodeBinaryProp(ints.data(), 0, {"points", {}, &array}), expected);
  for (size_t size = 0; size < ints.size(); ++size) {
    EXPECT_THROW(
        binaryTokenSize(std::span<const int32_t>{ints.data(), size}, 0),
        std::invalid_argument);
  }
  ints[2]--;
  EXPECT_THROW(binaryBodySize(ints, 1, array), std::invalid_argument);
}

TEST(BinaryPropsWriterTest, compactValidationStaysInsideItsRecord) {
  std::vector<int32_t> ints{512 << 8 | 11, 1, 3, 5 << 8 | 2, 99};
  EXPECT_THROW(
      binaryBodySize(std::span<const int32_t>{ints}.first(3), 1, pointValue),
      std::invalid_argument);
  EXPECT_THROW(
      decodeBinaryProp(ints.data(), 0, {"point", {}, &pointValue}),
      std::invalid_argument);
  EXPECT_EQ(binaryTokenSize(ints, 0), 3);
  EXPECT_EQ(ints[3], 5 << 8 | 2);
}

TEST(BinaryPropsWriterTest, compactFieldsPreserveNullEnumsPercentAndMixed) {
  enum class Checked { Mixed, None };
  std::array<std::string_view, 2> keywords{{"mixed", "none"}};
  BinaryValueDescriptor keyword{
      BinaryValueKind::Enum, nullptr, nullptr, {}, keywords};
  std::array<BinaryValueDescriptor, 2> checkedArms{{binaryBool, keyword}};
  BinaryValueDescriptor checked{
      BinaryValueKind::Union, nullptr, nullptr, checkedArms};
  std::array<BinaryValueDescriptor, 3> lengthArms{
      {binaryNull, binaryFloat32, binaryPercent}};
  BinaryValueDescriptor length{
      BinaryValueKind::Union, nullptr, nullptr, lengthArms};
  std::array<BinaryStructField, 4> fields{
      {{4, "checked", checked},
       {0, "length", length},
       {1, "absent", binaryString, true},
       {2, "mixed", binaryMixed}}};
  BinaryStructDescriptor layout{fields};
  BinaryValueDescriptor value{BinaryValueKind::Struct, &layout};
  validateBinaryDescriptor(value);
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  auto structure = writer.beginCompactStruct(512, layout);
  structure.setEnum(4, Checked::Mixed);
  structure.set(0, ValueUnit{25, UnitType::Percent});
  folly::dynamic mixed =
      folly::dynamic::object("a", folly::dynamic::array(1, nullptr, true));
  structure.set(2, mixed);
  writer.end(structure);
  auto decoded = decodeBinaryProp(ints.data(), 0, {"value", {}, &value});
  EXPECT_EQ(decoded["checked"].asString(), "mixed");
  EXPECT_EQ(decoded["length"].asString(), "25.000000%");
  EXPECT_EQ(decoded["mixed"], mixed);
  EXPECT_EQ(decoded.count("absent"), 0);
  ints.back() = 2;
  EXPECT_THROW(binaryBodySize(ints, 1, value), std::invalid_argument);
}

TEST(BinaryPropsWriterTest, compactRequiredAndEnumValidation) {
  std::array<std::string_view, 1> keywords{{"one"}};
  BinaryValueDescriptor keyword{
      BinaryValueKind::Enum, nullptr, nullptr, {}, keywords};
  std::array<BinaryStructField, 1> fields{{{0, "value", keyword}}};
  BinaryStructDescriptor layout{fields};
  BinaryValueDescriptor value{BinaryValueKind::Struct, &layout};
  std::vector<int32_t> missing{512 << 8 | 11, 1, 0};
  EXPECT_THROW(binaryBodySize(missing, 1, value), std::invalid_argument);
  std::vector<int32_t> invalid{512 << 8 | 11, 2, 1, 1};
  EXPECT_THROW(binaryBodySize(invalid, 1, value), std::invalid_argument);
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  auto structure = writer.beginCompactStruct(512, layout);
  EXPECT_THROW(writer.end(structure), std::invalid_argument);
}

TEST(BinaryPropsWriterTest, descriptorPrefixUsesWeightedPresenceMasks) {
  static constexpr std::array<BinaryValueDescriptor, 2> arms{
      {binaryFloat64, binaryFloat64}};
  static constexpr BinaryValueDescriptor threeWords{
      BinaryValueKind::Union, nullptr, nullptr, arms};
  static constexpr auto fields = [] {
    std::array<BinaryStructField, 65> result{};
    for (size_t i = 0; i < result.size(); ++i)
      result[i] = {
          static_cast<int32_t>(i),
          "f",
          i % 3 == 0       ? binaryFloat64
              : i % 3 == 1 ? binaryInt32
                           : threeWords,
          true};
    return result;
  }();
  static constexpr auto descriptor = makeBinaryStructDescriptor<fields>();
  std::array<int32_t, 3> masks{
      {static_cast<int32_t>(0xaaaaaaaa), static_cast<int32_t>(0xaaaaaaaa), 1}};
  size_t expected = 0;
  for (size_t i = 0; i <= fields.size(); ++i) {
    EXPECT_EQ(descriptor.prefixWords(masks, i), expected);
    if (i < fields.size() &&
        (static_cast<uint32_t>(masks[i / 32]) & (uint32_t{1} << (i % 32))))
      expected += fields[i].value.fixedWidth();
  }
  EXPECT_THROW(
      descriptor.prefixWords(std::span<const int32_t>{masks}.first(1), 32),
      std::invalid_argument);
}

TEST(BinaryPropsWriterTest, compactRootArrayRequiresStructElements) {
  BinaryValueDescriptor scalars{BinaryValueKind::Array, nullptr, &binaryInt32};
  std::vector<int32_t> ints;
  BinaryPropsWriter writer{ints};
  EXPECT_THROW(
      writer.setCompact(512, scalars, std::vector<int>{1}),
      std::invalid_argument);
  EXPECT_TRUE(ints.empty());
  std::array<int32_t, 4> malformed{{512 << 8 | 12, 1, 1, 7}};
  EXPECT_THROW(
      decodeBinaryProp(malformed.data(), 0, {"values", {}, &scalars}),
      std::invalid_argument);
  BinaryValueDescriptor nulls{BinaryValueKind::Array, nullptr, &binaryNull};
  std::array<int32_t, 2> body{{std::numeric_limits<int32_t>::max(), 0}};
  EXPECT_EQ(binaryBodySize(body, 0, nulls), 2);
}

} // namespace facebook::react
