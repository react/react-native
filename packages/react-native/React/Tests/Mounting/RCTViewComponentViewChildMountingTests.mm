/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/renderer/components/view/ViewProps.h>
#import <react/renderer/graphics/Color.h>

using namespace facebook::react;

static std::shared_ptr<ViewProps> makeBorderedProps()
{
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setBorder(facebook::yoga::Edge::Left, facebook::yoga::StyleLength::points(2));
  props->borderColors.left = colorFromRGBA(40, 40, 40, 255);
  return props;
}

@interface RCTTestFabricSubview : UIView
@end

@implementation RCTTestFabricSubview
+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return [RCTViewComponentView componentDescriptorProvider];
}
@end

@interface RCTTestParentWithCustomUnmount : RCTViewComponentView
@end

@implementation RCTTestParentWithCustomUnmount
- (void)unmountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  [childComponentView removeFromSuperview];
}
@end

@interface RCTTestParentWithCustomDidAddSubview : RCTViewComponentView
@end

@implementation RCTTestParentWithCustomDidAddSubview
- (void)didAddSubview:(UIView *)subview
{
  // A subclass can handle this notification without forwarding it to super.
}
@end

@interface RCTViewComponentViewChildMountingTests : XCTestCase
@end

@implementation RCTViewComponentViewChildMountingTests

- (void)testUnmountIgnoresNativeSiblings
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];

  // UIKit's pointer effects insert native siblings before and between Fabric children.
  UIView *leadingEffect = [UIView new];
  UIView *middleEffect = [UIView new];
  [parent insertSubview:leadingEffect atIndex:0];
  [parent insertSubview:middleEffect aboveSubview:first];

  XCTAssertNoThrow([parent unmountChildComponentView:second index:1]);
  XCTAssertNil(second.superview);
  XCTAssertNoThrow([parent unmountChildComponentView:first index:0]);
  XCTAssertNil(first.superview);
  XCTAssertEqualObjects(parent.subviews, (@[ leadingEffect, middleEffect ]));
}

- (void)testMountPreservesFabricOrderWithNativeSiblings
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:last index:1];

  UIView *leadingEffect = [UIView new];
  UIView *middleEffect = [UIView new];
  [parent insertSubview:leadingEffect atIndex:0];
  [parent insertSubview:middleEffect aboveSubview:first];

  RCTViewComponentView *middle = [RCTViewComponentView new];
  RCTViewComponentView *newFirst = [RCTViewComponentView new];
  RCTViewComponentView *newLast = [RCTViewComponentView new];
  [parent mountChildComponentView:middle index:1];
  [parent mountChildComponentView:newFirst index:0];
  [parent mountChildComponentView:newLast index:4];

  NSArray<UIView *> *children = @[ newFirst, first, middle, last, newLast ];
  NSArray<UIView *> *mountedChildren =
      [parent.subviews filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(UIView *view, NSDictionary *) {
                         return [children containsObject:view];
                       }]];
  XCTAssertEqualObjects(mountedChildren, children);
  XCTAssertEqual(leadingEffect.superview, parent);
  XCTAssertEqual(middleEffect.superview, parent);

  // Effect views may also disappear between mounting transactions.
  [leadingEffect removeFromSuperview];
  [middleEffect removeFromSuperview];
  XCTAssertNoThrow([parent unmountChildComponentView:middle index:2]);
  XCTAssertEqualObjects(parent.subviews, (@[ newFirst, first, last, newLast ]));
}

- (void)testRepeatedAppendsBelowTrailingDecorationWithAndWithoutNativeSibling
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  CALayer *decoration = [CALayer layer];
  [parent.layer addSublayer:decoration];

  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];
  XCTAssertEqualObjects(parent.layer.sublayers, (@[ first.layer, second.layer, decoration ]));

  UIView *effect = [UIView new];
  [parent insertSubview:effect atIndex:0];
  RCTViewComponentView *third = [RCTViewComponentView new];
  [parent mountChildComponentView:third index:2];
  XCTAssertEqualObjects(
      parent.layer.sublayers, (@[ effect.layer, first.layer, second.layer, third.layer, decoration ]));
}

- (void)testMountAfterCustomUnmountWithNativeSibling
{
  RCTTestParentWithCustomUnmount *parent = [RCTTestParentWithCustomUnmount new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *removed = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:removed index:1];
  [parent unmountChildComponentView:removed index:1];
  XCTAssertNil(removed.superview);

  UIView *effect = [UIView new];
  [parent insertSubview:effect atIndex:0];
  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:last index:1];
  XCTAssertEqualObjects(parent.subviews, (@[ effect, first, last ]));
}

- (void)testAppendWithBackgroundLayerBelowChildren
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];

  CALayer *background = [CALayer layer];
  [parent.layer insertSublayer:background atIndex:0];

  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:last index:2];
  XCTAssertEqualObjects(parent.subviews, (@[ first, second, last ]));
  XCTAssertNoThrow([parent unmountChildComponentView:last index:2]);
}

- (void)testAppendWithDecorationBetweenChildren
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];
  [parent.layer insertSublayer:[CALayer layer] atIndex:1];

  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:last index:2];
  XCTAssertEqualObjects(parent.subviews, (@[ first, second, last ]));
}

- (void)testAppendAfterRaisingChildrenAboveDecoration
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  RCTViewComponentView *third = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];
  [parent mountChildComponentView:third index:2];

  CALayer *decoration = [CALayer layer];
  [parent.layer addSublayer:decoration];
  [parent addSubview:second];
  [parent addSubview:third];
  XCTAssertEqualObjects(parent.layer.sublayers, (@[ first.layer, decoration, second.layer, third.layer ]));

  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:last index:3];
  XCTAssertEqualObjects(parent.subviews, (@[ first, second, third, last ]));
}

- (void)testMountAfterRecyclingWithRetainedNativeSubview
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  UIView *nativeSubview = [UIView new];
  [parent addSubview:nativeSubview];
  [parent prepareForRecycle];
  XCTAssertEqual(nativeSubview.superview, parent);

  RCTViewComponentView *first = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent sendSubviewToBack:nativeSubview];
  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:second index:1];
  XCTAssertEqualObjects(parent.subviews, (@[ nativeSubview, first, second ]));
}

- (void)testMountWithCustomDidAddSubviewAndNativeSibling
{
  RCTTestParentWithCustomDidAddSubview *parent = [RCTTestParentWithCustomDidAddSubview new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  UIView *nativeSubview = [UIView new];
  [parent insertSubview:nativeSubview atIndex:0];

  RCTViewComponentView *second = [RCTViewComponentView new];
  [parent mountChildComponentView:second index:1];
  XCTAssertEqualObjects(parent.subviews, (@[ nativeSubview, first, second ]));
}

- (void)testMountIgnoresBackingLayerOfViewOutsideContainer
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:last index:1];

  RCTViewComponentView *detached = [RCTViewComponentView new];
  [parent.layer insertSublayer:detached.layer atIndex:0];
  XCTAssertNil(detached.superview);
  RCTViewComponentView *middle = [RCTViewComponentView new];
  [parent mountChildComponentView:middle index:1];
  [detached.layer removeFromSuperlayer];
  XCTAssertEqualObjects(parent.subviews, (@[ first, middle, last ]));
}

- (void)testAppendAfterDisablingRemoveClippedSubviewsWithBorder
{
  RCTViewComponentView *parent = [[RCTViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  first.frame = CGRectMake(0, 0, 20, 20);
  second.frame = CGRectMake(0, 50, 20, 20);
  [parent mountChildComponentView:first index:0];
  [parent mountChildComponentView:second index:1];

  auto clipped = makeBorderedProps();
  clipped->removeClippedSubviews = true;
  [parent updateProps:clipped oldProps:parent.props];
  [parent finalizeUpdates:RNComponentViewUpdateMaskProps];
  [parent updateClippedSubviewsWithClipRect:second.frame relativeToView:parent];
  XCTAssertEqualObjects(parent.subviews, (@[ second ]));
  [parent updateProps:makeBorderedProps() oldProps:clipped];
  [parent finalizeUpdates:RNComponentViewUpdateMaskProps];
  XCTAssertEqualObjects(parent.subviews, (@[ first, second ]));
  XCTAssertGreaterThan(parent.layer.sublayers.count, parent.subviews.count);

  RCTViewComponentView *last = [RCTViewComponentView new];
  [parent mountChildComponentView:last index:2];
  XCTAssertEqualObjects(parent.subviews, (@[ first, second, last ]));
  XCTAssertNoThrow([parent unmountChildComponentView:last index:2]);
}

- (void)testMountAtRequestedIndexWhenFabricPredecessorIsMissing
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  UIView *first = [UIView new];
  UIView *last = [UIView new];
  [parent mountChildComponentView:(id)first index:0];
  [parent mountChildComponentView:(id)last index:1];

  RCTViewComponentView *middle = [RCTViewComponentView new];
  [parent mountChildComponentView:middle index:1];
  XCTAssertEqualObjects(parent.subviews, (@[ first, middle, last ]));
}

- (void)testRepeatedMountAndUnmountWithTrailingNativeSibling
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *first = [RCTViewComponentView new];
  [parent mountChildComponentView:first index:0];
  UIView *effect = [UIView new];
  [parent addSubview:effect];

  RCTViewComponentView *second = [RCTViewComponentView new];
  for (int i = 0; i < 2; i++) {
    [parent mountChildComponentView:second index:1];
    XCTAssertEqualObjects(parent.subviews, (@[ first, second, effect ]));
    [parent unmountChildComponentView:second index:1];
    XCTAssertEqualObjects(parent.subviews, (@[ first, effect ]));
  }
}

- (void)testUnmountAfterTogglingClippingWithNativeSibling
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTViewComponentView *child = [RCTViewComponentView new];
  [parent mountChildComponentView:child index:0];
  UIView *effect = [UIView new];
  [parent insertSubview:effect atIndex:0];

  auto clipped = std::make_shared<ViewProps>();
  clipped->removeClippedSubviews = true;
  [parent updateProps:clipped oldProps:parent.props];
  [parent updateProps:std::make_shared<ViewProps>() oldProps:clipped];

  XCTAssertEqualObjects(parent.subviews, (@[ effect, child ]));
  XCTAssertNoThrow([parent unmountChildComponentView:child index:0]);
  XCTAssertEqualObjects(parent.subviews, (@[ effect ]));
}

- (void)testFabricChildThatSubclassesUIViewDirectly
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  RCTTestFabricSubview *first = [RCTTestFabricSubview new];
  [parent mountChildComponentView:first index:0];
  UIView *effect = [UIView new];
  [parent insertSubview:effect atIndex:0];

  RCTTestFabricSubview *second = [RCTTestFabricSubview new];
  [parent mountChildComponentView:second index:1];
  XCTAssertEqualObjects(parent.subviews, (@[ effect, first, second ]));
  XCTAssertNoThrow([parent unmountChildComponentView:second index:1]);
}

@end
