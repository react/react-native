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

#ifdef RN_SERIALIZABLE_STATE

#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/scrollview/ScrollViewProps.h>
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/RawProps.h>
#include <react/renderer/core/RawPropsParser.h>
#include <react/utils/ContextContainer.h>

namespace facebook::react {

namespace {

using folly::dynamic;

const auto kRed = static_cast<int32_t>(0xFFFF0000);
const auto kBlue = static_cast<int32_t>(0xFF0000FF);

// Each commit's binary records decode to its Props 2.0 payload.
template <typename PropsT>
void expectRecordsEncodeTheDiffs(const std::vector<dynamic>& commits) {
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};
  auto previous = std::make_shared<const PropsT>();
  for (size_t i = 0; i < commits.size(); i++) {
    auto rawProps = RawProps(commits[i]);
    auto parser = RawPropsParser();
    parser.template prepare<PropsT>();
    rawProps.parse(parser);
    auto props =
        std::make_shared<const PropsT>(parserContext, *previous, rawProps);
    const Props* old = i == 0 ? nullptr : previous.get();
    auto payload = props->getDiffProps(old);
    std::vector<int32_t> records;
    BinaryPropsWriter writer{records};
    props->getBinaryDiffProps(writer, old);
    auto names = binaryPropNames(props->getDiffPropsImplementationTarget());
    EXPECT_TRUE(binaryPropsMatch(
        writer.ints(),
        0,
        records.size(),
        payload,
        names,
        static_cast<int32_t>(ViewPropId::Transform)))
        << "commit " << i << "\n  binary:    "
        << decodeBinaryPropsForDebug(
               writer.ints(),
               0,
               records.size(),
               names,
               static_cast<int32_t>(ViewPropId::Transform))
        << "\n  Props 2.0: " << payload;
    previous = props;
  }
}

} // namespace

// A Props subclass that does not write its own records sends its props as a
// map: the caller drops what the base class wrote.
TEST(BinaryPropsWriterTest, subclassesWithoutTheirOwnRecordsTakeTheMapPath) {
  struct LibraryProps : ViewProps {};
  std::vector<int32_t> records;
  BinaryPropsWriter writer{records};
  EXPECT_TRUE(ViewProps{}.getBinaryDiffProps(writer, nullptr));
  EXPECT_FALSE(LibraryProps{}.getBinaryDiffProps(writer, nullptr));
  EXPECT_TRUE(ImageProps{}.getBinaryDiffProps(writer, nullptr));
  EXPECT_TRUE(ParagraphProps{}.getBinaryDiffProps(writer, nullptr));
  EXPECT_TRUE(ScrollViewProps{}.getBinaryDiffProps(writer, nullptr));
}

// The nested values that the Props 2.0 payload tests do not reach.
TEST(BinaryPropsWriterTest, recordsEncodeTheNestedValuesOfEveryComponent) {
  expectRecordsEncodeTheDiffs<ViewProps>({
      dynamic::object(
          "transform",
          dynamic::array(
              dynamic::object("translateX", "50%"),
              dynamic::object("rotate", "45deg"),
              dynamic::object("scaleX", 2),
              dynamic::object("skewY", "10deg"),
              dynamic::object("perspective", 100)))(
          "transformOrigin", dynamic::array("10%", 5, 2))(
          "nativeBackgroundAndroid",
          dynamic::object("type", "RippleAndroid")("color", 0xff00ff00)(
              "borderless", true)("rippleRadius", 10))(
          "nativeForegroundAndroid",
          dynamic::object("type", "ThemeAttrAndroid")(
              "attribute", "selectableItemBackground"))(
          "hitSlop",
          dynamic::object("top", 1)("left", 2)("bottom", 3)("right", 4))(
          "accessibilityActions",
          dynamic::array(
              dynamic::object("name", "activate"),
              dynamic::object("name", "magic")("label", "Do it")))(
          "accessibilityLabelledBy", dynamic::array("a", "b"))(
          "experimental_accessibilityOrder", dynamic::array("c"))(
          "accessibilityLabel", "za\u017c\u00f3\u0142\u0107 \U0001F600")(
          "backgroundImage",
          dynamic::array(
              dynamic::object("type", "radial-gradient")("shape", "circle")(
                  "size", "closest-side")(
                  "position", dynamic::object("top", "10%")("left", 20))(
                  "colorStops",
                  dynamic::array(
                      dynamic::object("color", kRed)("position", nullptr),
                      dynamic::object("color", kBlue)("position", "40%"))),
              dynamic::object("type", "linear-gradient")(
                  "direction",
                  dynamic::object("type", "keyword")("value", "to top right"))(
                  "colorStops",
                  dynamic::array(
                      dynamic::object("color", kRed)("position", nullptr),
                      dynamic::object("color", kBlue)("position", nullptr)))))(
          "filter",
          dynamic::array(
              dynamic::object("brightness", 0.5),
              dynamic::object(
                  "dropShadow",
                  dynamic::object("offsetX", 1)("offsetY", 2)(
                      "standardDeviation", 3)("color", kRed))))(
          "boxShadow",
          dynamic::array(
              dynamic::object("offsetX", 1)("offsetY", 2)("blurRadius", 3)(
                  "spreadDistance", 4)("color", kRed)("inset", true))),
      dynamic::object("transform", nullptr)("transformOrigin", nullptr)(
          "nativeBackgroundAndroid", nullptr)("hitSlop", nullptr)(
          "accessibilityActions", nullptr)("backgroundImage", nullptr),
  });
  expectRecordsEncodeTheDiffs<ParagraphProps>({
      dynamic::object(
          "textShadowOffset", dynamic::object("width", 1)("height", 2))(
          "fontFamily", "serif")("fontVariant", dynamic::array("small-caps"))(
          "textAlign", "justify")("fontWeight", "bold")("letterSpacing", 2),
      dynamic::object("textShadowOffset", nullptr)("textAlign", nullptr)(
          "letterSpacing", nullptr),
  });
  expectRecordsEncodeTheDiffs<ScrollViewProps>({
      dynamic::object(
          "maintainVisibleContentPosition",
          dynamic::object("minIndexForVisible", 1)(
              "autoscrollToTopThreshold", 10))(
          "contentOffset", dynamic::object("x", 1)("y", 2))(
          "contentInset",
          dynamic::object("top", 1)("left", 2)("bottom", 3)("right", 4))(
          "snapToOffsets", dynamic::array(1, 2.5))(
          "fadingEdgeLength", dynamic::object("start", 1)("end", 2))(
          "snapToAlignment", "center"),
      dynamic::object("maintainVisibleContentPosition", nullptr)(
          "fadingEdgeLength", 5)("snapToAlignment", nullptr),
  });
  expectRecordsEncodeTheDiffs<ImageProps>({
      dynamic::object(
          "source",
          dynamic::array(
              dynamic::object("uri", "https://a/b.png")("width", 1)(
                  "height", 2)("scale", 2)(
                  "headers", dynamic::object("X-A", "b"))))(
          "defaultSource", dynamic::object("uri", "d.png"))(
          "loadingIndicatorSrc", dynamic::object("uri", "l.png"))(
          "capInsets",
          dynamic::object("top", 1)("left", 2)("bottom", 3)("right", 4))(
          "resizeMode", "contain"),
      dynamic::object("source", dynamic::array())("defaultSource", nullptr),
  });
}

} // namespace facebook::react

#endif

namespace facebook::react {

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

folly::dynamic sharedTables() {
  auto path = std::string(__FILE__);
  path.resize(path.find("/ReactCommon/"));
  path +=
      "/ReactAndroid/src/test/resources/com/facebook/react/uimanager/binary-props-tables.json";
  std::ifstream input(path);
  EXPECT_TRUE(input.good()) << path;
  return folly::parseJson(
      std::string{std::istreambuf_iterator<char>{input}, {}});
}

} // namespace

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

// BinaryPropsTest.kt checks BinaryPropIds.kt against the same file.
TEST(BinaryPropsWriterTest, tablesMatchTheSharedFixture) {
  auto tables = sharedTables();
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

#ifdef RN_SERIALIZABLE_STATE

// Every value of every enum prop decodes to the string Props 2.0 sends.
TEST(BinaryPropsWriterTest, recordsEncodeEveryEnumValue) {
  auto tables = sharedTables();
  auto commits = [&](std::initializer_list<const char*> components) {
    std::vector<dynamic> result;
    for (auto component : components) {
      auto structs = tables["structs"].getDefault(component, dynamic::object());
      for (const auto& [prop, values] : tables["enums"][component].items()) {
        // Enum values of a struct prop are not a value of the prop itself.
        if (structs.count(prop) != 0) {
          continue;
        }
        for (const auto& value : values) {
          result.push_back(dynamic::object(prop, value));
        }
      }
    }
    return result;
  };
  expectRecordsEncodeTheDiffs<ViewProps>(commits({"View"}));
  expectRecordsEncodeTheDiffs<ParagraphProps>(commits({"View", "Paragraph"}));
  expectRecordsEncodeTheDiffs<ImageProps>(commits({"View", "Image"}));
  expectRecordsEncodeTheDiffs<ScrollViewProps>(commits({"View", "ScrollView"}));
}

#endif

TEST(BinaryPropsWriterTest, replacesCodePointsAboveUnicodeRange) {
  std::vector<int32_t> ints;
  appendCodePoints(ints, "\xF4\x8F\xBF\xBF\xF4\x90\x80\x80\xF7\xBF\xBF\xBF");
  EXPECT_EQ(ints, (std::vector<int32_t>{3, 0x10ffff, 0xfffd, 0xfffd}));
}

} // namespace facebook::react
