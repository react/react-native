/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/jsi.h>

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/core/ComponentDescriptor.h>
#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/core/LayoutContext.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/RawProps.h>

namespace facebook::react {

namespace {

class PropsSharingFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  PropsSharingFeatureFlags(bool iteratorSetter, bool shareProps)
      : iteratorSetter_(iteratorSetter), shareProps_(shareProps) {}

  bool enableCppPropsIteratorSetter() override {
    return iteratorSetter_;
  }

  bool enableSharedIdenticalProps() override {
    return shareProps_;
  }

 private:
  bool iteratorSetter_;
  bool shareProps_;
};

const ViewProps& viewProps(const Props::Shared& props) {
  return static_cast<const ViewProps&>(*props);
}

} // namespace

class PropsSharingTest : public ::testing::Test {
 protected:
  void TearDown() override {
    ReactNativeFeatureFlags::dangerouslyReset();
  }

  // Creates the descriptor after setting the flags, which the descriptor
  // reads when it is constructed
  std::unique_ptr<ViewComponentDescriptor> makeDescriptor(
      bool iteratorSetter,
      bool shareProps) {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(
        std::make_unique<PropsSharingFeatureFlags>(iteratorSetter, shareProps));
    return std::make_unique<ViewComponentDescriptor>(
        ComponentDescriptorParameters{
            .eventDispatcher = EventDispatcher::Shared{},
            .contextContainer = std::make_shared<ContextContainer>(),
            .flavor = nullptr});
  }

  Props::Shared create(
      const ComponentDescriptor& descriptor,
      const char* code,
      SurfaceId surfaceId = 1) {
    PropsParserContext context{surfaceId, contextContainer_};
    return descriptor.cloneProps(
        context, nullptr, RawProps(*runtime_, evaluate(code)));
  }

  jsi::Value evaluate(const char* code) {
    return runtime_->evaluateJavaScript(
        std::make_shared<jsi::StringBuffer>(std::string("(") + code + ")"),
        "PropsSharingTest.js");
  }

  static bool hasTable(const ComponentDescriptor& descriptor) {
    return descriptor.sharedPropsTable_ != nullptr;
  }

  static size_t tableSize(const ComponentDescriptor& descriptor) {
    return descriptor.sharedPropsTable_->size();
  }

  std::unique_ptr<jsi::Runtime> runtime_{hermes::makeHermesRuntime()};
  ContextContainer contextContainer_{};
};

TEST_F(PropsSharingTest, SharesPropsMadeFromEqualPrimitiveValues) {
  for (bool iteratorSetter : {false, true}) {
    auto descriptor = makeDescriptor(iteratorSetter, true);
    const char* code =
        "{opacity: 0.5, width: 120, flexDirection: 'row', collapsable: false, nativeID: null}";

    auto first = create(*descriptor, code);
    auto second = create(*descriptor, code);

    EXPECT_EQ(first, second);
    EXPECT_FLOAT_EQ(viewProps(first).opacity, 0.5f);
    EXPECT_EQ(
        viewProps(first).yogaStyle.dimension(yoga::Dimension::Width),
        yoga::StyleSizeLength::points(120));
    EXPECT_EQ(
        viewProps(first).yogaStyle.flexDirection(), yoga::FlexDirection::Row);
    EXPECT_FALSE(viewProps(first).collapsable);
  }
}

TEST_F(PropsSharingTest, DoesNotShareWhenTheFlagIsOff) {
  for (bool iteratorSetter : {false, true}) {
    auto descriptor = makeDescriptor(iteratorSetter, false);

    auto first = create(*descriptor, "{opacity: 0.5, width: 100}");
    auto second = create(*descriptor, "{opacity: 0.5, width: 100}");

    EXPECT_NE(first, second);
    EXPECT_FALSE(hasTable(*descriptor));
  }
}

TEST_F(PropsSharingTest, DoesNotShareWhenAValueIsAnObjectOrArray) {
  for (bool iteratorSetter : {false, true}) {
    auto descriptor = makeDescriptor(iteratorSetter, true);

    for (const char* code :
         {"{opacity: 0.75, width: 80, transform: [{translateX: 12}]}",
          "{transform: [{translateX: 12}], opacity: 0.75, width: 80}"}) {
      auto first = create(*descriptor, code);
      auto second = create(*descriptor, code);

      EXPECT_NE(first, second);
      EXPECT_FLOAT_EQ(viewProps(first).opacity, 0.75f);
      EXPECT_EQ(
          viewProps(first).yogaStyle.dimension(yoga::Dimension::Width),
          yoga::StyleSizeLength::points(80));
      ASSERT_EQ(viewProps(first).transform.operations.size(), 1u);
      EXPECT_FLOAT_EQ(viewProps(first).transform.operations[0].x.value, 12);
    }

    auto withObject =
        create(*descriptor, "{hitSlop: {top: 4, bottom: 4}, opacity: 0.8}");
    EXPECT_NE(
        withObject,
        create(*descriptor, "{hitSlop: {top: 4, bottom: 4}, opacity: 0.8}"));
    EXPECT_FLOAT_EQ(viewProps(withObject).hitSlop.top, 4);
    EXPECT_FLOAT_EQ(viewProps(withObject).opacity, 0.8f);
  }
}

TEST_F(PropsSharingTest, KeysOnTheSurfaceAndEachValuesType) {
  auto descriptor = makeDescriptor(true, true);

  EXPECT_NE(
      create(*descriptor, "{opacity: 0.5}", 1),
      create(*descriptor, "{opacity: 0.5}", 2));
  EXPECT_NE(
      create(*descriptor, "{padding: 10, paddingLeft: 20}"),
      create(*descriptor, "{padding: 10, paddingLeft: 25}"));

  std::vector<Props::Shared> props;
  for (const char* code :
       {"{arbitraryProp: undefined}",
        "{arbitraryProp: null}",
        "{arbitraryProp: true}",
        "{arbitraryProp: false}",
        "{arbitraryProp: 1}",
        "{arbitraryProp: '1'}",
        "{arbitraryProp: ''}",
        "{}"}) {
    props.push_back(create(*descriptor, code));
    EXPECT_EQ(props.back(), create(*descriptor, code)) << code;
  }
  for (size_t i = 0; i < props.size(); i++) {
    for (size_t j = i + 1; j < props.size(); j++) {
      EXPECT_NE(props[i], props[j]) << i << ", " << j;
    }
  }
}

TEST_F(PropsSharingTest, ClonesFromSourcePropsAreNeverShared) {
  auto descriptor = makeDescriptor(true, true);
  PropsParserContext context{1, contextContainer_};
  auto created = create(*descriptor, "{opacity: 0.5}");

  auto cloned = descriptor->cloneProps(
      context, created, RawProps(*runtime_, evaluate("{opacity: 0.5}")));

  EXPECT_NE(created, cloned);
}

TEST_F(PropsSharingTest, DoesNotShareWhenTheKeyIsTooLong) {
  for (bool iteratorSetter : {false, true}) {
    auto descriptor = makeDescriptor(iteratorSetter, true);
    const char* code =
        "{opacity: 0.4, nativeID: 'x'.repeat(600), collapsable: false}";

    auto first = create(*descriptor, code);
    auto second = create(*descriptor, code);

    EXPECT_NE(first, second);
    EXPECT_FLOAT_EQ(viewProps(first).opacity, 0.4f);
    EXPECT_EQ(viewProps(first).nativeId.size(), 600u);
    EXPECT_FALSE(viewProps(first).collapsable);
  }
}

TEST_F(PropsSharingTest, ForgetsPropsOnceTheLastHolderReleasesThem) {
  auto descriptor = makeDescriptor(true, true);

  std::weak_ptr<const Props> released = create(*descriptor, "{opacity: 0.25}");
  ASSERT_TRUE(released.expired());

  auto recreated = create(*descriptor, "{opacity: 0.25}");
  EXPECT_FLOAT_EQ(viewProps(recreated).opacity, 0.25f);
  EXPECT_EQ(recreated, create(*descriptor, "{opacity: 0.25}"));
}

TEST_F(PropsSharingTest, RemovesReleasedEntriesAndKeepsLiveOnes) {
  auto descriptor = makeDescriptor(true, true);
  auto createWidth = [&](int width) {
    auto code = "{width: " + std::to_string(width) + "}";
    return create(*descriptor, code.c_str());
  };

  for (int width = 0; width < 2000; width++) {
    createWidth(width);
    EXPECT_LE(tableSize(*descriptor), 256u);
  }

  std::vector<Props::Shared> live;
  for (int width = 0; width < 2000; width++) {
    live.push_back(createWidth(width));
  }
  EXPECT_EQ(tableSize(*descriptor), 2000u);
  for (int width = 0; width < 2000; width++) {
    EXPECT_EQ(createWidth(width), live[width]);
  }

  live.clear();
  for (int width = 2000; width < 6000; width++) {
    createWidth(width);
  }
  EXPECT_LE(tableSize(*descriptor), 4000u);
}

TEST_F(PropsSharingTest, SharesAcrossThreads) {
  auto descriptor = makeDescriptor(true, true);
  constexpr int kThreads = 8;
  constexpr int kIterations = 500;
  std::vector<std::vector<Props::Shared>> results(kThreads);
  std::vector<std::thread> threads;

  for (int thread = 0; thread < kThreads; thread++) {
    threads.emplace_back([&, thread]() {
      auto runtime = hermes::makeHermesRuntime();
      ContextContainer contextContainer;
      PropsParserContext context{1, contextContainer};
      for (int i = 0; i < kIterations; i++) {
        auto code = "({width: " + std::to_string(i % 16) + ", nativeID: '" +
            (i % 5 == 0 ? std::to_string(thread) : "shared") + "'})";
        auto value = runtime->evaluateJavaScript(
            std::make_shared<jsi::StringBuffer>(code), "thread.js");
        results[thread].push_back(descriptor->cloneProps(
            context, nullptr, RawProps(*runtime, value)));
      }
    });
  }
  for (auto& thread : threads) {
    thread.join();
  }

  for (int i = 0; i < kIterations; i++) {
    const auto& props = viewProps(results[0][i]);
    EXPECT_EQ(
        props.yogaStyle.dimension(yoga::Dimension::Width),
        yoga::StyleSizeLength::points(i % 16));
    if (i % 5 != 0) {
      for (int thread = 1; thread < kThreads; thread++) {
        EXPECT_EQ(results[thread][i], results[0][i]);
      }
    }
  }
}

TEST_F(PropsSharingTest, RightToLeftLayoutSwapsOnACopy) {
  auto descriptor = makeDescriptor(true, true);
  auto createView = [&](Tag tag) {
    auto family = descriptor->createFamily({tag, 1, nullptr});
    auto props = create(*descriptor, "{borderTopLeftRadius: 8}");
    return std::static_pointer_cast<ViewShadowNode>(
        descriptor->createShadowNode({.props = props}, family));
  };
  auto first = createView(2);
  auto second = createView(3);
  ASSERT_EQ(first->getProps(), second->getProps());

  first->layoutTree(
      {.swapLeftAndRightInRTL = true},
      {.maximumSize = {100, 100},
       .layoutDirection = LayoutDirection::RightToLeft});

  EXPECT_NE(first->getProps(), second->getProps());
  EXPECT_TRUE(first->getConcreteProps().borderRadii.topStart.has_value());
  EXPECT_FALSE(first->getConcreteProps().borderRadii.topLeft.has_value());
  EXPECT_TRUE(second->getConcreteProps().borderRadii.topLeft.has_value());
  EXPECT_FALSE(second->getConcreteProps().borderRadii.topStart.has_value());
}

} // namespace facebook::react
