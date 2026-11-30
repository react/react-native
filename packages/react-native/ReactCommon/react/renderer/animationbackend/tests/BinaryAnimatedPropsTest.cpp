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
#include <react/renderer/animationbackend/AnimationFrame.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#include <react/renderer/components/androidtextinput/AndroidTextInputProps.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/core/BinaryPropsDebug.h>
#include <react/renderer/core/RawPropsParser.h>
#include <react/renderer/element/testUtils.h>
#include <fstream>
#include <map>
#include <random>
#include <variant>

namespace facebook::react {
namespace {
template <typename Records, typename Props>
concept HasAnimatedPropRemovalHelpers =
    requires(Records& records, Props& props) {
      removeBinaryAnimatedProps(records, props);
    } || requires(Records& records, Props& props) {
      removeRawAnimatedProps(props, records);
    };
static_assert(
    !HasAnimatedPropRemovalHelpers<std::vector<int32_t>, folly::dynamic>);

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
  registry.snapshotForReplay(1);
  props.setWidth(yoga::Style::SizeLength::percent(25));
  props.setOpacity(0.75f);
  update(props);
  auto snapshot = registry.snapshotForReplay(1);
  auto records = snapshot->records.records(*snapshot->records.find(10));
  BaseViewProps replay;
  applyBinaryAnimatedProps(replay, records);
  EXPECT_EQ(replay.opacity, 0.75f);
  EXPECT_EQ(
      replay.yogaStyle.dimension(yoga::Dimension::Width),
      yoga::Style::SizeLength::percent(25));
  EXPECT_EQ(
      byId(std::vector<int32_t>(records.begin(), records.end())).size(), 2);
  folly::dynamic raw =
      folly::dynamic::object("opacity", 0.5)("unsupported", true);
  props.storeDynamic(raw);
  update(props);
  auto fallback = registry.snapshotForReplay(1);
  EXPECT_EQ(
      byId(
          std::vector<int32_t>(
              fallback->records.records(*fallback->records.find(10)).begin(),
              fallback->records.records(*fallback->records.find(10)).end()))
          .count(static_cast<int32_t>(ViewPropId::Opacity)),
      0);
  EXPECT_EQ((*fallback->map.at(10)->rawProps)["opacity"], 0.5);
  props.setOpacity(0.9f);
  update(props);
  auto latest = registry.snapshotForReplay(1);
  EXPECT_FALSE(latest->map.at(10)->rawProps->count("opacity"));
  EXPECT_TRUE((*latest->map.at(10)->rawProps)["unsupported"].getBool());
  applyBinaryAnimatedProps(
      replay, latest->records.records(*latest->records.find(10)));
  EXPECT_EQ(replay.opacity, 0.9f);
  registry.clear(1);
  registry.clearOnSurfaceStop(1);
  applyBinaryAnimatedProps(replay, records);
  EXPECT_EQ(replay.opacity, 0.75f);
  EXPECT_TRUE(snapshot->families.contains(node->getFamilyShared()));
  applyBinaryAnimatedProps(
      replay, latest->records.records(*latest->records.find(10)));
  EXPECT_EQ(replay.opacity, 0.9f);
}

TEST_F(
    BinaryAnimatedPropsTest,
    FlatStoreDeduplicatesRelocatesAndBoundsStorage) {
  AnimatedRecordStore store;
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  std::vector<int32_t> records;
  encodeBinaryAnimatedProps(records, folly::dynamic::object("opacity", 0.25));
  auto duplicate = records;
  records.insert(records.end(), duplicate.begin(), duplicate.end());
  store.write(10, node->getFamilyShared(), records);
  EXPECT_EQ(store.records(*store.find(10)).size(), records.size() / 2);
  for (int size : {4, 128, 8, 1024, 2}) {
    records.clear();
    BinaryPropsWriter writer(records);
    writer.set(
        ViewPropId::Transform,
        folly::dynamic::array(
            folly::dynamic::object(
                "matrix",
                folly::dynamic::array_range(std::vector<double>(size, 1)))));
    store.write(10, node->getFamilyShared(), records);
    store.finishFrame();
    EXPECT_LE(store.ints.capacity(), store.liveInts() * 2);
  }
  store.remove(10, static_cast<int32_t>(ViewPropId::Transform));
  store.remove(10, static_cast<int32_t>(ViewPropId::Opacity));
  EXPECT_TRUE(store.empty());
  store.release();
  EXPECT_EQ(store.retainedBytes(), 0);
}

TEST_F(BinaryAnimatedPropsTest, RemovingHistoricalViewsPrunesSlotsAndIndex) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedRecordStore store;
  AnimatedPropsBuilder props;
  props.setOpacity(0.5f);
  auto values = build(props);
  store.write(10, node->getFamilyShared(), values.records);
  store.compact();
  auto baselineBytes = store.retainedBytes();
  for (int tag = 11; tag < 2011; ++tag) {
    store.write(tag, node->getFamilyShared(), values.records);
    if (tag % 2)
      store.removeView(tag);
    else
      store.remove(tag, static_cast<int32_t>(ViewPropId::Opacity));
    store.write(10, node->getFamilyShared(), values.records);
    store.finishFrame();
    ASSERT_EQ(store.slots.size(), 1);
    ASSERT_EQ(store.find(tag), nullptr);
    ASSERT_EQ(store.retainedBytes(), baselineBytes);
  }
}

TEST_F(BinaryAnimatedPropsTest, WritesKeepCapacityUntilFinishFrame) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedRecordStore frame, pending;
  frame.reset();
  for (int size = 4; size <= 40; ++size) {
    for (int tag = 10; tag < 14; ++tag) {
      std::vector<int32_t> values;
      BinaryPropsWriter writer{values};
      writer.set(ViewPropId::Transform, std::vector<float>(size, 1.0f));
      frame.write(tag, node->getFamilyShared(), values, true);
      pending.write(tag, node->getFamilyShared(), values);
    }
  }
  auto frameBytes = frame.retainedBytes();
  auto pendingBytes = pending.retainedBytes();
  EXPECT_GT(frame.ints.capacity(), 2 * frame.liveInts());
  frame.finishFrame();
  pending.finishFrame();
  EXPECT_LT(frame.retainedBytes(), frameBytes);
  EXPECT_LT(pending.retainedBytes(), pendingBytes);
  frameBytes = frame.retainedBytes();
  pendingBytes = pending.retainedBytes();
  frame.finishFrame();
  pending.finishFrame();
  EXPECT_EQ(frame.retainedBytes(), frameBytes);
  EXPECT_EQ(pending.retainedBytes(), pendingBytes);
  frame.remove(10, static_cast<int32_t>(ViewPropId::Transform));
  pending.removeView(10);
  EXPECT_EQ(frame.retainedBytes(), frameBytes);
  EXPECT_EQ(pending.retainedBytes(), pendingBytes);
  frame.finishFrame();
  pending.finishFrame();
  EXPECT_LE(frame.retainedBytes(), frameBytes);
  EXPECT_LE(pending.retainedBytes(), pendingBytes);
}

TEST_F(BinaryAnimatedPropsTest, FrameNumberDropsStoppedViewsAndResetsLayout) {
  AnimatedRecordStore store;
  std::vector<int32_t> values;
  BinaryPropsWriter{values}.set(ViewPropId::Opacity, 0.5f);
  store.write(10, nullptr, values, true);
  store.write(11, nullptr, values, true);
  store.finishFrame();
  store.reset();
  EXPECT_EQ(store.find(10), nullptr);
  store.write(10, nullptr, values);
  EXPECT_FALSE(store.find(10)->hasLayoutUpdates);
  store.finishFrame();
  ASSERT_EQ(store.slots.size(), 1);
  EXPECT_EQ(store.find(11), nullptr);
  store.write(10, nullptr, values, true);
  EXPECT_TRUE(store.find(10)->hasLayoutUpdates);
  store.reset();
  store.finishFrame();
  EXPECT_TRUE(store.empty());
  EXPECT_EQ(store.retainedBytes(), 0);
}

TEST_F(BinaryAnimatedPropsTest, ClearKeepsReadersAndStopNeedsNoFrame) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsRegistry registry;
  registry.initializeSurface(1);
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.5f);
  auto values = build(props);
  frame.write(10, node->getFamilyShared(), values.records);
  registry.update(frame);
  auto snapshot = registry.snapshotForReplay(1);
  ASSERT_NE(snapshot, nullptr);
  auto bytes = snapshot->records.retainedBytes();
  EXPECT_GT(bytes, 0u);
  std::weak_ptr<const RecordSurfaceSnapshot> reader = snapshot;
  registry.clear(1);
  EXPECT_EQ(snapshot->records.retainedBytes(), bytes);
  snapshot.reset();
  EXPECT_TRUE(reader.expired());
  registry.update(frame);
  registry.snapshotForReplay(1);
  registry.clear(1);
  registry.animationsStopped();
  EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
}

TEST_F(BinaryAnimatedPropsTest, StopCompactionPreservesTypedRecords) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  for (bool drain : {false, true}) {
    AnimatedPropsRegistry registry;
    registry.initializeSurface(1);
    std::vector<AnimationMutations> batches(1);
    AnimatedPropsBuilder props;
    auto width = yoga::Style::SizeLength::stretch(0.5f);
    auto transform = Transform::Translate(3, 4, 5);
    transform.operations.insert(
        transform.operations.begin(),
        Transform::DefaultTransformOperation(
            TransformOperationType::Arbitrary));
    props.setWidth(width);
    props.setTransform(transform);
    auto expected = props.records;
    BaseViewProps before;
    applyBinaryAnimatedProps(before, expected);
    props.addMutation(batches[0], 10, node->getFamilyShared());
    registry.update(batches);
    if (drain)
      registry.snapshotForReplay(1);
    registry.animationsStopped();
    auto replay = registry.snapshotForReplay(1);
    ASSERT_NE(replay, nullptr);
    EXPECT_TRUE(replay->map.empty());
    auto records = replay->records.records(*replay->records.find(10));
    EXPECT_EQ(std::vector<int32_t>(records.begin(), records.end()), expected);
    BaseViewProps actual;
    applyBinaryAnimatedProps(actual, records);
    EXPECT_EQ(
        actual.yogaStyle.dimension(yoga::Dimension::Width),
        before.yogaStyle.dimension(yoga::Dimension::Width));
    EXPECT_EQ(
        actual.resolveTransform({}).matrix, before.resolveTransform({}).matrix);
    EXPECT_EQ(replay->records.ints.capacity(), replay->records.liveInts());
    registry.clear(1);
    EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
    registry.clearOnSurfaceStop(1);
    EXPECT_GT(replay->records.retainedBytes(), 0u);
    replay.reset();
    EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
  }
}

TEST_F(BinaryAnimatedPropsTest, RegistryMatchesIndependentTypedOracle) {
  using Value =
      std::variant<std::monostate, float, yoga::Style::SizeLength, int>;
  struct Entry {
    Value value;
    bool raw;
  };
  struct Expected {
    std::shared_ptr<const ShadowNodeFamily> family;
    std::map<int32_t, Entry> props;
    std::optional<std::string> text;
  };
  std::map<Tag, Expected> pending, committed, expectedFrame;
  auto builder = simpleComponentBuilder(std::make_shared<ContextContainer>());
  std::vector<std::shared_ptr<ViewShadowNode>> nodes;
  for (int tag = 0; tag < 12; ++tag)
    nodes.push_back(
        builder.build(Element<ViewShadowNode>().surfaceId(1).tag(tag)));
  AnimatedPropsRegistry registry;
  AnimationFrame frame;
  registry.initializeSurface(1);
  bool running = true;
  std::mt19937 random(0x512060);
  auto merge = [](auto& target, const auto& source) {
    for (const auto& [tag, update] : source) {
      auto& current = target[tag];
      if (current.family != update.family)
        current = Expected{.family = update.family};
      for (const auto& [id, entry] : update.props)
        current.props.insert_or_assign(id, entry);
      if (update.text)
        current.text = update.text;
    }
  };
  auto flushFrame = [&] {
    frame.records.finishFrame();
    registry.update(frame);
    if (running)
      merge(pending, expectedFrame);
    frame.reset();
    expectedFrame.clear();
  };
  auto drain = [&] {
    merge(committed, pending);
    pending.clear();
    auto replay = registry.snapshotForReplay(1);
    if (committed.empty()) {
      EXPECT_EQ(replay, nullptr);
      return;
    }
    ASSERT_NE(replay, nullptr);
    std::set<Tag> actualTags;
    for (const auto& slot : replay->records.slots)
      if (slot.size)
        actualTags.insert(slot.tag);
    for (const auto& [tag, snapshot] : replay->map)
      actualTags.insert(tag);
    ASSERT_EQ(actualTags.size(), committed.size());
    for (const auto& [tag, expected] : committed) {
      ASSERT_TRUE(actualTags.contains(tag));
      auto cold = replay->map.find(tag);
      const folly::dynamic* raw = nullptr;
      if (cold != replay->map.end()) {
        EXPECT_EQ(replay->mapFamilies.at(tag), expected.family);
        EXPECT_EQ(cold->second->text, expected.text);
        raw = cold->second->rawProps.get();
      } else
        EXPECT_FALSE(expected.text.has_value());
      auto slot = replay->records.find(tag);
      std::set<int32_t> ids;
      if (slot) {
        EXPECT_EQ(slot->family, expected.family);
        auto records = replay->records.records(*slot);
        for (size_t i = 0; i < records.size();
             i += binaryTokenSize(records.data(), i)) {
          auto id = records[i] >> 8;
          EXPECT_TRUE(ids.insert(id).second);
          auto name = viewPropName(id).name;
          EXPECT_FALSE(
              raw && raw->count(folly::StringPiece(name.data(), name.size())));
          ASSERT_TRUE(expected.props.contains(id));
          EXPECT_FALSE(expected.props.at(id).raw);
        }
      }
      EXPECT_EQ(ids.size() + (raw ? raw->size() : 0), expected.props.size());
      auto props = nodes[tag]->getProps();
      if (raw)
        props = nodes[tag]->getComponentDescriptor().cloneProps(
            PropsParserContext{1, *nodes[tag]->getContextContainer()},
            props,
            RawProps(*raw));
      ViewProps actual{*static_cast<const ViewProps*>(props.get())};
      if (slot)
        applyBinaryAnimatedProps(actual, replay->records.records(*slot));
      ViewProps defaults;
      for (const auto& [id, entry] : expected.props) {
        auto name =
            id == 0 ? std::string_view("custom") : viewPropName(id).name;
        if (entry.raw)
          EXPECT_TRUE(
              raw && raw->count(folly::StringPiece(name.data(), name.size())));
        else
          EXPECT_TRUE(ids.contains(id));
        auto number = std::get_if<float>(&entry.value);
        switch (static_cast<ViewPropId>(id)) {
          case ViewPropId::Opacity:
            EXPECT_FLOAT_EQ(
                actual.opacity, number ? *number : defaults.opacity);
            break;
          case ViewPropId::Transform:
            EXPECT_EQ(
                actual.resolveTransform({}).matrix,
                number ? Transform::Scale(*number, *number, *number).matrix
                       : defaults.transform.matrix);
            break;
          case ViewPropId::Width:
            EXPECT_EQ(
                actual.yogaStyle.dimension(yoga::Dimension::Width),
                std::get<yoga::Style::SizeLength>(entry.value));
            break;
          case ViewPropId::Height:
            EXPECT_EQ(
                actual.yogaStyle.dimension(yoga::Dimension::Height),
                std::get<yoga::Style::SizeLength>(entry.value));
            break;
          default:
            ASSERT_NE(raw, nullptr);
            EXPECT_EQ((*raw)["custom"], std::get<int>(entry.value));
            break;
        }
      }
    }
  };
  for (int step = 0; step < 10000; ++step) {
    SCOPED_TRACE(step);
    auto operation = random() % 24;
    Tag tag = random() % nodes.size();
    if (operation == 0) {
      flushFrame();
      drain();
      continue;
    }
    if (operation == 1) {
      registry.clear(1);
      committed.clear();
      continue;
    }
    if (operation == 2) {
      registry.clearOnSurfaceStop(1);
      pending.clear();
      committed.clear();
      running = false;
      continue;
    }
    if (operation == 3) {
      registry.initializeSurface(1);
      running = true;
      continue;
    }
    if (operation == 4) {
      frame.reset();
      expectedFrame.clear();
      continue;
    }
    if (operation == 5) {
      flushFrame();
      continue;
    }
    if (operation == 6) {
      registry.animationsStopped();
      drain();
      continue;
    }
    if (operation == 7)
      nodes[tag] =
          builder.build(Element<ViewShadowNode>().surfaceId(1).tag(tag));
    auto& expected = expectedFrame[tag];
    auto family = nodes[tag]->getFamilyShared();
    if (expected.family != family)
      expected = Expected{.family = family};
    folly::dynamic raw = folly::dynamic::object();
    AnimatedPropsBuilder props;
    int32_t id;
    Value value;
    float number = float(random() % 100) / 16;
    switch (random() % 5) {
      case 0:
        id = static_cast<int32_t>(ViewPropId::Opacity);
        value = std::monostate{};
        raw["opacity"] = nullptr;
        break;
      case 1:
        id = static_cast<int32_t>(ViewPropId::Opacity);
        value = number;
        raw["opacity"] = number;
        break;
      case 2:
        id = static_cast<int32_t>(ViewPropId::Transform);
        value = number;
        raw["transform"] =
            folly::dynamic::array(folly::dynamic::object("scale", number));
        break;
      case 3:
        id = static_cast<int32_t>(ViewPropId::Width);
        value = yoga::Style::SizeLength::points(number);
        raw["width"] = number;
        break;
      default:
        id = static_cast<int32_t>(ViewPropId::Height);
        value = yoga::Style::SizeLength::percent(number);
        raw["height"] = std::to_string(number) + "%";
        break;
    }
    bool fallback = operation % 3 == 0;
    if (fallback)
      raw["custom"] = step;
    props.storeDynamic(raw);
    std::optional<std::string> text;
    if (operation % 7 == 0) {
      text = std::to_string(step);
      props.setText(*text);
    }
    expected.props.insert_or_assign(id, Entry{value, fallback});
    if (fallback)
      expected.props.insert_or_assign(0, Entry{step, true});
    if (expected.props.contains(0))
      for (auto& [key, entry] : expected.props)
        entry.raw = true;
    if (text)
      expected.text = text;
    AnimationMutations mutations;
    props.addMutation(mutations, tag, family, operation % 2 == 0);
    frame.add(std::move(mutations));
  }
  flushFrame();
  drain();
  registry.clearOnSurfaceStop(1);
  EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
}

TEST_F(
    BinaryAnimatedPropsTest,
    PublishedRecordsSurviveUpdatesClearAndSurfaceStop) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsRegistry registry;
  registry.initializeSurface(1);
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto first = build(props);
  frame.write(10, node->getFamilyShared(), first.records);
  registry.update(frame);
  auto old = registry.snapshotForReplay(1);
  EXPECT_EQ(registry.snapshotForReplay(1), old);
  frame.reset();
  props.setOpacity(0.75f);
  auto second = build(props);
  frame.write(10, node->getFamilyShared(), second.records);
  registry.update(frame);
  auto next = registry.snapshotForReplay(1);
  EXPECT_NE(next, old);
  registry.clear(1);
  EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
  registry.clearOnSurfaceStop(1);
  EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
  registry.update(frame);
  registry.initializeSurface(1);
  EXPECT_EQ(registry.snapshotForReplay(1), nullptr);
  BaseViewProps actual;
  applyBinaryAnimatedProps(
      actual, old->records.records(*old->records.find(10)));
  EXPECT_FLOAT_EQ(actual.opacity, 0.25f);
  applyBinaryAnimatedProps(
      actual, next->records.records(*next->records.find(10)));
  EXPECT_FLOAT_EQ(actual.opacity, 0.75f);
}

TEST_F(BinaryAnimatedPropsTest, FrameKeepsOnlyCurrentViewsAndFallsBackPerView) {
  auto builder = simpleComponentBuilder(std::make_shared<ContextContainer>());
  auto node = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimationFrame frame;
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto first = build(props);
  frame.reset();
  frame.write(10, node->getFamilyShared(), first.records);
  frame.records.finishFrame();
  EXPECT_FALSE(frame.empty());
  AnimationMutations fallback;
  fallback.batch.push_back(
      {.tag = 10,
       .family = node->getFamilyShared(),
       .props = {
           .rawProps = std::make_unique<RawProps>(
               folly::dynamic::object("opacity", 0.5)("custom", true))}});
  frame.add(std::move(fallback));
  props.setOpacity(0.75f);
  auto last = build(props);
  frame.write(10, node->getFamilyShared(), last.records);
  folly::dynamic expected =
      folly::dynamic::object("opacity", 0.75)("custom", true);
  EXPECT_EQ(frame.cold.at(10).props.rawProps->toDynamic(), expected);
  EXPECT_TRUE(frame.records.empty());
  frame.reset();
  frame.records.finishFrame();
  EXPECT_TRUE(frame.empty());
  EXPECT_EQ(frame.records.retainedBytes(), 0);
}

TEST_F(BinaryAnimatedPropsTest, FirstFrameWriteReplacesThePreviousPayload) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimationFrame frame;
  AnimatedPropsRegistry registry;
  registry.initializeSurface(1);
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  props.setTransform(Transform::Scale(2, 2, 2));
  auto first = build(props);
  frame.reset();
  frame.write(10, node->getFamilyShared(), first.records);
  frame.records.finishFrame();
  registry.update(frame);
  registry.snapshotForReplay(1);
  registry.clear(1);

  props.setOpacity(0.75f);
  auto second = build(props);
  frame.reset();
  frame.write(10, node->getFamilyShared(), second.records);
  EXPECT_EQ(
      frame.records.records(*frame.records.find(10)).size(),
      second.records.size());
  props.setWidth(yoga::Style::SizeLength::points(12));
  auto third = build(props);
  frame.write(10, node->getFamilyShared(), third.records, true);
  frame.records.finishFrame();
  EXPECT_TRUE(frame.records.find(10)->hasLayoutUpdates);
  registry.update(frame);
  auto replay = registry.snapshotForReplay(1);
  BaseViewProps actual;
  applyBinaryAnimatedProps(
      actual, replay->records.records(*replay->records.find(10)));
  EXPECT_FLOAT_EQ(actual.opacity, 0.75f);
  EXPECT_EQ(
      actual.yogaStyle.dimension(yoga::Dimension::Width),
      yoga::Style::SizeLength::points(12));
  EXPECT_EQ(actual.transform, BaseViewProps{}.transform);
}

TEST_F(BinaryAnimatedPropsTest, FrameDropsRecordsWhenTheViewFamilyChanges) {
  auto builder = simpleComponentBuilder(std::make_shared<ContextContainer>());
  auto oldNode = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  auto newNode = builder.build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsBuilder props;
  props.setOpacity(0.25f);
  auto values = build(props);
  for (bool textOnly : {false, true}) {
    AnimationFrame frame;
    frame.reset();
    frame.write(10, oldNode->getFamilyShared(), values.records);
    AnimationMutations mutations;
    AnimatedProps incoming;
    if (textOnly)
      incoming.text = "new";
    else
      incoming.rawProps =
          std::make_unique<RawProps>(folly::dynamic::object("custom", true));
    mutations.batch.push_back(
        {.tag = 10,
         .family = newNode->getFamilyShared(),
         .props = std::move(incoming)});
    frame.add(std::move(mutations));
    frame.records.finishFrame();
    EXPECT_TRUE(frame.records.empty());
    EXPECT_EQ(frame.cold.at(10).family, newNode->getFamilyShared());
    if (textOnly)
      EXPECT_EQ(frame.cold.at(10).props.text, "new");
    else
      EXPECT_FALSE(
          frame.cold.at(10).props.rawProps->toDynamic().count("opacity"));
  }
}

TEST_F(BinaryAnimatedPropsTest, NumericTransformsMatchRawParsing) {
  for (auto name :
       {"scale",
        "scaleX",
        "scaleY",
        "scaleZ",
        "translateX",
        "translateY",
        "translateZ",
        "rotate",
        "rotateX",
        "rotateY",
        "rotateZ",
        "skewX",
        "skewY",
        "perspective"}) {
    for (double number : {-2.5, 0.0, 0.5, 2.0}) {
      auto raw = folly::dynamic::array(folly::dynamic::object(name, number));
      BaseViewProps expected;
      ContextContainer context;
      fromRawValue(
          PropsParserContext{0, context}, RawValue(raw), expected.transform);
      AnimatedPropsBuilder builder;
      builder.setTransform(expected.transform);
      BaseViewProps actual;
      applyBinaryAnimatedProps(actual, build(builder).records);
      // The writer leaves out operations that keep their axes at the default.
      EXPECT_EQ(
          actual.resolveTransform({}).matrix,
          expected.resolveTransform({}).matrix)
          << name << "=" << number;
    }
  }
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

TEST_F(
    BinaryAnimatedPropsTest,
    FlatStoreReplacesCompactMasksAndUnionArmsInPlace) {
  enum class Checked { Mixed };
  std::array<std::string_view, 1> keywords{{"mixed"}};
  BinaryValueDescriptor keyword{
      BinaryValueKind::Enum, nullptr, nullptr, {}, keywords};
  std::array<BinaryValueDescriptor, 2> arms{{binaryBool, keyword}};
  BinaryValueDescriptor checked{BinaryValueKind::Union, nullptr, nullptr, arms};
  std::array<BinaryStructField, 3> fields{
      {{0, "x", binaryInt32, true},
       {1, "y", binaryInt32, true},
       {2, "checked", checked}}};
  BinaryStructDescriptor layout{fields};
  BinaryValueDescriptor value{BinaryValueKind::Struct, &layout};
  auto encode = [&](bool replace) {
    std::vector<int32_t> records;
    BinaryPropsWriter writer{records};
    auto structure = writer.beginCompactStruct(512, layout);
    if (replace) {
      structure.set(1, 9);
      structure.setEnum(2, Checked::Mixed);
    } else {
      structure.set(0, 7);
      structure.set(2, true);
    }
    writer.end(structure);
    return records;
  };
  AnimatedRecordStore store;
  auto first = encode(false);
  auto replacement = encode(true);
  ASSERT_EQ(first.size(), replacement.size());
  store.write(10, {}, first);
  auto offset = store.find(10)->offset;
  store.write(10, {}, replacement);
  EXPECT_EQ(store.find(10)->offset, offset);
  store.compact();
  auto current = store.records(*store.find(10));
  EXPECT_TRUE(
      std::equal(
          current.begin(),
          current.end(),
          replacement.begin(),
          replacement.end()));
  auto decoded = decodeBinaryProp(current.data(), 0, {"value", {}, &value});
  EXPECT_EQ(decoded.count("x"), 0);
  EXPECT_EQ(decoded["y"], 9);
  EXPECT_EQ(decoded["checked"], "mixed");
  for (auto malformed :
       {std::vector<int32_t>{512 << 8 | 11},
        std::vector<int32_t>{512 << 8 | 11, -1},
        std::vector<int32_t>{513 << 8 | 12, -1, 0},
        std::vector<int32_t>{513 << 8 | 12, 1, 2, 0}}) {
    store.write(10, {}, malformed);
    current = store.records(*store.find(10));
    EXPECT_TRUE(
        std::equal(
            current.begin(),
            current.end(),
            replacement.begin(),
            replacement.end()));
  }
}

TEST_F(
    BinaryAnimatedPropsTest,
    FlatStoreCarriesNullableStructArraysThroughRemovalAndCompaction) {
  std::array<BinaryValueDescriptor, 2> arms{{binaryNull, pointValue}};
  BinaryValueDescriptor element{BinaryValueKind::Union, nullptr, nullptr, arms};
  BinaryValueDescriptor array{BinaryValueKind::Array, nullptr, &element};
  auto encode = [&](bool replace) {
    std::vector<int32_t> records;
    BinaryPropsWriter writer{records};
    writer.set(ViewPropId::Opacity, 0.5f);
    std::vector<std::optional<Point>> points;
    if (replace)
      points = {Point{3, 4}, std::nullopt};
    else
      points = {std::nullopt, Point{1, 2}};
    writer.setCompact(512, array, points);
    return records;
  };
  AnimatedRecordStore store;
  auto first = encode(false);
  auto replacement = encode(true);
  ASSERT_EQ(first.size(), replacement.size());
  store.write(10, {}, first);
  auto offset = store.find(10)->offset;
  store.write(10, {}, replacement);
  EXPECT_EQ(store.find(10)->offset, offset);
  store.remove(10, static_cast<int32_t>(ViewPropId::Opacity));
  store.compact();
  auto current = store.records(*store.find(10));
  EXPECT_EQ(current[0] & 0xff, 12);
  auto decoded = decodeBinaryProp(current.data(), 0, {"points", {}, &array});
  EXPECT_EQ(decoded[0]["x"], 3);
  EXPECT_EQ(decoded[0]["y"], 4);
  EXPECT_TRUE(decoded[1].isNull());
  store.finishFrame();
  store.reset();
  store.write(10, {}, first);
  current = store.records(*store.find(10));
  auto start = binaryTokenSize(current, 0);
  decoded = decodeBinaryProp(current.data(), start, {"points", {}, &array});
  EXPECT_TRUE(decoded[0].isNull());
  EXPECT_EQ(decoded[1]["x"], 1);
  store.remove(10, 512);
  current = store.records(*store.find(10));
  BaseViewProps props;
  applyBinaryAnimatedProps(props, current);
  EXPECT_EQ(props.opacity, 0.5f);
}

TEST_F(BinaryAnimatedPropsTest, FlatStoreReplaysLatestCompactViewValues) {
  AnimatedRecordStore store;
  AnimatedPropsBuilder builder;
  for (float offset : {2.f, 7.f}) {
    builder.setShadowOffset(Size{offset, offset + 1});
    builder.setBoxShadow(
        std::vector<BoxShadow>{{.offsetX = offset, .offsetY = offset + 1}});
    auto records = build(builder).records;
    store.write(10, {}, records);
    store.finishFrame();
    store.compact();
    BaseViewProps props;
    applyBinaryAnimatedProps(props, store.records(*store.find(10)));
    EXPECT_EQ(props.shadowOffset, (Size{offset, offset + 1}));
    ASSERT_EQ(props.boxShadow.size(), 1);
    EXPECT_EQ(props.boxShadow.front().offsetX, offset);
    EXPECT_EQ(
        decodeBinaryAnimatedProps(
            store.records(*store.find(10)))["boxShadow"][0]["offsetY"],
        offset + 1);
  }
}

TEST_F(
    BinaryAnimatedPropsTest,
    FrameMergesCompactValuesWithColdPropsInEitherOrder) {
  auto node = simpleComponentBuilder(std::make_shared<ContextContainer>())
                  .build(Element<ViewShadowNode>().surfaceId(1).tag(10));
  AnimatedPropsBuilder builder;
  builder.setShadowOffset(Size{3.5f, 4.25f});
  builder.setBoxShadow(std::vector<BoxShadow>{{.offsetX = 2, .offsetY = 3}});
  auto values = build(builder).records;
  auto expected = decodeBinaryAnimatedProps(values);
  expected["custom"] = true;
  for (bool binaryFirst : {true, false}) {
    AnimationFrame frame;
    if (binaryFirst)
      frame.write(10, node->getFamilyShared(), values);
    AnimationMutations cold;
    cold.batch.push_back(
        {.tag = 10,
         .family = node->getFamilyShared(),
         .props = {
             .rawProps = std::make_unique<RawProps>(
                 folly::dynamic::object("custom", true))}});
    frame.add(std::move(cold));
    if (!binaryFirst)
      frame.write(10, node->getFamilyShared(), values);
    auto result = frame.takeMutations();
    EXPECT_TRUE(result.records.empty());
    ASSERT_EQ(result.batch.size(), 1);
    ASSERT_NE(result.batch.front().props.rawProps, nullptr);
    EXPECT_EQ(result.batch.front().props.rawProps->toDynamic(), expected);
    EXPECT_TRUE(frame.empty());
  }
}

TEST_F(BinaryAnimatedPropsTest, ReusedFrameReturnsOnlyCurrentCompactSpans) {
  AnimationFrame frame;
  AnimatedPropsBuilder builder;
  builder.setShadowOffset(Size{2, 3});
  builder.setBoxShadow(std::vector<BoxShadow>{{.offsetX = 2, .offsetY = 3}});
  auto old = build(builder).records;
  frame.write(10, {}, old);
  frame.write(20, {}, old);
  frame.records.finishFrame();
  frame.reset();
  builder.setShadowOffset(Size{7, 8});
  auto current = build(builder).records;
  frame.write(20, {}, current);
  auto result = frame.takeMutations();
  ASSERT_EQ(result.records.size(), 1);
  EXPECT_EQ(result.records.front().tag, 20);
  EXPECT_EQ(result.records.front().records, current);
  BaseViewProps props;
  applyBinaryAnimatedProps(props, result.records.front().records);
  EXPECT_EQ(props.shadowOffset, (Size{7, 8}));
  EXPECT_TRUE(props.boxShadow.empty());
}

} // namespace
} // namespace facebook::react
#endif
