/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <folly/json.h>
#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <react/renderer/components/binaryprops/Props.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsDebug.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/RawPropsParser.h>
#include <react/renderer/debug/DebugStringConvertible.h>

#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>
#include <react/renderer/uimanager/BinaryPropSchema.h>
#include <react/test_utils/MainPropsDiff.h>
#include <format>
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
  EXPECT_EQ(schema.size(), 16);
  EXPECT_EQ(schema["527"], binaryPropSchema(names(527)));
  EXPECT_EQ(schema["517"]["name"], "mode");
  EXPECT_EQ(schema["517"]["values"], folly::dynamic::array("first", "second"));
  EXPECT_EQ(schema["525"]["name"], "details");
  EXPECT_EQ(schema["525"]["layout"]["fields"][0]["name"], "label");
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

TEST(BinaryPropsCodegenTest, MixedUndefinedAndNullClearThePreviousValue) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  ContextContainer container;
  PropsParserContext context{-1, container};
  RawPropsParser parser;
  parser.prepare<BinaryPropsFixtureProps>();
  for (bool undefined : {false, true}) {
    jsi::Object object(*runtime);
    object.setProperty(*runtime, "payload", 7.0);
    RawProps raw(*runtime, jsi::Value(*runtime, object));
    raw.parse(parser);
    BinaryPropsFixtureProps previous(context, BinaryPropsFixtureProps{}, raw);
    object.setProperty(
        *runtime,
        "payload",
        undefined ? jsi::Value::undefined() : jsi::Value::null());
    RawProps cleared(*runtime, jsi::Value(*runtime, object));
    cleared.parse(parser);
    BinaryPropsFixtureProps props(context, previous, cleared);
    std::vector<int32_t> records;
    BinaryPropsWriter writer(records);
    ASSERT_TRUE(props.getBinaryDiffProps(writer, &previous));
    EXPECT_EQ(
        records,
        (std::vector<int32_t>{
            static_cast<int32_t>(BinaryPropsFixturePropId::payload) << 8}));
    folly::dynamic expected = folly::dynamic::object("payload", nullptr);
    EXPECT_EQ(props.getDiffProps(&previous), expected);
    EXPECT_TRUE(binaryPropsMatch(
        records, 0, records.size(), expected, props.getBinaryPropNames()));
  }
}

TEST(BinaryPropsCodegenTest, MixedValuesMatchMapsAcrossShapesAndResets) {
  std::ifstream input(BINARY_PROPS_MIXED_FIXTURE_PATH);
  ASSERT_TRUE(input.good());
  auto fixture =
      folly::parseJson(std::string{std::istreambuf_iterator<char>{input}, {}});
  ContextContainer container;
  PropsParserContext context{-1, container};
  RawPropsParser parser;
  parser.prepare<BinaryPropsFixtureProps>();
  auto previous = std::make_shared<const BinaryPropsFixtureProps>();
  std::vector<folly::dynamic> commits;
  for (const auto& sample : fixture["samples"]) {
    folly::dynamic commit = folly::dynamic::object("payload", sample["value"]);
    commits.push_back(commit);
    RawProps raw(commit);
    raw.parse(parser);
    auto props = std::make_shared<const BinaryPropsFixtureProps>(
        context, *previous, raw);
    std::vector<int32_t> records;
    BinaryPropsWriter writer(records);
    ASSERT_TRUE(props->getBinaryDiffProps(writer, previous.get()));
    std::vector<int32_t> expected;
    for (const auto& token : sample["token"]) {
      expected.push_back(token.asInt());
    }
    expected[0] |= static_cast<int32_t>(BinaryPropsFixturePropId::payload) << 8;
    EXPECT_EQ(records, expected) << commit;
    previous = props;
  }
  commits.push_back(folly::dynamic::object());
  auto payloads = expectRecordsEncodeTheDiffs<BinaryPropsFixtureProps>(commits);
  EXPECT_TRUE(payloads.back().empty());
  payloads =
      expectRecordsEncodeTheDiffs<BinaryPropsOptionalFixtureProps>(commits);
  EXPECT_TRUE(payloads.back().empty());
  EXPECT_EQ(payloads[payloads.size() - 2]["payload"], nullptr);
  EXPECT_EQ(fixture["schema"]["527"], binaryPropSchema({"payload"}));
}

TEST(
    BinaryPropsCodegenTest,
    HandWrittenMixedRecordsUseTheSameWriterInsideRawSections) {
  folly::dynamic value = folly::dynamic::object(
      "items", folly::dynamic::array(1, nullptr, "text"));
  std::vector<int32_t> records;
  BinaryPropsWriter writer(records);
  auto section = writer.beginRaw(binaryComponentSectionId);
  BinaryPropsWriter nested(section.ints());
  nested.set(BinaryPropsFixturePropId::payload, value);
  writer.end(section);
  EXPECT_EQ(decodeBinaryProp(writer.ints().data(), 2, {"payload"}), value);
  EXPECT_EQ(binaryTokenSize(writer.ints().data(), 0), records.size());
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
    folly::dynamic numericEnums = folly::dynamic::object();
    folly::dynamic enums = folly::dynamic::object();
    folly::dynamic structs = folly::dynamic::object();
    for (int32_t id = 512; !names(id).name.empty(); id++) {
      auto prop = names(id);
      if (prop.layout && !prop.layout->numericValues.empty()) {
        auto values = folly::dynamic::array();
        for (auto number : prop.layout->numericValues)
          values.push_back(number);
        numericEnums[std::string(prop.name)] = std::move(values);
      }
      if (!prop.values.empty()) {
        enums[std::string(prop.name)] = toArray(prop.values);
      }
      if (prop.layout->kind == BinaryValueKind::Struct ||
          prop.layout->isCompactStructArray()) {
        structs[std::string(prop.name)] = toLayout(*prop.layout);
      }
    }
    folly::dynamic actual =
        folly::dynamic::object("enums", enums)("structs", structs);
    if (!numericEnums.empty())
      actual["numericEnums"] = std::move(numericEnums);
    EXPECT_EQ(actual, expected[component]) << component;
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

namespace {
struct LibraryData {
  int32_t x{7};
  YGValue unit{.03125f, YGUnitPercent};
};
inline constexpr std::array<BinaryStructField, 2> libraryDataFields{
    {{0, "x", binaryInt32}, {1, "unit", binaryYogaValueDescriptor, true}}};
inline constexpr auto libraryDataLayout =
    makeBinaryStructDescriptor<libraryDataFields>();
inline constexpr BinaryValueDescriptor libraryDataValue{
    BinaryValueKind::Struct,
    &libraryDataLayout};
inline constexpr BinaryValueDescriptor libraryItemsValue{
    BinaryValueKind::Array,
    nullptr,
    &libraryDataValue};
constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<LibraryData>) {
  return libraryDataLayout;
}
template <typename Sink>
void writeFields(Sink& sink, const LibraryData& data) {
  sink.set(0, data.x);
  sink.set(1, data.unit);
}
struct LibraryProps : ViewProps {
  using ViewProps::ViewProps;
  LibraryProps() = default;
  BinaryPropNames getBinaryPropNames() const override {
    return +[](int32_t id) -> BinaryPropName {
      if (id == 512)
        return {"data", {}, &libraryDataValue};
      if (id == 513)
        return {"items", {}, &libraryItemsValue};
      if (id == 0)
        return {"private"};
      return id < 512 ? viewPropName(id) : BinaryPropName{};
    };
  }
  bool getBinaryDiffProps(BinaryPropsWriter& writer, const Props* previous)
      const override {
    writeViewBinaryDiffProps(writer, previous);
    writer.set(512, LibraryData{});
    writer.set(513, std::vector<LibraryData>{LibraryData{}});
    auto section = writer.beginRaw(0);
    BinaryPropsWriter nested(section.ints());
    nested.set(1, folly::dynamic(folly::dynamic::object("label", "cpp")));
    writer.end(section);
    return true;
  }
  folly::dynamic getDiffProps(const Props* previous) const override {
    auto props = ViewProps::getDiffProps(previous);
    folly::dynamic data = folly::dynamic::object("x", 7)("unit", "0.03125%");
    props["data"] = data;
    props["items"] = folly::dynamic::array(data);
    props["private"] = folly::dynamic::object("label", "cpp");
    return props;
  }
};
struct SparseLibraryProps : LibraryProps {
  using LibraryProps::LibraryProps;
  SparseLibraryProps() = default;
  BinaryPropNames getBinaryPropNames() const override {
    return +[](int32_t id) -> BinaryPropName {
      return id == 600 ? BinaryPropName{"data", {}, &libraryDataValue}
                       : BinaryPropName{};
    };
  }
};
inline constexpr char LibraryName[] = "NativeLibrary";
inline constexpr char SparseLibraryName[] = "SparseNativeLibrary";
using LibraryNode =
    ConcreteViewShadowNode<LibraryName, LibraryProps, ViewEventEmitter>;
using SparseLibraryNode = ConcreteViewShadowNode<
    SparseLibraryName,
    SparseLibraryProps,
    ViewEventEmitter>;
} // namespace

inline constexpr char OptionalObjectFallbackName[] = "OptionalObjectFallback";
using OptionalObjectFallbackNode = ConcreteViewShadowNode<
    OptionalObjectFallbackName,
    BinaryPropsOptionalObjectFixtureProps,
    ViewEventEmitter>;

inline constexpr char RichFixtureName[] = "BinaryPropsRichFixture";
using RichFixtureNode = ConcreteViewShadowNode<
    RichFixtureName,
    BinaryPropsRichFixtureProps,
    ViewEventEmitter>;

TEST(BinaryPropsCodegenTest, ExportsCompactSchemaAndRecordsFromRegistry) {
  auto context = std::make_shared<ContextContainer>();
  ComponentDescriptorProviderRegistry providers;
  providers.add(
      concreteComponentDescriptorProvider<
          ConcreteComponentDescriptor<FallbackFixtureShadowNode>>());
  providers.add(
      concreteComponentDescriptorProvider<
          ConcreteComponentDescriptor<OptionalObjectFallbackNode>>());
  providers.add(
      concreteComponentDescriptorProvider<
          ConcreteComponentDescriptor<LibraryNode>>());
  providers.add(
      concreteComponentDescriptorProvider<
          ConcreteComponentDescriptor<SparseLibraryNode>>());
  providers.add(
      concreteComponentDescriptorProvider<
          ConcreteComponentDescriptor<RichFixtureNode>>());
  auto registry = providers.createComponentDescriptorRegistry(
      {EventDispatcher::Shared{}, context, nullptr});
  auto fixtures = folly::dynamic::array();
  auto append = [&]<typename PropsT>(std::string name, folly::dynamic input) {
    RawPropsParser parser;
    parser.prepare<PropsT>();
    RawProps raw(input);
    raw.parse(parser);
    PropsT previous;
    PropsT props(PropsParserContext{0, *context}, previous, raw);
    std::vector<int32_t> records;
    BinaryPropsWriter writer(records);
    ASSERT_TRUE(props.getBinaryDiffProps(writer, &previous));
    auto words = folly::dynamic::array();
    for (auto word : records)
      words.push_back(word);
    auto expected = props.getDiffProps(&previous);
    EXPECT_TRUE(binaryPropsMatch(
        records, 0, records.size(), expected, props.getBinaryPropNames()));
    expected.erase("private");
    fixtures.push_back(
        folly::dynamic::object("component", name)(
            "schema", binaryComponentSchema(*registry, name, *context))(
            "ints", std::move(words))("value", std::move(expected)));
  };
  append.operator()<BinaryPropsFixtureProps>(
      FallbackFixtureName,
      folly::dynamic::object("level", 2)(
          "details",
          folly::dynamic::object("label", "label")("amount", .25)(
              "size", "large")("origin", folly::dynamic::object("x", 1.5)))(
          "items",
          folly::dynamic::array(
              folly::dynamic::object("label", "item")("amount", .5))));
  append.operator()<BinaryPropsOptionalObjectFixtureProps>(
      OptionalObjectFallbackName,
      folly::dynamic::object("config", folly::dynamic::object("scale", 2.0)));
  append.operator()<LibraryProps>(LibraryName, folly::dynamic::object());
  append.operator()<BinaryPropsRichFixtureProps>(
      RichFixtureName, folly::parseJson(R"({"config":{
    "choices":["second","first"], "colors":[-16776961,-65536], "offsets":[{"x":2,"y":3}],
    "dimensions":[2,"0.03125%","auto"], "nested":[[{"label":"nested","payload":{"a":[true,null]}}]],
    "image":{"uri":"https://example.com/image.png","headers":{"Accept":"image/png"}}, "level":2
  }})"));
  auto dense = binaryComponentSchema(*registry, LibraryName, *context);
  EXPECT_EQ(dense.size(), 2);
  EXPECT_EQ(dense["512"]["name"], "data");
  EXPECT_TRUE(
      binaryComponentSchema(*registry, SparseLibraryName, *context).empty());
  auto percentCases = folly::dynamic::array();
  auto addPercent = [&](float value) {
    percentCases.push_back(
        folly::dynamic::object("bits", std::bit_cast<int32_t>(value))(
            "value", std::format("{}%", value))("fixed", toString(value, '%')));
  };
  for (float value :
       {25.f, .03125f, .0001f, .00001f, 10000.f, 1000000.f, 1e20f, -0.f})
    addPercent(value);
  uint32_t percentBits = 173;
  for (int i = 0; i < 256; ++i) {
    percentBits = percentBits * 1664525u + 1013904223u;
    addPercent(std::bit_cast<float>(percentBits));
  }
  for (int32_t bits : {1, 0x7f7fffff, 0x7f800000, -8388608})
    addPercent(std::bit_cast<float>(bits));
  fixtures[0]["percentCases"] = std::move(percentCases);
  if (const char* output = std::getenv("BINARY_PROPS_SCHEMA_FIXTURE_OUT")) {
    std::ofstream stream(output);
    ASSERT_TRUE(stream.good());
    stream << folly::toPrettyJson(fixtures) << '\n';
  } else {
    auto path = std::string(BINARY_PROPS_TEST_FIXTURE_PATH);
    path.replace(
        path.rfind("binary-props-tables.json"),
        std::string::npos,
        "binary-props-generated-compact.json");
    std::ifstream input(path);
    ASSERT_TRUE(input.good());
    EXPECT_EQ(
        folly::parseJson(
            std::string{std::istreambuf_iterator<char>{input}, {}}),
        fixtures);
  }
}

} // namespace facebook::react
