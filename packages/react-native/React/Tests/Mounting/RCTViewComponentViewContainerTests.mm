/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTAssert.h>
#import <React/RCTTextInputComponentView.h>
#import <React/RCTViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/iostextinput/TextInputProps.h>
#import <react/renderer/components/view/ViewProps.h>
#import <react/renderer/core/LayoutMetrics.h>
#import <react/renderer/graphics/Color.h>
#import <react/renderer/graphics/Filter.h>

using namespace facebook::react;

// A view that clips and has a box shadow draws the shadow outside its bounds,
// so RCTViewComponentView moves its children into a separate clipping
// container view.
static Props::Shared makeProps(bool clips, bool hasBoxShadow)
{
  auto props = std::make_shared<ViewProps>();
  if (clips) {
    props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  }
  if (hasBoxShadow) {
    BoxShadow shadow;
    shadow.offsetY = 2;
    shadow.blurRadius = 6;
    shadow.color = colorFromRGBA(0, 0, 0, 102);
    props->boxShadow = {shadow};
  }
  return props;
}

static void applyProps(RCTViewComponentView *view, const Props::Shared &props)
{
  // Like the mounting layer does for an Insert, pass no old props: the view
  // diffs against its own.
  [view updateProps:props oldProps:nullptr];
  LayoutMetrics layoutMetrics;
  layoutMetrics.frame.size = {100, 40};
  [view updateLayoutMetrics:layoutMetrics oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
}

// Unmounts `child` and returns the message of any RCTAssert it raised, or nil.
static NSString *
unmountAndReturnAssertMessage(RCTViewComponentView *parent, UIView<RCTComponentViewProtocol> *child, NSInteger index)
{
  __block NSString *message = nil;
  RCTPerformBlockWithAssertFunction(
      ^{
        @try {
          [parent unmountChildComponentView:child index:index];
        } @catch (NSException *exception) {
          message = message ?: exception.reason;
        }
      },
      ^(NSString *condition, NSString *fileName, NSNumber *lineNumber, NSString *function, NSString *assertMessage) {
        message = assertMessage;
      });
  return message;
}

@interface RCTViewComponentViewContainerTests : XCTestCase
@end

@implementation RCTViewComponentViewContainerTests

// When a view stops clipping, its children move from the container back into
// the view. The box shadow layer was already re-added by then, and
// `insertSubview:atIndex:` counts sublayers, so children appended after it were
// mounted one index too low from then on.
- (void)testChildrenMovedOutOfContainerStayBelowSelfDrawnLayers
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  applyProps(parent, makeProps(/*clips=*/true, /*hasBoxShadow=*/true));

  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];
  XCTAssertNotEqual(first.superview, parent, @"children of a clipping view with a box shadow go into a container");

  applyProps(parent, makeProps(/*clips=*/false, /*hasBoxShadow=*/true));
  XCTAssertEqual(first.superview, parent);
  XCTAssertEqual(parent.layer.sublayers.firstObject, first.layer, @"children must precede the box shadow layer");

  RCTViewComponentView *third = [RCTViewComponentView new];
  [parent mountChildComponentView:third index:2];
  NSArray *expected = @[ first, second, third ];
  XCTAssertEqualObjects(parent.subviews, expected);

  XCTAssertNil(unmountAndReturnAssertMessage(parent, third, 2));
}

// A recycled view must not keep the container of its previous owner. Fabric
// mounts a view's children before it applies that view's props, so those
// children used to go into the stale container and were later moved above the
// next owner's box shadow layer.
- (void)testRecycledViewDropsContainerBeforeNextOwnerMountsChildren
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  applyProps(view, makeProps(/*clips=*/true, /*hasBoxShadow=*/true));
  RCTViewComponentView *previousChild = [RCTViewComponentView new];
  [view mountChildComponentView:previousChild index:0];
  UIView *previousContainer = previousChild.superview;
  XCTAssertNotEqual(previousContainer, view);
  [view unmountChildComponentView:previousChild index:0];

  [view prepareForRecycle];
  XCTAssertNil(previousContainer.superview, @"the container is removed on recycle");
  XCTAssertEqual(view.subviews.count, 0u);

  // The next owner has a box shadow but doesn't clip.
  RCTViewComponentView *first = [RCTViewComponentView new];
  [view mountChildComponentView:first index:0];
  XCTAssertEqual(first.superview, view);
  applyProps(view, makeProps(/*clips=*/false, /*hasBoxShadow=*/true));
  XCTAssertFalse(view.clipsToBounds);

  RCTViewComponentView *second = [RCTViewComponentView new];
  [view mountChildComponentView:second index:1];
  NSArray *expected = @[ first, second ];
  XCTAssertEqualObjects(view.subviews, expected);

  XCTAssertNil(unmountAndReturnAssertMessage(view, second, 1));
}

// `updateProps` compares against the props kept from the previous owner, so a
// next owner that also clips gets no `overflow` update. The clipping that the
// container held must move back to the view when the container is dropped.
- (void)testRecycledViewKeepsClippingForNextOwnerThatClips
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  applyProps(view, makeProps(/*clips=*/true, /*hasBoxShadow=*/true));
  [view prepareForRecycle];

  RCTViewComponentView *child = [RCTViewComponentView new];
  [view mountChildComponentView:child index:0];
  applyProps(view, makeProps(/*clips=*/true, /*hasBoxShadow=*/false));

  XCTAssertEqual(child.superview, view);
  XCTAssertTrue(view.clipsToBounds);
}

// Subclasses such as image and text views put their own content view into the
// container. It has to come back with the children.
- (void)testRecycledViewMovesContentViewOutOfContainer
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  applyProps(view, makeProps(/*clips=*/true, /*hasBoxShadow=*/true));
  UIView *contentView = [UIView new];
  view.contentView = contentView;
  XCTAssertNotEqual(contentView.superview, view);

  [view prepareForRecycle];

  XCTAssertEqual(contentView.superview, view);
}

// Creating the SwiftUI filter wrapper must initialize its content view with
// `self.bounds` so autoresizing subviews do not receive a spurious resize delta.
- (void)testSwiftUIWrapperPreservesAutoresizingSubviewFrame
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIView *autoresizingChild = [[UIView alloc] initWithFrame:view.bounds];
  autoresizingChild.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  [view addSubview:autoresizingChild];

  auto props = std::make_shared<ViewProps>();
  props->filter = {FilterFunction{.type = FilterType::Blur, .parameters = 2.0f}};
  applyProps(view, props);

  XCTAssertNotEqual(autoresizingChild.superview, view);
  XCTAssertTrue(CGRectEqualToRect(autoresizingChild.frame, CGRectMake(0, 0, 100, 40)));
}

// Removing a SwiftUI filter on a view with self-drawn layers must keep children
// before those layers so subsequent mount/unmount index checks succeed.
- (void)testRemovingSwiftUIWrapperKeepsChildrenBelowSelfDrawnLayers
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  auto filteredProps = std::static_pointer_cast<ViewProps>(
      std::const_pointer_cast<Props>(makeProps(/*clips=*/false, /*hasBoxShadow=*/true)));
  filteredProps->filter = {FilterFunction{.type = FilterType::Blur, .parameters = 2.0f}};
  applyProps(parent, filteredProps);

  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];
  XCTAssertNotEqual(first.superview, parent);

  applyProps(parent, makeProps(/*clips=*/false, /*hasBoxShadow=*/true));
  XCTAssertEqual(first.superview, parent);
  XCTAssertEqual(parent.layer.sublayers.firstObject, first.layer);

  RCTViewComponentView *third = [RCTViewComponentView new];
  [parent mountChildComponentView:third index:2];
  NSArray *expected = @[ first, second, third ];
  XCTAssertEqualObjects(parent.subviews, expected);

  XCTAssertNil(unmountAndReturnAssertMessage(parent, third, 2));
}

// A recycled view must detach its SwiftUI wrapper so the next owner does not
// mount children into the previous owner's wrapper, reuse the wrapper if the
// next owner also uses a filter, and release it when the next owner does not.
- (void)testRecycledViewDetachesReusesAndReleasesSwiftUIWrapper
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIView *contentView = [UIView new];
  view.contentView = contentView;

  auto filteredProps = std::make_shared<ViewProps>();
  filteredProps->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  filteredProps->filter = {FilterFunction{.type = FilterType::Contrast, .parameters = 1.0f}};
  applyProps(view, filteredProps);
  id wrapperBeforeRecycle = [view valueForKey:@"_swiftUIWrapper"];
  XCTAssertNotNil(wrapperBeforeRecycle);
  XCTAssertNotEqual(contentView.superview, view);

  [view prepareForRecycle];
  XCTAssertEqual(contentView.superview, view);
  XCTAssertEqual(view.subviews.count, 1u);
  XCTAssertTrue(view.clipsToBounds);

  // Children mounted before the next owner's props must land directly on `view`.
  RCTViewComponentView *nextChild = [RCTViewComponentView new];
  [view mountChildComponentView:nextChild index:1];
  XCTAssertEqual(nextChild.superview, view);

  // Reusing with a filter reattaches the pooled wrapper without reallocating it.
  applyProps(view, filteredProps);
  XCTAssertEqual([view valueForKey:@"_swiftUIWrapper"], wrapperBeforeRecycle);
  XCTAssertNotEqual(contentView.superview, view);
  XCTAssertNotEqual(nextChild.superview, view);

  // Recycling again and reusing without a filter releases the wrapper.
  [view unmountChildComponentView:nextChild index:1];
  [view prepareForRecycle];
  applyProps(view, makeProps(/*clips=*/false, /*hasBoxShadow=*/false));
  XCTAssertNil([view valueForKey:@"_swiftUIWrapper"]);
  XCTAssertEqual(contentView.superview, view);
}

// Toggling `multiline` on a filtered TextInput must keep the replacement
// backed text input view inside the active SwiftUI filter container.
- (void)testTextInputMultilineToggleStaysInsideSwiftUIWrapper
{
  RCTTextInputComponentView *textInput = [RCTTextInputComponentView new];
  auto singleLineProps = std::make_shared<TextInputProps>();
  singleLineProps->multiline = false;
  singleLineProps->filter = {FilterFunction{.type = FilterType::Blur, .parameters = 3.0f}};
  applyProps(textInput, singleLineProps);

  UIView *originalBackedInput = [textInput valueForKey:@"_backedTextInputView"];
  UIView *filterContainer = originalBackedInput.superview;
  XCTAssertNotNil(filterContainer);
  XCTAssertNotEqual(filterContainer, textInput);

  auto multiLineProps = std::make_shared<TextInputProps>();
  multiLineProps->multiline = true;
  multiLineProps->filter = {FilterFunction{.type = FilterType::Blur, .parameters = 3.0f}};
  applyProps(textInput, multiLineProps);

  UIView *updatedBackedInput = [textInput valueForKey:@"_backedTextInputView"];
  XCTAssertNotEqual(updatedBackedInput, originalBackedInput);
  XCTAssertEqual(updatedBackedInput.superview, filterContainer);
}

// Detaching and reattaching a pooled SwiftUI wrapper must detach `layer.mask`
// from the source layer before assigning it to the destination layer.
- (void)testRecycledViewDetachesLayerMaskFromPooledSwiftUIWrapper
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto maskedFilteredProps = std::make_shared<ViewProps>();
  maskedFilteredProps->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  maskedFilteredProps->borderRadii.topLeft = ValueUnit{12, UnitType::Point};
  // Different radii, so the clip needs a mask rather than `maskedCorners`.
  maskedFilteredProps->borderRadii.topRight = ValueUnit{6, UnitType::Point};
  maskedFilteredProps->filter = {FilterFunction{.type = FilterType::Blur, .parameters = 2.0f}};
  applyProps(view, maskedFilteredProps);

  id wrapper = [view valueForKey:@"_swiftUIWrapper"];
  UIView *swiftUIContentView = [wrapper valueForKey:@"contentView"];
  CALayer *maskLayer = swiftUIContentView.layer.mask;
  XCTAssertNotNil(maskLayer);
  XCTAssertNil(view.layer.mask);

  [view prepareForRecycle];
  XCTAssertNil(swiftUIContentView.layer.mask);
  XCTAssertEqual(view.layer.mask, maskLayer);
  XCTAssertFalse(swiftUIContentView.clipsToBounds);
  XCTAssertTrue(view.clipsToBounds);

  // Reattach for a filtered next owner; mask moves cleanly back without sharing.
  applyProps(view, maskedFilteredProps);
  XCTAssertNil(view.layer.mask);
  XCTAssertNotNil(swiftUIContentView.layer.mask);
}

// Recycling a view with both a SwiftUI filter wrapper and an overflow-ink
// clipping container must unwind both layers cleanly.
- (void)testRecycledViewWithSwiftUIWrapperAndClippingContainerUnwindsCleanly
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto combinedProps = std::static_pointer_cast<ViewProps>(
      std::const_pointer_cast<Props>(makeProps(/*clips=*/true, /*hasBoxShadow=*/true)));
  combinedProps->filter = {FilterFunction{.type = FilterType::Contrast, .parameters = 1.0f}};
  applyProps(view, combinedProps);

  RCTViewComponentView *child = [RCTViewComponentView new];
  [view mountChildComponentView:child index:0];
  XCTAssertNotEqual(child.superview, view);
  [view unmountChildComponentView:child index:0];

  [view prepareForRecycle];
  XCTAssertEqual(view.subviews.count, 0u);
  XCTAssertTrue(view.clipsToBounds);

  RCTViewComponentView *nextChild = [RCTViewComponentView new];
  [view mountChildComponentView:nextChild index:0];
  XCTAssertEqual(nextChild.superview, view);

  applyProps(view, makeProps(/*clips=*/false, /*hasBoxShadow=*/true));
  XCTAssertNil([view valueForKey:@"_swiftUIWrapper"]);
  XCTAssertEqual(nextChild.superview, view);
  XCTAssertEqual(view.layer.sublayers.firstObject, nextChild.layer);
  XCTAssertNil(unmountAndReturnAssertMessage(view, nextChild, 0));
}

@end
