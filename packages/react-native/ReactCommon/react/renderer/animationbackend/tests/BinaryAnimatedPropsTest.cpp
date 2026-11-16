/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifdef RN_SERIALIZABLE_STATE
#include <folly/json.h>
#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/JSIDynamic.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/animationbackend/AnimatedPropsBuilder.h>
#include <react/renderer/animationbackend/AnimatedPropsRegistry.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#include <react/renderer/components/androidtextinput/AndroidTextInputProps.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/core/BinaryPropsDebug.h>
#include <react/renderer/core/RawPropsParser.h>
#include <react/renderer/element/testUtils.h>
#include <fstream>
#include <map>

namespace facebook::react {
namespace {
class BinaryAnimationFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableBinaryPropsAndroid() override {
    return true;
  }
  bool enablePropsUpdateReconciliationAndroid() override {
    return true;
  }
};
struct BuiltProps {
  std::vector<std::unique_ptr<AnimatedPropBase>> props;
  std::unique_ptr<RawProps> rawProps;
  std::vector<int32_t> records;
  bool hasLayoutUpdates{false};
};
BuiltProps build(AnimatedPropsBuilder& builder) {
  AnimationMutations mutations;
  builder.addMutation(mutations, 0, nullptr);
  BuiltProps built;
  if (!mutations.batch.empty()) {
    built.props = std::move(mutations.batch.front().props.props);
    built.rawProps = std::move(mutations.batch.front().props.rawProps);
  }
  if (!mutations.records.empty()) {
    built.hasLayoutUpdates = mutations.records.front().hasLayoutUpdates;
    built.records = std::move(mutations.records.front().records);
  }
  return built;
}
class BinaryAnimatedPropsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(std::make_unique<BinaryAnimationFlags>());
  }
  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  std::unique_ptr<jsi::Runtime> runtime_{hermes::makeHermesRuntime()};

  std::map<int32_t, std::vector<int32_t>> byId(
      const std::vector<int32_t>& records) {
    std::map<int32_t, std::vector<int32_t>> result;
    for (size_t i = 0; i < records.size();) {
      auto end = i + binaryTokenSize(records.data(), i);
      result[records[i] >> 8] = {records.begin() + i, records.begin() + end};
      i = end;
    }
    return result;
  }

  BuiltProps buildFromJSI(const folly::dynamic& values) {
    jsi::Value value = jsi::valueFromDynamic(*runtime_, values);
    AnimatedPropsBuilder builder;
    builder.storeJSI(*runtime_, value);
    return build(builder);
  }

  BuiltProps buildFromDynamic(folly::dynamic values) {
    AnimatedPropsBuilder builder;
    builder.storeDynamic(values);
    return build(builder);
  }

  void expectJSIFallback(const folly::dynamic& values) {
    auto result = buildFromJSI(values);
    ASSERT_NE(result.rawProps, nullptr);
    EXPECT_EQ(result.rawProps->getDynamic(), nullptr);
    EXPECT_TRUE(result.records.empty());
    EXPECT_EQ(result.rawProps->toDynamic(), values);
  }

  template <typename T, typename Setter>
  void expectParity(PropName name, const T& value, Setter setter) {
    AnimatedPropsBuilder builder;
    setter(builder);
    auto result = build(builder);
    ASSERT_FALSE(result.records.empty());
    auto values = decodeBinaryAnimatedProps(result.records);
    auto fromDynamic = buildFromDynamic(values);
    auto fromJSI = buildFromJSI(values);
    EXPECT_EQ(fromDynamic.rawProps, nullptr);
    EXPECT_EQ(fromJSI.rawProps, nullptr);
    EXPECT_EQ(decodeBinaryAnimatedProps(fromDynamic.records), values);
    EXPECT_EQ(byId(fromJSI.records), byId(fromDynamic.records));
    EXPECT_EQ(fromJSI.hasLayoutUpdates, fromDynamic.hasLayoutUpdates);
    EXPECT_TRUE(result.props.empty());
    EXPECT_EQ(result.rawProps, nullptr);
    ViewProps before;
    ViewProps expected{before};
    ViewProps actual{before};
    cloneProp(expected, AnimatedProp<T>{name, value});
    applyBinaryAnimatedProps(actual, result.records);
    EXPECT_EQ(
        result.hasLayoutUpdates,
        name == Z_INDEX || expected.yogaStyle != before.yogaStyle);
    EXPECT_EQ(actual.yogaStyle, expected.yogaStyle);
    EXPECT_EQ(actual.opacity, expected.opacity);
    // The wire format stores operations; resolve the matrix cached by typed
    // constructors.
    EXPECT_EQ(
        actual.resolveTransform({}).matrix,
        expected.resolveTransform({}).matrix);
    EXPECT_EQ(actual.transformOrigin, expected.transformOrigin);
    EXPECT_EQ(actual.backgroundColor, expected.backgroundColor);
    EXPECT_EQ(actual.shadowColor, expected.shadowColor);
    EXPECT_EQ(actual.shadowOffset, expected.shadowOffset);
    EXPECT_EQ(actual.shadowOpacity, expected.shadowOpacity);
    EXPECT_EQ(actual.shadowRadius, expected.shadowRadius);
    EXPECT_EQ(actual.filter, expected.filter);
    EXPECT_EQ(actual.outlineColor, expected.outlineColor);
    EXPECT_EQ(actual.outlineOffset, expected.outlineOffset);
    EXPECT_EQ(actual.outlineStyle, expected.outlineStyle);
    EXPECT_EQ(actual.outlineWidth, expected.outlineWidth);
    EXPECT_EQ(actual.zIndex, expected.zIndex);
    EXPECT_EQ(actual.pointerEvents, expected.pointerEvents);
    EXPECT_EQ(actual.isolation, expected.isolation);
    EXPECT_EQ(actual.cursor, expected.cursor);
    EXPECT_EQ(actual.boxShadow, expected.boxShadow);
    EXPECT_EQ(actual.mixBlendMode, expected.mixBlendMode);
    EXPECT_EQ(actual.backfaceVisibility, expected.backfaceVisibility);
    EXPECT_EQ(actual.borderRadii, expected.borderRadii);
    EXPECT_EQ(actual.borderColors, expected.borderColors);
    EXPECT_EQ(actual.borderCurves, expected.borderCurves);
    EXPECT_EQ(actual.borderStyles, expected.borderStyles);
    std::vector<int32_t> diff;
    BinaryPropsWriter writer{diff};
    expected.getBinaryDiffProps(writer, &before);
    std::vector<int32_t> replayedDiff;
    BinaryPropsWriter replayedWriter{replayedDiff};
    actual.getBinaryDiffProps(replayedWriter, &before);
    EXPECT_EQ(replayedDiff, diff);
    auto emitted = byId(result.records);
    for (const auto& [id, bytes] : byId(diff)) {
      // A changed origin also resends the unchanged transform at commit time.
      if ((name == TRANSFORM_ORIGIN &&
           id == static_cast<int32_t>(ViewPropId::Transform)) ||
          name == STYLE_OVERFLOW) {
        continue;
      }
      auto emittedId = id;
      if (id == static_cast<int32_t>(ViewPropId::BorderBlockWidth)) {
        emittedId = static_cast<int32_t>(ViewPropId::BorderVerticalWidth);
      } else if (id == static_cast<int32_t>(ViewPropId::BorderInlineWidth)) {
        emittedId = static_cast<int32_t>(ViewPropId::BorderHorizontalWidth);
      }
      auto expectedBytes = bytes;
      expectedBytes[0] = (emittedId << 8) | (expectedBytes[0] & 0xff);
      ASSERT_TRUE(emitted.contains(emittedId)) << emittedId;
      EXPECT_EQ(emitted.at(emittedId), expectedBytes) << emittedId;
    }
  }
};
TEST_F(
    BinaryAnimatedPropsTest,
    BuilderKeepsLayoutFlagWhenFallingBackToRawProps) {
  AnimatedPropsBuilder builder;
  builder.setWidth(yoga::Style::SizeLength::points(20));
  folly::dynamic raw = folly::dynamic::object("custom", true);
  builder.storeDynamic(raw);
  AnimationMutations mutations;
  builder.addMutation(mutations, 10, nullptr);
  ASSERT_EQ(mutations.batch.size(), 1);
  EXPECT_TRUE(mutations.batch[0].hasLayoutUpdates);
  builder.setOpacity(0.5f);
  EXPECT_FALSE(build(builder).hasLayoutUpdates);
}

TEST_F(BinaryAnimatedPropsTest, BuilderResetsLayoutFlagAfterEachMutation) {
  AnimatedPropsBuilder builder;
  builder.setWidth(yoga::Style::SizeLength::points(20));
  builder.setOpacity(0.5f);
  EXPECT_TRUE(build(builder).hasLayoutUpdates);
  builder.setOpacity(0.75f);
  EXPECT_FALSE(build(builder).hasLayoutUpdates);
  builder.setHeight(yoga::Style::SizeLength::points(30));
  builder.get();
  builder.setOpacity(1.0f);
  EXPECT_FALSE(build(builder).hasLayoutUpdates);
}

TEST_F(BinaryAnimatedPropsTest, BuilderResetsLayoutFlagAfterEmptyEdges) {
  AnimatedPropsBuilder builder;
  CascadedRectangleEdges<yoga::StyleLength> empty;
  builder.setMargin(empty);
  builder.get();
  builder.setOpacity(0.5f);
  EXPECT_FALSE(build(builder).hasLayoutUpdates);
  builder.setPadding(empty);
  build(builder);
  builder.setOpacity(0.75f);
  EXPECT_FALSE(build(builder).hasLayoutUpdates);
}

TEST_F(
    BinaryAnimatedPropsTest,
    TextInputPaddingRequiresComponentPropsHandling) {
  auto context = std::make_shared<ContextContainer>();
  RawPropsParser parser;
  parser.prepare<AndroidTextInputProps>();
  PropsParserContext parserContext{1, *context};
  Props::Shared props = std::make_shared<AndroidTextInputProps>();
  EXPECT_FALSE(supportsBinaryAnimatedProps(*props));
  for (auto name :
       {"padding",
        "paddingTop",
        "paddingBottom",
        "paddingLeft",
        "paddingRight",
        "paddingStart",
        "paddingEnd",
        "paddingHorizontal",
        "paddingVertical"}) {
    for (auto value : {folly::dynamic(12), folly::dynamic(nullptr)}) {
      AnimatedPropsBuilder builder;
      folly::dynamic raw = folly::dynamic::object(name, value);
      builder.storeDynamic(raw);
      auto encoded = build(builder);
      ASSERT_FALSE(encoded.records.empty());
      auto clone = [&](folly::dynamic values) {
        RawProps rawProps(std::move(values));
        rawProps.parse(parser);
        return std::make_shared<AndroidTextInputProps>(
            parserContext,
            static_cast<const AndroidTextInputProps&>(*props),
            rawProps);
      };
      auto replayed = clone(decodeBinaryAnimatedProps(encoded.records));
      auto expected = clone(raw);
      const auto& actual = static_cast<const AndroidTextInputProps&>(*replayed);
      const auto& reference =
          static_cast<const AndroidTextInputProps&>(*expected);
      EXPECT_EQ(actual.yogaStyle, reference.yogaStyle);
      EXPECT_EQ(actual.hasPadding, reference.hasPadding);
      EXPECT_EQ(actual.hasPaddingTop, reference.hasPaddingTop);
      EXPECT_EQ(actual.hasPaddingBottom, reference.hasPaddingBottom);
      EXPECT_EQ(actual.hasPaddingLeft, reference.hasPaddingLeft);
      EXPECT_EQ(actual.hasPaddingRight, reference.hasPaddingRight);
      EXPECT_EQ(actual.hasPaddingStart, reference.hasPaddingStart);
      EXPECT_EQ(actual.hasPaddingEnd, reference.hasPaddingEnd);
      EXPECT_EQ(actual.hasPaddingHorizontal, reference.hasPaddingHorizontal);
      EXPECT_EQ(actual.hasPaddingVertical, reference.hasPaddingVertical);
      props = replayed;
    }
  }
}

TEST_F(BinaryAnimatedPropsTest, DynamicNullResetsPreserveClearRecords) {
  folly::dynamic fixtures = folly::dynamic::object();
  for (auto name : {"opacity", "transform"}) {
    folly::dynamic raw = folly::dynamic::object(name, nullptr);
    AnimatedPropsBuilder builder;
    builder.storeDynamic(raw);
    auto encoded = build(builder);
    ASSERT_EQ(decodeBinaryAnimatedProps(encoded.records), raw);
    BaseViewProps props;
    props.opacity = 0.4f;
    props.transform = Transform::Translate(10, 20, 0);
    applyBinaryAnimatedProps(props, encoded.records);
    if (std::string_view(name) == "opacity")
      EXPECT_EQ(props.opacity, 1);
    else
      EXPECT_EQ(props.resolveTransform({}).matrix, Transform{}.matrix);
    fixtures[std::string(name) + "Reset"] =
        folly::dynamic::array_range(encoded.records);
  }
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.7f);
  auto opacity = build(builder);
  fixtures["opacity"] = folly::dynamic::array_range(opacity.records);
  builder.setTransform(Transform::Scale(2, 3, 1));
  auto transform = build(builder);
  fixtures["transform"] = folly::dynamic::array_range(transform.records);
  builder.setOpacity(0.2f);
  builder.setBackgroundColor(colorFromRGBA(12, 34, 56, 255));
  auto mounting = build(builder);
  fixtures["mounting"] = folly::dynamic::array_range(mounting.records);
  builder.setBackgroundColor(colorFromRGBA(12, 34, 56, 255));
  auto background = build(builder);
  fixtures["background"] = folly::dynamic::array_range(background.records);
  auto path = std::string(__FILE__);
  path.resize(path.find("/ReactCommon/"));
  path +=
      "/ReactAndroid/src/test/resources/com/facebook/react/fabric/binary-animation-records.json";
  if (std::getenv("UPDATE_BINARY_ANIMATION_FIXTURES")) {
    std::ofstream(path) << folly::toJson(fixtures);
  }
  std::ifstream input(path);
  ASSERT_TRUE(input.good()) << path;
  std::string json{std::istreambuf_iterator<char>{input}, {}};
  EXPECT_EQ(folly::parseJson(json), fixtures);
}

TEST_F(BinaryAnimatedPropsTest, OpacityMatchesTypedAndCommitPaths) {
  auto value = 0.4f;
  expectParity<Float>(
      OPACITY, value, [&](auto& builder) { builder.setOpacity(value); });
}
TEST_F(BinaryAnimatedPropsTest, TransformMatchesTypedAndCommitPaths) {
  auto value = Transform::Translate(12, 0, 50) * Transform::Perspective(400);
  expectParity<Transform>(
      TRANSFORM, value, [&](auto& builder) { builder.setTransform(value); });
}
TEST_F(BinaryAnimatedPropsTest, TextInputReplaysTransformWithZTranslation) {
  auto context = std::make_shared<ContextContainer>();
  RawPropsParser parser;
  parser.prepare<AndroidTextInputProps>();
  PropsParserContext parserContext{1, *context};
  AndroidTextInputProps before;
  ASSERT_FALSE(supportsBinaryAnimatedProps(before));
  auto transform =
      Transform::Translate(12, 0, 50) * Transform::Perspective(400);
  AnimatedPropsBuilder builder;
  builder.setTransform(transform);
  auto encoded = build(builder);
  ASSERT_FALSE(encoded.records.empty());
  RawProps rawProps(decodeBinaryAnimatedProps(encoded.records));
  rawProps.parse(parser);
  AndroidTextInputProps actual{parserContext, before, rawProps};
  EXPECT_EQ(actual.resolveTransform({}).matrix, transform.matrix);
}

TEST_F(BinaryAnimatedPropsTest, TransformOriginMatchesTypedAndCommitPaths) {
  auto value = TransformOrigin{
      {ValueUnit{25, UnitType::Percent}, ValueUnit{4, UnitType::Point}}, 3};
  expectParity<TransformOrigin>(TRANSFORM_ORIGIN, value, [&](auto& builder) {
    builder.setTransformOrigin(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BackgroundColorMatchesTypedAndCommitPaths) {
  auto value = colorFromRGBA(12, 34, 56, 255);
  expectParity<SharedColor>(BACKGROUND_COLOR, value, [&](auto& builder) {
    builder.setBackgroundColor(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, ShadowColorMatchesTypedAndCommitPaths) {
  auto value = colorFromRGBA(12, 34, 56, 255);
  expectParity<SharedColor>(SHADOW_COLOR, value, [&](auto& builder) {
    builder.setShadowColor(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, ShadowOffsetMatchesTypedAndCommitPaths) {
  auto value = Size{2, 3};
  expectParity<Size>(SHADOW_OFFSET, value, [&](auto& builder) {
    builder.setShadowOffset(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, ShadowOpacityMatchesTypedAndCommitPaths) {
  auto value = 0.4f;
  expectParity<Float>(SHADOW_OPACITY, value, [&](auto& builder) {
    builder.setShadowOpacity(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, ShadowRadiusMatchesTypedAndCommitPaths) {
  auto value = 0.4f;
  expectParity<Float>(SHADOW_RADIUS, value, [&](auto& builder) {
    builder.setShadowRadius(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, FilterMatchesTypedAndCommitPaths) {
  auto value = std::vector<FilterFunction>{{FilterType::Brightness, 0.5f}};
  expectParity<std::vector<FilterFunction>>(
      FILTER, value, [&](auto& builder) { builder.setFilter(value); });
}
TEST_F(BinaryAnimatedPropsTest, OutlineColorMatchesTypedAndCommitPaths) {
  auto value = colorFromRGBA(12, 34, 56, 255);
  expectParity<SharedColor>(OUTLINE_COLOR, value, [&](auto& builder) {
    builder.setOutlineColor(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, OutlineOffsetMatchesTypedAndCommitPaths) {
  auto value = 0.4f;
  expectParity<Float>(OUTLINE_OFFSET, value, [&](auto& builder) {
    builder.setOutlineOffset(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, OutlineStyleMatchesTypedAndCommitPaths) {
  auto value = OutlineStyle::Dashed;
  expectParity<OutlineStyle>(OUTLINE_STYLE, value, [&](auto& builder) {
    builder.setOutlineStyle(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, OutlineWidthMatchesTypedAndCommitPaths) {
  auto value = 0.4f;
  expectParity<Float>(OUTLINE_WIDTH, value, [&](auto& builder) {
    builder.setOutlineWidth(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, ZIndexMatchesTypedAndCommitPaths) {
  auto value = std::optional<int>{3};
  expectParity<std::optional<int>>(
      Z_INDEX, value, [&](auto& builder) { builder.setZIndex(value); });
}
TEST_F(BinaryAnimatedPropsTest, PointerEventsMatchesTypedAndCommitPaths) {
  auto value = PointerEventsMode::BoxOnly;
  expectParity<PointerEventsMode>(POINTER_EVENTS, value, [&](auto& builder) {
    builder.setPointerEvents(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, IsolationMatchesTypedAndCommitPaths) {
  auto value = Isolation::Isolate;
  expectParity<Isolation>(
      ISOLATION, value, [&](auto& builder) { builder.setIsolation(value); });
}
TEST_F(BinaryAnimatedPropsTest, CursorMatchesTypedAndCommitPaths) {
  auto value = Cursor::Crosshair;
  expectParity<Cursor>(
      CURSOR, value, [&](auto& builder) { builder.setCursor(value); });
}
TEST_F(BinaryAnimatedPropsTest, BoxShadowMatchesTypedAndCommitPaths) {
  auto value = std::vector<BoxShadow>{
      {.offsetX = 2,
       .offsetY = 3,
       .blurRadius = 4,
       .spreadDistance = 1,
       .color = colorFromRGBA(1, 2, 3, 255),
       .inset = true}};
  expectParity<std::vector<BoxShadow>>(
      BOX_SHADOW, value, [&](auto& builder) { builder.setBoxShadow(value); });
}
TEST_F(BinaryAnimatedPropsTest, MixBlendModeMatchesTypedAndCommitPaths) {
  auto value = BlendMode::Multiply;
  expectParity<BlendMode>(MIX_BLEND_MODE, value, [&](auto& builder) {
    builder.setMixBlendMode(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BackfaceVisibilityMatchesTypedAndCommitPaths) {
  auto value = BackfaceVisibility::Hidden;
  expectParity<BackfaceVisibility>(
      BACKFACE_VISIBILITY, value, [&](auto& builder) {
        builder.setBackfaceVisibility(value);
      });
}
TEST_F(BinaryAnimatedPropsTest, WidthMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      WIDTH, value, [&](auto& builder) { builder.setWidth(value); });
}
TEST_F(BinaryAnimatedPropsTest, HeightMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      HEIGHT, value, [&](auto& builder) { builder.setHeight(value); });
}
TEST_F(BinaryAnimatedPropsTest, FlexMatchesTypedAndCommitPaths) {
  auto value = yoga::FloatOptional{0.4f};
  expectParity<yoga::FloatOptional>(
      FLEX, value, [&](auto& builder) { builder.setFlex(value); });
}
TEST_F(BinaryAnimatedPropsTest, AlignContentMatchesTypedAndCommitPaths) {
  auto value = yoga::Align::Center;
  expectParity<yoga::Align>(ALIGN_CONTENT, value, [&](auto& builder) {
    builder.setAlignContent(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, AlignItemsMatchesTypedAndCommitPaths) {
  auto value = yoga::Align::Center;
  expectParity<yoga::Align>(
      ALIGN_ITEMS, value, [&](auto& builder) { builder.setAlignItems(value); });
}
TEST_F(BinaryAnimatedPropsTest, AlignSelfMatchesTypedAndCommitPaths) {
  auto value = yoga::Align::Center;
  expectParity<yoga::Align>(
      ALIGN_SELF, value, [&](auto& builder) { builder.setAlignSelf(value); });
}
TEST_F(BinaryAnimatedPropsTest, AspectRatioMatchesTypedAndCommitPaths) {
  auto value = yoga::FloatOptional{0.4f};
  expectParity<yoga::FloatOptional>(ASPECT_RATIO, value, [&](auto& builder) {
    builder.setAspectRatio(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BoxSizingMatchesTypedAndCommitPaths) {
  auto value = yoga::BoxSizing::ContentBox;
  expectParity<yoga::BoxSizing>(
      BOX_SIZING, value, [&](auto& builder) { builder.setBoxSizing(value); });
}
TEST_F(BinaryAnimatedPropsTest, DisplayMatchesTypedAndCommitPaths) {
  auto value = yoga::Display::None;
  expectParity<yoga::Display>(
      DISPLAY, value, [&](auto& builder) { builder.setDisplay(value); });
}
TEST_F(BinaryAnimatedPropsTest, FlexBasisMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      FLEX_BASIS, value, [&](auto& builder) { builder.setFlexBasis(value); });
}
TEST_F(BinaryAnimatedPropsTest, FlexDirectionMatchesTypedAndCommitPaths) {
  auto value = yoga::FlexDirection::Row;
  expectParity<yoga::FlexDirection>(FLEX_DIRECTION, value, [&](auto& builder) {
    builder.setFlexDirection(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, RowGapMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::Length::percent(12.5f);
  expectParity<yoga::Style::Length>(
      ROW_GAP, value, [&](auto& builder) { builder.setRowGap(value); });
}
TEST_F(BinaryAnimatedPropsTest, ColumnGapMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::Length::percent(12.5f);
  expectParity<yoga::Style::Length>(
      COLUMN_GAP, value, [&](auto& builder) { builder.setColumnGap(value); });
}
TEST_F(BinaryAnimatedPropsTest, FlexGrowMatchesTypedAndCommitPaths) {
  auto value = yoga::FloatOptional{0.4f};
  expectParity<yoga::FloatOptional>(
      FLEX_GROW, value, [&](auto& builder) { builder.setFlexGrow(value); });
}
TEST_F(BinaryAnimatedPropsTest, FlexShrinkMatchesTypedAndCommitPaths) {
  auto value = yoga::FloatOptional{0.4f};
  expectParity<yoga::FloatOptional>(
      FLEX_SHRINK, value, [&](auto& builder) { builder.setFlexShrink(value); });
}
TEST_F(BinaryAnimatedPropsTest, FlexWrapMatchesTypedAndCommitPaths) {
  auto value = yoga::Wrap::Wrap;
  expectParity<yoga::Wrap>(
      FLEX_WRAP, value, [&](auto& builder) { builder.setFlexWrap(value); });
}
TEST_F(BinaryAnimatedPropsTest, JustifyContentMatchesTypedAndCommitPaths) {
  auto value = yoga::Justify::SpaceBetween;
  expectParity<yoga::Justify>(JUSTIFY_CONTENT, value, [&](auto& builder) {
    builder.setJustifyContent(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, MaxHeightMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      MAX_HEIGHT, value, [&](auto& builder) { builder.setMaxHeight(value); });
}
TEST_F(BinaryAnimatedPropsTest, MaxWidthMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      MAX_WIDTH, value, [&](auto& builder) { builder.setMaxWidth(value); });
}
TEST_F(BinaryAnimatedPropsTest, MinHeightMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      MIN_HEIGHT, value, [&](auto& builder) { builder.setMinHeight(value); });
}
TEST_F(BinaryAnimatedPropsTest, MinWidthMatchesTypedAndCommitPaths) {
  auto value = yoga::Style::SizeLength::percent(23.125f);
  expectParity<yoga::Style::SizeLength>(
      MIN_WIDTH, value, [&](auto& builder) { builder.setMinWidth(value); });
}
TEST_F(BinaryAnimatedPropsTest, OverflowMatchesTypedAndCommitPaths) {
  auto value = yoga::Overflow::Scroll;
  expectParity<yoga::Overflow>(STYLE_OVERFLOW, value, [&](auto& builder) {
    builder.setOverflow(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, PositionTypeMatchesTypedAndCommitPaths) {
  auto value = yoga::PositionType::Absolute;
  expectParity<yoga::PositionType>(POSITION_TYPE, value, [&](auto& builder) {
    builder.setPositionType(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, DirectionMatchesTypedAndCommitPaths) {
  auto value = yoga::Direction::RTL;
  expectParity<yoga::Direction>(
      DIRECTION, value, [&](auto& builder) { builder.setDirection(value); });
}
TEST_F(BinaryAnimatedPropsTest, BorderRadiiMatchesTypedAndCommitPaths) {
  CascadedBorderRadii value;
  value.all = ValueUnit{25, UnitType::Percent};
  value.topLeft = ValueUnit{25, UnitType::Percent};
  value.topRight = ValueUnit{25, UnitType::Percent};
  value.bottomRight = ValueUnit{25, UnitType::Percent};
  value.bottomLeft = ValueUnit{25, UnitType::Percent};
  value.topStart = ValueUnit{25, UnitType::Percent};
  value.topEnd = ValueUnit{25, UnitType::Percent};
  value.bottomStart = ValueUnit{25, UnitType::Percent};
  value.bottomEnd = ValueUnit{25, UnitType::Percent};
  value.endEnd = ValueUnit{25, UnitType::Percent};
  value.endStart = ValueUnit{25, UnitType::Percent};
  value.startEnd = ValueUnit{25, UnitType::Percent};
  value.startStart = ValueUnit{25, UnitType::Percent};
  expectParity<CascadedBorderRadii>(BORDER_RADII, value, [&](auto& builder) {
    builder.setBorderRadii(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BorderColorMatchesTypedAndCommitPaths) {
  CascadedBorderColors value;
  value.horizontal = colorFromRGBA(9, 8, 7, 255);
  value.vertical = colorFromRGBA(6, 5, 4, 255);
  value.all = colorFromRGBA(12, 34, 56, 255);
  value.left = colorFromRGBA(12, 34, 56, 255);
  value.right = colorFromRGBA(12, 34, 56, 255);
  value.top = colorFromRGBA(12, 34, 56, 255);
  value.bottom = colorFromRGBA(12, 34, 56, 255);
  value.end = colorFromRGBA(12, 34, 56, 255);
  value.start = colorFromRGBA(12, 34, 56, 255);
  value.block = colorFromRGBA(12, 34, 56, 255);
  value.blockEnd = colorFromRGBA(12, 34, 56, 255);
  value.blockStart = colorFromRGBA(12, 34, 56, 255);
  expectParity<CascadedBorderColors>(BORDER_COLOR, value, [&](auto& builder) {
    builder.setBorderColor(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BorderCurvesMatchesTypedAndCommitPaths) {
  CascadedBorderCurves value;
  value.all = BorderCurve::Continuous;
  value.topLeft = BorderCurve::Continuous;
  value.topRight = BorderCurve::Continuous;
  value.bottomRight = BorderCurve::Continuous;
  value.bottomLeft = BorderCurve::Continuous;
  value.topStart = BorderCurve::Continuous;
  value.topEnd = BorderCurve::Continuous;
  value.bottomStart = BorderCurve::Continuous;
  value.bottomEnd = BorderCurve::Continuous;
  value.endEnd = BorderCurve::Continuous;
  value.endStart = BorderCurve::Continuous;
  value.startEnd = BorderCurve::Continuous;
  value.startStart = BorderCurve::Continuous;
  expectParity<CascadedBorderCurves>(BORDER_CURVES, value, [&](auto& builder) {
    builder.setBorderCurves(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BorderStylesMatchesTypedAndCommitPaths) {
  CascadedBorderStyles value;
  value.horizontal = BorderStyle::Dotted;
  value.vertical = BorderStyle::Solid;
  value.all = BorderStyle::Dashed;
  value.left = BorderStyle::Dashed;
  value.right = BorderStyle::Dashed;
  value.top = BorderStyle::Dashed;
  value.bottom = BorderStyle::Dashed;
  value.end = BorderStyle::Dashed;
  value.start = BorderStyle::Dashed;
  value.block = BorderStyle::Dashed;
  value.blockEnd = BorderStyle::Dashed;
  value.blockStart = BorderStyle::Dashed;
  expectParity<CascadedBorderStyles>(BORDER_STYLES, value, [&](auto& builder) {
    builder.setBorderStyles(value);
  });
}
TEST_F(BinaryAnimatedPropsTest, BorderWidthMatchesTypedAndCommitPaths) {
  CascadedRectangleEdges<yoga::StyleLength> value;
  value.left = yoga::StyleLength::points(1);
  value.top = yoga::StyleLength::points(2);
  value.right = yoga::StyleLength::points(3);
  value.bottom = yoga::StyleLength::points(4);
  value.start = yoga::StyleLength::points(5);
  value.end = yoga::StyleLength::points(6);
  value.horizontal = yoga::StyleLength::points(7);
  value.vertical = yoga::StyleLength::points(8);
  value.all = yoga::StyleLength::points(9);
  expectParity<CascadedRectangleEdges<yoga::StyleLength>>(
      BORDER_WIDTH, value, [&](auto& builder) {
        builder.setBorderWidth(value);
      });
}
TEST_F(BinaryAnimatedPropsTest, MarginMatchesTypedAndCommitPaths) {
  CascadedRectangleEdges<yoga::StyleLength> value;
  value.left = yoga::StyleLength::points(1);
  value.top = yoga::StyleLength::points(2);
  value.right = yoga::StyleLength::points(3);
  value.bottom = yoga::StyleLength::points(4);
  value.start = yoga::StyleLength::points(5);
  value.end = yoga::StyleLength::points(6);
  value.horizontal = yoga::StyleLength::points(7);
  value.vertical = yoga::StyleLength::points(8);
  value.all = yoga::StyleLength::points(9);
  expectParity<CascadedRectangleEdges<yoga::StyleLength>>(
      MARGIN, value, [&](auto& builder) { builder.setMargin(value); });
}
TEST_F(BinaryAnimatedPropsTest, PaddingMatchesTypedAndCommitPaths) {
  CascadedRectangleEdges<yoga::StyleLength> value;
  value.left = yoga::StyleLength::points(1);
  value.top = yoga::StyleLength::points(2);
  value.right = yoga::StyleLength::points(3);
  value.bottom = yoga::StyleLength::points(4);
  value.start = yoga::StyleLength::points(5);
  value.end = yoga::StyleLength::points(6);
  value.horizontal = yoga::StyleLength::points(7);
  value.vertical = yoga::StyleLength::points(8);
  value.all = yoga::StyleLength::points(9);
  expectParity<CascadedRectangleEdges<yoga::StyleLength>>(
      PADDING, value, [&](auto& builder) { builder.setPadding(value); });
}
TEST_F(BinaryAnimatedPropsTest, PositionMatchesTypedAndCommitPaths) {
  CascadedRectangleEdges<yoga::StyleLength> value;
  value.left = yoga::StyleLength::points(1);
  value.top = yoga::StyleLength::points(2);
  value.right = yoga::StyleLength::points(3);
  value.bottom = yoga::StyleLength::points(4);
  value.start = yoga::StyleLength::points(5);
  value.end = yoga::StyleLength::points(6);
  value.horizontal = yoga::StyleLength::points(7);
  value.vertical = yoga::StyleLength::points(8);
  value.all = yoga::StyleLength::points(9);
  expectParity<CascadedRectangleEdges<yoga::StyleLength>>(
      POSITION, value, [&](auto& builder) { builder.setPosition(value); });
}
TEST_F(
    BinaryAnimatedPropsTest,
    UnsupportedDynamicKeepsTheWholeViewAndBuilderResets) {
  AnimatedPropsBuilder builder;
  folly::dynamic values =
      folly::dynamic::object("opacity", 0.25)("unknownProp", 7);
  builder.storeDynamic(values);
  auto result = build(builder);
  ASSERT_NE(result.rawProps, nullptr);
  EXPECT_TRUE(result.records.empty());
  folly::dynamic expected =
      folly::dynamic::object("opacity", 0.25)("unknownProp", 7);
  EXPECT_EQ(result.rawProps->toDynamic(), expected);
  builder.setOpacity(0.5f);
  auto next = build(builder);
  EXPECT_EQ(next.rawProps, nullptr);
  EXPECT_FALSE(next.records.empty());
}

TEST_F(BinaryAnimatedPropsTest, DynamicValuesUseTheTypedValueEncoders) {
  AnimatedPropsBuilder typed;
  typed.setOpacity(0.25f);
  auto expected = build(typed);
  AnimatedPropsBuilder dynamic;
  folly::dynamic value = folly::dynamic::object("opacity", 0.25);
  dynamic.storeDynamic(value);
  auto actual = build(dynamic);
  EXPECT_EQ(actual.records, expected.records);
}

TEST_F(BinaryAnimatedPropsTest, GetDecodesRecordsForMapCallers) {
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.25f);
  auto props = builder.get();
  EXPECT_TRUE(builder.records.empty());
  ASSERT_NE(props.rawProps, nullptr);
  EXPECT_EQ(props.rawProps->toDynamic()["opacity"], 0.25);
}

TEST_F(BinaryAnimatedPropsTest, RecordsMergeByIdAndPreserveOtherEdges) {
  AnimatedPropsBuilder builder;
  CascadedRectangleEdges<yoga::StyleLength> first;
  first.left = yoga::StyleLength::points(5);
  builder.setMargin(first);
  auto result = build(builder);
  CascadedRectangleEdges<yoga::StyleLength> second;
  second.right = yoga::StyleLength::percent(25);
  builder.setMargin(second);
  builder.setOpacity(0.25f);
  auto next = build(builder);
  mergeBinaryAnimatedProps(result.records, next.records);
  builder.setOpacity(0.75f);
  auto last = build(builder);
  mergeBinaryAnimatedProps(result.records, last.records);
  BaseViewProps props;
  applyBinaryAnimatedProps(props, result.records);
  EXPECT_EQ(props.yogaStyle.margin(yoga::Edge::Left), *first.left);
  EXPECT_EQ(props.yogaStyle.margin(yoga::Edge::Right), *second.right);
  EXPECT_EQ(props.opacity, 0.75f);
  EXPECT_EQ(byId(result.records).size(), 3);
}
TEST_F(
    BinaryAnimatedPropsTest,
    RegistryReplaysLatestRecordsAndRespectsRawFallbackOrder) {
  auto builder = simpleComponentBuilder(std::make_shared<ContextContainer>());
  auto node = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsRegistry registry;
  registry.initializeSurface(1);
  auto update = [&](AnimatedPropsBuilder& props) {
    std::vector<AnimationMutations> batches(1);
    props.addMutation(batches[0], 10, node->getFamilyShared());
    registry.update(batches);
  };
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  update(props);
  registry.getMap(1);
  props.setWidth(yoga::Style::SizeLength::percent(25));
  props.setOpacity(0.75f);
  update(props);
  auto snapshot = registry.getMap(1);
  const auto& records = snapshot.second->at(10)->records;
  BaseViewProps replay;
  applyBinaryAnimatedProps(replay, records);
  EXPECT_EQ(replay.opacity, 0.75f);
  EXPECT_EQ(
      replay.yogaStyle.dimension(yoga::Dimension::Width),
      yoga::Style::SizeLength::percent(25));
  EXPECT_EQ(byId(records).size(), 2);
  folly::dynamic raw =
      folly::dynamic::object("opacity", 0.5)("unsupported", true);
  props.storeDynamic(raw);
  update(props);
  auto fallback = registry.getMap(1);
  EXPECT_EQ(
      byId(fallback.second->at(10)->records)
          .count(static_cast<int32_t>(ViewPropId::Opacity)),
      0);
  EXPECT_EQ((*fallback.second->at(10)->rawProps)["opacity"], 0.5);
  props.setOpacity(0.9f);
  update(props);
  auto latest = registry.getMap(1);
  EXPECT_FALSE(latest.second->at(10)->rawProps->count("opacity"));
  EXPECT_TRUE((*latest.second->at(10)->rawProps)["unsupported"].getBool());
  applyBinaryAnimatedProps(replay, latest.second->at(10)->records);
  EXPECT_EQ(replay.opacity, 0.9f);
  registry.clear(1);
  registry.clearOnSurfaceStop(1);
  applyBinaryAnimatedProps(replay, records);
  EXPECT_EQ(replay.opacity, 0.75f);
  EXPECT_TRUE(snapshot.first->contains(node->getFamilyShared()));
  applyBinaryAnimatedProps(replay, latest.second->at(10)->records);
  EXPECT_EQ(replay.opacity, 0.9f);
}

class BinaryFlagWithoutReconciliation : public BinaryAnimationFlags {
 public:
  bool enablePropsUpdateReconciliationAndroid() override {
    return false;
  }
};
TEST_F(BinaryAnimatedPropsTest, ReconciliationIsRequiredForRecords) {
  ReactNativeFeatureFlags::dangerouslyReset();
  ReactNativeFeatureFlags::override(
      std::make_unique<BinaryFlagWithoutReconciliation>());
  AnimatedPropsBuilder builder;
  builder.setOpacity(0.5f);
  auto props = build(builder);
  EXPECT_TRUE(props.records.empty());
  ASSERT_EQ(props.props.size(), 1);
  EXPECT_EQ(get<Float>(*props.props[0]), 0.5f);
}

TEST_F(
    BinaryAnimatedPropsTest,
    RadiusResetAndHighPrecisionPercentagesSurviveReplay) {
  AnimatedPropsBuilder builder;
  CascadedBorderRadii radii;
  radii.topLeft = ValueUnit{12.345678f, UnitType::Percent};
  builder.setBorderRadii(radii);
  BaseViewProps props;
  props.borderRadii.all = ValueUnit{10, UnitType::Point};
  applyBinaryAnimatedProps(props, build(builder).records);
  EXPECT_EQ(props.borderRadii, radii);
  radii = {};
  builder.setBorderRadii(radii);
  applyBinaryAnimatedProps(props, build(builder).records);
  EXPECT_EQ(props.borderRadii, radii);
}

TEST_F(BinaryAnimatedPropsTest, PlatformColorsKeepTheWholeDynamicView) {
  AnimatedPropsBuilder builder;
  folly::dynamic values = folly::dynamic::object("opacity", 0.5)(
      "backgroundColor",
      folly::dynamic::object(
          "resource_paths", folly::dynamic::array("?attr/colorAccent")));
  auto expected = values;
  builder.storeDynamic(values);
  auto props = build(builder);
  ASSERT_NE(props.rawProps, nullptr);
  EXPECT_TRUE(props.records.empty());
  EXPECT_EQ(props.rawProps->toDynamic(), expected);
}

TEST_F(BinaryAnimatedPropsTest, UnsupportedJSIViewKeepsItsRawProps) {
  auto runtime = hermes::makeHermesRuntime();
  jsi::Object object{*runtime};
  object.setProperty(*runtime, "opacity", 0.5);
  object.setProperty(*runtime, "unsupported", true);
  jsi::Value value{std::move(object)};
  AnimatedPropsBuilder builder;
  builder.storeJSI(*runtime, value);
  auto props = build(builder);
  ASSERT_NE(props.rawProps, nullptr);
  EXPECT_EQ(props.rawProps->getDynamic(), nullptr);
  EXPECT_TRUE(props.records.empty());
  EXPECT_EQ(props.rawProps->toDynamic()["opacity"], 0.5);
}

TEST_F(BinaryAnimatedPropsTest, JSINullResetsMatchDynamicRecords) {
  folly::dynamic values = folly::dynamic::object();
  for (const auto& [name, id] : binaryAnimatedPropIds())
    values[std::string(name)] = nullptr;
  auto fromDynamic = buildFromDynamic(values);
  auto fromJSI = buildFromJSI(values);
  EXPECT_EQ(fromJSI.rawProps, nullptr);
  EXPECT_EQ(byId(fromJSI.records).size(), binaryAnimatedPropIds().size());
  EXPECT_EQ(byId(fromJSI.records), byId(fromDynamic.records));
  EXPECT_EQ(fromJSI.hasLayoutUpdates, fromDynamic.hasLayoutUpdates);
  EXPECT_EQ(decodeBinaryAnimatedProps(fromJSI.records), values);
}

TEST_F(BinaryAnimatedPropsTest, JSIMultiplePropsMatchDynamicRecords) {
  folly::dynamic values = folly::dynamic::object("opacity", 0.5)(
      "transform",
      folly::dynamic::array(
          folly::dynamic::object("translateX", 10),
          folly::dynamic::object("rotate", "45deg"),
          folly::dynamic::object("scale", 2)))(
      "transformOrigin", folly::dynamic::array("25%", 4, 0))(
      "backgroundColor", 0xff102030)("borderTopLeftRadius", "10%")(
      "width", 120)("margin", "5%")(
      "filter",
      folly::dynamic::array(
          folly::dynamic::object("blur", 4),
          folly::dynamic::object("brightness", 0.5)))(
      "boxShadow",
      folly::dynamic::array(
          folly::dynamic::object("offsetX", 2)("offsetY", 3)("blurRadius", 4)(
              "color", "red")("inset", true)))(
      "shadowOffset", folly::dynamic::object("width", 1)("height", 2))(
      "zIndex", 3)("pointerEvents", "box-none")("display", "flex");
  auto fromDynamic = buildFromDynamic(values);
  auto fromJSI = buildFromJSI(values);
  EXPECT_EQ(fromJSI.rawProps, nullptr);
  EXPECT_EQ(byId(fromJSI.records).size(), values.size());
  EXPECT_EQ(byId(fromJSI.records), byId(fromDynamic.records));
  EXPECT_EQ(fromJSI.hasLayoutUpdates, fromDynamic.hasLayoutUpdates);
}

TEST_F(BinaryAnimatedPropsTest, JSISkipsUndefinedPropsLikeDynamic) {
  jsi::Object object{*runtime_};
  object.setProperty(*runtime_, "opacity", 0.5);
  object.setProperty(*runtime_, "transform", jsi::Value::undefined());
  jsi::Value value{std::move(object)};
  AnimatedPropsBuilder builder;
  builder.storeJSI(*runtime_, value);
  auto fromJSI = build(builder);
  auto fromDynamic = buildFromDynamic(folly::dynamic::object("opacity", 0.5));
  EXPECT_EQ(fromJSI.rawProps, nullptr);
  EXPECT_EQ(fromJSI.records, fromDynamic.records);
}

TEST_F(BinaryAnimatedPropsTest, JSIFallbackCasesKeepRawProps) {
  expectJSIFallback(folly::dynamic::object("opacity", 0.5)("unknownProp", 7));
  expectJSIFallback(
      folly::dynamic::object("opacity", 0.5)(
          "backgroundColor",
          folly::dynamic::object(
              "resource_paths", folly::dynamic::array("?attr/colorAccent"))));
  expectJSIFallback(
      folly::dynamic::object(
          "boxShadow",
          folly::dynamic::array(
              folly::dynamic::object("offsetX", 2)("offsetY", 3)(
                  "color",
                  folly::dynamic::object(
                      "semantic", folly::dynamic::array("labelColor"))))));
  expectJSIFallback(
      folly::dynamic::object(
          "filter",
          folly::dynamic::array(
              folly::dynamic::object(
                  "dropShadow",
                  folly::dynamic::object("offsetX", 1)("offsetY", 1)(
                      "color",
                      folly::dynamic::object(
                          "resource_paths",
                          folly::dynamic::array("?attr/colorAccent")))))));
}

TEST_F(BinaryAnimatedPropsTest, LayoutRecordsStayOnTheCppSide) {
  AnimatedPropsBuilder builder;
  builder.setWidth(yoga::Style::SizeLength::points(10));
  builder.setFlex(yoga::FloatOptional{1});
  builder.setOverflow(yoga::Overflow::Hidden);
  builder.setZIndex(2);
  CascadedRectangleEdges<yoga::StyleLength> edges;
  edges.all = yoga::StyleLength::points(3);
  builder.setMargin(edges);
  builder.setPadding(edges);
  builder.setPosition(edges);
  builder.setBorderWidth(edges);
  auto props = build(builder);
  for (const auto& [id, record] : byId(props.records))
    EXPECT_FALSE(isJavaAnimatedProp(id)) << id;
}

TEST_F(
    BinaryAnimatedPropsTest,
    WholeViewFallbackPreservesNegativeNumbersAndRadiusResets) {
  AnimatedPropsBuilder builder;
  builder.setShadowRadius(-2);
  CascadedBorderRadii radii;
  builder.setBorderRadii(radii);
  folly::dynamic dynamic = folly::dynamic::object("unsupported", true);
  builder.storeDynamic(dynamic);
  auto props = build(builder);
  ASSERT_NE(props.rawProps, nullptr);
  EXPECT_TRUE(props.records.empty());
  auto raw = props.rawProps->toDynamic();
  EXPECT_EQ(raw["shadowRadius"], -2);
  EXPECT_TRUE(raw["borderRadius"].isNull());
}

TEST_F(BinaryAnimatedPropsTest, ShadowColorResetMatchesCommitBytes) {
  AnimatedPropsBuilder builder;
  builder.setShadowColor({});
  auto props = build(builder);
  ViewProps before;
  before.shadowColor = colorFromRGBA(1, 2, 3, 255);
  ViewProps expected;
  std::vector<int32_t> diff;
  BinaryPropsWriter writer{diff};
  expected.getBinaryDiffProps(writer, &before);
  EXPECT_EQ(props.records, diff);
  applyBinaryAnimatedProps(before, props.records);
  EXPECT_EQ(before.shadowColor, expected.shadowColor);
}

TEST_F(
    BinaryAnimatedPropsTest,
    NegativeDefinedRadiusIsDifferentFromTheUnsetSentinel) {
  CascadedBorderRadii value;
  value.all = ValueUnit{-1, UnitType::Point};
  expectParity<CascadedBorderRadii>(BORDER_RADII, value, [&](auto& builder) {
    builder.setBorderRadii(value);
  });
}

TEST_F(
    BinaryAnimatedPropsTest,
    NestedAndFallbackPercentagesPreserveFloatPrecision) {
  AnimatedPropsBuilder builder;
  TransformOrigin origin{
      {ValueUnit{0.12345679f, UnitType::Percent},
       ValueUnit{4, UnitType::Point}},
      0};
  builder.setTransformOrigin(origin);
  BaseViewProps props;
  applyBinaryAnimatedProps(props, build(builder).records);
  EXPECT_EQ(props.transformOrigin, origin);
  builder.setWidth(yoga::Style::SizeLength::percent(0.12345679f));
  folly::dynamic unsupported = folly::dynamic::object("unsupported", true);
  builder.storeDynamic(unsupported);
  auto fallback = build(builder);
  ASSERT_NE(fallback.rawProps, nullptr);
  auto raw = fallback.rawProps->toDynamic();
  ContextContainer context;
  props.setProp(
      PropsParserContext{0, context},
      RAW_PROPS_KEY_HASH("width"),
      "width",
      RawValue(raw["width"]));
  EXPECT_EQ(
      props.yogaStyle.dimension(yoga::Dimension::Width),
      yoga::Style::SizeLength::percent(0.12345679f));
}

TEST_F(
    BinaryAnimatedPropsTest,
    CompactStructuresReplayAndResetWithoutLegacyFields) {
  auto shadows = std::vector<BoxShadow>{
      {.offsetX = 2,
       .offsetY = 3,
       .blurRadius = 4,
       .spreadDistance = 1,
       .color = colorFromRGBA(1, 2, 3, 255),
       .inset = true}};
  AnimatedPropsBuilder builder;
  builder.setShadowOffset(Size{3.5f, 4.25f});
  builder.setBoxShadow(shadows);
  auto built = build(builder);
  auto records = byId(built.records);
  EXPECT_EQ(
      records.at(static_cast<int32_t>(ViewPropId::ShadowOffset))[0] & 0xff, 11);
  EXPECT_EQ(
      records.at(static_cast<int32_t>(ViewPropId::BoxShadow))[0] & 0xff, 12);
  auto raw = decodeBinaryAnimatedProps(built.records);
  folly::dynamic expectedOffset =
      folly::dynamic::object("width", 3.5)("height", 4.25);
  EXPECT_EQ(raw["shadowOffset"], expectedOffset);
  EXPECT_EQ(raw["boxShadow"].size(), 1);
  BaseViewProps props;
  applyBinaryAnimatedProps(props, built.records);
  EXPECT_EQ(props.shadowOffset, (Size{3.5f, 4.25f}));
  EXPECT_EQ(props.boxShadow, shadows);
  folly::dynamic reset =
      folly::dynamic::object("shadowOffset", nullptr)("boxShadow", nullptr);
  builder.storeDynamic(reset);
  applyBinaryAnimatedProps(props, build(builder).records);
  EXPECT_EQ(props.shadowOffset, BaseViewProps{}.shadowOffset);
  EXPECT_TRUE(props.boxShadow.empty());
}

TEST_F(
    BinaryAnimatedPropsTest,
    CompactReplayKeepsPercentPrecisionWhileDebugMatchesMaps) {
  std::array<BinaryStructField, 1> fields{{{0, "width", binaryPercent}}};
  BinaryStructDescriptor layout{fields};
  BinaryValueDescriptor value{BinaryValueKind::Struct, &layout};
  std::vector<int32_t> records;
  BinaryPropsWriter writer{records};
  auto structure = writer.beginCompactStruct(512, layout);
  structure.set(0, 0.03125f);
  writer.end(structure);
  BinaryPropName name{"value", {}, &value};
  auto replay = decodeBinaryProp(records.data(), 0, name);
  auto debug = decodeBinaryPropForDebug(records.data(), 0, name);
  EXPECT_EQ(replay["width"], "0.03125%");
  EXPECT_EQ(debug["width"], "0.0312%");
}

} // namespace
} // namespace facebook::react
#endif
