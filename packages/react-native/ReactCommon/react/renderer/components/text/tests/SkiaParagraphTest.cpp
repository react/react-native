/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include <gtest/gtest.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/text/ParagraphComponentDescriptor.h>
#include <react/renderer/components/text/RawTextComponentDescriptor.h>
#include <react/renderer/components/text/SkiaSurface.h>
#ifdef __APPLE__
#include <CoreText/CoreText.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <thread>

namespace facebook::react {
namespace {

class SkiaParagraphTest : public ::testing::Test {
 protected:
  static constexpr SurfaceId surfaceId = -1;
  void SetUp() override {
    if (!skia::available()) {
      GTEST_SKIP() << "Skia was omitted from this build";
    }
    skia::attach(surfaceId, [] {}, {});
  }
  void TearDown() override {
    skia::detach(surfaceId);
  }
};

TEST_F(SkiaParagraphTest, reportsMixedTextAndNewlinesAcrossReflow) {
  AttributedString text;
  AttributedString::Fragment fragment;
  fragment.string = "中文 👩🏽‍💻 inline text\n\n第二段 😁";
  fragment.textAttributes.fontSize = 16;
  fragment.textAttributes.lineHeight = 28;
  text.appendFragment(std::move(fragment));

  size_t previousCount = 0;
  for (Float width : {400.f, 80.f}) {
    LayoutConstraints constraints;
    constraints.maximumSize.width = width;
    LinesMeasurements lines;
    auto measured = skia::measure(surfaceId, text, {}, constraints, &lines);
    ASSERT_TRUE(measured.has_value());
    ASSERT_GT(lines.size(), previousCount);
    previousCount = lines.size();
    std::string reported;
    Float bottom = 0;
    for (const auto& line : lines) {
      EXPECT_FLOAT_EQ(line.frame.origin.y, bottom);
      EXPECT_GT(line.frame.size.height, 0);
      reported += line.text;
      bottom += line.frame.size.height;
    }
    EXPECT_EQ(reported, text.getString());
    EXPECT_EQ(std::ceil(bottom), measured->size.height);
    const auto count = skia::paragraphLayoutCountForTesting();
    const auto baseline = skia::baseline(surfaceId, text, {}, constraints, 1);
    EXPECT_NEAR(lines.front().ascender, baseline, 1);
    constraints.maximumSize.height = 1;
    auto clamped = skia::measure(surfaceId, text, {}, constraints);
    ASSERT_TRUE(clamped);
    EXPECT_EQ(clamped->size.height, 1);
    EXPECT_EQ(skia::paragraphLayoutCountForTesting(), count);
    EXPECT_FLOAT_EQ(baseline, skia::baseline(text, {}, width));
    const auto beforeContextChange = skia::paragraphLayoutCountForTesting();
    skia::baseline(surfaceId, text, {}, constraints, 2);
    constraints.layoutDirection = LayoutDirection::RightToLeft;
    skia::baseline(surfaceId, text, {}, constraints, 2);
    EXPECT_EQ(skia::paragraphLayoutCountForTesting(), beforeContextChange + 2);
  }
}

TEST_F(SkiaParagraphTest, hitTestsNestedTextBeforePaintAndAfterReflow) {
  ShadowView view;
  view.tag = 10;
  view.surfaceId = surfaceId;
  view.componentHandle = ParagraphShadowNode::Handle();
  view.props = std::make_shared<ParagraphProps>();
  view.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  view.layoutMetrics.frame.size = {240, 180};
  AttributedString text;
  AttributedString::Fragment prefix;
  prefix.string = "中文👩🏽‍💻 paragraph wraps\n";
  prefix.textAttributes.fontSize = 16;
  text.appendFragment(std::move(prefix));
  AttributedString::Fragment link;
  link.string = "Link";
  link.textAttributes.fontSize = 16;
  link.parentShadowView.tag = 11;
  link.parentShadowView.eventEmitter = view.eventEmitter;
  text.appendFragment(std::move(link));
  auto data = std::make_shared<ParagraphState>();
  data->attributedString = text;
  view.state = std::make_shared<ParagraphShadowNode::ConcreteState>(
      data, ShadowNodeFamily::Weak{});

  ShadowViewMutationList projected;
  Point linkPoint{}, firstPoint{};
  skia::HitFrameHandle firstFrame;
  for (Float width : {240.f, 95.f}) {
    LayoutConstraints constraints;
    constraints.maximumSize.width = width;
    LinesMeasurements lines;
    const auto layouts = skia::paragraphLayoutCountForTesting();
    std::thread yoga([&] {
      EXPECT_TRUE(skia::measure(surfaceId, text, {}, constraints, &lines));
      EXPECT_EQ(skia::paragraphLayoutCountForTesting(), 1u);
    });
    yoga.join();
    if (width != view.layoutMetrics.frame.size.width) {
      auto previous = view;
      view.layoutMetrics.frame.size.width = width;
      ASSERT_TRUE(
          skia::mount(
              {surfaceId,
               2,
               {ShadowViewMutation::UpdateMutation(previous, view, surfaceId)},
               {}},
              projected));
    } else {
      ASSERT_TRUE(skia::mount(
          {surfaceId, 1,
           {ShadowViewMutation::CreateMutation(view),
            ShadowViewMutation::InsertMutation(surfaceId, view, 0)}, {}},
          projected));
    }
    ASSERT_FALSE(lines.empty());
    const auto& last = lines.back();
    ASSERT_EQ(last.text, "Link");
    Point point{
        last.frame.origin.x + 4,
        last.frame.origin.y + last.frame.size.height / 2};
    linkPoint = point;
    if (!firstFrame) {
      auto path = skia::gesturePath(surfaceId, surfaceId, point, 1);
      ASSERT_FALSE(path.empty());
      EXPECT_EQ(path.front(), 11);
    }
    skia::HitFrameHandle recorded;
    auto entries = skia::frame(surfaceId, surfaceId, recorded);
    ASSERT_TRUE(recorded);
    ASSERT_GE(entries.size(), 5u);
    EXPECT_EQ(skia::paragraphLayoutCountForTesting(), layouts);
    if (!firstFrame) {
      firstFrame = recorded;
      firstPoint = point;
      EXPECT_EQ(
          skia::resolveTouchTarget(surfaceId, surfaceId, point, recorded).tag,
          11);
    }
    uint32_t pixel{};
    ASSERT_TRUE(skia::rasterNode(
        surfaceId, view.tag, entries[4], &pixel, 1, 1, sizeof(pixel), 1, 0, 0));
    EXPECT_EQ(
        skia::resolveTouchTarget(surfaceId, surfaceId, point, recorded).tag,
        11);
    EXPECT_EQ(
        skia::resolveTouchTarget(surfaceId, surfaceId, firstPoint, firstFrame).tag,
        11);
    EXPECT_EQ(skia::paragraphLayoutCountForTesting(), layouts);
    auto path = skia::gesturePath(surfaceId, surfaceId, point, 1);
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path.front(), 11);
    point.x = width - 1;
    path = skia::gesturePath(surfaceId, surfaceId, point, 1);
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path.front(), view.tag);
  }

  skia::HitFrameHandle oldHit, newHit;
  skia::FrameHandle oldFrame, newFrame;
  auto before = skia::frame(surfaceId, surfaceId, oldHit, oldFrame);
  const auto count = skia::paragraphLayoutCountForTesting();
  skia::notifyFontChange();
  EXPECT_EQ(skia::frameStatus(surfaceId, surfaceId, oldFrame), skia::FrameStatus::Stale);
  auto after = skia::frame(surfaceId, surfaceId, newHit, newFrame);
  EXPECT_NE(before.at(4), after.at(4));
  EXPECT_NE(oldHit, newHit);
  EXPECT_EQ(skia::resolveTouchTarget(surfaceId, surfaceId, linkPoint, oldHit).tag, 11);
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), count);
  EXPECT_EQ(skia::resolveTouchTarget(surfaceId, surfaceId, linkPoint, newHit).tag, 11);
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), count + 1);
  // Leave the next snapshot cold and retire its font catalog before input.
  skia::notifyFontChange();
  skia::frame(surfaceId, surfaceId, oldHit);
  skia::notifyFontChange();
  EXPECT_EQ(skia::resolveTouchTarget(surfaceId, surfaceId, linkPoint, oldHit).kind,
            skia::TouchTargetKind::Retired);

  auto previous = view;
  auto props = std::make_shared<ParagraphProps>();
  props->pointerEvents = PointerEventsMode::BoxOnly;
  view.props = props;
  ASSERT_TRUE(
      skia::mount(
          {surfaceId,
           3,
           {ShadowViewMutation::UpdateMutation(previous, view, surfaceId)},
           {}},
          projected));
  skia::frame(surfaceId, surfaceId);
  auto path = skia::gesturePath(surfaceId, surfaceId, linkPoint, 1);
  ASSERT_FALSE(path.empty());
  EXPECT_EQ(path.front(), view.tag);
}

TEST_F(SkiaParagraphTest, interleavedFabricParagraphsKeepTheirMeasuredLayouts) {
  ComponentDescriptorParameters parameters{
      {}, std::make_shared<ContextContainer>(), {}};
  ParagraphComponentDescriptor paragraphs(parameters);
  RawTextComponentDescriptor strings(parameters);
  LayoutContext context{};
  LayoutMetrics metrics{};
  metrics.frame.size = {96, 32};
  metrics.layoutDirection = LayoutDirection::LeftToRight;
  LayoutConstraints constraints{
      metrics.frame.size, metrics.frame.size, metrics.layoutDirection};
  std::vector<std::shared_ptr<ParagraphShadowNode>> nodes;
  const auto before = skia::paragraphLayoutCountForTesting();
  for (auto label : {"First", "Second"}) {
    auto tag = static_cast<Tag>(10 + 2 * nodes.size());
    auto rawProps = std::make_shared<RawTextProps>();
    rawProps->text = label;
    auto child = strings.createShadowNode(
        {.props = rawProps}, strings.createFamily({tag + 1, surfaceId, {}}));
    auto props = std::make_shared<ParagraphProps>();
    props->onTextLayout = true;
    auto family = paragraphs.createFamily({tag, surfaceId, {}});
    auto shadowNode = paragraphs.createShadowNode(
        {.props = props, .state = paragraphs.createInitialState(props, family)},
        family);
    paragraphs.appendChild(shadowNode, child);
    auto node = std::static_pointer_cast<ParagraphShadowNode>(shadowNode);
    metrics.frame.origin.y = nodes.size() * metrics.frame.size.height;
    node->setLayoutMetrics(metrics);
    EXPECT_EQ(node->measureContent(context, constraints), metrics.frame.size);
    nodes.push_back(std::move(node));
  }
  ASSERT_EQ(skia::paragraphLayoutCountForTesting(), before + 2);
  ShadowViewMutationList mutations, projected;
  for (const auto& node : nodes) {
    EXPECT_GT(node->baseline(context, metrics.frame.size), 0);
    node->layout(context);
    ASSERT_TRUE(node->getLinesMeasurements());
    ASSERT_EQ(node->getLinesMeasurements()->size(), 1u);
    EXPECT_EQ(
        node->getLinesMeasurements()->front().text,
        node == nodes.front() ? "First" : "Second");
    ShadowView view{*node};
    mutations.push_back(ShadowViewMutation::CreateMutation(view));
    mutations.push_back(ShadowViewMutation::InsertMutation(
        surfaceId, view, mutations.size() / 2));
  }
  MountingTransaction transaction{surfaceId, 1, std::move(mutations), {}};
  ASSERT_TRUE(skia::mount(transaction, projected));
  skia::HitFrameHandle hit;
  auto entries = skia::frame(surfaceId, surfaceId, hit);
  std::array<uint32_t, 96 * 32> first{};
  size_t offset = 1;
  for (const auto& node : nodes) {
    std::array<uint32_t, 96 * 32> pixels{};
    ASSERT_EQ(entries.at(offset + 1), node->getTag());
    Point point{4, node->getLayoutMetrics().frame.origin.y + 8};
    EXPECT_EQ(
        skia::resolveTouchTarget(surfaceId, surfaceId, point, hit).tag,
        node->getTag());
    ASSERT_TRUE(skia::rasterNode(
        surfaceId,
        node->getTag(),
        entries.at(offset + 3),
        pixels.data(),
        96,
        32,
        96 * sizeof(uint32_t),
        1,
        0,
        0));
    EXPECT_TRUE(std::any_of(
        pixels.begin(), pixels.end(), [](auto p) { return p != 0; }));
    if (node == nodes.front())
      first = pixels;
    else
      EXPECT_NE(first, pixels);
    offset += skia::frameEntryWords(entries.at(offset + 2));
  }
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), before + 2);

  auto label =
      std::make_shared<ParagraphProps>(nodes.front()->getConcreteProps());
  label->accessibilityLabel = "Article title";
  auto labeled = std::static_pointer_cast<ParagraphShadowNode>(
      nodes.front()->clone({.props = label}));
  labeled->measureContent(context, constraints);
  labeled->layout(context);
  EXPECT_EQ(labeled->getState(), nodes.front()->getState());
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), before + 2);

  auto changed = std::make_shared<ParagraphProps>(*label);
  changed->textAttributes.fontSize = 24;
  auto larger = std::static_pointer_cast<ParagraphShadowNode>(
      labeled->clone({.props = changed}));
  larger->layout(context);
  EXPECT_NE(
      larger->getStateData().skiaMeasurement,
      labeled->getStateData().skiaMeasurement);
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), before + 3);

  skia::detach(surfaceId);
  skia::attach(surfaceId, [] {}, {});
  ASSERT_TRUE(skia::mount(transaction, projected));
  skia::frame(surfaceId, surfaceId, hit);
  EXPECT_EQ(
      skia::resolveTouchTarget(surfaceId, surfaceId, {4, 8}, hit).tag,
      nodes.front()->getTag());
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), before + 4);
}

TEST_F(SkiaParagraphTest, measurementHandoffChecksPaintAttributes) {
  constexpr int width = 80, height = 32;
  ShadowView view;
  view.tag = 12;
  view.surfaceId = surfaceId;
  view.componentHandle = ParagraphShadowNode::Handle();
  view.layoutMetrics.frame.size = {width, height};
  view.props = std::make_shared<ParagraphProps>();
  LayoutConstraints constraints;
  constraints.maximumSize.width = width;
  ShadowViewMutationList native;
  ShadowView previous;
  int revision = 0;
  for (const auto& tint : {blackColor(), whiteColor()}) {
    auto data = std::make_shared<ParagraphState>();
    AttributedString::Fragment fragment;
    fragment.string = "Skia";
    fragment.textAttributes.foregroundColor = tint;
    data->attributedString.appendFragment(std::move(fragment));
    // A color-only edit can reuse sizes from the previous measurement.
    const auto before = skia::paragraphLayoutCountForTesting();
    ASSERT_TRUE(skia::measure(surfaceId, data->attributedString, {}, constraints));
    const bool first = ++revision == 1;
    EXPECT_EQ(skia::paragraphLayoutCountForTesting(), before + (first ? 1 : 0));
    view.state = std::make_shared<ParagraphShadowNode::ConcreteState>(
        data, ShadowNodeFamily::Weak{});
    ShadowViewMutationList changes;
    if (first) {
      changes.push_back(ShadowViewMutation::CreateMutation(view));
      changes.push_back(ShadowViewMutation::InsertMutation(surfaceId, view, 0));
    } else {
      changes.push_back(ShadowViewMutation::UpdateMutation(previous, view, surfaceId));
    }
    ASSERT_TRUE(skia::mount({surfaceId, revision, std::move(changes), {}}, native));
    auto entries = skia::frame(surfaceId, surfaceId);
    std::array<uint32_t, width * height> pixels{};
    ASSERT_TRUE(skia::rasterNode(
        surfaceId, view.tag, entries.at(4), pixels.data(), width, height,
        width * sizeof(uint32_t), 1, 0, 0));
    EXPECT_EQ(skia::paragraphLayoutCountForTesting(), before + 1);
    EXPECT_TRUE(std::any_of(
        pixels.begin(), pixels.end(), [](auto p) { return p != 0; }));
    const bool colored = std::any_of(pixels.begin(), pixels.end(), [](auto p) {
      return (p & 0x00ffffff) != 0;
    });
    EXPECT_EQ(colored, !first);
    previous = view;
  }
}

TEST_F(
    SkiaParagraphTest,
    filteredScrollReusesTextPixelsAcrossInteractionUpdates) {
  ShadowView scroll;
  scroll.surfaceId = surfaceId;
  scroll.tag = 20;
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  scroll.layoutMetrics.frame.size = {40, 40};
  auto props = std::make_shared<ScrollViewProps>();
  props->filter = {
      {FilterType::DropShadow, DropShadowParams{80, 0, 0, blackColor()}}};
  scroll.props = props;
  scroll.eventEmitter = std::make_shared<ScrollViewEventEmitter>(
      nullptr, EventDispatcher::Weak{});
  auto content = std::make_shared<ScrollViewState>();
  content->contentBoundingRect.size = {80, 80};
  scroll.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      content, ShadowNodeFamily::Weak{});

  auto text = scroll;
  text.tag = 21;
  text.componentHandle = ParagraphShadowNode::Handle();
  text.layoutMetrics.frame = {{10, 10}, {28, 16}};
  auto style = std::make_shared<ParagraphProps>();
  style->backgroundColor = whiteColor();
  text.props = style;
  text.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  auto state = std::make_shared<ParagraphState>();
  AttributedString::Fragment fragment;
  fragment.string = "Link";
  fragment.textAttributes.foregroundColor = whiteColor();
  state->attributedString.appendFragment(std::move(fragment));
  text.state = std::make_shared<ParagraphShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});
  ShadowViewMutationList projected;
  ASSERT_TRUE(skia::mount(
      {surfaceId,
       1,
       {ShadowViewMutation::CreateMutation(scroll),
        ShadowViewMutation::CreateMutation(text),
        ShadowViewMutation::InsertMutation(surfaceId, scroll, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, text, 0)},
       {}},
      projected));
  ASSERT_TRUE(skia::scrollTo(surfaceId, scroll.tag, {0, 8}, false, false));
  std::vector<uint32_t> records;
  skia::setRenderRecordReplayObserverForTesting(
      surfaceId, [&](uint32_t id) { records.push_back(id); });
  auto sample = [&](int revision, int x, int y) {
    uint32_t pixel{};
    EXPECT_TRUE(skia::rasterNode(
        surfaceId, scroll.tag, revision, &pixel, 1, 1, sizeof(pixel), 1, x, y));
    return pixel;
  };
  skia::HitFrameHandle oldHit, newHit;
  auto before = skia::frame(surfaceId, surfaceId, oldHit);
  EXPECT_EQ(sample(before.at(4), 12, 3), 0xffffffffu);
  EXPECT_EQ(
      skia::resolveTouchTarget(surfaceId, surfaceId, {12, 3}, oldHit).tag,
      text.tag);

  auto labeled = text;
  auto label = std::make_shared<ParagraphProps>(*style);
  label->accessibilityLabel = "Updated text";
  label->pointerEvents = PointerEventsMode::None;
  labeled.props = label;
  ASSERT_TRUE(skia::mount(
      {surfaceId,
       2,
       {ShadowViewMutation::UpdateMutation(text, labeled, scroll.tag)},
       {}},
      projected));
  auto after = skia::frame(surfaceId, surfaceId, newHit);
  EXPECT_EQ(after.at(4), before.at(4));
  EXPECT_EQ(
      skia::resolveTouchTarget(surfaceId, surfaceId, {12, 3}, newHit).tag,
      scroll.tag);
  EXPECT_EQ(
      skia::resolveTouchTarget(surfaceId, surfaceId, {12, 3}, oldHit).tag,
      text.tag);
  auto semantics = skia::semantics(surfaceId, surfaceId);
  EXPECT_TRUE(
      std::any_of(semantics.begin(), semantics.end(), [&](const auto& entry) {
        return entry.tag == text.tag && entry.label == "Updated text";
      }));

  auto scrollProps = std::make_shared<ScrollViewProps>(*props);
  scrollProps->accessibilityLabel = "Article";
  ASSERT_TRUE(skia::setVirtualProps(surfaceId, scroll.tag, scrollProps));
  after = skia::frame(surfaceId, surfaceId);
  EXPECT_EQ(after.at(4), before.at(4));
  EXPECT_EQ(sample(after.at(4), 12, 3), 0xffffffffu);
  ASSERT_EQ(records.size(), 2u);
  EXPECT_EQ(records[0], records[1]);

  auto horizontal = std::make_shared<ScrollViewProps>(*scrollProps);
  horizontal->yogaStyle.setFlexDirection(yoga::FlexDirection::Row);
  ASSERT_TRUE(skia::setVirtualProps(surfaceId, scroll.tag, horizontal));
  auto rotated = skia::frame(surfaceId, surfaceId);
  EXPECT_NE(rotated.at(4), after.at(4));
  EXPECT_EQ(sample(rotated.at(4), 12, 3), 0u);
  EXPECT_EQ(sample(rotated.at(4), 4, 12), 0xffffffffu);
}

TEST_F(SkiaParagraphTest, filteredRecordReplaysTextAfterSurfaceRetires) {
  constexpr int width = 96, height = 32;
  constexpr Tag tag = 12;
  std::array<uint32_t, width * height> direct{}, replayed{};
  ShadowView view;
  view.tag = tag;
  view.surfaceId = surfaceId;
  view.componentHandle = ParagraphShadowNode::Handle();
  view.layoutMetrics.frame.size = {width, height};
  view.props = std::make_shared<ParagraphProps>();
  auto state = std::make_shared<ParagraphState>();
  AttributedString::Fragment fragment;
  fragment.string = "Text 文字";
  fragment.textAttributes.fontSize = 16;
  state->attributedString.appendFragment(std::move(fragment));
  view.state = std::make_shared<ParagraphShadowNode::ConcreteState>(
      std::move(state), ShadowNodeFamily::Weak{});
  ShadowViewMutationList native;
  ASSERT_TRUE(skia::mount(
      {surfaceId,
       1,
       {ShadowViewMutation::CreateMutation(view),
        ShadowViewMutation::InsertMutation(surfaceId, view, 0)},
       {}},
      native));
  auto entries = skia::frame(surfaceId, surfaceId);
  ASSERT_TRUE(skia::rasterNode(
      surfaceId,
      tag,
      entries.at(4),
      direct.data(),
      width,
      height,
      width * sizeof(uint32_t),
      1,
      0,
      0));
  ASSERT_TRUE(std::any_of(
      direct.begin(), direct.end(), [](auto pixel) { return pixel != 0; }));

  auto filtered = view;
  auto props = std::make_shared<ParagraphProps>();
  // The shadow is outside the layer clip, leaving only the original glyphs.
  props->filter = {
      {FilterType::DropShadow,
       DropShadowParams{2 * width, 0, 0, blackColor()}}};
  filtered.props = props;
  ASSERT_TRUE(skia::mount(
      {surfaceId,
       2,
       {ShadowViewMutation::UpdateMutation(view, filtered, surfaceId)},
       {}},
      native));
  view.state.reset();
  filtered.state.reset();
  skia::HitFrameHandle hit;
  skia::FrameHandle frame;
  entries = skia::frame(surfaceId, surfaceId, hit, frame);
  hit.reset();
  bool retired = false;
  skia::setRenderRecordReplayObserverForTesting(surfaceId, [&](uint32_t) {
    skia::detach(surfaceId);
    retired = true;
  });
  EXPECT_FALSE(skia::rasterNode(
      surfaceId,
      tag,
      entries.at(4),
      replayed.data(),
      width,
      height,
      width * sizeof(uint32_t),
      1,
      0,
      0,
      frame));
  EXPECT_TRUE(retired);
  EXPECT_EQ(replayed, direct);
}

TEST_F(SkiaParagraphTest, fontScalingChangesVisibleLinesAndAttachmentGeometry) {
  size_t previousCount = 0;
  Float previousTop = -1;
  for (Float scale : {1.f, 2.f}) {
    AttributedString text;
    AttributedString::Fragment body;
    body.string = "中文字号 👩🏽‍💻 text scaling";
    body.textAttributes.fontSize = 16;
    body.textAttributes.fontSizeMultiplier = scale;
    body.textAttributes.allowFontScaling = true;
    text.appendFragment(std::move(body));
    AttributedString::Fragment badge;
    badge.string = AttributedString::Fragment::AttachmentCharacter();
    badge.parentShadowView.layoutMetrics.frame.size = {12, 14};
    text.appendFragment(std::move(badge));

    LayoutConstraints constraints;
    constraints.maximumSize.width = 100;
    LinesMeasurements lines;
    auto measured = skia::measure(surfaceId, text, {}, constraints, &lines);
    ASSERT_TRUE(measured.has_value());
    ASSERT_EQ(measured->attachments.size(), 1);
    const auto& attachment = measured->attachments.front();
    EXPECT_FALSE(attachment.isClipped);
    EXPECT_GT(attachment.frame.origin.y, previousTop);
    EXPECT_GT(lines.size(), previousCount);
    EXPECT_FLOAT_EQ(attachment.frame.size.height, 14);
    EXPECT_LE(
        attachment.frame.origin.y + attachment.frame.size.height,
        measured->size.height);
    previousTop = attachment.frame.origin.y;
    previousCount = lines.size();
  }
}

TEST_F(SkiaParagraphTest, truncationKeepsInlineAttachmentIndicesStable) {
  AttributedString text;
  AttributedString::Fragment attachment;
  attachment.string = AttributedString::Fragment::AttachmentCharacter();
  attachment.parentShadowView.layoutMetrics.frame.size = {12, 14};
  text.appendFragment(AttributedString::Fragment(attachment));
  AttributedString::Fragment label;
  label.string = "👩🏽‍💻\n";
  text.appendFragment(std::move(label));
  text.appendFragment(std::move(attachment));
  ParagraphAttributes attributes;
  attributes.maximumNumberOfLines = 1;
  LayoutConstraints constraints;
  constraints.maximumSize.width = 160;
  LinesMeasurements lines;
  auto measured =
      skia::measure(surfaceId, text, attributes, constraints, &lines);
  ASSERT_TRUE(measured.has_value());
  ASSERT_EQ(lines.size(), 1);
  ASSERT_EQ(measured->attachments.size(), 2);
  EXPECT_FALSE(measured->attachments[0].isClipped);
  EXPECT_FLOAT_EQ(measured->attachments[0].frame.size.width, 12);
  EXPECT_TRUE(measured->attachments[1].isClipped);
  const auto count = skia::paragraphLayoutCountForTesting();
  text.getFragments().front().parentShadowView.layoutMetrics.frame.size.width =
      20;
  measured = skia::measure(surfaceId, text, attributes, constraints);
  ASSERT_TRUE(measured);
  EXPECT_FLOAT_EQ(measured->attachments.at(0).frame.size.width, 20);
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), count + 1);
#ifdef __APPLE__
  CFNotificationCenterPostNotification(
      CFNotificationCenterGetLocalCenter(),
      kCTFontManagerRegisteredFontsChangedNotification,
      nullptr,
      nullptr,
      true);
  skia::baseline(surfaceId, text, attributes, constraints, 1);
  EXPECT_EQ(skia::paragraphLayoutCountForTesting(), count + 2);
#endif
}

} // namespace
} // namespace facebook::react
#endif
