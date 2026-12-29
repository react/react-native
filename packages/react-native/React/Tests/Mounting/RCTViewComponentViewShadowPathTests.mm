/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/view/ViewProps.h>
#import <react/renderer/components/view/ViewShadowNode.h>
#import <react/renderer/graphics/Color.h>

using namespace facebook::react;

namespace {

LayoutMetrics layoutMetricsWithSize(Float width, Float height)
{
  LayoutMetrics layoutMetrics;
  layoutMetrics.frame.size = {width, height};
  return layoutMetrics;
}

// A view without a background that only carries a shadow.
std::shared_ptr<ViewProps> makeShadowProps()
{
  auto props = std::make_shared<ViewProps>();
  props->shadowColor = blackColor();
  props->shadowOpacity = 0.2;
  props->shadowRadius = 8;
  props->borderRadii.all = ValueUnit{12, UnitType::Point};
  return props;
}

// The child that holds the background, the corners and `overflow: 'hidden'`.
std::shared_ptr<ViewProps> makeCardProps()
{
  auto props = std::make_shared<ViewProps>();
  props->backgroundColor = whiteColor();
  props->borderRadii.all = ValueUnit{12, UnitType::Point};
  props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  return props;
}

RCTViewComponentView *makeView(const Props::Shared &props, const LayoutMetrics &layoutMetrics)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layoutMetrics oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  return view;
}

} // namespace

// The props of a view subclass, which must not be plain `ViewProps`.
class SubclassProps final : public ViewProps {
 public:
  SubclassProps() = default;
  explicit SubclassProps(const ViewProps &viewProps) : ViewProps(viewProps) {}
};

// A subclass can draw its own content, so it keeps the pixel shadow.
@interface RCTShadowPathTestsViewSubclass : RCTViewComponentView
@end

@implementation RCTShadowPathTestsViewSubclass

- (instancetype)init
{
  if (self = [super init]) {
    _props = std::make_shared<const SubclassProps>();
  }
  return self;
}

@end

@interface RCTViewComponentViewShadowPathTests : XCTestCase
@end

@implementation RCTViewComponentViewShadowPathTests

- (void)testShadowTakesTheShapeOfACoveringClippedChild
{
  RCTViewComponentView *wrapper = makeView(makeShadowProps(), layoutMetricsWithSize(100, 60));
  XCTAssertTrue(wrapper.layer.shadowPath == nil);

  RCTViewComponentView *card = makeView(makeCardProps(), layoutMetricsWithSize(100, 60));
  [wrapper mountChildComponentView:card index:0];

  CGPathRef shadowPath = wrapper.layer.shadowPath;
  XCTAssertTrue(shadowPath != nil);
  CGRect bounds = CGPathGetPathBoundingBox(shadowPath);
  XCTAssertEqualWithAccuracy(CGRectGetMinX(bounds), 0, 0.01);
  XCTAssertEqualWithAccuracy(CGRectGetMinY(bounds), 0, 0.01);
  XCTAssertEqualWithAccuracy(CGRectGetWidth(bounds), 100, 0.01);
  XCTAssertEqualWithAccuracy(CGRectGetHeight(bounds), 60, 0.01);
  // Rounded with the child's radius: the corner point lies outside the path.
  XCTAssertFalse(CGPathContainsPoint(shadowPath, nil, CGPointMake(1, 1), NO));
  XCTAssertTrue(CGPathContainsPoint(shadowPath, nil, CGPointMake(50, 30), NO));

  [wrapper unmountChildComponentView:card index:0];
  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowStaysPixelBasedWhenTheChildDoesNotClip
{
  auto cardProps = makeCardProps();
  cardProps->yogaStyle.setOverflow(facebook::yoga::Overflow::Visible);
  RCTViewComponentView *wrapper = makeView(makeShadowProps(), layoutMetricsWithSize(100, 60));
  [wrapper mountChildComponentView:makeView(cardProps, layoutMetricsWithSize(100, 60)) index:0];

  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowStaysPixelBasedWhenTheChildDoesNotCoverTheView
{
  RCTViewComponentView *wrapper = makeView(makeShadowProps(), layoutMetricsWithSize(100, 60));
  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(80, 60)) index:0];

  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowStaysPixelBasedWithASecondChild
{
  RCTViewComponentView *wrapper = makeView(makeShadowProps(), layoutMetricsWithSize(100, 60));
  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(100, 60)) index:0];
  XCTAssertTrue(wrapper.layer.shadowPath != nil);

  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(10, 10)) index:1];
  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowFollowsChangesOfTheChild
{
  RCTViewComponentView *wrapper = makeView(makeShadowProps(), layoutMetricsWithSize(100, 60));
  auto cardProps = makeCardProps();
  RCTViewComponentView *card = makeView(cardProps, layoutMetricsWithSize(100, 60));
  [wrapper mountChildComponentView:card index:0];
  XCTAssertTrue(wrapper.layer.shadowPath != nil);

  // A translucent child lets the shadow show the pixels, as before.
  auto fadedProps = std::make_shared<ViewProps>(*cardProps);
  fadedProps->opacity = 0.5;
  [card updateProps:fadedProps oldProps:cardProps];
  [card finalizeUpdates:RNComponentViewUpdateMaskProps];
  XCTAssertTrue(wrapper.layer.shadowPath == nil);

  [card updateProps:cardProps oldProps:fadedProps];
  [card finalizeUpdates:RNComponentViewUpdateMaskProps];
  XCTAssertTrue(wrapper.layer.shadowPath != nil);
}

- (void)testShadowStaysPixelBasedWhenTheViewHasATranslucentBackground
{
  auto shadowProps = makeShadowProps();
  shadowProps->backgroundColor = colorFromComponents({.red = 0, .green = 0, .blue = 0, .alpha = 0.5});
  RCTViewComponentView *wrapper = makeView(shadowProps, layoutMetricsWithSize(100, 60));
  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(100, 60)) index:0];

  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowStaysPixelBasedWithAnOutlineAppliedAfterTheChildIsMounted
{
  // Fabric inserts children before it applies the parent's props.
  RCTViewComponentView *wrapper = [RCTViewComponentView new];
  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(100, 60)) index:0];

  auto shadowProps = makeShadowProps();
  shadowProps->outlineWidth = 2;
  shadowProps->outlineColor = blackColor();
  [wrapper updateProps:shadowProps oldProps:ViewShadowNode::defaultSharedProps()];
  [wrapper updateLayoutMetrics:layoutMetricsWithSize(100, 60) oldLayoutMetrics:EmptyLayoutMetrics];
  [wrapper finalizeUpdates:RNComponentViewUpdateMaskAll];

  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowTakesTheShapeOfTheChildWhenItIsMountedBeforeTheProps
{
  RCTViewComponentView *wrapper = [RCTViewComponentView new];
  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(100, 60)) index:0];
  [wrapper updateProps:makeShadowProps() oldProps:ViewShadowNode::defaultSharedProps()];
  [wrapper updateLayoutMetrics:layoutMetricsWithSize(100, 60) oldLayoutMetrics:EmptyLayoutMetrics];
  [wrapper finalizeUpdates:RNComponentViewUpdateMaskAll];

  XCTAssertTrue(wrapper.layer.shadowPath != nil);
}

- (void)testShadowStaysPixelBasedOnASubclass
{
  RCTViewComponentView *wrapper = [RCTShadowPathTestsViewSubclass new];
  auto shadowProps = std::make_shared<const SubclassProps>(*makeShadowProps());
  [wrapper updateProps:shadowProps oldProps:std::make_shared<const SubclassProps>()];
  [wrapper updateLayoutMetrics:layoutMetricsWithSize(100, 60) oldLayoutMetrics:EmptyLayoutMetrics];
  [wrapper finalizeUpdates:RNComponentViewUpdateMaskAll];
  [wrapper mountChildComponentView:makeView(makeCardProps(), layoutMetricsWithSize(100, 60)) index:0];

  XCTAssertTrue(wrapper.layer.shadowPath == nil);
}

- (void)testShadowFollowsAnAppearanceChangeOfTheChild
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  window.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
  RCTViewComponentView *wrapper = makeView(makeShadowProps(), layoutMetricsWithSize(100, 60));
  [window addSubview:wrapper];

  // Opaque in light, translucent in dark.
  auto cardProps = makeCardProps();
  cardProps->backgroundColor = SharedColor(Color(
      DynamicColor{.lightColor = static_cast<int32_t>(0xFFFFFFFF), .darkColor = static_cast<int32_t>(0x80000000)}));
  RCTViewComponentView *card = [RCTViewComponentView new];
  [wrapper mountChildComponentView:card index:0];
  [card.traitCollection performAsCurrentTraitCollection:^{
    [card updateProps:cardProps oldProps:ViewShadowNode::defaultSharedProps()];
    [card updateLayoutMetrics:layoutMetricsWithSize(100, 60) oldLayoutMetrics:EmptyLayoutMetrics];
    [card finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];
  XCTAssertTrue(wrapper.layer.shadowPath != nil);

  window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  [window layoutIfNeeded];
  XCTAssertEqual(card.traitCollection.userInterfaceStyle, UIUserInterfaceStyleDark);
  // UIKit doesn't deliver the trait change to a view in an offscreen test window, so call it directly.
  [card traitCollectionDidChange:[UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight]];
  XCTAssertTrue(wrapper.layer.shadowPath == nil);
  window.windowScene = nil;
}

@end
