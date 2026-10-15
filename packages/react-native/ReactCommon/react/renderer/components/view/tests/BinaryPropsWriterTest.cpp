/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/core/BinaryPropsDebug.h>

#include <folly/json.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/components/view/DynamicPropsSink.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <yoga/enums/Overflow.h>

#include <fstream>
#include <span>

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
          32 << 8 | 9,
          4,
          8, // hitSlop: Struct of 4 fields in 8 ints
          0 << 8 | 3,
          0x3f800000, // left: 1
          1 << 8 | 3,
          0x40000000, // top: 2
          2 << 8 | 3,
          0x40400000, // right: 3
          3 << 8 | 3,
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
      return {"hitSlop", {}, edgeInsetsFields};
    case ViewPropId::ShadowOffset:
      return {"shadowOffset", {}, sizeFields};
    default:
      return viewPropName(propId);
  }
}

} // namespace

// A struct writes its set fields by id; both sinks get them from writeFields.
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
      writer.ints(),
      0,
      ints.size(),
      expected,
      propWithGeometry,
      static_cast<int32_t>(ViewPropId::Transform)));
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
      decodeBinaryPropsForDebug(
          writer.ints(),
          0,
          ints.size(),
          viewPropName,
          static_cast<int32_t>(ViewPropId::Transform)),
      withoutRaw);
  folly::dynamic withRaw = withoutRaw;
  withRaw["transform"] = folly::dynamic::array(1);
  EXPECT_TRUE(binaryPropsMatch(
      writer.ints(),
      0,
      ints.size(),
      withRaw,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
  EXPECT_TRUE(binaryPropsMatch(
      writer.ints(),
      0,
      ints.size(),
      withoutRaw,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
  withRaw["zIndex"] = 3;
  EXPECT_FALSE(binaryPropsMatch(
      writer.ints(),
      0,
      ints.size(),
      withRaw,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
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
      decodeBinaryPropsForDebug(
          writer.ints(),
          0,
          ints.size(),
          viewPropName,
          static_cast<int32_t>(ViewPropId::Transform)),
      viewProps);
  EXPECT_TRUE(binaryPropsMatch(
      writer.ints(),
      0,
      ints.size(),
      viewProps,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
  viewProps["opacity"] = 0.25;
  EXPECT_FALSE(binaryPropsMatch(
      writer.ints(),
      0,
      ints.size(),
      viewProps,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
}

namespace {

folly::dynamic toArray(std::span<const std::string_view> strings) {
  folly::dynamic result = folly::dynamic::array();
  for (auto string : strings) {
    result.push_back(std::string(string));
  }
  return result;
}

// A field is its name, or an object with its name and its values or fields.
folly::dynamic toFields(BinaryPropFields fields) {
  folly::dynamic result = folly::dynamic::array();
  for (const auto& field : fields) {
    if (field.values.empty() && field.fields.empty()) {
      result.push_back(std::string(field.name));
      continue;
    }
    folly::dynamic entry =
        folly::dynamic::object("name", std::string(field.name));
    if (!field.values.empty()) {
      entry["values"] = toArray(field.values);
    }
    if (!field.fields.empty()) {
      entry["fields"] = toFields(field.fields);
    }
    result.push_back(std::move(entry));
  }
  return result;
}

} // namespace

// BinaryPropsTest.kt checks BinaryPropIds.kt against the same file.
TEST(BinaryPropsWriterTest, tablesMatchTheSharedFixture) {
  auto path = std::string(__FILE__);
  path.resize(path.find("/ReactCommon/"));
  path +=
      "/ReactAndroid/src/test/resources/com/facebook/react/uimanager/binary-props-tables.json";
  std::ifstream input(path);
  ASSERT_TRUE(input.good()) << path;
  auto tables =
      folly::parseJson(std::string{std::istreambuf_iterator<char>{input}, {}});

  EXPECT_EQ(tables["transformOperations"], toArray(transformOperationNames));
  for (const auto& [component, expected] : tables["enums"].items()) {
    auto names = binaryPropNames(component.asString());
    ASSERT_NE(names, nullptr) << component;
    // Each component lists the props of its own ids: View 1-511, others 512+.
    int32_t first = component == "View" ? 1 : 512;
    folly::dynamic propNames = folly::dynamic::array();
    folly::dynamic enums = folly::dynamic::object();
    folly::dynamic structs = folly::dynamic::object();
    for (int32_t id = first; id < first + 511; id++) {
      auto prop = names(id);
      if (!prop.name.empty())
        propNames.push_back(std::string(prop.name));
      if (!prop.values.empty()) {
        enums[std::string(prop.name)] = toArray(prop.values);
      }
      if (!prop.fields.empty()) {
        structs[std::string(prop.name)] = toFields(prop.fields);
      }
    }
    EXPECT_EQ(propNames, tables["propNames"][component]) << component;
    EXPECT_EQ(enums, expected) << component;
    EXPECT_EQ(
        structs,
        tables["structs"].getDefault(component, folly::dynamic::object()))
        << component;
  }
}

TEST(BinaryPropsWriterTest, replacesCodePointsAboveUnicodeRange) {
  std::vector<int32_t> ints;
  appendCodePoints(ints, "\xF4\x8F\xBF\xBF\xF4\x90\x80\x80\xF7\xBF\xBF\xBF");
  EXPECT_EQ(ints, (std::vector<int32_t>{3, 0x10ffff, 0xfffd, 0xfffd}));
}

} // namespace facebook::react
