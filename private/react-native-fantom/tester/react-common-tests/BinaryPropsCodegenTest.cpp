/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <folly/json.h>
#include <gtest/gtest.h>
#include <react/renderer/components/binaryprops/Props.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsDebug.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/RawPropsParser.h>

#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>
#include <react/renderer/uimanager/BinaryPropSchema.h>
#include <react/test_utils/MainPropsDiff.h>
#include <fstream>

namespace facebook::react {

namespace {

// Parses each commit on top of the previous props and checks that the binary
// records decode to the map payload. Returns the map payloads.
template <typename PropsT>
std::vector<folly::dynamic> expectRecordsEncodeTheDiffs(
    const std::vector<folly::dynamic>& commits) {
  ContextContainer contextContainer;
  PropsParserContext context{-1, contextContainer};
  RawPropsParser parser;
  parser.prepare<PropsT>();
  std::vector<folly::dynamic> payloads;
  auto previous = std::make_shared<const PropsT>();
  for (const auto& commit : commits) {
    RawProps raw(commit);
    raw.parse(parser);
    auto props = std::make_shared<const PropsT>(context, *previous, raw);
    std::vector<int32_t> records;
    BinaryPropsWriter writer(records);
    EXPECT_TRUE(props->getBinaryDiffProps(writer, previous.get()));
    for (size_t i = 0; i < records.size();
         i += binaryTokenSize(records.data(), i)) {
      EXPECT_NE(records[i] >> 8, static_cast<int32_t>(ViewPropId::Opacity));
    }
    auto payload = props->getDiffProps(previous.get());
    auto names = props->getBinaryPropNames();
    EXPECT_TRUE(binaryPropsMatch(
        writer.ints(),
        0,
        records.size(),
        payload,
        names,
        static_cast<int32_t>(ViewPropId::Transform)))
        << commit << "\n  binary:    "
        << decodeBinaryPropsForDebug(
               writer.ints(),
               0,
               records.size(),
               names,
               static_cast<int32_t>(ViewPropId::Transform))
        << "\n  Props 2.0: " << payload;
    payloads.push_back(std::move(payload));
    previous = props;
  }
  return payloads;
}

folly::dynamic toArray(std::span<const std::string_view> strings) {
  folly::dynamic result = folly::dynamic::array();
  for (auto string : strings) {
    result.push_back(std::string(string));
  }
  return result;
}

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

inline constexpr char FallbackFixtureName[] = "FallbackFixture";
using FallbackFixtureShadowNode = ConcreteViewShadowNode<
    FallbackFixtureName,
    BinaryPropsFixtureProps,
    ViewEventEmitter>;

TEST(BinaryPropsCodegenTest, GeneratedFlagOffDiffMatchesMainGolden) {
  expectMainPropsDiff<BinaryPropsFixtureProps>("BinaryPropsFixture");
}

TEST(BinaryPropsCodegenTest, RegistryProvidesGeneratedFallbackSchema) {
  auto context = std::make_shared<ContextContainer>();
  ComponentDescriptorProviderRegistry providers;
  providers.add(
      concreteComponentDescriptorProvider<
          ConcreteComponentDescriptor<FallbackFixtureShadowNode>>());
  auto registry = providers.createComponentDescriptorRegistry(
      {EventDispatcher::Shared{}, context, nullptr});
  auto schema = binaryComponentSchema(*registry, FallbackFixtureName, *context);
  auto names = BinaryPropsFixtureProps{}.getBinaryPropNames();
  for (int32_t id = 512; !names(id).name.empty(); ++id) {
    EXPECT_EQ(schema[std::to_string(id)]["name"], std::string(names(id).name));
  }
  EXPECT_EQ(schema.size(), 15);
  EXPECT_EQ(schema["517"]["name"], "mode");
  EXPECT_EQ(schema["517"]["values"], folly::dynamic::array("first", "second"));
  EXPECT_EQ(schema["525"]["name"], "details");
  EXPECT_EQ(schema["525"]["fields"][0]["name"], "label");
}

TEST(BinaryPropsCodegenTest, DecodesToTheStringDiffAcrossUpdatesAndResets) {
  folly::dynamic values = folly::dynamic::object("opacity", 0.25)(
      "title", "hello")("enabled", true)("count", 42)("precision", 0.125)(
      "mode", "second")("level", 2)("tint", 0xff112233)(
      "source", folly::dynamic::object("uri", "https://example.com/image.png"))(
      "point", folly::dynamic::object("x", 2)("y", 3))(
      "insets",
      folly::dynamic::object("left", 1)("right", 2)("top", 3)("bottom", 4))(
      "dimension", "50%")("numbers", folly::dynamic::array(1, 2, 3))(
      "details",
      folly::dynamic::object("label", "one")("amount", 2.5)("size", "large")(
          "origin", folly::dynamic::object("x", 4)))(
      "items",
      folly::dynamic::array(
          folly::dynamic::object("label", "two")("amount", 3.5)));
  folly::dynamic resets = folly::dynamic::object();
  for (const auto& [name, value] : values.items()) {
    resets[name] = nullptr;
  }
  expectRecordsEncodeTheDiffs<BinaryPropsFixtureProps>(
      {values, resets, values, folly::dynamic::object()});
}

// generateOptionalProperties: a cleared prop is an explicit null.
TEST(BinaryPropsCodegenTest, OptionalPropsSendNullWhenCleared) {
  auto payloads = expectRecordsEncodeTheDiffs<BinaryPropsOptionalFixtureProps>(
      {folly::dynamic::object("label", "a")("ratio", 0.5)(
           "shape", folly::dynamic::object("width", 2)),
       folly::dynamic::object("label", nullptr)("ratio", nullptr)(
           "shape", nullptr)});
  EXPECT_EQ(
      payloads[1],
      folly::dynamic(
          folly::dynamic::object("label", nullptr)("ratio", nullptr)(
              "shape", nullptr)));
}

// generateOptionalObjectProperties: an unset field is absent, a field with a
// default is sent.
TEST(BinaryPropsCodegenTest, OptionalObjectFieldsAreAbsentWhenUnset) {
  auto payloads =
      expectRecordsEncodeTheDiffs<BinaryPropsOptionalObjectFixtureProps>(
          {folly::dynamic::object(
               "config", folly::dynamic::object("name", "a")("scale", 2)),
           folly::dynamic::object("config", folly::dynamic::object())});
  EXPECT_EQ(
      payloads[1]["config"],
      folly::dynamic(folly::dynamic::object("count", 1)));
}

// The generated tables match binary-props-tables.json, which the generated
// Java delegates of the same specs are checked against.
TEST(BinaryPropsCodegenTest, TablesMatchTheSharedFixture) {
  std::ifstream input(BINARY_PROPS_TEST_FIXTURE_PATH);
  ASSERT_TRUE(input.good()) << BINARY_PROPS_TEST_FIXTURE_PATH;
  auto tables =
      folly::parseJson(std::string{std::istreambuf_iterator<char>{input}, {}});
  auto expected = tables["codegen"];
  std::vector<std::pair<std::string, BinaryPropNames>> components{
      {"BinaryPropsFixture", BinaryPropsFixtureProps{}.getBinaryPropNames()},
      {"BinaryPropsOptionalFixture",
       BinaryPropsOptionalFixtureProps{}.getBinaryPropNames()},
      {"BinaryPropsOptionalObjectFixture",
       BinaryPropsOptionalObjectFixtureProps{}.getBinaryPropNames()}};
  for (const auto& [component, names] : components) {
    folly::dynamic propNames = folly::dynamic::array();
    for (int32_t id = 512; !names(id).name.empty(); ++id) {
      propNames.push_back(std::string(names(id).name));
    }
    EXPECT_EQ(propNames, tables["propNames"][component]) << component;
    folly::dynamic enums = folly::dynamic::object();
    folly::dynamic structs = folly::dynamic::object();
    for (int32_t id = 512; !names(id).name.empty(); id++) {
      auto prop = names(id);
      if (!prop.values.empty()) {
        enums[std::string(prop.name)] = toArray(prop.values);
      }
      if (!prop.fields.empty()) {
        structs[std::string(prop.name)] = toFields(prop.fields);
      }
    }
    EXPECT_EQ(
        folly::dynamic(
            folly::dynamic::object("enums", enums)("structs", structs)),
        expected[component])
        << component;
  }
}

// A hand-written Props class has no names of its own: the debug check in
// FabricMountingManager compares its View records under the View names and
// leaves out its own records and its section.
TEST(BinaryPropsCodegenTest, HandWrittenPropsCheckTheirViewRecords) {
  struct HandWrittenProps : ViewProps {
    float lineWidth{1};

    bool getBinaryDiffProps(BinaryPropsWriter& writer, const Props* prevProps)
        const override {
      writeViewBinaryDiffProps(writer, prevProps);
      writer.set(BinaryPropsOptionalFixturePropId::ratio, lineWidth);
      auto section = writer.beginRaw(binaryComponentSectionId);
      section.ints().push_back(7);
      writer.end(section);
      return true;
    }
  };
  HandWrittenProps props;
  props.opacity = 0.5;
  std::vector<int32_t> records;
  BinaryPropsWriter writer(records);
  ASSERT_TRUE(props.getBinaryDiffProps(writer, nullptr));
  ASSERT_EQ(props.getBinaryPropNames(), nullptr);

  auto payload = props.getDiffProps(nullptr);
  EXPECT_EQ(payload, folly::dynamic(folly::dynamic::object("opacity", 0.5)));
  EXPECT_TRUE(binaryPropsMatch(
      writer.ints(),
      0,
      records.size(),
      payload,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
  payload["opacity"] = 0.25;
  EXPECT_FALSE(binaryPropsMatch(
      writer.ints(),
      0,
      records.size(),
      payload,
      viewPropName,
      static_cast<int32_t>(ViewPropId::Transform)));
}

} // namespace facebook::react
