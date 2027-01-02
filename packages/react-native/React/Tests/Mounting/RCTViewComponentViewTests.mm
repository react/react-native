/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTScrollViewComponentView.h>
#import <React/RCTViewComponentView.h>
#import <XCTest/XCTest.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#import <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#import <react/renderer/components/view/ViewProps.h>
#import <react/renderer/components/view/ViewShadowNode.h>
#import <react/renderer/graphics/Color.h>

using namespace facebook::react;

static Props::Shared makeViewProps(bool removeClippedSubviews)
{
  auto props = std::make_shared<ViewProps>();
  props->removeClippedSubviews = removeClippedSubviews;
  return props;
}

// The ScrollView's clipping pass, which runs after each mounting transaction and while scrolling.
@interface RCTScrollViewComponentView (Testing)
- (void)_remountChildren;
@end

// Counts the clipping passes that reach it.
@interface RCTClippingPassSpyView : UIView
@property (nonatomic, assign) NSUInteger passCount;
@end

@implementation RCTClippingPassSpyView
- (void)updateClippedSubviewsWithClipRect:(CGRect)clipRect relativeToView:(UIView *)clipView
{
  self.passCount++;
}
@end

// An offscreen row of `list`, attached by hand: the clipping pass detaches it when it reaches `list`.
static BOOL clippingPassReaches(RCTScrollViewComponentView *scrollView, UIView *list, UIView *probe)
{
  [list addSubview:probe];
  [scrollView _remountChildren];
  return probe.superview == nil;
}

// A row 1500 points down, below a 400 point tall ScrollView.
static UIView *makeOffscreenRow()
{
  UIView *row = [UIView new];
  row.frame = CGRectMake(0, 1500, 100, 100);
  return row;
}

// The props of a View subclass, which must not be plain `ViewProps`.
class RCTWindowlessSubclassProps final : public ViewProps {
 public:
  RCTWindowlessSubclassProps() = default;
  explicit RCTWindowlessSubclassProps(const ViewProps &viewProps) : ViewProps(viewProps) {}
};

// A ScrollView, 400 points tall, with `content` as its content view.
static RCTScrollViewComponentView *makeScrollView(UIView *content)
{
  RCTScrollViewComponentView *scrollView =
      [[RCTScrollViewComponentView alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  [scrollView mountChildComponentView:(id)content index:0];
  return scrollView;
}

// A View subclass that overrides `didMoveToWindow` without calling super, as some libraries' views do.
@interface RCTNoSuperDidMoveToWindowView : RCTViewComponentView
@end

@implementation RCTNoSuperDidMoveToWindowView

- (instancetype)init
{
  if (self = [super init]) {
    _props = std::make_shared<const RCTWindowlessSubclassProps>();
  }
  return self;
}

- (void)didMoveToWindow
{
}

@end

@interface RCTViewComponentViewTests : XCTestCase
@end

@implementation RCTViewComponentViewTests

#pragma mark - removeClippedSubviews toggle

- (void)testToggleRemoveClippedSubviewsOffRemountsClippedChildren
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  UIView *child1 = [UIView new];
  child1.frame = CGRectMake(0, 0, 50, 50);
  UIView *child2 = [UIView new];
  child2.frame = CGRectMake(0, 200, 50, 50);
  UIView *child3 = [UIView new];
  child3.frame = CGRectMake(0, 400, 50, 50);

  // Mount children normally
  [parent mountChildComponentView:(id)child1 index:0];
  [parent mountChildComponentView:(id)child2 index:1];
  [parent mountChildComponentView:(id)child3 index:2];

  XCTAssertEqual(parent.subviews.count, 3u);

  // Toggle removeClippedSubviews ON via props
  auto propsOn = makeViewProps(true);
  [parent updateProps:propsOn oldProps:ViewShadowNode::defaultSharedProps()];

  // Simulate clipping: remove child2 and child3 from superview (as updateClippedSubviewsWithClipRect would)
  [child2 removeFromSuperview];
  [child3 removeFromSuperview];
  XCTAssertEqual(parent.subviews.count, 1u);
  XCTAssertNil(child2.superview);
  XCTAssertNil(child3.superview);

  // Toggle removeClippedSubviews OFF via props
  auto propsOff = makeViewProps(false);
  [parent updateProps:propsOff oldProps:propsOn];

  // All children should be re-mounted
  XCTAssertEqual(parent.subviews.count, 3u);
  XCTAssertEqual(child1.superview, parent);
  XCTAssertEqual(child2.superview, parent);
  XCTAssertEqual(child3.superview, parent);
}

- (void)testToggleRemoveClippedSubviewsOffPreservesOrder
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  UIView *child1 = [UIView new];
  child1.frame = CGRectMake(0, 0, 50, 50);
  UIView *child2 = [UIView new];
  child2.frame = CGRectMake(0, 100, 50, 50);
  UIView *child3 = [UIView new];
  child3.frame = CGRectMake(0, 200, 50, 50);

  [parent mountChildComponentView:(id)child1 index:0];
  [parent mountChildComponentView:(id)child2 index:1];
  [parent mountChildComponentView:(id)child3 index:2];

  // Toggle ON and clip child1 (first child)
  auto propsOn = makeViewProps(true);
  [parent updateProps:propsOn oldProps:ViewShadowNode::defaultSharedProps()];
  [child1 removeFromSuperview];
  XCTAssertEqual(parent.subviews.count, 2u);

  // Toggle OFF — all children re-mounted in correct order
  auto propsOff = makeViewProps(false);
  [parent updateProps:propsOff oldProps:propsOn];

  XCTAssertEqual(parent.subviews.count, 3u);
  XCTAssertEqual(parent.subviews[0], child1);
  XCTAssertEqual(parent.subviews[1], child2);
  XCTAssertEqual(parent.subviews[2], child3);
}

- (void)testToggleRemoveClippedSubviewsOffClearsReactSubviews
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  UIView *child1 = [UIView new];
  child1.frame = CGRectMake(0, 0, 50, 50);

  [parent mountChildComponentView:(id)child1 index:0];

  // Toggle ON
  auto propsOn = makeViewProps(true);
  [parent updateProps:propsOn oldProps:ViewShadowNode::defaultSharedProps()];

  // Toggle OFF
  auto propsOff = makeViewProps(false);
  [parent updateProps:propsOff oldProps:propsOn];

  // _reactSubviews should be cleared
  NSMutableArray *reactSubviews = [parent valueForKey:@"_reactSubviews"];
  XCTAssertEqual(reactSubviews.count, 0u);
}

- (void)testUnmountAfterToggleOffCleansUpReactSubviews
{
  RCTViewComponentView *parent = [RCTViewComponentView new];
  UIView *child1 = [UIView new];
  child1.frame = CGRectMake(0, 0, 50, 50);
  UIView *child2 = [UIView new];
  child2.frame = CGRectMake(0, 100, 50, 50);

  // Toggle ON first, then mount children
  auto propsOn = makeViewProps(true);
  [parent updateProps:propsOn oldProps:ViewShadowNode::defaultSharedProps()];
  [parent mountChildComponentView:(id)child1 index:0];
  [parent mountChildComponentView:(id)child2 index:1];

  // Toggle OFF — re-mounts children
  auto propsOff = makeViewProps(false);
  [parent updateProps:propsOff oldProps:propsOn];

  XCTAssertEqual(parent.subviews.count, 2u);

  // Unmount child2 — should succeed without assert failures
  [parent unmountChildComponentView:(id)child2 index:1];
  XCTAssertEqual(parent.subviews.count, 1u);
  XCTAssertNil(child2.superview);
}

- (void)testReactSubviewsAllocatedOnFirstClippedMountAndReleasedOnRecycle
{
  auto parent = [RCTViewComponentView new];
  auto child = [RCTViewComponentView new];
  [parent mountChildComponentView:child index:0];
  XCTAssertNil([parent valueForKey:@"_reactSubviews"]);
  [parent unmountChildComponentView:child index:0];

  [parent updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  XCTAssertNil([parent valueForKey:@"_reactSubviews"]);
  [parent mountChildComponentView:child index:0];
  XCTAssertEqualObjects([parent valueForKey:@"_reactSubviews"], @[ child ]);
  [parent unmountChildComponentView:child index:0];

  [parent prepareForRecycle];
  XCTAssertNil([parent valueForKey:@"_reactSubviews"]);
}

- (void)testRemoveClippedSubviewsIsKeptOnRecycledView
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  [view updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  [view prepareForRecycle];

  // Reused for another view with removeClippedSubviews. Like the mounting layer
  // does for an Insert, pass no old props: the view diffs against its own.
  [view updateProps:makeViewProps(true) oldProps:nullptr];

  UIView *child = [UIView new];
  child.frame = CGRectMake(0, 400, 50, 50);
  [view mountChildComponentView:(id)child index:0];

  // Clipping is on, so the child is tracked and left for the clipping pass to attach.
  XCTAssertNil(child.superview);
  NSMutableArray *reactSubviews = [view valueForKey:@"_reactSubviews"];
  XCTAssertEqual(reactSubviews.count, 1u);
}

#pragma mark - ScrollView clipping pass

- (void)testScrollViewSkipsClippingPassWithoutClippingViews
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  RCTClippingPassSpyView *spy = [RCTClippingPassSpyView new];
  RCTScrollViewComponentView *scrollView = makeScrollView(spy);
  [window addSubview:scrollView];

  [scrollView _remountChildren];
  XCTAssertEqual(spy.passCount, 0u);
}

- (void)testScrollViewOutsideWindowSkipsClippingPass
{
  // For example a ScrollView in an unselected tab or in a screen lower in a stack: it stays mounted,
  // and every mounting transaction on its surface used to walk its content.
  RCTViewComponentView *content = [RCTViewComponentView new];
  content.frame = CGRectMake(0, 0, 100, 2000);
  RCTClippingPassSpyView *spy = [RCTClippingPassSpyView new];
  [content mountChildComponentView:(id)spy index:0];
  RCTViewComponentView *list = [RCTViewComponentView new];
  list.frame = CGRectMake(0, 0, 100, 2000);
  [list updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  UIView *probe = makeOffscreenRow();
  [list mountChildComponentView:(id)probe index:0];
  [content mountChildComponentView:list index:1];
  RCTScrollViewComponentView *scrollView = makeScrollView(content);

  XCTAssertFalse(clippingPassReaches(scrollView, list, probe));
  XCTAssertEqual(spy.passCount, 0u);

  // Leaving the window stops the pass too.
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  [window addSubview:scrollView];
  XCTAssertTrue(clippingPassReaches(scrollView, list, probe));
  [scrollView removeFromSuperview];
  XCTAssertFalse(clippingPassReaches(scrollView, list, probe));
  // The pass goes straight to the clipping view, not through the rest of the content.
  XCTAssertEqual(spy.passCount, 0u);
}

- (void)testClippingViewMountedOutsideWindowIsClippedWhenShown
{
  // Rows mounted into a clipping view while its ScrollView is outside a window stay unattached until a
  // pass runs. Showing the ScrollView runs one in its next layout pass.
  RCTViewComponentView *content = [RCTViewComponentView new];
  content.frame = CGRectMake(0, 0, 100, 2000);
  RCTViewComponentView *list = [RCTViewComponentView new];
  list.frame = CGRectMake(0, 0, 100, 2000);
  [list updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  [content mountChildComponentView:list index:0];
  RCTScrollViewComponentView *scrollView = makeScrollView(content);

  UIView *visibleRow = [UIView new];
  visibleRow.frame = CGRectMake(0, 0, 100, 100);
  UIView *offscreenRow = [UIView new];
  offscreenRow.frame = CGRectMake(0, 1500, 100, 100);
  [list mountChildComponentView:(id)visibleRow index:0];
  [list mountChildComponentView:(id)offscreenRow index:1];
  [scrollView _remountChildren];
  XCTAssertNil(visibleRow.superview);

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  [window addSubview:scrollView];
  [scrollView layoutIfNeeded];
  XCTAssertEqual(visibleRow.superview, list);
  XCTAssertNil(offscreenRow.superview);
}

- (void)testClippingViewInWindowGetsClippingPass
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  RCTViewComponentView *content = [RCTViewComponentView new];
  content.frame = CGRectMake(0, 0, 100, 2000);
  RCTClippingPassSpyView *spy = [RCTClippingPassSpyView new];
  [content mountChildComponentView:(id)spy index:0];

  // Mount the rows before turning clipping on, so that both start attached.
  RCTViewComponentView *list = [RCTViewComponentView new];
  list.frame = CGRectMake(0, 0, 100, 2000);
  UIView *visibleRow = [UIView new];
  visibleRow.frame = CGRectMake(0, 0, 100, 100);
  RCTClippingPassSpyView *visibleRowContent = [RCTClippingPassSpyView new];
  [visibleRow addSubview:visibleRowContent];
  UIView *offscreenRow = makeOffscreenRow();
  [list mountChildComponentView:(id)visibleRow index:0];
  [list mountChildComponentView:(id)offscreenRow index:1];
  [list updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  [content mountChildComponentView:list index:1];
  XCTAssertEqual(offscreenRow.superview, list);

  RCTScrollViewComponentView *scrollView = makeScrollView(content);
  [window addSubview:scrollView];

  [scrollView _remountChildren];
  XCTAssertEqual(visibleRow.superview, list);
  XCTAssertNil(offscreenRow.superview);
  // Only the clipping view gets the pass: not the rest of the content, nor what is inside its rows.
  XCTAssertEqual(spy.passCount, 0u);
  XCTAssertEqual(visibleRowContent.passCount, 0u);
}

- (void)testClippingPassFollowsClippingViewProps
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  RCTViewComponentView *content = [RCTViewComponentView new];
  content.frame = CGRectMake(0, 0, 100, 2000);
  RCTViewComponentView *list = [RCTViewComponentView new];
  list.frame = CGRectMake(0, 0, 100, 2000);
  [list updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  UIView *probe = makeOffscreenRow();
  [list mountChildComponentView:(id)probe index:0];
  [content mountChildComponentView:list index:0];
  RCTScrollViewComponentView *scrollView = makeScrollView(content);
  [window addSubview:scrollView];

  XCTAssertTrue(clippingPassReaches(scrollView, list, probe));

  [list updateProps:makeViewProps(false) oldProps:nullptr];
  XCTAssertFalse(clippingPassReaches(scrollView, list, probe));
  XCTAssertEqual([[scrollView valueForKey:@"_clippingViews"] count], 0u);

  [list updateProps:makeViewProps(true) oldProps:nullptr];
  XCTAssertTrue(clippingPassReaches(scrollView, list, probe));

  // A clipping view outside the window doesn't need the pass.
  [content unmountChildComponentView:list index:0];
  XCTAssertFalse(clippingPassReaches(scrollView, list, probe));
  XCTAssertEqual([[scrollView valueForKey:@"_clippingViews"] count], 0u);

  [content mountChildComponentView:list index:0];
  XCTAssertTrue(clippingPassReaches(scrollView, list, probe));

  // A recycled view starts without `removeClippedSubviews`.
  [content unmountChildComponentView:list index:0];
  [list prepareForRecycle];
  [list mountChildComponentView:(id)probe index:0];
  [content mountChildComponentView:list index:0];
  XCTAssertFalse(clippingPassReaches(scrollView, list, probe));
  XCTAssertEqual([[scrollView valueForKey:@"_clippingViews"] count], 0u);

  // Turned on outside the window, the view registers once it is attached.
  [content unmountChildComponentView:list index:0];
  [list updateProps:makeViewProps(true) oldProps:nullptr];
  [content mountChildComponentView:list index:0];
  XCTAssertTrue(clippingPassReaches(scrollView, list, probe));
}

- (void)testClippingViewOnlyRegistersWithNearestScrollView
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  RCTViewComponentView *innerContent = [RCTViewComponentView new];
  innerContent.frame = CGRectMake(0, 0, 100, 2000);
  RCTViewComponentView *list = [RCTViewComponentView new];
  list.frame = CGRectMake(0, 0, 100, 2000);
  [list updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];
  UIView *probe = makeOffscreenRow();
  [list mountChildComponentView:(id)probe index:0];
  [innerContent mountChildComponentView:list index:0];
  RCTScrollViewComponentView *innerScrollView = makeScrollView(innerContent);

  RCTViewComponentView *content = [RCTViewComponentView new];
  RCTClippingPassSpyView *spy = [RCTClippingPassSpyView new];
  [content mountChildComponentView:(id)spy index:0];
  [content mountChildComponentView:innerScrollView index:1];
  RCTScrollViewComponentView *outerScrollView = makeScrollView(content);
  [window addSubview:outerScrollView];

  // The outer ScrollView has no clipping view of its own: `list` belongs to the inner one.
  XCTAssertFalse(clippingPassReaches(outerScrollView, list, probe));
  XCTAssertEqual(spy.passCount, 0u);
  XCTAssertTrue(clippingPassReaches(innerScrollView, list, probe));
}

- (void)testScrollViewWithRemoveClippedSubviewsDoesNotRegisterWithOuterScrollView
{
  // For example a horizontal list inside a vertical one: ScrollView forwards the prop to the
  // native ScrollView too, but the inner ScrollView clips its own content.
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  RCTScrollViewComponentView *innerScrollView = makeScrollView([RCTViewComponentView new]);
  auto innerProps = std::make_shared<ScrollViewProps>();
  innerProps->removeClippedSubviews = true;
  [innerScrollView updateProps:innerProps oldProps:ScrollViewShadowNode::defaultSharedProps()];

  RCTViewComponentView *content = [RCTViewComponentView new];
  RCTClippingPassSpyView *spy = [RCTClippingPassSpyView new];
  [content mountChildComponentView:(id)spy index:0];
  [content mountChildComponentView:innerScrollView index:1];
  RCTScrollViewComponentView *outerScrollView = makeScrollView(content);
  [window addSubview:outerScrollView];

  [outerScrollView _remountChildren];
  XCTAssertEqual(spy.passCount, 0u);
}

#pragma mark - hitTest against non-invertible transforms (#50797)

- (void)testHitTestReturnsNilForZeroScaleYView
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = CGRectMake(0, 0, 100, 100);
  view.layer.transform = CATransform3DMakeScale(1, 0, 1);

  XCTAssertNil([view hitTest:CGPointMake(50, 50) withEvent:nil]);
}

- (void)testHitTestReturnsNilForZeroScaleXView
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = CGRectMake(0, 0, 100, 100);
  view.layer.transform = CATransform3DMakeScale(0, 1, 1);

  XCTAssertNil([view hitTest:CGPointMake(50, 50) withEvent:nil]);
}

- (void)testHitTestReturnsSelfForIdentityTransform
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = CGRectMake(0, 0, 100, 100);

  XCTAssertEqual([view hitTest:CGPointMake(50, 50) withEvent:nil], view);
}

- (void)testHitTestAfterScaleTransitionedToZeroReturnsNil
{
  // #50797 variant: a view scaled to 0.9 first and then to 0.0 should stop receiving hits.
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = CGRectMake(0, 0, 100, 100);

  view.layer.transform = CATransform3DMakeScale(1, 0.9, 1);
  XCTAssertEqual([view hitTest:CGPointMake(50, 50) withEvent:nil], view);

  view.layer.transform = CATransform3DMakeScale(1, 0, 1);
  XCTAssertNil([view hitTest:CGPointMake(50, 50) withEvent:nil]);
}

#pragma mark - non-finite transforms

static RCTViewComponentView *makeViewWithTransform(const Transform &transform)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->transform = transform;
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  return view;
}

- (void)testFiniteTransformIsApplied
{
  RCTViewComponentView *view = makeViewWithTransform(Transform::Translate(5, 10, 0));

  XCTAssertEqual(view.layer.transform.m41, 5.0);
  XCTAssertEqual(view.layer.transform.m42, 10.0);
}

- (void)testTransformWithNaNIsNotApplied
{
  RCTViewComponentView *view = makeViewWithTransform(Transform::Translate(NAN, 10, 0));

  XCTAssertTrue(CATransform3DIsIdentity(view.layer.transform));
}

- (void)testTransformWithInfinityIsNotApplied
{
  RCTViewComponentView *view = makeViewWithTransform(Transform::Scale(INFINITY, 1, 1));

  XCTAssertTrue(CATransform3DIsIdentity(view.layer.transform));
}

#pragma mark - Full Keyboard Access focusability

static RCTViewComponentView *makeViewWithRole(bool accessible, const std::string &accessibilityRole)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->accessible = accessible;
  props->accessibilityRole = accessibilityRole;
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  return view;
}

- (void)testInteractiveRolesWithoutUIKitTraitsAreKeyboardFocusable
{
  // These roles intentionally map to no interactive UIKit trait, because
  // VoiceOver conveys them through accessibilityValue. They must still be
  // reachable under Full Keyboard Access.
  for (const std::string &role : {"checkbox", "radio", "combobox", "dropdownlist", "menuitem", "spinbutton", "tab"}) {
    RCTViewComponentView *view = makeViewWithRole(true, role);
    XCTAssertTrue(view.canBecomeFocused, @"role '%s' should be keyboard focusable", role.c_str());
  }
}

- (void)testTraitBackedInteractiveRolesRemainKeyboardFocusable
{
  for (const std::string &role :
       {"button", "togglebutton", "link", "search", "keyboardkey", "adjustable", "imagebutton", "switch"}) {
    RCTViewComponentView *view = makeViewWithRole(true, role);
    XCTAssertTrue(view.canBecomeFocused, @"role '%s' should be keyboard focusable", role.c_str());
  }
}

- (void)testNonInteractiveRolesAreNotKeyboardFocusable
{
  for (const std::string &role : {"none", "text", "header", "image", "progressbar", "timer"}) {
    RCTViewComponentView *view = makeViewWithRole(true, role);
    XCTAssertFalse(view.canBecomeFocused, @"role '%s' should not be keyboard focusable", role.c_str());
  }
}

- (void)testNonAccessibleViewIsNotKeyboardFocusable
{
  // An interactive role on a view opted out of accessibility must stay
  // unreachable, otherwise the focus ring lands on an invisible element.
  RCTViewComponentView *view = makeViewWithRole(false, "button");
  XCTAssertFalse(view.canBecomeFocused);
}

- (void)testViewWithoutRoleIsNotKeyboardFocusable
{
  RCTViewComponentView *view = makeViewWithRole(true, "");
  XCTAssertFalse(view.canBecomeFocused);
}

#pragma mark - accessibilityValue for expanded state

static RCTViewComponentView *makeViewWithExpandedState(std::optional<bool> expanded)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->accessible = true;
  props->accessibilityRole = "button";
  AccessibilityState accessibilityState;
  accessibilityState.expanded = expanded;
  props->accessibilityState = accessibilityState;
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  return view;
}

- (void)testAccessibilityValueAnnouncesExpanded
{
  RCTViewComponentView *view = makeViewWithExpandedState(true);
  XCTAssertEqualObjects(view.accessibilityValue, @"expanded");
}

- (void)testAccessibilityValueAnnouncesCollapsed
{
  RCTViewComponentView *view = makeViewWithExpandedState(false);
  XCTAssertEqualObjects(view.accessibilityValue, @"collapsed");
}

- (void)testAccessibilityValueIsNilWithoutExpandedState
{
  RCTViewComponentView *view = makeViewWithExpandedState(std::nullopt);
  XCTAssertNil(view.accessibilityValue);
}

#pragma mark - accessibilityValue for a range

static RCTViewComponentView *makeViewWithValueRange(int min, int max, int now)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->accessible = true;
  AccessibilityValue accessibilityValue;
  accessibilityValue.min = min;
  accessibilityValue.max = max;
  accessibilityValue.now = now;
  props->accessibilityValue = accessibilityValue;
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  return view;
}

static NSString *percentString(double fraction)
{
  return [NSNumberFormatter localizedStringFromNumber:@(fraction) numberStyle:NSNumberFormatterPercentStyle];
}

- (void)testAccessibilityValueIsThePositionInTheRange
{
  XCTAssertEqualObjects(makeViewWithValueRange(0, 10, 5).accessibilityValue, percentString(0.5));
  XCTAssertEqualObjects(makeViewWithValueRange(10, 20, 15).accessibilityValue, percentString(0.5));
  XCTAssertEqualObjects(makeViewWithValueRange(10, 20, 10).accessibilityValue, percentString(0));
  XCTAssertEqualObjects(makeViewWithValueRange(-10, 10, 10).accessibilityValue, percentString(1));
}

- (void)testAccessibilityValueIsNilForAnEmptyRange
{
  XCTAssertNil(makeViewWithValueRange(5, 5, 5).accessibilityValue);
  XCTAssertNil(makeViewWithValueRange(20, 10, 15).accessibilityValue);
}

- (void)testAccessibilityValueIsNilOutsideTheRange
{
  XCTAssertNil(makeViewWithValueRange(0, 10, 15).accessibilityValue);
  XCTAssertNil(makeViewWithValueRange(10, 20, 5).accessibilityValue);
}

#pragma mark - outline style on square corners (#57841)

static RCTViewComponentView *makeViewWithOutlineStyle(OutlineStyle outlineStyle)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = CGRectMake(0, 0, 100, 100);

  auto props = std::make_shared<ViewProps>();
  props->outlineWidth = 8;
  props->outlineColor = colorFromRGBA(255, 165, 0, 255);
  props->outlineStyle = outlineStyle;

  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  return view;
}

- (void)testSquareSolidOutlineUsesCoreAnimationBorder
{
  // Solid outlines keep the cheaper Core Animation path.
  RCTViewComponentView *view = makeViewWithOutlineStyle(OutlineStyle::Solid);
  CALayer *outlineLayer = [view valueForKey:@"_outlineLayer"];

  XCTAssertNotNil(outlineLayer);
  XCTAssertEqualWithAccuracy(outlineLayer.borderWidth, 8.0, 0.001);
  XCTAssertNil(outlineLayer.contents);
  XCTAssertEqual(outlineLayer.cornerRadius, 0);
}

- (void)testSquareDottedAndDashedOutlinesAreStrokedByTheOutlineLayer
{
  // A view without border radii used to take the Core Animation border path, which can
  // only render solid contours, so `outlineStyle` was silently dropped.
  for (OutlineStyle outlineStyle : {OutlineStyle::Dotted, OutlineStyle::Dashed}) {
    RCTViewComponentView *view = makeViewWithOutlineStyle(outlineStyle);
    CAShapeLayer *outlineLayer = [view valueForKey:@"_outlineLayer"];

    XCTAssertNotNil(outlineLayer);
    XCTAssertEqualWithAccuracy(outlineLayer.borderWidth, 0.0, 0.001);
    XCTAssertNil(outlineLayer.contents);
    XCTAssertTrue(outlineLayer.path != nil);
    XCTAssertEqualWithAccuracy(outlineLayer.lineWidth, 8.0, 0.001);
    // The dash lengths of the border image: 3 widths for dashes, 1 width for dots.
    const CGFloat dashLength = outlineStyle == OutlineStyle::Dashed ? 24 : 8;
    XCTAssertEqualObjects(outlineLayer.lineDashPattern, (@[ @(dashLength), @(dashLength) ]));
    XCTAssertTrue(outlineLayer.fillColor == nil);
    CGFloat red, green, blue, alpha;
    [[UIColor colorWithCGColor:outlineLayer.strokeColor] getRed:&red green:&green blue:&blue alpha:&alpha];
    XCTAssertEqualWithAccuracy(red, 1, 0.001);
    XCTAssertEqualWithAccuracy(green, 165 / 255.0, 0.001);
    XCTAssertEqualWithAccuracy(blue, 0, 0.001);
    XCTAssertEqualWithAccuracy(alpha, 1, 0.001);
    // Stroked along the middle of the outline, so it reaches the outline layer's edge.
    XCTAssertTrue(
        CGRectEqualToRect(CGPathGetPathBoundingBox(outlineLayer.path), CGRectInset(outlineLayer.bounds, 4, 4)));
  }
}

static RCTViewComponentView *makeViewWithRoundedOutline(
    OutlineStyle outlineStyle,
    Float outlineWidth,
    Float outlineOffset,
    bool unevenCorners = false)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->outlineWidth = outlineWidth;
  props->outlineOffset = outlineOffset;
  props->outlineStyle = outlineStyle;
  props->outlineColor = blackColor();
  props->borderRadii.all = ValueUnit{8, UnitType::Point};
  if (unevenCorners) {
    props->borderRadii.topLeft = ValueUnit{16, UnitType::Point};
  }
  LayoutMetrics layout;
  layout.frame.size = {100, 60};
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  return view;
}

- (void)testRoundedSolidOutlineUsesCoreAnimationBorder
{
  RCTViewComponentView *view = makeViewWithRoundedOutline(OutlineStyle::Solid, 2, 3);
  CALayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
  XCTAssertNil(outlineLayer.contents);
  XCTAssertEqual(outlineLayer.borderWidth, 2);
  // The outline's outer radius: border radius + outline width + outline offset.
  XCTAssertEqual(outlineLayer.cornerRadius, 8 + 2 + 3);
  XCTAssertEqualObjects(outlineLayer.cornerCurve, kCACornerCurveCircular);
  XCTAssertTrue(CGSizeEqualToSize(outlineLayer.frame.size, CGSizeMake(100 + 2 * 5, 60 + 2 * 5)));
}

- (void)testRoundedOutlineWithANegativeOffsetBeyondTheRadiusHasSquareCorners
{
  RCTViewComponentView *view = makeViewWithRoundedOutline(OutlineStyle::Solid, 2, -20);
  CALayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
  XCTAssertNil(outlineLayer.contents);
  XCTAssertEqual(outlineLayer.cornerRadius, 0);
}

- (void)testRoundedOutlinesCoreAnimationCannotDrawUseAnImage
{
  for (RCTViewComponentView *view in @[
         makeViewWithRoundedOutline(OutlineStyle::Solid, 2, 3, /* unevenCorners */ true),
         // Off the pixel grid (on any screen scale): the image snaps its edges to pixels.
         makeViewWithRoundedOutline(OutlineStyle::Solid, 1.1, 3),
       ]) {
    CAShapeLayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
    XCTAssertNotNil(outlineLayer.contents);
    XCTAssertEqual(outlineLayer.borderWidth, 0);
    XCTAssertTrue(outlineLayer.path == nil);
  }
}

- (void)testDashedOutlineNarrowerThanItsWidthKeepsTheImagePath
{
  // The outline layer of a 100x60 view with a 30pt negative offset is 100x60 - 2 * 28 = 44x4, less
  // than the outline width in height, so no path can be inset by half the width.
  RCTViewComponentView *view = makeViewWithRoundedOutline(OutlineStyle::Dashed, 6, -34);
  CAShapeLayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
  XCTAssertTrue(outlineLayer.path == nil);
}

- (void)testRoundedDashedOutlinesAreStrokedByTheOutlineLayer
{
  for (RCTViewComponentView *view in @[
         makeViewWithRoundedOutline(OutlineStyle::Dashed, 2, 3),
         makeViewWithRoundedOutline(OutlineStyle::Dashed, 2, 3, /* unevenCorners */ true),
         makeViewWithRoundedOutline(OutlineStyle::Dotted, 1.1, 3),
       ]) {
    CAShapeLayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
    XCTAssertNil(outlineLayer.contents);
    XCTAssertEqual(outlineLayer.borderWidth, 0);
    XCTAssertTrue(outlineLayer.path != nil);
  }
}

#pragma mark - dynamic layer colors

static SharedColor redInLightGreenInDark()
{
  return SharedColor(Color(
      DynamicColor{
          .lightColor = static_cast<int32_t>(0xFFFF0000),
          .darkColor = static_cast<int32_t>(0xFF00FF00),
      }));
}

- (void)testDynamicLayerColorsUseViewTraitsDuringMounting
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = window.bounds;
  [window addSubview:view];
  XCTAssertEqual(view.traitCollection.userInterfaceStyle, UIUserInterfaceStyleDark);

  auto dynamicColor = redInLightGreenInDark();
  auto props = std::make_shared<ViewProps>();
  // Clipping selects the Core Animation border path.
  props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(4));
  props->borderColors.all = dynamicColor;
  props->outlineWidth = 4;
  props->outlineColor = dynamicColor;
  props->boxShadow = {BoxShadow{.offsetY = 2, .color = dynamicColor}};

  UITraitCollection *lightTraits = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight];
  [lightTraits performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
    [view finalizeUpdates:RNComponentViewUpdateMaskProps];
    XCTAssertEqual(UITraitCollection.currentTraitCollection.userInterfaceStyle, UIUserInterfaceStyleLight);
  }];

  CALayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
  NSArray<CALayer *> *shadowLayers = [view valueForKey:@"_boxShadowLayers"];
  UIColor *green = [UIColor colorWithRed:0 green:1 blue:0 alpha:1];
  XCTAssertTrue(CGColorEqualToColor(view.layer.borderColor, green.CGColor));
  XCTAssertTrue(CGColorEqualToColor(outlineLayer.borderColor, green.CGColor));
  XCTAssertTrue(CGColorEqualToColor(shadowLayers.firstObject.shadowColor, green.CGColor));

  window.windowScene = nil;
}

static CAGradientLayer *findGradientLayer(CALayer *layer)
{
  if ([layer isKindOfClass:CAGradientLayer.class]) {
    return (CAGradientLayer *)layer;
  }
  for (CALayer *sublayer in layer.sublayers) {
    CAGradientLayer *gradient = findGradientLayer(sublayer);
    if (gradient != nil) {
      return gradient;
    }
  }
  return nil;
}

- (void)testDynamicGradientUsesViewTraitsAfterResize
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];
  XCTAssertEqual(view.traitCollection.userInterfaceStyle, UIUserInterfaceStyleDark);

  auto props = std::make_shared<ViewProps>();
  props->backgroundImage = {LinearGradient{
      .direction = 90.0f,
      .colorStops = {ColorStop{.color = redInLightGreenInDark()}, ColorStop{.color = blackColor()}}}};
  LayoutMetrics layout;
  layout.frame.size = {100, 100};
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:nullptr];
    [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];

  UIColor *green = [UIColor colorWithRed:0 green:1 blue:0 alpha:1];
  CAGradientLayer *gradient = findGradientLayer(view.layer);
  XCTAssertEqual(gradient.bounds.size.width, 100);
  XCTAssertEqualObjects(gradient.colors.firstObject, (__bridge id)green.CGColor);

  // A layout-only update can run outside UIKit's callbacks, with light traits current.
  UITraitCollection *lightTraits = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight];
  [lightTraits performAsCurrentTraitCollection:^{
    LayoutMetrics resized = layout;
    resized.frame.size.width = 150;
    [view updateLayoutMetrics:resized oldLayoutMetrics:layout];
    [view finalizeUpdates:RNComponentViewUpdateMaskLayoutMetrics];
  }];

  gradient = findGradientLayer(view.layer);
  XCTAssertEqual(gradient.bounds.size.width, 150);
  XCTAssertEqualObjects(gradient.colors.firstObject, (__bridge id)green.CGColor);

  window.windowScene = nil;
}

#pragma mark - border rendering paths

class NativeUniformBorderFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableIOSViewNativeUniformBorder() override
  {
    return true;
  }
};

class ScopedNativeUniformBorderFeatureFlags {
 public:
  explicit ScopedNativeUniformBorderFeatureFlags(bool enabled)
  {
    ReactNativeFeatureFlags::dangerouslyReset();
    if (enabled) {
      ReactNativeFeatureFlags::override(std::make_unique<NativeUniformBorderFeatureFlags>());
    }
  }

  ~ScopedNativeUniformBorderFeatureFlags()
  {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

enum class BorderCase {
  Simple,
  Dashed,
  Clipped,
  PerSideColors,
  UnevenCorners,
  DashedUnevenCorners,
  DashedPerSideColors,
  DashedPerSideWidths
};

static std::shared_ptr<ViewProps> makeBorderProps(BorderCase borderCase)
{
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(2));
  props->borderColors.all = colorFromRGBA(255, 0, 0, 255);
  props->borderRadii.all = ValueUnit{8, UnitType::Point};
  switch (borderCase) {
    case BorderCase::Simple:
      break;
    case BorderCase::Dashed:
      props->borderStyles.all = BorderStyle::Dashed;
      break;
    case BorderCase::Clipped:
      props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
      break;
    case BorderCase::PerSideColors:
      props->borderColors.left = colorFromRGBA(0, 0, 255, 255);
      break;
    case BorderCase::UnevenCorners:
      props->borderRadii.topLeft = ValueUnit{20, UnitType::Point};
      break;
    case BorderCase::DashedUnevenCorners:
      props->borderStyles.all = BorderStyle::Dashed;
      props->borderRadii.topLeft = ValueUnit{20, UnitType::Point};
      break;
    case BorderCase::DashedPerSideColors:
      props->borderStyles.all = BorderStyle::Dashed;
      props->borderColors.left = colorFromRGBA(0, 0, 255, 255);
      break;
    case BorderCase::DashedPerSideWidths:
      props->borderStyles.all = BorderStyle::Dashed;
      props->yogaStyle.setBorder(facebook::yoga::Edge::Top, facebook::yoga::StyleLength::points(4));
      break;
  }
  return props;
}

static RCTViewComponentView *makeBorderView()
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  LayoutMetrics layout;
  layout.frame.size = {100, 100};
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  return view;
}

// Applies `props` to `view` (after `oldProps`) and returns how its border is drawn.
- (NSString *)applyBorderProps:(const std::shared_ptr<ViewProps> &)props
                        toView:(RCTViewComponentView *)view
                      oldProps:(const Props::Shared &)oldProps
{
  [view updateProps:props oldProps:oldProps];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  CAShapeLayer *borderLayer = [view valueForKey:@"_borderLayer"];
  if (borderLayer == nil) {
    return view.layer.borderWidth > 0 ? @"view layer" : @"none";
  }
  XCTAssertEqualWithAccuracy(view.layer.borderWidth, 0.0, 0.001);
  XCTAssertNil((__bridge id)view.layer.borderColor);
  if (borderLayer.path != nil) {
    // Nothing is left from the image or the border layer path.
    XCTAssertNil(borderLayer.contents);
    XCTAssertEqualWithAccuracy(borderLayer.borderWidth, 0.0, 0.001);
    XCTAssertNil((__bridge id)borderLayer.borderColor);
    XCTAssertEqualWithAccuracy(borderLayer.cornerRadius, 0.0, 0.001);
    return @"shape";
  }
  if (borderLayer.contents != nil) {
    // Nothing is left from the border layer path.
    XCTAssertEqualWithAccuracy(borderLayer.borderWidth, 0.0, 0.001);
    XCTAssertNil((__bridge id)borderLayer.borderColor);
    XCTAssertEqualWithAccuracy(borderLayer.cornerRadius, 0.0, 0.001);
    return @"image";
  }
  return borderLayer.borderWidth > 0 ? @"border layer" : @"none";
}

- (void)testSimpleBorderIsDrawnByBorderLayerWhenFlagIsOn
{
  ScopedNativeUniformBorderFeatureFlags flags(true);
  RCTViewComponentView *view = makeBorderView();
  NSString *path = [self applyBorderProps:makeBorderProps(BorderCase::Simple)
                                   toView:view
                                 oldProps:ViewShadowNode::defaultSharedProps()];
  XCTAssertEqualObjects(path, @"border layer");

  CALayer *borderLayer = [view valueForKey:@"_borderLayer"];
  XCTAssertNotNil(borderLayer);
  XCTAssertNil(borderLayer.contents);
  XCTAssertEqualWithAccuracy(borderLayer.borderWidth, 2.0, 0.001);
  XCTAssertEqualWithAccuracy(borderLayer.cornerRadius, 8.0, 0.001);
  UIColor *red = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
  XCTAssertTrue(CGColorEqualToColor(borderLayer.borderColor, red.CGColor));
  // Behind the children, like the border image.
  XCTAssertLessThan(borderLayer.zPosition, 0);
  XCTAssertEqual(borderLayer.animationKeys.count, 0u);
}

- (void)testSimpleBorderIsDrawnAsImageWhenFlagIsOff
{
  ScopedNativeUniformBorderFeatureFlags flags(false);
  RCTViewComponentView *view = makeBorderView();
  NSString *path = [self applyBorderProps:makeBorderProps(BorderCase::Simple)
                                   toView:view
                                 oldProps:ViewShadowNode::defaultSharedProps()];
  XCTAssertEqualObjects(path, @"image");
}

- (void)testSwitchingBorderPathsLeavesNothingFromThePreviousPath
{
  ScopedNativeUniformBorderFeatureFlags flags(true);
  RCTViewComponentView *view = makeBorderView();

  const std::vector<std::pair<BorderCase, NSString *>> steps = {
      {BorderCase::Simple, @"border layer"},
      {BorderCase::Dashed, @"shape"},
      {BorderCase::Simple, @"border layer"},
      {BorderCase::Clipped, @"view layer"},
      {BorderCase::Simple, @"border layer"},
      {BorderCase::PerSideColors, @"image"},
      {BorderCase::Dashed, @"shape"},
      {BorderCase::UnevenCorners, @"image"},
      {BorderCase::DashedUnevenCorners, @"shape"},
      // Border widths reach the view with its layout; the radius change here invalidates the layer.
      {BorderCase::DashedPerSideWidths, @"image"},
      // Dashed borders of several colors aren't drawn at all.
      {BorderCase::DashedPerSideColors, @"none"},
      {BorderCase::Dashed, @"shape"},
      {BorderCase::Clipped, @"view layer"},
      {BorderCase::UnevenCorners, @"image"},
      {BorderCase::Simple, @"border layer"},
  };

  Props::Shared oldProps = ViewShadowNode::defaultSharedProps();
  NSMutableArray<NSString *> *paths = [NSMutableArray new];
  NSMutableArray<NSString *> *expectedPaths = [NSMutableArray new];
  for (const auto &[borderCase, expectedPath] : steps) {
    auto props = makeBorderProps(borderCase);
    [paths addObject:[self applyBorderProps:props toView:view oldProps:oldProps]];
    [expectedPaths addObject:expectedPath];
    oldProps = props;
  }
  XCTAssertEqualObjects(paths, expectedPaths);
}

- (void)testDashedBorderIsStrokedAlongTheMiddleOfTheBorder
{
  ScopedNativeUniformBorderFeatureFlags flags(true);
  RCTViewComponentView *view = makeBorderView();
  XCTAssertEqualObjects(
      [self applyBorderProps:makeBorderProps(BorderCase::Dashed)
                      toView:view
                    oldProps:ViewShadowNode::defaultSharedProps()],
      @"shape");

  CAShapeLayer *borderLayer = [view valueForKey:@"_borderLayer"];
  XCTAssertEqualWithAccuracy(borderLayer.lineWidth, 2.0, 0.001);
  XCTAssertEqualObjects(borderLayer.lineDashPattern, (@[ @6, @6 ]));
  XCTAssertTrue(borderLayer.fillColor == nil);
  UIColor *red = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
  XCTAssertTrue(CGColorEqualToColor(borderLayer.strokeColor, red.CGColor));
  XCTAssertTrue(CGRectEqualToRect(CGPathGetPathBoundingBox(borderLayer.path), CGRectInset(borderLayer.bounds, 1, 1)));
  // Behind the children, like the border image.
  XCTAssertLessThan(borderLayer.zPosition, 0);
  XCTAssertEqual(borderLayer.animationKeys.count, 0u);
}

static RCTViewComponentView *makeDynamicBorderViewInWindow(UIWindow *window)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];

  auto props = std::make_shared<ViewProps>();
  // A rounded border on a view that doesn't clip is drawn as a border image. The odd width keeps
  // this test's images apart from other entries in the process-wide image cache.
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(3.25));
  props->borderColors.all = redInLightGreenInDark();
  props->borderRadii.all = ValueUnit{7, UnitType::Point};
  LayoutMetrics layout;
  layout.frame.size = {100, 100};
  layout.borderWidth = {3.25, 3.25, 3.25, 3.25};
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
    [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];
  return view;
}

- (void)testViewsWithTheSameDynamicBorderShareTheBorderImage
{
  // A simple uniform border is drawn natively, without an image, when this flag is on.
  ScopedNativeUniformBorderFeatureFlags flags(false);
  UIWindow *darkWindow = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  darkWindow.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  UIWindow *lightWindow = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  lightWindow.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;

  CALayer *firstDark = [makeDynamicBorderViewInWindow(darkWindow) valueForKey:@"_borderLayer"];
  CALayer *secondDark = [makeDynamicBorderViewInWindow(darkWindow) valueForKey:@"_borderLayer"];
  CALayer *light = [makeDynamicBorderViewInWindow(lightWindow) valueForKey:@"_borderLayer"];

  XCTAssertNotNil(firstDark.contents);
  XCTAssertEqual(firstDark.contents, secondDark.contents);
  XCTAssertNotNil(light.contents);
  XCTAssertNotEqual(firstDark.contents, light.contents);

  darkWindow.windowScene = nil;
  lightWindow.windowScene = nil;
}

#pragma mark - background color layer

// A rounded border on a View that doesn't clip is drawn as an image, with the background in a sublayer.
static RCTViewComponentView *makeRoundedBorderView(SharedColor backgroundColor, bool unevenCorners = false)
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(2));
  props->borderColors.all = blackColor();
  props->borderRadii.all = ValueUnit{8, UnitType::Point};
  if (unevenCorners) {
    props->borderRadii.topLeft = ValueUnit{20, UnitType::Point};
  }
  props->backgroundColor = backgroundColor;
  LayoutMetrics layout;
  layout.frame.size = {100, 60};
  layout.borderWidth = {2, 2, 2, 2};
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  return view;
}

- (void)testBorderedViewWithoutBackgroundHasNoBackgroundColorLayer
{
  for (RCTViewComponentView *view in @[
         makeRoundedBorderView({}),
         makeRoundedBorderView(clearColor()),
         makeRoundedBorderView({}, /* unevenCorners */ true),
       ]) {
    XCTAssertNil([view valueForKey:@"_backgroundColorLayer"]);
    XCTAssertNil((__bridge id)view.layer.backgroundColor);
  }
}

- (void)testBackgroundColorLayerFollowsTheBackgroundColor
{
  RCTViewComponentView *view = makeRoundedBorderView(whiteColor(), /* unevenCorners */ true);
  CAShapeLayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNotNil(backgroundColorLayer);
  // Uneven corners are filled as a path, not masked.
  XCTAssertNil(backgroundColorLayer.mask);
  XCTAssertNotNil((__bridge id)backgroundColorLayer.path);
  XCTAssertNotNil((__bridge id)backgroundColorLayer.fillColor);
  XCTAssertNil((__bridge id)backgroundColorLayer.backgroundColor);

  auto oldProps = view.props;
  auto props = std::make_shared<ViewProps>(static_cast<const ViewProps &>(*oldProps));
  props->backgroundColor = clearColor();
  [view updateProps:props oldProps:oldProps];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];
  XCTAssertNil([view valueForKey:@"_backgroundColorLayer"]);
  XCTAssertNil(backgroundColorLayer.superlayer);

  auto opaqueProps = std::make_shared<ViewProps>(*props);
  opaqueProps->backgroundColor = whiteColor();
  [view updateProps:opaqueProps oldProps:props];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];
  backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNotNil(backgroundColorLayer);
  XCTAssertEqual(backgroundColorLayer.superlayer, view.layer);
}

- (void)testBackgroundColorLayerSwitchesBetweenFillAndBackgroundColor
{
  RCTViewComponentView *view = makeRoundedBorderView(whiteColor(), /* unevenCorners */ true);
  CAShapeLayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNotNil((__bridge id)backgroundColorLayer.path);

  auto oldProps = view.props;
  auto props = std::make_shared<ViewProps>(static_cast<const ViewProps &>(*oldProps));
  props->borderRadii.topLeft = ValueUnit{8, UnitType::Point};
  [view updateProps:props oldProps:oldProps];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  XCTAssertEqual([view valueForKey:@"_backgroundColorLayer"], backgroundColorLayer);
  XCTAssertNil((__bridge id)backgroundColorLayer.path);
  XCTAssertNil((__bridge id)backgroundColorLayer.fillColor);
  XCTAssertNotNil((__bridge id)backgroundColorLayer.backgroundColor);
  XCTAssertEqual(backgroundColorLayer.cornerRadius, 8);
}

- (void)testUnevenCornersSwitchFromBackgroundColorToFill
{
  RCTViewComponentView *view = makeRoundedBorderView(whiteColor());
  CALayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  // Views that Core Animation can round keep a plain layer.
  XCTAssertFalse([backgroundColorLayer isKindOfClass:[CAShapeLayer class]]);
  XCTAssertNotNil((__bridge id)backgroundColorLayer.backgroundColor);

  auto oldProps = view.props;
  auto props = std::make_shared<ViewProps>(static_cast<const ViewProps &>(*oldProps));
  props->borderRadii.topLeft = ValueUnit{20, UnitType::Point};
  [view updateProps:props oldProps:oldProps];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  CAShapeLayer *shapeLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertTrue([shapeLayer isKindOfClass:[CAShapeLayer class]]);
  // The shape layer takes the plain layer's place.
  XCTAssertNil(backgroundColorLayer.superlayer);
  XCTAssertEqual(shapeLayer.superlayer, view.layer);
  XCTAssertEqual(shapeLayer.zPosition, backgroundColorLayer.zPosition);
  XCTAssertNil(shapeLayer.mask);
  XCTAssertNil((__bridge id)shapeLayer.backgroundColor);
  XCTAssertNotNil((__bridge id)shapeLayer.fillColor);
  XCTAssertEqual(shapeLayer.cornerRadius, 0);
}

- (void)testFilledBackgroundFollowsTheViewSize
{
  RCTViewComponentView *view = makeRoundedBorderView(whiteColor(), /* unevenCorners */ true);
  CAShapeLayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertTrue(CGRectEqualToRect(CGPathGetBoundingBox(backgroundColorLayer.path), CGRectMake(0, 0, 100, 60)));

  LayoutMetrics layout;
  layout.frame.size = {80, 40};
  layout.borderWidth = {2, 2, 2, 2};
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskLayoutMetrics];
  XCTAssertTrue(CGRectEqualToRect(CGPathGetBoundingBox(backgroundColorLayer.path), CGRectMake(0, 0, 80, 40)));

  // A filled path isn't clipped to the layer, so a view with no size must not keep it.
  LayoutMetrics emptyLayout;
  emptyLayout.borderWidth = {2, 2, 2, 2};
  [view updateLayoutMetrics:emptyLayout oldLayoutMetrics:layout];
  [view finalizeUpdates:RNComponentViewUpdateMaskLayoutMetrics];
  XCTAssertNil((__bridge id)backgroundColorLayer.path);
}

- (void)testDynamicBackgroundTransparentInOneAppearanceGetsALayerInTheOther
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  window.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(2));
  props->borderColors.all = blackColor();
  props->borderRadii.all = ValueUnit{8, UnitType::Point};
  props->backgroundColor = SharedColor(Color(
      DynamicColor{.lightColor = static_cast<int32_t>(0x00000000), .darkColor = static_cast<int32_t>(0xFF00FF00)}));
  LayoutMetrics layout;
  layout.frame.size = {100, 60};
  layout.borderWidth = {2, 2, 2, 2};
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
    [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];
  XCTAssertNil([view valueForKey:@"_backgroundColorLayer"]);

  window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  [window layoutIfNeeded];
  XCTAssertEqual(view.traitCollection.userInterfaceStyle, UIUserInterfaceStyleDark);
  // UIKit doesn't deliver the trait change to a view in an offscreen test window, so call it directly.
  [view traitCollectionDidChange:[UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight]];
  CALayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNotNil(backgroundColorLayer);
  UIColor *green = [UIColor colorWithRed:0 green:1 blue:0 alpha:1];
  XCTAssertTrue(CGColorEqualToColor(backgroundColorLayer.backgroundColor, green.CGColor));
  window.windowScene = nil;
}

#pragma mark - keeping layers whose inputs didn't change

static std::shared_ptr<ViewProps> makeDecoratedViewProps(SharedColor borderColor)
{
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(2));
  props->borderColors.all = borderColor;
  props->borderRadii.all = ValueUnit{8, UnitType::Point};
  props->outlineWidth = 2;
  props->outlineColor = blackColor();
  props->boxShadow = {BoxShadow{.offsetY = 2, .blurRadius = 4, .color = redInLightGreenInDark()}};
  props->backgroundImage = {LinearGradient{
      .direction = 180.0f, .colorStops = {ColorStop{.color = whiteColor()}, ColorStop{.color = blackColor()}}}};
  return props;
}

static LayoutMetrics makeDecoratedLayout(Float width)
{
  LayoutMetrics layout;
  layout.frame.size = {width, 60};
  layout.borderWidth = {2, 2, 2, 2};
  return layout;
}

static NSArray *decorationLayersOf(RCTViewComponentView *view)
{
  NSMutableArray *layers = [NSMutableArray new];
  [layers addObject:[view valueForKey:@"_outlineLayer"]];
  [layers addObjectsFromArray:[view valueForKey:@"_boxShadowLayers"]];
  [layers addObjectsFromArray:[view valueForKey:@"_backgroundImageLayers"]];
  return layers;
}

static void assertSameLayers(NSArray *before, NSArray *after, BOOL same)
{
  XCTAssertEqual(before.count, 3u);
  XCTAssertEqual(after.count, 3u);
  for (NSUInteger i = 0; i < MIN(before.count, after.count); i++) {
    if (same) {
      XCTAssertEqual(before[i], after[i]);
    } else {
      XCTAssertNotEqual(before[i], after[i]);
    }
  }
}

- (RCTViewComponentView *)mountDecoratedViewInWindow:(UIWindow *)window
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:makeDecoratedViewProps(blackColor()) oldProps:ViewShadowNode::defaultSharedProps()];
    [view updateLayoutMetrics:makeDecoratedLayout(100) oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];
  return view;
}

- (void)testBorderColorChangeKeepsOutlineBoxShadowAndBackgroundImageLayers
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  RCTViewComponentView *view = [self mountDecoratedViewInWindow:window];
  NSArray *before = decorationLayersOf(view);

  auto oldProps = view.props;
  [view updateProps:makeDecoratedViewProps(whiteColor()) oldProps:oldProps];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  assertSameLayers(before, decorationLayersOf(view), YES);
  window.windowScene = nil;
}

- (void)testSizeChangeRebuildsOutlineBoxShadowAndBackgroundImageLayers
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  RCTViewComponentView *view = [self mountDecoratedViewInWindow:window];
  NSArray *before = decorationLayersOf(view);

  [view updateLayoutMetrics:makeDecoratedLayout(150) oldLayoutMetrics:makeDecoratedLayout(100)];
  [view finalizeUpdates:RNComponentViewUpdateMaskLayoutMetrics];

  assertSameLayers(before, decorationLayersOf(view), NO);
  CALayer *outlineLayer = [view valueForKey:@"_outlineLayer"];
  XCTAssertEqual(outlineLayer.frame.size.width, 150 + 2 * 2);
  window.windowScene = nil;
}

- (void)testColorAppearanceChangeRebuildsLayersWithDynamicColors
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  window.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
  RCTViewComponentView *view = [self mountDecoratedViewInWindow:window];
  NSArray *before = decorationLayersOf(view);

  window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  [window layoutIfNeeded];
  [view traitCollectionDidChange:[UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight]];

  NSArray<CALayer *> *shadowLayers = [view valueForKey:@"_boxShadowLayers"];
  XCTAssertNotEqual(before[1], shadowLayers.firstObject);
  UIColor *green = [UIColor colorWithRed:0 green:1 blue:0 alpha:1];
  XCTAssertTrue(CGColorEqualToColor(shadowLayers.firstObject.shadowColor, green.CGColor));
  window.windowScene = nil;
}

- (void)testBackgroundColorLayerCreatedLaterStaysBelowKeptBackgroundImage
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];

  // A transparent border is drawn by the view's own layer, so there is no background color layer yet.
  auto props = makeDecoratedViewProps(clearColor());
  props->backgroundColor = whiteColor();
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
    [view updateLayoutMetrics:makeDecoratedLayout(100) oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];
  XCTAssertNil([view valueForKey:@"_backgroundColorLayer"]);
  CALayer *gradientLayer = [[view valueForKey:@"_backgroundImageLayers"] firstObject];

  // An opaque border switches to the border image, which needs a background color layer.
  auto opaqueBorderProps = makeDecoratedViewProps(blackColor());
  opaqueBorderProps->backgroundColor = whiteColor();
  [view updateProps:opaqueBorderProps oldProps:props];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  CALayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNotNil(backgroundColorLayer);
  XCTAssertEqual([[view valueForKey:@"_backgroundImageLayers"] firstObject], gradientLayer);
  XCTAssertLessThan(
      [view.layer.sublayers indexOfObject:backgroundColorLayer], [view.layer.sublayers indexOfObject:gradientLayer]);
  window.windowScene = nil;
}

- (void)testChildrenKeepTheirOrderWhenTheBackgroundColorLayerIsCreatedLater
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];

  auto props = makeDecoratedViewProps(clearColor());
  props->backgroundColor = whiteColor();
  RCTViewComponentView *first = [RCTViewComponentView new];
  RCTViewComponentView *second = [RCTViewComponentView new];
  RCTViewComponentView *third = [RCTViewComponentView new];
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
    [view updateLayoutMetrics:makeDecoratedLayout(100) oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
    [view mountChildComponentView:first index:0];
    [view mountChildComponentView:second index:1];
  }];

  // An opaque border creates the background color layer after the children were mounted.
  auto opaqueBorderProps = makeDecoratedViewProps(blackColor());
  opaqueBorderProps->backgroundColor = whiteColor();
  [view updateProps:opaqueBorderProps oldProps:props];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];
  XCTAssertNotNil([view valueForKey:@"_backgroundColorLayer"]);

  [view mountChildComponentView:third index:2];
  NSArray *expected = @[ first, second, third ];
  XCTAssertEqualObjects(view.subviews, expected);
  window.windowScene = nil;
}

- (void)testTraitChangeThatChangesNoLayerColorKeepsTheLayers
{
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
  window.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
  RCTViewComponentView *view = [RCTViewComponentView new];
  [window addSubview:view];
  auto props = makeDecoratedViewProps(blackColor());
  // Static colors only, so a light to dark change resolves every layer color the same way.
  props->boxShadow = {BoxShadow{.offsetY = 2, .blurRadius = 4, .color = blackColor()}};
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
    [view updateLayoutMetrics:makeDecoratedLayout(100) oldLayoutMetrics:EmptyLayoutMetrics];
    [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  }];
  NSArray *before = decorationLayersOf(view);

  window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  [window layoutIfNeeded];
  XCTAssertEqual(view.traitCollection.userInterfaceStyle, UIUserInterfaceStyleDark);

  // The first update after the trait change keeps the layers.
  auto updated = std::make_shared<ViewProps>(*props);
  updated->borderColors.all = whiteColor();
  [view.traitCollection performAsCurrentTraitCollection:^{
    [view updateProps:updated oldProps:props];
    [view finalizeUpdates:RNComponentViewUpdateMaskProps];
  }];
  assertSameLayers(before, decorationLayersOf(view), YES);
  window.windowScene = nil;
}

#pragma mark - background image layers

static CALayer *firstBackgroundImageLayer(void (^configure)(ViewProps &props, LayoutMetrics &layout))
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->borderRadii.all = ValueUnit{8, UnitType::Point};
  props->backgroundImage = {LinearGradient{
      .direction = 180.0f, .colorStops = {ColorStop{.color = whiteColor()}, ColorStop{.color = blackColor()}}}};
  LayoutMetrics layout;
  layout.frame.size = {100, 60};
  configure(*props, layout);
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
  return [[view valueForKey:@"_backgroundImageLayers"] firstObject];
}

// A gradient that covers the View is only wrapped in the container that clips it, without repeat layers.
static CAGradientLayer *gradientInClippingContainer(CALayer *layer)
{
  if (layer.sublayers.count != 1 || ![layer.sublayers.firstObject isKindOfClass:[CAGradientLayer class]]) {
    return nil;
  }
  return (CAGradientLayer *)layer.sublayers.firstObject;
}

- (void)testGradientCoveringTheViewIsOnlyClippedByItsContainer
{
  CALayer *layer = firstBackgroundImageLayer(^(ViewProps &, LayoutMetrics &){
  });
  XCTAssertTrue(CGRectEqualToRect(layer.frame, CGRectMake(0, 0, 100, 60)));
  XCTAssertEqual(layer.cornerRadius, 8);
  XCTAssertTrue(layer.masksToBounds);
  CAGradientLayer *gradient = gradientInClippingContainer(layer);
  XCTAssertNotNil(gradient);
  XCTAssertTrue(CGRectEqualToRect(gradient.frame, CGRectMake(0, 0, 100, 60)));
}

- (void)testGradientCoveringTheViewSkipsRepeatLayersWhateverTheRepeatAndCenteredPosition
{
  NSArray<CALayer *> *layers = @[
    firstBackgroundImageLayer(^(ViewProps &props, LayoutMetrics &) {
      BackgroundRepeat repeat;
      repeat.x = BackgroundRepeatStyle::Space;
      repeat.y = BackgroundRepeatStyle::NoRepeat;
      props.backgroundRepeat = {repeat};
    }),
    firstBackgroundImageLayer(^(ViewProps &props, LayoutMetrics &) {
      BackgroundPosition position;
      position.left = ValueUnit{50, UnitType::Percent};
      position.top = std::nullopt;
      position.bottom = ValueUnit{0, UnitType::Point};
      props.backgroundPosition = {position};
    }),
  ];
  for (CALayer *layer in layers) {
    XCTAssertNotNil(gradientInClippingContainer(layer));
  }
}

- (void)testStackedGradientsCoveringTheViewAreSeparateLayersInOrder
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->backgroundImage = {
      LinearGradient{
          .direction = 90.0f, .colorStops = {ColorStop{.color = whiteColor()}, ColorStop{.color = clearColor()}}},
      LinearGradient{
          .direction = 180.0f, .colorStops = {ColorStop{.color = blackColor()}, ColorStop{.color = whiteColor()}}}};
  LayoutMetrics layout;
  layout.frame.size = {100, 60};
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];

  NSArray<CALayer *> *layers = [view valueForKey:@"_backgroundImageLayers"];
  XCTAssertEqual(layers.count, 2u);
  // CSS paints the first background image on top: the last one is added first, below it.
  CAGradientLayer *bottom = gradientInClippingContainer(layers.firstObject);
  CAGradientLayer *top = gradientInClippingContainer(layers.lastObject);
  XCTAssertNotNil(bottom);
  XCTAssertNotNil(top);
  CGFloat bottomRed = -1;
  CGFloat topRed = -1;
  [[UIColor colorWithCGColor:(__bridge CGColorRef)bottom.colors.firstObject] getRed:&bottomRed
                                                                              green:nil
                                                                               blue:nil
                                                                              alpha:nil];
  [[UIColor colorWithCGColor:(__bridge CGColorRef)top.colors.firstObject] getRed:&topRed green:nil blue:nil alpha:nil];
  XCTAssertEqualWithAccuracy(bottomRed, 0, 0.01);
  XCTAssertEqualWithAccuracy(topRed, 1, 0.01);
  XCTAssertLessThan(
      [view.layer.sublayers indexOfObject:layers.firstObject], [view.layer.sublayers indexOfObject:layers.lastObject]);
}

- (void)testGradientThatDoesNotCoverTheViewKeepsItsPositioningLayers
{
  NSArray<CALayer *> *layers = @[
    // A border makes the positioning area (padding box) smaller than the painting area (border box).
    firstBackgroundImageLayer(^(ViewProps &props, LayoutMetrics &layout) {
      props.yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(4));
      props.borderColors.all = blackColor();
      layout.borderWidth = {4, 4, 4, 4};
    }),
    firstBackgroundImageLayer(^(ViewProps &props, LayoutMetrics &) {
      BackgroundSizeLengthPercentage size;
      size.x = ValueUnit{50, UnitType::Percent};
      size.y = ValueUnit{50, UnitType::Percent};
      props.backgroundSize = {size};
    }),
    firstBackgroundImageLayer(^(ViewProps &props, LayoutMetrics &) {
      BackgroundPosition position;
      position.left = ValueUnit{10, UnitType::Point};
      props.backgroundPosition = {position};
    }),
  ];
  for (CALayer *layer in layers) {
    // The default background-repeat puts the gradient in repeat layers.
    XCTAssertNil(gradientInClippingContainer(layer));
    XCTAssertTrue([layer.sublayers.firstObject isKindOfClass:[CAReplicatorLayer class]]);
  }
}

#pragma mark - box shadow paint order

- (void)testInsetBoxShadowIsBelowChildrenWithoutBorderLayer
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  view.frame = CGRectMake(0, 0, 100, 100);

  // A view without borders draws with Core Animation and has no border layer.
  auto props = std::make_shared<ViewProps>();
  props->boxShadow = {BoxShadow{.spreadDistance = 8, .color = colorFromRGBA(0, 0, 0, 255), .inset = true}};
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];

  UIView *child = [UIView new];
  [view addSubview:child];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];

  NSArray<CALayer *> *shadowLayers = [view valueForKey:@"_boxShadowLayers"];
  XCTAssertEqual(shadowLayers.count, 1u);
  XCTAssertNil([view valueForKey:@"_borderLayer"]);
  XCTAssertLessThan(shadowLayers.firstObject.zPosition, child.layer.zPosition);
}

- (void)testInsetBoxShadowOnAPillIsClippedWithoutAMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];

  // The usual pill: a radius far past half the height, scaled down to fit when the border metrics are resolved, with a
  // border so the shadow sits on the padding box.
  auto props = std::make_shared<ViewProps>();
  props->borderRadii.all = ValueUnit(9999, UnitType::Point);
  props->boxShadow = {
      BoxShadow{.offsetY = 2, .blurRadius = 6, .color = colorFromRGBA(0, 0, 0, 102), .inset = true},
  };
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(2));
  LayoutMetrics layout;
  layout.frame.size = {123, 37};
  layout.borderWidth = EdgeInsets{2, 2, 2, 2};

  [view updateProps:props oldProps:nullptr];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];

  NSArray<CALayer *> *shadowLayers = [view valueForKey:@"_boxShadowLayers"];
  XCTAssertEqual(shadowLayers.count, 1u);
  CALayer *shadowLayer = shadowLayers.firstObject;
  XCTAssertNil(shadowLayer.mask);
  XCTAssertTrue(shadowLayer.masksToBounds);
  // The padding box: the 18.5 pill radius less the 2 pt border.
  XCTAssertEqualWithAccuracy(shadowLayer.cornerRadius, 16.5, 0.001);
  XCTAssertTrue(CGRectEqualToRect(shadowLayer.frame, CGRectMake(2, 2, 119, 33)));
  XCTAssertTrue(CGRectEqualToRect(shadowLayer.bounds, CGRectMake(2, 2, 119, 33)));
}

#pragma mark - image view masks

static void updateClippingView(RCTViewComponentView *view, float borderWidth)
{
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  props->borderRadii.all = ValueUnit(20, UnitType::Point);
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(borderWidth));
  LayoutMetrics layout;
  layout.frame.size = {100, 100};
  layout.borderWidth = EdgeInsets{borderWidth, borderWidth, borderWidth, borderWidth};

  [view updateProps:props oldProps:nullptr];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
}

static void updateImageContainer(RCTViewComponentView *view, float radius, float borderWidth, bool clips)
{
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setOverflow(clips ? facebook::yoga::Overflow::Hidden : facebook::yoga::Overflow::Visible);
  props->borderRadii.all = ValueUnit(radius, UnitType::Point);
  props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(borderWidth));
  LayoutMetrics layout;
  layout.frame.size = {100, 100};
  layout.borderWidth = EdgeInsets{borderWidth, borderWidth, borderWidth, borderWidth};

  [view updateProps:props oldProps:nullptr];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
}

- (void)testImageViewCoveringBorderlessContainerIsNotMasked
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  // Autoresizing leaves rounding errors like these.
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(0.000002, 0, 99.999996, 100.000004)];
  [view addSubview:imageView];

  updateClippingView(view, 0);

  XCTAssertTrue(view.clipsToBounds);
  XCTAssertEqual(view.layer.cornerRadius, 20);
  XCTAssertNil(imageView.layer.mask);
}

- (void)testImageViewUnderUniformBorderIsRoundedWithoutMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(4, 4, 92, 92)];
  [view addSubview:imageView];

  updateClippingView(view, 4);

  // The border's inner edge has the radius less the border width.
  XCTAssertNil(imageView.layer.mask);
  XCTAssertEqual(imageView.layer.cornerRadius, 16);
  XCTAssertEqualObjects(imageView.layer.cornerCurve, kCACornerCurveCircular);
  XCTAssertTrue(imageView.layer.masksToBounds);

  imageView.frame = CGRectMake(0, 0, 100, 100);
  updateClippingView(view, 0);

  XCTAssertNil(imageView.layer.mask);
  XCTAssertEqual(imageView.layer.cornerRadius, 0);
}

- (void)testImageViewUnderUnevenBorderIsMasked
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(2, 4, 96, 92)];
  [view addSubview:imageView];

  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
  props->borderRadii.all = ValueUnit(20, UnitType::Point);
  props->yogaStyle.setBorder(facebook::yoga::Edge::Horizontal, facebook::yoga::StyleLength::points(2));
  props->yogaStyle.setBorder(facebook::yoga::Edge::Vertical, facebook::yoga::StyleLength::points(4));
  LayoutMetrics layout;
  layout.frame.size = {100, 100};
  layout.borderWidth = EdgeInsets{2, 4, 2, 4};
  [view updateProps:props oldProps:nullptr];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];

  // Different widths give the image elliptical corners, which a corner radius can't draw.
  XCTAssertNotNil(imageView.layer.mask);
  XCTAssertEqual(imageView.layer.cornerRadius, 0);
}

- (void)testImageViewCornerRadiusSetElsewhereIsKept
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
  imageView.layer.cornerRadius = 5;
  [view addSubview:imageView];

  updateClippingView(view, 0);

  XCTAssertNil(imageView.layer.mask);
  XCTAssertEqual(imageView.layer.cornerRadius, 5);
}

- (void)testRadiusLargerThanHalfTheImageIsMasked
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(20, 20, 60, 60)];
  [view addSubview:imageView];

  updateImageContainer(view, 50, 0, true);

  // Core Animation would limit a corner radius of 50 to 30 and draw a circle; the mask keeps 50.
  XCTAssertNotNil(imageView.layer.mask);
  XCTAssertEqual(imageView.layer.cornerRadius, 0);
}

- (void)testCornerRadiusOfImageViewIsRestored
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(4, 4, 92, 92)];
  imageView.layer.cornerRadius = 5;
  imageView.layer.masksToBounds = NO;
  [view addSubview:imageView];

  updateImageContainer(view, 20, 4, true);
  XCTAssertEqual(imageView.layer.cornerRadius, 16);
  XCTAssertTrue(imageView.layer.masksToBounds);

  imageView.frame = CGRectMake(0, 0, 100, 100);
  updateImageContainer(view, 20, 0, true);
  XCTAssertEqual(imageView.layer.cornerRadius, 5);
  XCTAssertFalse(imageView.layer.masksToBounds);
}

- (void)testImageViewRoundingIsUndoneWhenContainerStopsClipping
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(4, 4, 92, 92)];
  [view addSubview:imageView];

  updateImageContainer(view, 20, 4, true);
  XCTAssertEqual(imageView.layer.cornerRadius, 16);

  updateImageContainer(view, 20, 4, false);
  XCTAssertEqual(imageView.layer.cornerRadius, 0);
  XCTAssertFalse(imageView.layer.masksToBounds);
}

- (void)testInsetImageViewIsRoundedWithoutMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  UIImageView *imageView = [[UIImageView alloc] initWithFrame:CGRectMake(10, 10, 80, 80)];
  [view addSubview:imageView];

  updateClippingView(view, 0);

  // The container doesn't round the corners of an image inset by padding; the image view's own
  // corner radius does.
  XCTAssertNil(imageView.layer.mask);
  XCTAssertEqual(imageView.layer.cornerRadius, 20);
}

#pragma mark - corners Core Animation can round

static const CACornerMask kTopCorners = kCALayerMinXMinYCorner | kCALayerMaxXMinYCorner;
static const CACornerMask kAllCorners =
    kCALayerMinXMinYCorner | kCALayerMaxXMinYCorner | kCALayerMinXMaxYCorner | kCALayerMaxXMaxYCorner;

static void updateCornerView(
    RCTViewComponentView *view,
    float topRadius,
    float bottomRadius,
    bool clips,
    bool boxShadow = false,
    bool continuousCurve = false,
    float borderWidth = 0)
{
  auto props = std::make_shared<ViewProps>();
  if (continuousCurve) {
    props->borderCurves.all = BorderCurve::Continuous;
  }
  if (borderWidth != 0) {
    props->yogaStyle.setBorder(facebook::yoga::Edge::All, facebook::yoga::StyleLength::points(borderWidth));
    props->borderColors.all = blackColor();
  }
  if (boxShadow) {
    // Clipping with a box shadow moves the children into a separate container view.
    props->boxShadow = {BoxShadow{.offsetY = 2, .blurRadius = 4, .color = blackColor()}};
  }
  props->yogaStyle.setOverflow(clips ? facebook::yoga::Overflow::Hidden : facebook::yoga::Overflow::Visible);
  props->borderRadii.topLeft = ValueUnit{topRadius, UnitType::Point};
  props->borderRadii.topRight = ValueUnit{topRadius, UnitType::Point};
  props->borderRadii.bottomLeft = ValueUnit{bottomRadius, UnitType::Point};
  props->borderRadii.bottomRight = ValueUnit{bottomRadius, UnitType::Point};
  props->backgroundColor = whiteColor();
  LayoutMetrics layout;
  layout.frame.size = {100, 60};
  layout.borderWidth = EdgeInsets{borderWidth, borderWidth, borderWidth, borderWidth};
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layout oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];
}

- (void)testTopRoundedBackgroundIsRoundedWithoutMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 0, false);

  CALayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNotNil(backgroundColorLayer);
  XCTAssertNil(backgroundColorLayer.mask);
  XCTAssertEqual(backgroundColorLayer.cornerRadius, 16);
  XCTAssertEqual(backgroundColorLayer.maskedCorners, kTopCorners);
}

- (void)testTopRoundedClippingViewIsRoundedWithoutMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 0, true);

  XCTAssertTrue(view.clipsToBounds);
  XCTAssertNil(view.layer.mask);
  XCTAssertEqual(view.layer.cornerRadius, 16);
  XCTAssertEqual(view.layer.maskedCorners, kTopCorners);
}

- (void)testDifferentNonZeroRadiiClipWithAMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 8, true);

  XCTAssertNotNil(view.layer.mask);
  // The background is filled in the mask's shape instead of being masked.
  CAShapeLayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNil(backgroundColorLayer.mask);
  XCTAssertNotNil((__bridge id)backgroundColorLayer.path);
}

- (void)testRadiusLargerThanHalfTheViewClipsWithAMask
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  // Core Animation would limit 40 to half the height, 30; CSS only shrinks it when the top corners overlap.
  updateCornerView(view, 40, 0, true);

  XCTAssertNotNil(view.layer.mask);
  // The background is filled in the mask's shape instead of being masked.
  CAShapeLayer *backgroundColorLayer = [view valueForKey:@"_backgroundColorLayer"];
  XCTAssertNil(backgroundColorLayer.mask);
  XCTAssertNotNil((__bridge id)backgroundColorLayer.path);
}

- (void)testContainerViewLosesItsCornerRadiusWhenMasked
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 0, true, /* boxShadow */ true);
  UIView *containerView = [view valueForKey:@"_containerView"];
  XCTAssertNotNil(containerView);
  XCTAssertNil(containerView.layer.mask);
  XCTAssertEqual(containerView.layer.cornerRadius, 16);
  XCTAssertEqual(containerView.layer.maskedCorners, kTopCorners);

  updateCornerView(view, 8, 4, true, /* boxShadow */ true);

  XCTAssertEqual([view valueForKey:@"_containerView"], containerView);
  XCTAssertNotNil(containerView.layer.mask);
  XCTAssertEqual(containerView.layer.cornerRadius, 0);
  XCTAssertEqual(containerView.layer.maskedCorners, kAllCorners);
}

- (void)testContainerViewKeepsTheBorderCurveWhenCornersBecomeEven
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 0, true, /* boxShadow */ true, /* continuousCurve */ true);
  UIView *containerView = [view valueForKey:@"_containerView"];
  XCTAssertEqualObjects(containerView.layer.cornerCurve, kCACornerCurveCircular);

  updateCornerView(view, 16, 16, true, /* boxShadow */ true, /* continuousCurve */ true);

  XCTAssertEqual([view valueForKey:@"_containerView"], containerView);
  XCTAssertEqual(containerView.layer.maskedCorners, kAllCorners);
  XCTAssertEqualObjects(containerView.layer.cornerCurve, kCACornerCurveContinuous);
}

class ClipToPaddingBoxFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  bool enableIOSViewClipToPaddingBox() override
  {
    return true;
  }
};

class ScopedClipToPaddingBoxFeatureFlags {
 public:
  ScopedClipToPaddingBoxFeatureFlags()
  {
    ReactNativeFeatureFlags::dangerouslyReset();
    ReactNativeFeatureFlags::override(std::make_unique<ClipToPaddingBoxFeatureFlags>());
  }

  ~ScopedClipToPaddingBoxFeatureFlags()
  {
    ReactNativeFeatureFlags::dangerouslyReset();
  }
};

- (void)testTopRoundedViewWithoutBorderClipsToPaddingBoxWithoutMask
{
  ScopedClipToPaddingBoxFeatureFlags flags;
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 0, true);

  XCTAssertNil(view.layer.mask);
  XCTAssertEqual(view.layer.cornerRadius, 16);
  XCTAssertEqual(view.layer.maskedCorners, kTopCorners);
}

- (void)testTopRoundedViewWithBorderClipsToPaddingBoxWithMask
{
  ScopedClipToPaddingBoxFeatureFlags flags;
  RCTViewComponentView *view = [RCTViewComponentView new];
  // The padding box is inset by the border, so its corners differ from the border box's.
  updateCornerView(view, 16, 0, true, /* boxShadow */ false, /* continuousCurve */ false, /* borderWidth */ 2);

  // Clipping to the padding box with a border moves the children into a separate container view.
  UIView *containerView = [view valueForKey:@"_containerView"];
  XCTAssertNotNil(containerView);
  XCTAssertNotNil(containerView.layer.mask);
  XCTAssertEqual(containerView.layer.cornerRadius, 0);
}

- (void)testMaskedCornersAreResetForEvenCorners
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  updateCornerView(view, 16, 0, true);
  updateCornerView(view, 16, 16, true);

  XCTAssertNil(view.layer.mask);
  XCTAssertEqual(view.layer.cornerRadius, 16);
  XCTAssertEqual(view.layer.maskedCorners, kAllCorners);
}

- (void)testOutsetShadowsShareOneLayerThatIsKeptWhenTheyDoNotChange
{
  RCTViewComponentView *view = [RCTViewComponentView new];
  auto props = std::make_shared<ViewProps>();
  props->backgroundColor = whiteColor();
  props->borderRadii.all = ValueUnit{12, UnitType::Point};
  props->boxShadow = {
      BoxShadow{.offsetY = 10, .blurRadius = 15, .spreadDistance = -3, .color = blackColor()},
      BoxShadow{.offsetY = 4, .blurRadius = 6, .spreadDistance = -4, .color = blackColor()},
  };
  LayoutMetrics layoutMetrics;
  layoutMetrics.frame.size = {100, 60};
  [view updateProps:props oldProps:ViewShadowNode::defaultSharedProps()];
  [view updateLayoutMetrics:layoutMetrics oldLayoutMetrics:EmptyLayoutMetrics];
  [view finalizeUpdates:RNComponentViewUpdateMaskAll];

  NSArray<CALayer *> *shadowLayers = [view valueForKey:@"_boxShadowLayers"];
  XCTAssertEqual(shadowLayers.count, 1u);
  CALayer *shadowsLayer = shadowLayers.firstObject;
  XCTAssertNotNil(shadowsLayer.mask);
  XCTAssertEqual(shadowsLayer.sublayers.count, 2u);
  XCTAssertTrue(shadowsLayer.superlayer == view.layer);

  // Another prop changes: the shadows don't, so their layer is kept.
  auto updated = std::make_shared<ViewProps>(*props);
  updated->backgroundColor = blackColor();
  [view updateProps:updated oldProps:props];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];
  XCTAssertEqualObjects([view valueForKey:@"_boxShadowLayers"], @[ shadowsLayer ]);

  // A third shadow replaces the layer.
  auto threeShadows = std::make_shared<ViewProps>(*updated);
  threeShadows->boxShadow.push_back(BoxShadow{.offsetY = 1, .blurRadius = 2, .color = blackColor()});
  [view updateProps:threeShadows oldProps:updated];
  [view finalizeUpdates:RNComponentViewUpdateMaskProps];
  NSArray<CALayer *> *replaced = [view valueForKey:@"_boxShadowLayers"];
  XCTAssertEqual(replaced.count, 1u);
  XCTAssertNotEqual(replaced.firstObject, shadowsLayer);
  XCTAssertEqual(replaced.firstObject.sublayers.count, 3u);
}

- (void)testNestedClippingViewLeavesAndRejoinsWithItsRow
{
  // A list in the first row of another list, under one ScrollView.
  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  RCTViewComponentView *innerList = [RCTViewComponentView new];
  innerList.frame = CGRectMake(0, 0, 100, 100);
  UIView *innerVisibleRow = [UIView new];
  innerVisibleRow.frame = CGRectMake(0, 0, 100, 50);
  UIView *innerOffscreenRow = makeOffscreenRow();
  [innerList mountChildComponentView:(id)innerVisibleRow index:0];
  [innerList mountChildComponentView:(id)innerOffscreenRow index:1];
  [innerList updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];

  RCTViewComponentView *firstRow = [RCTViewComponentView new];
  firstRow.frame = CGRectMake(0, 0, 100, 100);
  [firstRow mountChildComponentView:innerList index:0];
  UIView *lastRow = makeOffscreenRow();
  RCTViewComponentView *outerList = [RCTViewComponentView new];
  outerList.frame = CGRectMake(0, 0, 100, 2000);
  [outerList mountChildComponentView:firstRow index:0];
  [outerList mountChildComponentView:(id)lastRow index:1];
  [outerList updateProps:makeViewProps(true) oldProps:ViewShadowNode::defaultSharedProps()];

  RCTViewComponentView *content = [RCTViewComponentView new];
  content.frame = CGRectMake(0, 0, 100, 2000);
  [content mountChildComponentView:outerList index:0];
  RCTScrollViewComponentView *scrollView = makeScrollView(content);
  [window addSubview:scrollView];
  NSHashTable *clippingViews = [scrollView valueForKey:@"_clippingViews"];
  XCTAssertTrue([clippingViews containsObject:innerList]);

  [scrollView _remountChildren];
  XCTAssertNil(lastRow.superview);
  XCTAssertNil(innerOffscreenRow.superview);
  XCTAssertEqual(innerVisibleRow.superview, innerList);

  // Scrolled down: the outer list unmounts the first row, which takes the inner list out of the window.
  scrollView.scrollView.contentOffset = CGPointMake(0, 1300);
  [scrollView _remountChildren];
  XCTAssertNil(firstRow.superview);
  XCTAssertEqual(lastRow.superview, outerList);
  XCTAssertFalse([clippingViews containsObject:innerList]);

  // A layout change, not a scroll, brings the row back: the outer list mounts it during the pass, the
  // inner list registers then, and gets its own pass in the next layout. A row it had mounted while
  // out of the window is clipped again.
  [innerList addSubview:innerOffscreenRow];
  firstRow.frame = CGRectMake(0, 1400, 100, 100);
  [scrollView _remountChildren];
  XCTAssertEqual(firstRow.superview, outerList);
  XCTAssertTrue([clippingViews containsObject:innerList]);
  [scrollView layoutIfNeeded];
  XCTAssertNil(innerOffscreenRow.superview);
  XCTAssertEqual(innerVisibleRow.superview, innerList);
}

- (void)testClippingViewThatSkipsSuperDidMoveToWindowStillGetsThePass
{
  RCTNoSuperDidMoveToWindowView *list = [RCTNoSuperDidMoveToWindowView new];
  list.frame = CGRectMake(0, 0, 100, 2000);
  auto listProps = std::make_shared<ViewProps>();
  listProps->removeClippedSubviews = true;
  [list updateProps:std::make_shared<const RCTWindowlessSubclassProps>(*listProps)
           oldProps:std::make_shared<const RCTWindowlessSubclassProps>()];
  RCTViewComponentView *content = [RCTViewComponentView new];
  content.frame = CGRectMake(0, 0, 100, 2000);
  [content mountChildComponentView:list index:0];
  RCTScrollViewComponentView *scrollView = makeScrollView(content);

  UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 400)];
  [window addSubview:scrollView];

  // Mounted while in the window: it registers when it gets a child, or in layout.
  UIView *visibleRow = [UIView new];
  visibleRow.frame = CGRectMake(0, 0, 100, 100);
  UIView *offscreenRow = makeOffscreenRow();
  [list mountChildComponentView:(id)visibleRow index:0];
  [list mountChildComponentView:(id)offscreenRow index:1];
  [scrollView layoutIfNeeded];

  XCTAssertTrue([[scrollView valueForKey:@"_clippingViews"] containsObject:list]);
  XCTAssertEqual(visibleRow.superview, list);
  XCTAssertNil(offscreenRow.superview);
}

@end
