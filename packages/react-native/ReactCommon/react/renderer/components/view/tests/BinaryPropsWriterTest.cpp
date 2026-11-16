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

TEST(BinaryPropsWriterTest, mixedScrollPropChangesShapeAndResets) {
  expectRecordsEncodeTheDiffs<ScrollViewProps>({
      dynamic::object("fadingEdgeLength", 7),
      dynamic::object(
          "fadingEdgeLength", dynamic::object("start", 1)("end", 2)),
      dynamic::object(
          "fadingEdgeLength",
          dynamic::array(1, nullptr, dynamic::object("nested", true))),
      dynamic::object("fadingEdgeLength", "text"),
      dynamic::object("fadingEdgeLength", nullptr),
      dynamic::object(),
  });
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

// A layout is its kind, or an object with its kind and its enum values,
// element, arms or fields.
folly::dynamic toLayout(const BinaryValueDescriptor& value) {
  switch (value.kind) {
    case BinaryValueKind::Null:
      return "null";
    case BinaryValueKind::Bool:
      return "bool";
    case BinaryValueKind::Int32:
      return "int32";
    case BinaryValueKind::Float32:
      return "float32";
    case BinaryValueKind::Float64:
      return "float64";
    case BinaryValueKind::Percent:
      return "percent";
    case BinaryValueKind::String:
      return "string";
    case BinaryValueKind::Mixed:
      return "mixed";
    case BinaryValueKind::Enum: {
      auto values = toArray(value.values);
      for (auto number : value.numericValues) {
        values.push_back(number);
      }
      return folly::dynamic::object("enum", std::move(values));
    }
    case BinaryValueKind::Array:
      return folly::dynamic::object("array", toLayout(*value.element));
    case BinaryValueKind::Union: {
      folly::dynamic arms = folly::dynamic::array();
      for (const auto& arm : value.arms) {
        arms.push_back(toLayout(arm));
      }
      return folly::dynamic::object("union", std::move(arms));
    }
    case BinaryValueKind::Struct: {
      folly::dynamic fields = folly::dynamic::array();
      for (const auto& field : value.structure->fields) {
        folly::dynamic entry = folly::dynamic::object(
            "name", std::string(field.name))("value", toLayout(field.value));
        if (field.optional) {
          entry["optional"] = true;
        }
        fields.push_back(std::move(entry));
      }
      return folly::dynamic::object("struct", std::move(fields));
    }
  }
  return nullptr;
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
      if (prop.layout != nullptr) {
        structs[std::string(prop.name)] = toLayout(*prop.layout);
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
  EXPECT_EQ(decoded["length"].asString(), "25%");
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

TEST(BinaryPropsWriterTest, compactFixturesDecodeAcrossCppAndJava) {
  auto path = std::string(BINARY_PROPS_TEST_FIXTURE_PATH);
  path.replace(
      path.rfind("binary-props-tables.json"),
      std::string::npos,
      "binary-props-compact.json");
  std::ifstream input(path);
  ASSERT_TRUE(input.good()) << path;
  auto fixtures =
      folly::parseJson(std::string{std::istreambuf_iterator<char>{input}, {}});
  std::array<BinaryStructField, 2> pointLabelFields{
      {{0, "x", binaryFloat32}, {1, "label", binaryString, true}}};
  BinaryStructDescriptor pointLabel{pointLabelFields};
  BinaryValueDescriptor pointLabelValue{BinaryValueKind::Struct, &pointLabel};
  std::array<BinaryStructField, 4> doubleFields{
      {{0, "d", binaryFloat64, true},
       {1, "i", binaryInt32, true},
       {2, "after", binaryString, true},
       {3, "tail", binaryInt32, true}}};
  BinaryStructDescriptor doubleLayout{doubleFields};
  BinaryValueDescriptor doubleValue{BinaryValueKind::Struct, &doubleLayout};
  std::array<BinaryStructField, 0> emptyFields{};
  BinaryStructDescriptor empty{emptyFields};
  BinaryValueDescriptor emptyValue{BinaryValueKind::Struct, &empty};
  std::array<BinaryValueDescriptor, 2> nullableArms{{binaryNull, emptyValue}};
  BinaryValueDescriptor nullable{
      BinaryValueKind::Union, nullptr, nullptr, nullableArms};
  BinaryValueDescriptor nullableArray{
      BinaryValueKind::Array, nullptr, &nullable};
  std::array<BinaryStructField, 1> mixedFields{{{0, "value", binaryMixed}}};
  BinaryStructDescriptor mixed{mixedFields};
  BinaryValueDescriptor mixedValue{BinaryValueKind::Struct, &mixed};
  std::array<BinaryValueDescriptor, 2> dimensionArms{
      {binaryFloat32, binaryPercent}};
  BinaryValueDescriptor dimension{
      BinaryValueKind::Union, nullptr, nullptr, dimensionArms};
  std::array<BinaryStructField, 1> dimensionFields{{{0, "width", dimension}}};
  BinaryStructDescriptor dimensionLayout{dimensionFields};
  BinaryValueDescriptor dimensionValue{
      BinaryValueKind::Struct, &dimensionLayout};
  for (const auto& fixture : fixtures) {
    SCOPED_TRACE(fixture["name"].asString());
    std::vector<int32_t> ints;
    for (const auto& word : fixture["ints"])
      ints.push_back(static_cast<int32_t>(word.asInt()));
    const BinaryValueDescriptor* layout = nullptr;
    std::vector<std::string> names;
    std::vector<BinaryStructField> fields;
    BinaryStructDescriptor wide{};
    BinaryValueDescriptor wideValue{BinaryValueKind::Struct, &wide};
    auto kind = fixture["layout"].asString();
    if (kind == "hitSlop")
      layout = &edgeInsetsValue;
    else if (kind == "accessibilityState")
      layout =
          viewPropName(static_cast<int32_t>(ViewPropId::AccessibilityState))
              .layout;
    else if (kind == "backgroundImage")
      layout = viewPropName(static_cast<int32_t>(ViewPropId::BackgroundImage))
                   .layout;
    else if (kind == "accessibilityActions")
      layout =
          viewPropName(static_cast<int32_t>(ViewPropId::AccessibilityActions))
              .layout;
    else if (kind == "pointLabel")
      layout = &pointLabelValue;
    else if (kind == "doublePrefix")
      layout = &doubleValue;
    else if (kind == "nullableEmptyStructs")
      layout = &nullableArray;
    else if (kind == "mixed")
      layout = &mixedValue;
    else if (kind == "dimension")
      layout = &dimensionValue;
    else if (kind == "point")
      layout = &pointValue;
    else if (kind == "size")
      layout = &sizeValue;
    else if (kind == "maintainVisible")
      layout = binaryPropNames("ScrollView")(
                   static_cast<int32_t>(
                       ScrollViewPropId::MaintainVisibleContentPosition))
                   .layout;
    else if (kind == "imageSource")
      layout = binaryPropNames("Image")(
                   static_cast<int32_t>(ImagePropId::DefaultSource))
                   .layout;
    else if (kind == "wide") {
      auto count = fixture["fieldCount"].asInt();
      names.reserve(count);
      for (int32_t i = 0; i < count; ++i)
        names.push_back("f" + std::to_string(i));
      for (int32_t i = 0; i < count; ++i)
        fields.push_back({i, names[i], binaryInt32, true});
      wide.fields = fields;
      layout = &wideValue;
    }
    ASSERT_NE(layout, nullptr);
    if (kind == "dimension") {
      std::vector<int32_t> written;
      BinaryPropsWriter writer{written};
      auto sink = writer.beginCompactStruct(512, dimensionLayout);
      sink.set(
          0,
          binaryUnionArm(
              static_cast<size_t>(ints[3]), std::bit_cast<float>(ints[4])));
      writer.end(sink);
      EXPECT_EQ(written, ints);
    }
    validateBinaryDescriptor(*layout);
    EXPECT_EQ(binaryTokenSize(std::span<const int32_t>{ints}, 0), ints.size());
    EXPECT_EQ(binaryBodySize(ints, 1, *layout), ints.size() - 1);
    EXPECT_EQ(
        decodeBinaryPropForDebug(ints.data(), 0, {"value", {}, layout}),
        fixture["value"]);
  }
}

TEST(
    BinaryPropsWriterTest,
    independentWritersCanExcludeBaseViewNamesFromPrivatePayloads) {
  for (size_t i = 0; i < viewPropNames.size(); ++i) {
    auto id = viewPropId(viewPropNames[i]);
    ASSERT_TRUE(id.has_value());
    EXPECT_EQ(viewPropNames[static_cast<size_t>(*id) - 1], viewPropNames[i]);
  }
  EXPECT_EQ(viewPropId("data"), std::nullopt);
  EXPECT_EQ(viewPropId(""), std::nullopt);
}

} // namespace facebook::react
