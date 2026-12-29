/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTViewComponentView.h"
#import <React/RCTSurfaceHostingProxyRootView.h>

#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <algorithm>
#import <ranges>
#import <string_view>
#import <unordered_set>

#import <RCTSwiftUIWrapper/RCTSwiftUIContainerViewWrapper.h>
#import <React/RCTAssert.h>
#import <React/RCTBackgroundImageURLLoader.h>
#import <React/RCTBackgroundImageUtils.h>
#import <React/RCTBorderDrawing.h>
#import <React/RCTBoxShadow.h>
#import <React/RCTConicGradient.h>
#import <React/RCTConversions.h>
#import <React/RCTLinearGradient.h>
#import <React/RCTLocalizedString.h>
#import <React/RCTLog.h>
#import <React/RCTRadialGradient.h>
#import <React/RCTUtils.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/components/view/ViewComponentDescriptor.h>
#import <react/renderer/components/view/ViewEventEmitter.h>
#import <react/renderer/components/view/ViewProps.h>
#import <react/renderer/components/view/accessibilityPropsConversions.h>
#import <react/renderer/graphics/BlendMode.h>

#ifdef RCT_DYNAMIC_FRAMEWORKS
#import <React/RCTComponentViewFactory.h>
#endif

using namespace facebook::react;

const CGFloat BACKGROUND_COLOR_ZPOSITION = -1024.0f;

// The corner radius and masksToBounds an image view had before it was rounded to clip it to its
// container's shape, kept to restore them.
static char kRCTImageViewCornerRadiusKey;

static void RCTRoundImageView(UIView *imageView, CGFloat cornerRadius)
{
  if (objc_getAssociatedObject(imageView, &kRCTImageViewCornerRadiusKey) == nil) {
    objc_setAssociatedObject(
        imageView,
        &kRCTImageViewCornerRadiusKey,
        @[ @(imageView.layer.cornerRadius), @(imageView.layer.masksToBounds), imageView.layer.cornerCurve ],
        OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  }
  imageView.layer.mask = nil;
  imageView.layer.cornerRadius = cornerRadius;
  imageView.layer.cornerCurve = kCACornerCurveCircular;
  imageView.layer.masksToBounds = YES;
}

static void RCTRestoreImageViewCornerRadius(UIView *imageView)
{
  NSArray *previous = objc_getAssociatedObject(imageView, &kRCTImageViewCornerRadiusKey);
  if (previous != nil) {
    imageView.layer.cornerRadius = [previous[0] doubleValue];
    imageView.layer.masksToBounds = [previous[1] boolValue];
    imageView.layer.cornerCurve = previous[2];
    objc_setAssociatedObject(imageView, &kRCTImageViewCornerRadiusKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  }
}

static const CACornerMask kRCTAllCorners =
    kCALayerMinXMinYCorner | kCALayerMaxXMinYCorner | kCALayerMinXMaxYCorner | kCALayerMaxXMaxYCorner;

// Whether Core Animation can draw these corners: each rounded corner is circular with one shared
// radius, the others are square, and the radius fits, so Core Animation doesn't shrink it.
static BOOL RCTGetMaskedCorners(const BorderRadii &radii, CGSize size, CGFloat *radius, CACornerMask *corners)
{
  const std::array<std::pair<CornerRadii, CACornerMask>, 4> all{{
      {radii.topLeft, kCALayerMinXMinYCorner},
      {radii.topRight, kCALayerMaxXMinYCorner},
      {radii.bottomLeft, kCALayerMinXMaxYCorner},
      {radii.bottomRight, kCALayerMaxXMaxYCorner},
  }};
  CGFloat r = 0;
  CACornerMask mask = 0;
  for (const auto &[corner, bit] : all) {
    if (corner.horizontal != corner.vertical) {
      return NO;
    }
    if (corner.horizontal == 0) {
      continue;
    }
    if (r != 0 && corner.horizontal != r) {
      return NO;
    }
    r = corner.horizontal;
    mask |= bit;
  }
  if (r == 0 || 2 * r > MIN(size.width, size.height) + 0.01) {
    return NO;
  }
  *radius = r;
  *corners = mask;
  return YES;
}

#if !TARGET_OS_TV
// iOS Full Keyboard Access only focuses a view when it is an accessibility
// element that also exposes an interactive trait. Views that surface their
// interactivity through a grouping accessibility element (rather than the
// underlying control) are otherwise skipped by the focus engine, leaving
// keyboard-only users unable to reach them.
//
// The trait mask alone is not sufficient, because it is a lossy projection of
// the role: `checkbox`, `radio`, `combobox`, `menuitem`, `spinbutton`, `tab`
// and friends deliberately carry no interactive trait, since VoiceOver conveys
// them through `accessibilityValue` instead. The role is therefore consulted
// as well, otherwise those controls stay unreachable by keyboard.
static BOOL RCTViewIsInteractiveAccessibilityElement(UIView *view, const ViewProps &props)
{
  if (!view.isAccessibilityElement) {
    return NO;
  }

  UIAccessibilityTraits interactiveTraits = UIAccessibilityTraitButton | UIAccessibilityTraitLink |
      UIAccessibilityTraitSearchField | UIAccessibilityTraitKeyboardKey | UIAccessibilityTraitAdjustable;
  if ((view.accessibilityTraits & interactiveTraits) != 0) {
    return YES;
  }

  // `role` wins over the legacy `accessibilityRole` when both are set, matching
  // how the traits themselves are resolved.
  if (props.role.value_or(Role::None) != Role::None) {
    static const std::unordered_set<Role> interactiveRoles{
        Role::Button,
        Role::Checkbox,
        Role::Combobox,
        Role::Link,
        Role::Menuitem,
        Role::Option,
        Role::Radio,
        Role::Searchbox,
        Role::Slider,
        Role::Spinbutton,
        Role::Switch,
        Role::Tab,
        Role::Treeitem};
    return interactiveRoles.contains(*props.role);
  }

  static const std::unordered_set<std::string_view> interactiveAccessibilityRoles{
      "adjustable",
      "button",
      "checkbox",
      "combobox",
      "dropdownlist",
      "imagebutton",
      "keyboardkey",
      "link",
      "menuitem",
      "radio",
      "search",
      "spinbutton",
      "switch",
      "tab",
      "togglebutton"};
  return interactiveAccessibilityRoles.contains(props.accessibilityRole);
}
#endif

// What the outline, box shadow and background image layers were last built from. When none of it
// changes, invalidateLayer keeps those layers instead of building them again, e.g. when only the
// border color changes.
namespace {
struct RCTOutlineLayerInputs {
  Float width;
  Float offset;
  OutlineStyle style;
  SharedColor color;
  BorderRadii borderRadii;
  facebook::react::Size size;
  bool operator==(const RCTOutlineLayerInputs &other) const = default;
};

struct RCTBoxShadowLayerInputs {
  std::vector<BoxShadow> boxShadow;
  BorderRadii borderRadii;
  BorderWidths borderWidths;
  BorderCurves borderCurves;
  bool circularCorners;
  facebook::react::Size size;
  bool operator==(const RCTBoxShadowLayerInputs &other) const = default;
};

struct RCTBackgroundImageLayerInputs {
  std::vector<BackgroundImage> backgroundImage;
  std::vector<BackgroundSize> backgroundSize;
  std::vector<BackgroundPosition> backgroundPosition;
  std::vector<BackgroundRepeat> backgroundRepeat;
  BorderRadii borderRadii;
  BorderCurves borderCurves;
  facebook::react::Rect paddingFrame;
  facebook::react::Size size;
  bool operator==(const RCTBackgroundImageLayerInputs &other) const = default;
};

// Allocated only for views that have an outline, box shadow or background image.
struct RCTLayerInputs {
  std::optional<RCTOutlineLayerInputs> outline;
  std::optional<RCTBoxShadowLayerInputs> boxShadow;
  std::optional<RCTBackgroundImageLayerInputs> backgroundImage;
  // Layers drawn with dynamic colors have to be built again when the color appearance changes.
  UITraitCollection *traitCollection;
};
} // namespace

static BOOL RCTLayersAreSublayersOf(NSArray<CALayer *> *layers, CALayer *superlayer)
{
  for (CALayer *sublayer in layers) {
    if (sublayer.superlayer != superlayer) {
      return NO;
    }
  }
  return YES;
}

@implementation RCTViewComponentView {
  UIColor *_backgroundColor;
  CALayer *_backgroundColorLayer;
  // Shape layers, so that they can stroke dashed and dotted contours; see RCTAddContourEffectToLayer.
  __weak CAShapeLayer *_borderLayer;
  CAShapeLayer *_outlineLayer;
  NSMutableArray<CALayer *> *_boxShadowLayers;
  CALayer *_filterLayer;
  NSMutableArray<CALayer *> *_backgroundImageLayers;
  BOOL _needsInvalidateLayer;
  BOOL _isJSResponder;
  BOOL _removeClippedSubviews;
  NSMutableArray<UIView *> *_reactSubviews;
  NSSet<NSString *> *_Nullable _propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN;
  UIView *_containerView;
  BOOL _useCustomContainerView;
  NSMutableSet<NSString *> *_accessibilityOrderNativeIDs;
  RCTSwiftUIContainerViewWrapper *_swiftUIWrapper;
  BOOL _useSwiftUIWrapper;
  // Whether an image view subview was rounded to clip it to this view's shape.
  BOOL _hasRoundedImageViews;
  BOOL _focusable;
  std::shared_ptr<ImageManager> _imageManager;
  RCTBackgroundImageURLLoader *_backgroundImageURLLoader;
  std::unique_ptr<RCTLayerInputs> _layerInputs;
}

#ifdef RCT_DYNAMIC_FRAMEWORKS
+ (void)load
{
  [RCTComponentViewFactory.currentComponentViewFactory registerComponentViewClass:self];
}
#endif

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    _props = ViewShadowNode::defaultSharedProps();
#if !TARGET_OS_TV
    self.multipleTouchEnabled = YES;
#endif
    _useCustomContainerView = NO;
    _useSwiftUIWrapper = NO;
    _removeClippedSubviews = NO;
  }
  return self;
}

- (facebook::react::Props::Shared)props
{
  return _props;
}

- (void)setContentView:(UIView *)contentView
{
  if (_contentView) {
    [_contentView removeFromSuperview];
  }

  _contentView = contentView;

  if (_contentView) {
    [self.currentContainerView addSubview:_contentView];
    _contentView.frame = RCTCGRectFromRect(_layoutMetrics.getContentFrame());
  }
}

// Rejects hits against views whose 2D transform collapses an axis (e.g. `scaleX: 0`,
// `scaleY: 0`, or any other non-invertible affine). Such views are visually degenerate, and
// UIKit's `-convertPoint:fromView:` falls back to the original matrix when
// `CGAffineTransformInvert` can't invert, so without this check the degenerate transform is
// applied to the touch point and the view can still register hits along the collapsed axis.
static BOOL RCTLayerTransformCollapsesAxis(CALayer *layer)
{
  CATransform3D t = layer.transform;
  // Determinant of the 2x2 projection onto the XY plane. Anything non-zero is invertible; we
  // treat values within float epsilon as zero to avoid numerical issues near machine precision.
  CGFloat det = t.m11 * t.m22 - t.m12 * t.m21;
  return fabs(det) < (CGFloat)1e-6;
}

- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent *)event
{
  if (RCTLayerTransformCollapsesAxis(self.layer)) {
    return NO;
  }
  if (UIEdgeInsetsEqualToEdgeInsets(self.hitTestEdgeInsets, UIEdgeInsetsZero)) {
    return [super pointInside:point withEvent:event];
  }
  CGRect hitFrame = UIEdgeInsetsInsetRect(self.bounds, self.hitTestEdgeInsets);
  return CGRectContainsPoint(hitFrame, point);
}

- (UIColor *)backgroundColor
{
  return _backgroundColor;
}

- (void)setBackgroundColor:(UIColor *)backgroundColor
{
  _backgroundColor = backgroundColor;
}

- (void)traitCollectionDidChange:(UITraitCollection *)previousTraitCollection
{
  [super traitCollectionDidChange:previousTraitCollection];

  // `previousTraitCollection` is nullable, and resolving a system color against nil throws.
  if ([self.traitCollection hasDifferentColorAppearanceComparedToTraitCollection:previousTraitCollection] &&
      (previousTraitCollection == nil ||
       [self layerColorsDifferBetweenTraitCollection:previousTraitCollection
                                  andTraitCollection:self.traitCollection])) {
    [self invalidateLayer];
  }
}

static BOOL RCTUIColorDiffers(UIColor *color, UITraitCollection *previous, UITraitCollection *current)
{
  // A static color resolves to itself under any traits, so it never differs.
  return color != nil &&
      ![[color resolvedColorWithTraitCollection:previous] isEqual:[color resolvedColorWithTraitCollection:current]];
}

static BOOL RCTSharedColorDiffers(const SharedColor &color, UITraitCollection *previous, UITraitCollection *current)
{
  return color && RCTUIColorDiffers(RCTUIColorFromSharedColor(color), previous, current);
}

static BOOL
RCTColorStopsDiffer(const std::vector<ColorStop> &colorStops, UITraitCollection *previous, UITraitCollection *current)
{
  for (const auto &colorStop : colorStops) {
    if (RCTSharedColorDiffers(colorStop.color, previous, current)) {
      return YES;
    }
  }
  return NO;
}

// Whether any color drawn by `invalidateLayer` resolves differently under the
// two trait collections. On iOS 26+, a new view gets a trait change when it
// first joins the window that leaves every public trait alone (a private
// vibrancy trait). Redrawing the layer for it only matters when a color it
// uses actually changes.
- (BOOL)layerColorsDifferBetweenTraitCollection:(UITraitCollection *)previous
                             andTraitCollection:(UITraitCollection *)current
{
  if (RCTUIColorDiffers(_backgroundColor, previous, current)) {
    return YES;
  }

  const auto borderMetrics = _props->resolveBorderMetrics(_layoutMetrics);
  const auto &borderColors = borderMetrics.borderColors;
  if (RCTSharedColorDiffers(borderColors.left, previous, current) ||
      RCTSharedColorDiffers(borderColors.top, previous, current) ||
      RCTSharedColorDiffers(borderColors.right, previous, current) ||
      RCTSharedColorDiffers(borderColors.bottom, previous, current)) {
    return YES;
  }

  if (RCTSharedColorDiffers(_props->shadowColor, previous, current)) {
    return YES;
  }

  if (_props->outlineWidth != 0 && RCTSharedColorDiffers(_props->outlineColor, previous, current)) {
    return YES;
  }

  for (const auto &boxShadow : _props->boxShadow) {
    if (RCTSharedColorDiffers(boxShadow.color, previous, current)) {
      return YES;
    }
  }

  for (const auto &primitive : _props->filter) {
    if (const auto *dropShadowParams = std::get_if<DropShadowParams>(&primitive.parameters)) {
      if (RCTSharedColorDiffers(dropShadowParams->color, previous, current)) {
        return YES;
      }
    }
  }

  for (const auto &backgroundImage : _props->backgroundImage) {
    if (const auto *linearGradient = std::get_if<LinearGradient>(&backgroundImage)) {
      if (RCTColorStopsDiffer(linearGradient->colorStops, previous, current)) {
        return YES;
      }
    } else if (const auto *radialGradient = std::get_if<RadialGradient>(&backgroundImage)) {
      if (RCTColorStopsDiffer(radialGradient->colorStops, previous, current)) {
        return YES;
      }
    } else if (const auto *conicGradient = std::get_if<ConicGradient>(&backgroundImage)) {
      if (RCTColorStopsDiffer(conicGradient->colorStops, previous, current)) {
        return YES;
      }
    }
  }

  return NO;
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  RCTAssert(
      self == [RCTViewComponentView class],
      @"`+[RCTComponentViewProtocol componentDescriptorProvider]` must be implemented for all subclasses (and `%@` particularly).",
      NSStringFromClass([self class]));
  return concreteComponentDescriptorProvider<ViewComponentDescriptor>();
}

- (void)mountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  RCTAssert(
      childComponentView.superview == nil,
      @"Attempt to mount already mounted component view. (parent: %@, child: %@, index: %@, existing parent: %@)",
      self,
      childComponentView,
      @(index),
      @([childComponentView.superview tag]));

  if (_removeClippedSubviews) {
    if (!_reactSubviews) {
      _reactSubviews = [NSMutableArray new];
    }
    [_reactSubviews insertObject:childComponentView atIndex:index];
  } else {
    [self.currentContainerView insertSubview:childComponentView atIndex:index];
  }
  [self _updateShadowPathFromCoveringChild];
}

- (void)unmountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  if (_removeClippedSubviews) {
    [_reactSubviews removeObjectAtIndex:index];
  } else {
    // This getter can migrate children from a recycled clipping container.
    // Reconcile before reading superview, even when assertions are disabled.
    [[maybe_unused]] UIView *containerView = self.currentContainerView;
    RCTAssert(
        childComponentView.superview != nil,
        @"Attempt to unmount a view which is not mounted. (parent: %@, child: %@, index: %@)",
        self,
        childComponentView,
        @(index));
    RCTAssert(
        childComponentView.superview == containerView,
        @"Attempt to unmount a view which is mounted inside a different view. (parent: %@, child: %@, index: %@, existing parent: %@)",
        self,
        childComponentView,
        @(index),
        @([childComponentView.superview tag]));
#ifndef NS_BLOCK_ASSERTIONS
    NSArray<UIView *> *containerSubviews = containerView.subviews;
    BOOL isIndexInBounds = index >= 0 && (NSUInteger)index < containerSubviews.count;
    RCTAssert(
        isIndexInBounds && [containerSubviews objectAtIndex:index] == childComponentView,
        @"Attempt to unmount a view which has a different index. (parent: %@, child: %@, index: %@, actual index: %@, tag at index: %@)",
        self,
        childComponentView,
        @(index),
        @([containerSubviews indexOfObject:childComponentView]),
        isIndexInBounds ? @([[containerSubviews objectAtIndex:index] tag]) : @"out of bounds");
#endif
  }

  [childComponentView removeFromSuperview];
  [self _updateShadowPathFromCoveringChild];
}

- (void)_updateRemoveClippedSubviewsState
{
  if (_removeClippedSubviews) {
    // Toggled ON: populate _reactSubviews from the current view hierarchy.
    // Actual clipping will happen on the next scroll event.
    RCTAssert(
        _reactSubviews.count == 0,
        @"_reactSubviews should be empty when toggling removeClippedSubviews on. (view: %@, count: %@)",
        self,
        @(_reactSubviews.count));
    if (self.currentContainerView.subviews.count > 0) {
      _reactSubviews = [NSMutableArray arrayWithArray:self.currentContainerView.subviews];
    }
  } else {
    // Toggled OFF: re-mount all children in the correct order, then clear the tracking array.
    // addSubview: on an already-present child moves it to the front, so iterating in order
    // produces the correct subview ordering.
    for (UIView *view in _reactSubviews) {
      [self.currentContainerView addSubview:view];
    }
    [_reactSubviews removeAllObjects];
  }
}

- (void)updateClippedSubviewsWithClipRect:(CGRect)clipRect relativeToView:(UIView *)clipView
{
  if (!_removeClippedSubviews) {
    // Use default behavior if unmounting is disabled
    return [super updateClippedSubviewsWithClipRect:clipRect relativeToView:clipView];
  }

  if (_reactSubviews.count == 0) {
    // Do nothing if we have no subviews
    return;
  }

  if (CGSizeEqualToSize(self.bounds.size, CGSizeZero)) {
    // Do nothing if layout hasn't happened yet
    return;
  }

  // Convert clipping rect to local coordinates
  clipRect = [clipView convertRect:clipRect toView:self];

  // Mount / unmount views
  for (UIView *view in _reactSubviews) {
    if (CGRectIntersectsRect(clipRect, view.frame)) {
      // View is at least partially visible, so remount it if unmounted
      [self.currentContainerView addSubview:view];
      // View is visible, update clipped subviews
      [view updateClippedSubviewsWithClipRect:clipRect relativeToView:self];
    } else if (view.superview) {
      // View is completely outside the clipRect, so unmount it
      [view removeFromSuperview];
    }
  }
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  RCTAssert(props, @"`props` must not be `null`.");

#ifndef NS_BLOCK_ASSERTIONS
  auto propsRawPtr = _props.get();
  RCTAssert(
      propsRawPtr &&
          ([self class] == [RCTViewComponentView class] ||
           typeid(*propsRawPtr).hash_code() != typeid(const ViewProps).hash_code()),
      @"`RCTViewComponentView` subclasses (and `%@` particularly) must setup `_props`"
       " instance variable with a default value in the constructor.",
      NSStringFromClass([self class]));
#endif

  const auto &oldViewProps = static_cast<const ViewProps &>(*_props);
  const auto &newViewProps = static_cast<const ViewProps &>(*props);

  BOOL needsInvalidateLayer = NO;

  // `opacity`
  if (oldViewProps.opacity != newViewProps.opacity &&
      ![_propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN containsObject:@"opacity"]) {
    self.layer.opacity = (float)newViewProps.opacity;
    // `invalidateLayer` only reads the opacity to combine it with `filter`.
    if (!newViewProps.filter.empty()) {
      needsInvalidateLayer = YES;
    }
  }

  // Disable `removeClippedSubviews` when Fabric View Culling is enabled.
  if (!ReactNativeFeatureFlags::enableViewCulling()) {
    // Compare against the current state, not `_props`: `prepareForRecycle` resets
    // `_removeClippedSubviews` but keeps `_props`.
    if (_removeClippedSubviews != newViewProps.removeClippedSubviews) {
      _removeClippedSubviews = newViewProps.removeClippedSubviews;
      [self _updateRemoveClippedSubviewsState];
    }
  }

  // `backgroundColor`
  if (oldViewProps.backgroundColor != newViewProps.backgroundColor) {
    self.backgroundColor = RCTUIColorFromSharedColor(newViewProps.backgroundColor);
    needsInvalidateLayer = YES;
  }

  // `shadowColor`
  if (oldViewProps.shadowColor != newViewProps.shadowColor) {
    UIColor *shadowColor = RCTUIColorFromSharedColor(newViewProps.shadowColor);
    self.layer.shadowColor = shadowColor.CGColor;
    needsInvalidateLayer = YES;
  }

  // `shadowOffset`
  if (oldViewProps.shadowOffset != newViewProps.shadowOffset) {
    self.layer.shadowOffset = RCTCGSizeFromSize(newViewProps.shadowOffset);
    needsInvalidateLayer = YES;
  }

  // `shadowOpacity`
  if (oldViewProps.shadowOpacity != newViewProps.shadowOpacity) {
    self.layer.shadowOpacity = (float)newViewProps.shadowOpacity;
    needsInvalidateLayer = YES;
  }

  // `shadowRadius`
  if (oldViewProps.shadowRadius != newViewProps.shadowRadius) {
    self.layer.shadowRadius = (CGFloat)newViewProps.shadowRadius;
    needsInvalidateLayer = YES;
  }

  // `backfaceVisibility`
  if (oldViewProps.backfaceVisibility != newViewProps.backfaceVisibility) {
    self.layer.doubleSided = newViewProps.backfaceVisibility == BackfaceVisibility::Visible;
  }

  // `cursor`
  if (oldViewProps.cursor != newViewProps.cursor) {
    needsInvalidateLayer = YES;
  }

  // `shouldRasterize`
  if (oldViewProps.shouldRasterize != newViewProps.shouldRasterize) {
    self.layer.shouldRasterize = newViewProps.shouldRasterize;
    self.layer.rasterizationScale = newViewProps.shouldRasterize ? self.traitCollection.displayScale : 1.0;
  }

  // `pointerEvents`
  if (oldViewProps.pointerEvents != newViewProps.pointerEvents) {
    self.userInteractionEnabled = newViewProps.pointerEvents != PointerEventsMode::None;
  }

  // `transform`
  if ((oldViewProps.transform != newViewProps.transform ||
       oldViewProps.transformOrigin != newViewProps.transformOrigin) &&
      ![_propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN containsObject:@"transform"]) {
    auto newTransform = newViewProps.resolveTransform(_layoutMetrics);
    CATransform3D caTransform = RCTCATransform3DFromTransformMatrix(newTransform);

    self.layer.transform = caTransform;
    // Enable edge antialiasing in rotation, skew, or perspective transforms
    self.layer.allowsEdgeAntialiasing = caTransform.m12 != 0.0f || caTransform.m21 != 0.0f || caTransform.m34 != 0.0f;
  }

  // `hitSlop`
  if (oldViewProps.hitSlop != newViewProps.hitSlop) {
    self.hitTestEdgeInsets = {
        -newViewProps.hitSlop.top,
        -newViewProps.hitSlop.left,
        -newViewProps.hitSlop.bottom,
        -newViewProps.hitSlop.right};
  }

  // `onSafeAreaInsetsChange`. Re-armed whenever the prop is set rather than on
  // its transition: `oldViewProps` comes from `_props`, which a recycled view
  // keeps from its previous occupant, so `!old && new` would miss a reuse.
  if (newViewProps.onSafeAreaInsetsChange) {
    [self setNeedsLayout];
  } else if (oldViewProps.onSafeAreaInsetsChange) {
    [self _setLastSentSafeAreaInsets:nil];
  }

  // `overflow`
  if (oldViewProps.getClipsContentToBounds() != newViewProps.getClipsContentToBounds()) {
    self.currentContainerView.clipsToBounds = newViewProps.getClipsContentToBounds();
    needsInvalidateLayer = YES;
  }

  // `border`
  if (oldViewProps.borderStyles != newViewProps.borderStyles || oldViewProps.borderRadii != newViewProps.borderRadii ||
      oldViewProps.borderColors != newViewProps.borderColors ||
      oldViewProps.borderCurves != newViewProps.borderCurves) {
    needsInvalidateLayer = YES;
  }

  // `outline`
  if (oldViewProps.outlineStyle != newViewProps.outlineStyle ||
      oldViewProps.outlineColor != newViewProps.outlineColor ||
      oldViewProps.outlineOffset != newViewProps.outlineOffset ||
      oldViewProps.outlineWidth != newViewProps.outlineWidth) {
    needsInvalidateLayer = YES;
  }

  // `nativeId`
  if (oldViewProps.nativeId != newViewProps.nativeId) {
    self.nativeId = RCTNSStringFromStringNilIfEmpty(newViewProps.nativeId);
  }

  // `accessible`
  if (oldViewProps.accessible != newViewProps.accessible) {
    self.accessibilityElement.isAccessibilityElement = newViewProps.accessible;
  }

  // `accessibilityLabel`
  if (oldViewProps.accessibilityLabel != newViewProps.accessibilityLabel) {
    self.accessibilityElement.accessibilityLabel = RCTNSStringFromStringNilIfEmpty(newViewProps.accessibilityLabel);
  }

  // `accessibilityLanguage`
  if (oldViewProps.accessibilityLanguage != newViewProps.accessibilityLanguage) {
    self.accessibilityElement.accessibilityLanguage =
        RCTNSStringFromStringNilIfEmpty(newViewProps.accessibilityLanguage);
  }

  // `accessibilityHint`
  if (oldViewProps.accessibilityHint != newViewProps.accessibilityHint) {
    self.accessibilityElement.accessibilityHint = RCTNSStringFromStringNilIfEmpty(newViewProps.accessibilityHint);
  }

  // `accessibilityViewIsModal`
  if (oldViewProps.accessibilityViewIsModal != newViewProps.accessibilityViewIsModal) {
    self.accessibilityElement.accessibilityViewIsModal = newViewProps.accessibilityViewIsModal;
  }

  // `accessibilityElementsHidden`
  if (oldViewProps.accessibilityElementsHidden != newViewProps.accessibilityElementsHidden) {
    self.accessibilityElement.accessibilityElementsHidden = newViewProps.accessibilityElementsHidden;
  }

  // `accessibilityShowsLargeContentViewer`
  if (oldViewProps.accessibilityShowsLargeContentViewer != newViewProps.accessibilityShowsLargeContentViewer) {
#if !TARGET_OS_TV
    if (@available(iOS 13.0, *)) {
      if (newViewProps.accessibilityShowsLargeContentViewer) {
        self.showsLargeContentViewer = YES;
        UILargeContentViewerInteraction *interaction = [[UILargeContentViewerInteraction alloc] init];
        [self addInteraction:interaction];
      } else {
        self.showsLargeContentViewer = NO;
      }
    }
#endif
  }

  // `accessibilityLargeContentTitle`
  if (oldViewProps.accessibilityLargeContentTitle != newViewProps.accessibilityLargeContentTitle) {
#if !TARGET_OS_TV
    if (@available(iOS 13.0, *)) {
      self.largeContentTitle = RCTNSStringFromStringNilIfEmpty(newViewProps.accessibilityLargeContentTitle);
    }
#endif
  }

  // `accessibilityOrder`
  if (oldViewProps.accessibilityOrder != newViewProps.accessibilityOrder &&
      ReactNativeFeatureFlags::enableAccessibilityOrder()) {
    // Creating a set since a lot of logic requires lookups in here. However,
    // we still need to preserve the orginal order. So just read from props
    // if need to access that
    _accessibilityOrderNativeIDs = [NSMutableSet new];
    for (const std::string &childId : newViewProps.accessibilityOrder) {
      [_accessibilityOrderNativeIDs addObject:RCTNSStringFromString(childId)];
    }

    // If we are prop updating and have children we can go ahead and assign this prop.
    // Otherwise, we might not have children attached yet and need to wait before then.
    if (self.currentContainerView.subviews.count > 0) {
      [self updateAccessibilityElements];
    }
  }

  // `accessibilityTraits`
  if (oldViewProps.accessibilityTraits != newViewProps.accessibilityTraits) {
    self.accessibilityElement.accessibilityTraits =
        RCTUIAccessibilityTraitsFromAccessibilityTraits(newViewProps.accessibilityTraits);
  }

  // `accessibilityIgnoresInvertColors`
  if (oldViewProps.accessibilityIgnoresInvertColors != newViewProps.accessibilityIgnoresInvertColors) {
    self.accessibilityIgnoresInvertColors = newViewProps.accessibilityIgnoresInvertColors;
  }

  // `accessibilityValue`
  if (oldViewProps.accessibilityValue != newViewProps.accessibilityValue) {
    if (newViewProps.accessibilityValue.text.has_value()) {
      self.accessibilityElement.accessibilityValue =
          RCTNSStringFromStringNilIfEmpty(newViewProps.accessibilityValue.text.value());
    } else if (
        newViewProps.accessibilityValue.now.has_value() && newViewProps.accessibilityValue.min.has_value() &&
        newViewProps.accessibilityValue.max.has_value()) {
      CGFloat min = newViewProps.accessibilityValue.min.value();
      CGFloat max = newViewProps.accessibilityValue.max.value();
      CGFloat now = newViewProps.accessibilityValue.now.value();
      if (min < max && min <= now && now <= max) {
        self.accessibilityElement.accessibilityValue =
            [NSNumberFormatter localizedStringFromNumber:@((now - min) / (max - min))
                                             numberStyle:NSNumberFormatterPercentStyle];
      } else {
        self.accessibilityElement.accessibilityValue = nil;
      }
    } else {
      self.accessibilityElement.accessibilityValue = nil;
    }
  }

  if (oldViewProps.accessibilityRespondsToUserInteraction != newViewProps.accessibilityRespondsToUserInteraction) {
    self.accessibilityElement.accessibilityRespondsToUserInteraction =
        newViewProps.accessibilityRespondsToUserInteraction;
  }

  // `testId`
  if (oldViewProps.testId != newViewProps.testId) {
    SEL setAccessibilityIdentifierSelector = @selector(setAccessibilityIdentifier:);
    NSString *identifier = RCTNSStringFromString(newViewProps.testId);
    if ([self.accessibilityElement respondsToSelector:setAccessibilityIdentifierSelector]) {
      UIView *accessibilityView = (UIView *)self.accessibilityElement;
      accessibilityView.accessibilityIdentifier = identifier;
    } else {
      self.accessibilityIdentifier = identifier;
    }
  }

  // `filter`
  if (oldViewProps.filter != newViewProps.filter) {
    needsInvalidateLayer = YES;
  }

  // `focusable`
#if TARGET_OS_TV
  if (oldViewProps.focusable != newViewProps.focusable) {
    _focusable = (bool)newViewProps.focusable;
  }
#endif

  // `mixBlendMode`
  if (oldViewProps.mixBlendMode != newViewProps.mixBlendMode) {
    switch (newViewProps.mixBlendMode) {
      case BlendMode::Multiply:
        self.layer.compositingFilter = @"multiplyBlendMode";
        break;
      case BlendMode::Screen:
        self.layer.compositingFilter = @"screenBlendMode";
        break;
      case BlendMode::Overlay:
        self.layer.compositingFilter = @"overlayBlendMode";
        break;
      case BlendMode::Darken:
        self.layer.compositingFilter = @"darkenBlendMode";
        break;
      case BlendMode::Lighten:
        self.layer.compositingFilter = @"lightenBlendMode";
        break;
      case BlendMode::ColorDodge:
        self.layer.compositingFilter = @"colorDodgeBlendMode";
        break;
      case BlendMode::ColorBurn:
        self.layer.compositingFilter = @"colorBurnBlendMode";
        break;
      case BlendMode::HardLight:
        self.layer.compositingFilter = @"hardLightBlendMode";
        break;
      case BlendMode::SoftLight:
        self.layer.compositingFilter = @"softLightBlendMode";
        break;
      case BlendMode::Difference:
        self.layer.compositingFilter = @"differenceBlendMode";
        break;
      case BlendMode::Exclusion:
        self.layer.compositingFilter = @"exclusionBlendMode";
        break;
      case BlendMode::Hue:
        self.layer.compositingFilter = @"hueBlendMode";
        break;
      case BlendMode::Saturation:
        self.layer.compositingFilter = @"saturationBlendMode";
        break;
      case BlendMode::Color:
        self.layer.compositingFilter = @"colorBlendMode";
        break;
      case BlendMode::Luminosity:
        self.layer.compositingFilter = @"luminosityBlendMode";
        break;
      case BlendMode::PlusLighter:
        self.layer.compositingFilter = @"linearDodgeBlendMode";
        break;
      case BlendMode::Normal:
        self.layer.compositingFilter = nil;
        break;
    }
  }

  // `backgroundImage`
  if (oldViewProps.backgroundImage != newViewProps.backgroundImage ||
      oldViewProps.backgroundPosition != newViewProps.backgroundPosition ||
      oldViewProps.backgroundRepeat != newViewProps.backgroundRepeat ||
      oldViewProps.backgroundSize != newViewProps.backgroundSize) {
    needsInvalidateLayer = YES;
  }

  // `boxShadow`
  if (oldViewProps.boxShadow != newViewProps.boxShadow) {
    needsInvalidateLayer = YES;
  }

  _needsInvalidateLayer = _needsInvalidateLayer || needsInvalidateLayer;

  _props = std::static_pointer_cast<const ViewProps>(props);
}

- (void)updateEventEmitter:(const EventEmitter::Shared &)eventEmitter
{
  assert(std::dynamic_pointer_cast<const ViewEventEmitter>(eventEmitter));
  _eventEmitter = std::static_pointer_cast<const ViewEventEmitter>(eventEmitter);
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  // Using stored `_layoutMetrics` as `oldLayoutMetrics` here to avoid
  // re-applying individual sub-values which weren't changed.
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:_layoutMetrics];

  // Capture the frame size that was used by updateProps to resolve the
  // transform, before overwriting _layoutMetrics. This is important because
  // _layoutMetrics may be stale (e.g., from a recycled view) and differ from
  // the oldLayoutMetrics parameter (which comes from the shadow tree).
  auto previousFrameSize = _layoutMetrics.frame.size;

  // A relayout that only moves the view leaves everything `invalidateLayer`
  // derives unchanged, since it works in the view's own coordinates. The hover
  // shape is the exception: iOS evaluates it in the superview's space.
  auto movedLayoutMetrics = layoutMetrics;
  movedLayoutMetrics.frame.origin = _layoutMetrics.frame.origin;
  BOOL const onlyMoved = movedLayoutMetrics == _layoutMetrics;
  _layoutMetrics = layoutMetrics;
  if (!onlyMoved || _props->cursor == Cursor::Pointer) {
    _needsInvalidateLayer = YES;
  }

  _borderLayer.frame = self.layer.bounds;

  if (_contentView) {
    _contentView.frame = RCTCGRectFromRect(_layoutMetrics.getContentFrame());
  }

  if (_containerView) {
    _containerView.frame = CGRectMake(0, 0, self.layer.bounds.size.width, self.layer.bounds.size.height);
  }

  if (_backgroundColorLayer) {
    _backgroundColorLayer.frame = CGRectMake(0, 0, self.layer.bounds.size.width, self.layer.bounds.size.height);
  }

  // Recompute the transform whenever the layout size differs from what was
  // used in updateProps. Using previousFrameSize (the stored _layoutMetrics)
  // instead of the oldLayoutMetrics parameter ensures correctness even when
  // the view was recycled with stale dimensions.
  if ((_props->transformOrigin.isSet() || !_props->transform.operations.empty()) &&
      layoutMetrics.frame.size != previousFrameSize) {
    auto newTransform = _props->resolveTransform(layoutMetrics);
    self.layer.transform = RCTCATransform3DFromTransformMatrix(newTransform);
  }

  if (_swiftUIWrapper != nullptr && _swiftUIWrapper.hostingView.superview != nil) {
    [_swiftUIWrapper updateLayoutWithBounds:self.bounds];
  }
}

#pragma mark - Safe area insets

- (NSValue *_Nullable)_lastSentSafeAreaInsets
{
  return objc_getAssociatedObject(self, _cmd);
}

- (void)_setLastSentSafeAreaInsets:(NSValue *_Nullable)lastSentSafeAreaInsets
{
  objc_setAssociatedObject(
      self, @selector(_lastSentSafeAreaInsets), lastSentSafeAreaInsets, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static BOOL RCTEdgeInsetsEqualWithThreshold(UIEdgeInsets lhs, UIEdgeInsets rhs, CGFloat threshold)
{
  return ABS(lhs.left - rhs.left) <= threshold && ABS(lhs.top - rhs.top) <= threshold &&
      ABS(lhs.right - rhs.right) <= threshold && ABS(lhs.bottom - rhs.bottom) <= threshold;
}

// The event is only ever emitted from `layoutSubviews`; everything that might
// have changed the insets merely marks the view as needing layout. This defers
// the emit out of arbitrary call contexts — in particular out of
// `updateProps`, which runs inside the mounting transaction where
// synchronously re-entering React is not safe — while keeping it in the same
// frame: the layout pass runs before the frame is displayed.
- (void)_safeAreaInsetsMayHaveChanged
{
  if (!_eventEmitter) {
    return;
  }

  if (self.window == nil || CGSizeEqualToSize(self.bounds.size, CGSizeZero)) {
    return;
  }

  UIEdgeInsets insets = self.safeAreaInsets;
  NSValue *lastSentSafeAreaInsets = [self _lastSentSafeAreaInsets];
  if (lastSentSafeAreaInsets != nil &&
      RCTEdgeInsetsEqualWithThreshold(insets, lastSentSafeAreaInsets.UIEdgeInsetsValue, 1.0 / RCTScreenScale())) {
    return;
  }

  [self _setLastSentSafeAreaInsets:[NSValue valueWithUIEdgeInsets:insets]];

  static_cast<const ViewEventEmitter &>(*_eventEmitter)
      .onSafeAreaInsetsChange(
          EdgeInsets{
              .left = (Float)insets.left,
              .top = (Float)insets.top,
              .right = (Float)insets.right,
              .bottom = (Float)insets.bottom});
}

- (BOOL)_observesSafeAreaInsets
{
  return static_cast<const ViewProps &>(*_props).onSafeAreaInsetsChange;
}

- (void)safeAreaInsetsDidChange
{
  [super safeAreaInsetsDidChange];
  if ([self _observesSafeAreaInsets]) {
    [self setNeedsLayout];
  }
}

- (void)didMoveToWindow
{
  [super didMoveToWindow];
  if ([self _observesSafeAreaInsets]) {
    [self setNeedsLayout];
  }
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  // Moving or resizing the view changes its insets without
  // `safeAreaInsetsDidChange` firing; that only reports window-level changes.
  if ([self _observesSafeAreaInsets]) {
    [self _safeAreaInsetsMayHaveChanged];
  }
}

- (BOOL)isJSResponder
{
  return _isJSResponder;
}

- (void)setIsJSResponder:(BOOL)isJSResponder
{
  _isJSResponder = isJSResponder;
}

- (void)finalizeUpdates:(RNComponentViewUpdateMask)updateMask
{
  [super finalizeUpdates:updateMask];
  _useSwiftUIWrapper = [self styleNeedsSwiftUIContainer];
  _useCustomContainerView = [self styleWouldClipOverflowInk];
  if (!_useSwiftUIWrapper && _swiftUIWrapper != nullptr) {
    [self _detachSwiftUIWrapper];
    _swiftUIWrapper = nil;
  }
  if ((updateMask & RNComponentViewUpdateMaskProps) != 0) {
    [self updateBackgroundImageURLRequests];
  }
  if (_needsInvalidateLayer) {
    _needsInvalidateLayer = NO;
    [self invalidateLayer];
  } else {
    // Opacity, transform and layout changes don't invalidate the layer.
    [self _updateSuperviewShadowPath];
  }
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];

  // If view was managed by animated, its props need to align with UIView's properties.
  const auto &props = static_cast<const ViewProps &>(*_props);
  if ([_propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN containsObject:@"transform"]) {
    self.layer.transform = RCTCATransform3DFromTransformMatrix(props.transform);
  }
  if ([_propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN containsObject:@"opacity"]) {
    self.layer.opacity = (float)props.opacity;
  }

  // Clean up box shadow layers to prevent cross-component contamination
  if (_boxShadowLayers != nullptr) {
    for (CALayer *boxShadowLayer in _boxShadowLayers) {
      [boxShadowLayer removeFromSuperlayer];
    }
    [_boxShadowLayers removeAllObjects];
    _boxShadowLayers = nil;
  }
  _layerInputs.reset();

  // Clean up other visual layers
  [_backgroundColorLayer removeFromSuperlayer];
  _backgroundColorLayer = nil;
  [_borderLayer removeFromSuperlayer];
  _borderLayer = nil;
  [_outlineLayer removeFromSuperlayer];
  _outlineLayer = nil;
  [_filterLayer removeFromSuperlayer];
  _filterLayer = nil;
  [self clearExistingBackgroundImageLayers];
  _backgroundImageURLLoader = nil;

  // Drop the clipping container and detach the SwiftUI filter wrapper of the
  // previous owner. Fabric mounts a view's children before it applies that
  // view's props, so an attached wrapper would receive the next owner's
  // children. Keep `_swiftUIWrapper` alive until `finalizeUpdates:` so a
  // recycled view reused with a filter can reattach it without rebuilding the
  // `UIHostingController`.
  _useCustomContainerView = NO;
  [self currentContainerView];
  _useSwiftUIWrapper = NO;
  if (_swiftUIWrapper != nullptr && _swiftUIWrapper.hostingView.superview != nil) {
    [self _detachSwiftUIWrapper];
    [_swiftUIWrapper resetStyles];
    _needsInvalidateLayer = YES;
  }

  [self _setLastSentSafeAreaInsets:nil];
  _propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN = nil;
  _eventEmitter.reset();
  _isJSResponder = NO;
  _removeClippedSubviews = NO;
  _reactSubviews = nil;
  _layoutMetrics = EmptyLayoutMetrics;
}

- (void)setPropKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN:(NSSet<NSString *> *_Nullable)props
{
  _propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN = props;
}

- (NSSet<NSString *> *_Nullable)propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN
{
  return _propKeysManagedByAnimated_DO_NOT_USE_THIS_IS_BROKEN;
}

- (UIView *)betterHitTest:(CGPoint)point withEvent:(UIEvent *)event
{
  // This is a classic textbook implementation of `hitTest:` with a couple of improvements:
  //   * It does not stop algorithm if some touch is outside the view
  //     which does not have `clipToBounds` enabled.
  //   * Taking `layer.zIndex` field into an account is not required because
  //     lists of `ShadowView`s are already sorted based on `zIndex` prop.

  if (!self.userInteractionEnabled || self.hidden || self.alpha < 0.01) {
    return nil;
  }

  BOOL isPointInside = [self pointInside:point withEvent:event];

  UIView *currentContainerView = self.currentContainerView;

  BOOL clipsToBounds = currentContainerView.clipsToBounds;

  clipsToBounds = clipsToBounds || _layoutMetrics.overflowInset == EdgeInsets{};

  if (clipsToBounds && !isPointInside) {
    return nil;
  }

  for (UIView *subview in [currentContainerView.subviews reverseObjectEnumerator]) {
    UIView *hitView = [subview hitTest:[subview convertPoint:point fromView:currentContainerView] withEvent:event];
    if (hitView) {
      return hitView;
    }
  }

  return isPointInside ? self : nil;
}

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
  switch (_props->pointerEvents) {
    case PointerEventsMode::Auto:
      return [self betterHitTest:point withEvent:event];
    case PointerEventsMode::None:
      return nil;
    case PointerEventsMode::BoxOnly:
      return [self pointInside:point withEvent:event] ? self : nil;
    case PointerEventsMode::BoxNone:
      UIView *view = [self betterHitTest:point withEvent:event];
      return view != self ? view : nil;
  }
}

static RCTCornerRadii RCTCornerRadiiFromBorderRadii(BorderRadii borderRadii)
{
  return RCTCornerRadii{
      .topLeftHorizontal = (CGFloat)borderRadii.topLeft.horizontal,
      .topLeftVertical = (CGFloat)borderRadii.topLeft.vertical,
      .topRightHorizontal = (CGFloat)borderRadii.topRight.horizontal,
      .topRightVertical = (CGFloat)borderRadii.topRight.vertical,
      .bottomLeftHorizontal = (CGFloat)borderRadii.bottomLeft.horizontal,
      .bottomLeftVertical = (CGFloat)borderRadii.bottomLeft.vertical,
      .bottomRightHorizontal = (CGFloat)borderRadii.bottomRight.horizontal,
      .bottomRightVertical = (CGFloat)borderRadii.bottomRight.vertical};
}

static RCTCornerRadii
RCTCreateOutlineCornerRadiiFromBorderRadii(const BorderRadii &borderRadii, CGFloat outlineWidth, CGFloat outlineOffset)
{
  return RCTCornerRadii{
      borderRadii.topLeft.horizontal != 0 ? borderRadii.topLeft.horizontal + outlineWidth + outlineOffset : 0,
      borderRadii.topLeft.vertical != 0 ? borderRadii.topLeft.vertical + outlineWidth + outlineOffset : 0,
      borderRadii.topRight.horizontal != 0 ? borderRadii.topRight.horizontal + outlineWidth + outlineOffset : 0,
      borderRadii.topRight.vertical != 0 ? borderRadii.topRight.vertical + outlineWidth + outlineOffset : 0,
      borderRadii.bottomLeft.horizontal != 0 ? borderRadii.bottomLeft.horizontal + outlineWidth + outlineOffset : 0,
      borderRadii.bottomLeft.vertical != 0 ? borderRadii.bottomLeft.vertical + outlineWidth + outlineOffset : 0,
      borderRadii.bottomRight.horizontal != 0 ? borderRadii.bottomRight.horizontal + outlineWidth + outlineOffset : 0,
      borderRadii.bottomRight.vertical != 0 ? borderRadii.bottomRight.vertical + outlineWidth + outlineOffset : 0};
}

// A dashed or dotted contour of one width and one color is a single stroked path, the one
// RCTGetBorderImage strokes, so a shape layer can draw it without a view-sized image.
static BOOL RCTSetDashedContourPathOnLayer(
    CAShapeLayer *layer,
    const RCTCornerRadii &cornerRadii,
    const RCTBorderColors &contourColors,
    const UIEdgeInsets &contourInsets,
    const RCTBorderStyle &contourStyle)
{
  if ((contourStyle != RCTBorderStyleDashed && contourStyle != RCTBorderStyleDotted) ||
      !RCTBorderColorsAreEqual(contourColors) || !RCTBorderInsetsAreEqual(contourInsets) || contourInsets.top <= 0) {
    return NO;
  }

  const CGFloat lineWidth = contourInsets.top;
  // Stroked along the middle of the contour, so it reaches the edge of the layer. A layer narrower
  // than the contour (an empty view, an outline with a large negative offset) keeps the image.
  const CGRect pathRect = CGRectInset(layer.bounds, lineWidth / 2.0, lineWidth / 2.0);
  if (CGRectIsNull(pathRect) || CGRectIsEmpty(pathRect)) {
    return NO;
  }
  const CGFloat dashLength = (contourStyle == RCTBorderStyleDashed ? 3 : 1) * lineWidth;
  CGPathRef path = RCTPathCreateWithRoundedRect(pathRect, RCTGetCornerInsets(cornerRadii, UIEdgeInsetsZero), NULL, NO);
  layer.contents = nil;
  layer.path = path;
  CGPathRelease(path);
  layer.fillColor = nil;
  layer.strokeColor = contourColors.top.CGColor;
  layer.lineWidth = lineWidth;
  layer.lineDashPattern = @[ @(dashLength), @(dashLength) ];
  return YES;
}

// To be used for CSS properties like `border` and `outline`.
static void RCTAddContourEffectToLayer(
    CAShapeLayer *layer,
    const RCTCornerRadii &cornerRadii,
    const RCTBorderColors &contourColors,
    const UIEdgeInsets &contourInsets,
    const RCTBorderStyle &contourStyle)
{
  if (RCTSetDashedContourPathOnLayer(layer, cornerRadii, contourColors, contourInsets, contourStyle)) {
    [layer removeAllAnimations];
    return;
  }
  layer.path = nil;

  UIImage *image = RCTGetBorderImage(
      contourStyle, layer.bounds.size, cornerRadii, contourInsets, contourColors, [UIColor clearColor], NO);

  if (image == nil) {
    layer.contents = nil;
  } else {
    CGSize imageSize = image.size;
    UIEdgeInsets imageCapInsets = image.capInsets;
    CGRect contentsCenter = CGRect{
        CGPoint{imageCapInsets.left / imageSize.width, imageCapInsets.top / imageSize.height},
        CGSize{(CGFloat)1.0 / imageSize.width, (CGFloat)1.0 / imageSize.height}};
    layer.contents = (id)image.CGImage;
    layer.contentsScale = image.scale;

    BOOL isResizable = !UIEdgeInsetsEqualToEdgeInsets(image.capInsets, UIEdgeInsetsZero);
    if (isResizable) {
      layer.contentsCenter = contentsCenter;
    } else {
      layer.contentsCenter = CGRect{CGPoint{0.0, 0.0}, CGSize{1.0, 1.0}};
    }
  }

  // If mutations are applied inside of Animation block, it may cause layer to be animated.
  // To stop that, imperatively remove all animations from layer.
  [layer removeAllAnimations];
}

static RCTBorderColors RCTCreateRCTBorderColorsFromBorderColors(BorderColors borderColors)
{
  return RCTBorderColors{
      .top = RCTUIColorFromSharedColor(borderColors.top),
      .left = RCTUIColorFromSharedColor(borderColors.left),
      .bottom = RCTUIColorFromSharedColor(borderColors.bottom),
      .right = RCTUIColorFromSharedColor(borderColors.right)};
}

static CALayerCornerCurve CornerCurveFromBorderCurve(BorderCurve borderCurve)
{
  // The constants are available only starting from iOS 13
  // CALayerCornerCurve is a typealias on NSString *
  switch (borderCurve) {
    case BorderCurve::Continuous:
      return @"continuous"; // kCACornerCurveContinuous;
    case BorderCurve::Circular:
      return @"circular"; // kCACornerCurveCircular;
  }
}

static RCTBorderStyle RCTBorderStyleFromBorderStyle(BorderStyle borderStyle)
{
  switch (borderStyle) {
    case BorderStyle::Solid:
      return RCTBorderStyleSolid;
    case BorderStyle::Dotted:
      return RCTBorderStyleDotted;
    case BorderStyle::Dashed:
      return RCTBorderStyleDashed;
  }
}

static RCTBorderStyle RCTBorderStyleFromOutlineStyle(OutlineStyle outlineStyle)
{
  switch (outlineStyle) {
    case OutlineStyle::Solid:
      return RCTBorderStyleSolid;
    case OutlineStyle::Dotted:
      return RCTBorderStyleDotted;
    case OutlineStyle::Dashed:
      return RCTBorderStyleDashed;
  }
}

- (BOOL)styleWouldClipOverflowInk
{
  const auto borderMetrics = _props->resolveBorderMetrics(_layoutMetrics);
  BOOL nonZeroBorderWidth = !(borderMetrics.borderWidths.isUniform() && borderMetrics.borderWidths.left == 0);
  BOOL clipToPaddingBox = ReactNativeFeatureFlags::enableIOSViewClipToPaddingBox();
  return _props->getClipsContentToBounds() &&
      ((!_props->boxShadow.empty() || (clipToPaddingBox && nonZeroBorderWidth)) || _props->outlineWidth != 0);
}

- (void)_detachSwiftUIWrapper
{
  if (_swiftUIWrapper == nullptr || _swiftUIWrapper.hostingView.superview == nil) {
    return;
  }

  UIView *swiftUIContentView = _swiftUIWrapper.contentView;
  NSArray<UIView *> *subviews = swiftUIContentView.subviews;
  for (NSUInteger index = 0; index < subviews.count; index++) {
    [self insertSubview:subviews[index] atIndex:static_cast<NSInteger>(index)];
  }
  self.clipsToBounds = swiftUIContentView.clipsToBounds;
  swiftUIContentView.clipsToBounds = NO;
  CALayer *mask = swiftUIContentView.layer.mask;
  swiftUIContentView.layer.mask = nil;
  self.layer.mask = mask;

  [self transferVisualPropertiesFromView:swiftUIContentView toView:self];

  [_swiftUIWrapper.hostingView removeFromSuperview];
}

// The view that is used as the receiver for all styling (borders, background,
// etc.). Most of the time, this is just `self`. When a view has a filter like
// `blur` applied, we need to wrap it in a SwiftUI view to render the effect.
// In this case, `effectiveContentView` will be the content view inside the
// SwiftUI wrapper.
- (UIView *)effectiveContentView
{
  if (!ReactNativeFeatureFlags::enableSwiftUIBasedFilters()) {
    return self;
  }

  UIView *effectiveContentView = self;

  if (_useSwiftUIWrapper) {
    if (_swiftUIWrapper == nullptr) {
      _swiftUIWrapper = [RCTSwiftUIContainerViewWrapper new];
      UIView *swiftUIContentView = [[UIView alloc] initWithFrame:self.bounds];
      [_swiftUIWrapper updateContentView:swiftUIContentView];
    }

    UIView *swiftUIContentView = _swiftUIWrapper.contentView;
    if (_swiftUIWrapper.hostingView.superview == nil) {
      [_swiftUIWrapper updateLayoutWithBounds:self.bounds];
      for (UIView *subview in self.subviews) {
        [swiftUIContentView addSubview:subview];
      }
      swiftUIContentView.clipsToBounds = self.clipsToBounds;
      self.clipsToBounds = NO;
      CALayer *mask = self.layer.mask;
      self.layer.mask = nil;
      swiftUIContentView.layer.mask = mask;
      [self addSubview:_swiftUIWrapper.hostingView];

      [self transferVisualPropertiesFromView:self toView:swiftUIContentView];
    }

    effectiveContentView = swiftUIContentView;
  } else {
    [self _detachSwiftUIWrapper];
  }

  return effectiveContentView;
}

// This UIView is the UIView that holds all subviews. It is sometimes not self
// because we want to render "overflow ink" that extends beyond the bounds of
// the view and is not affected by clipping.
- (UIView *)currentContainerView
{
  UIView *effectiveContentView = self.effectiveContentView;

  if (_useCustomContainerView) {
    if (!_containerView) {
      _containerView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, self.bounds.size.width, self.bounds.size.height)];
      for (UIView *subview in effectiveContentView.subviews) {
        [_containerView addSubview:subview];
      }
      _containerView.clipsToBounds = effectiveContentView.clipsToBounds;
      effectiveContentView.clipsToBounds = NO;
      _containerView.layer.mask = effectiveContentView.layer.mask;
      effectiveContentView.layer.mask = nil;
      [effectiveContentView addSubview:_containerView];
    }

    effectiveContentView = _containerView;
  } else {
    if (_containerView) {
      // Put the children back below the layers this view draws itself (box
      // shadows, outlines), where they sit when no container is used.
      // `insertSubview:atIndex:` counts sublayers, so appending them after
      // those layers would shift every later mount by one.
      NSArray<UIView *> *subviews = _containerView.subviews;
      for (NSUInteger index = 0; index < subviews.count; index++) {
        [effectiveContentView insertSubview:subviews[index] atIndex:index];
      }
      effectiveContentView.clipsToBounds = _containerView.clipsToBounds;
      effectiveContentView.layer.mask = _containerView.layer.mask;
      [_containerView removeFromSuperview];
      _containerView = nil;
    }
  }
  return effectiveContentView;
}

// A shadow without a `shadowPath` is rendered from the layer's pixels, offscreen
// on every frame. A view without a background often only carries the shadow for
// a single child that holds the background, the corner radii and
// `overflow: 'hidden'` (`overflow` on the view itself would clip the shadow).
// Then the view's pixels are exactly the child's rounded rect, which can be the
// shadow path. Returns NULL (falling back to a pixel-based shadow) unless
// nothing else could contribute to the shadow. Decides from props rather than
// from layers, which `_invalidateLayer` may not have built yet.
- (CGPathRef)_copyShadowPathFromCoveringChild CF_RETURNS_RETAINED
{
  // Subclasses can draw their own content and don't refresh the path when the
  // child changes.
  if (![self isMemberOfClass:[RCTViewComponentView class]] || self.effectiveContentView != self ||
      _containerView != nil || self.subviews.count != 1) {
    return NULL;
  }

  // Cheap checks of the child first: they change while it animates.
  UIView *subview = self.subviews.firstObject;
  if (![subview isMemberOfClass:[RCTViewComponentView class]]) {
    return NULL;
  }
  RCTViewComponentView *child = (RCTViewComponentView *)subview;
  CALayer *childLayer = child.layer;
  if (child.hidden || childLayer.opacity < 1 || !CATransform3DIsIdentity(childLayer.transform) ||
      !child.clipsToBounds || child->_containerView != nil || !CGRectEqualToRect(child.frame, self.bounds) ||
      childLayer.shadowOpacity > 0 || child.effectiveContentView != child ||
      CGColorGetAlpha([child->_backgroundColor resolvedColorWithTraitCollection:child.traitCollection].CGColor) <=
          0.999) {
    return NULL;
  }

  const auto borderMetrics = _props->resolveBorderMetrics(_layoutMetrics);
  const auto &borderWidths = borderMetrics.borderWidths;
  if (_props->outlineWidth != 0 || !_props->boxShadow.empty() || !_props->backgroundImage.empty() ||
      !_props->filter.empty() || borderWidths.left != 0 || borderWidths.top != 0 || borderWidths.right != 0 ||
      borderWidths.bottom != 0 ||
      CGColorGetAlpha([_backgroundColor resolvedColorWithTraitCollection:self.traitCollection].CGColor) > 0) {
    return NULL;
  }

  const auto childBorderMetrics = child->_props->resolveBorderMetrics(child->_layoutMetrics);
  const RCTCornerInsets cornerInsets =
      RCTGetCornerInsets(RCTCornerRadiiFromBorderRadii(childBorderMetrics.borderRadii), UIEdgeInsetsZero);
  return RCTPathCreateWithRoundedRect(child.frame, cornerInsets, nil, NO);
}

// Updates the shadow path of a view whose shadow may come from its covering
// child, after its children or that child changed.
- (void)_updateShadowPathFromCoveringChild
{
  CALayer *layer = self.layer;
  // A subclass may set a shadow path of its own.
  if (![self isMemberOfClass:[RCTViewComponentView class]] || layer.shadowOpacity <= 0 ||
      CGColorGetAlpha(layer.shadowColor) <= 0 ||
      CGColorGetAlpha([_backgroundColor resolvedColorWithTraitCollection:self.traitCollection].CGColor) > 0.999) {
    return;
  }
  CGPathRef childShadowPath = [self _copyShadowPathFromCoveringChild];
  layer.shadowPath = childShadowPath;
  CGPathRelease(childShadowPath);
}

// Lets the parent re-check whether this view still gives its shadow its shape.
- (void)_updateSuperviewShadowPath
{
  UIView *superview = self.superview;
  if ([superview isMemberOfClass:[RCTViewComponentView class]] && superview.layer.shadowOpacity > 0) {
    [(RCTViewComponentView *)superview _updateShadowPathFromCoveringChild];
  }
}

// Keep `layerColorsDifferBetweenTraitCollection:andTraitCollection:` in sync with the colors used here.
- (void)invalidateLayer
{
  // Mounting can run outside UIKit callbacks, where the current traits may
  // differ from the view's. Converting dynamic colors to CGColor uses the
  // current traits, including in helpers that draw gradients and box shadows.
  [self.traitCollection performAsCurrentTraitCollection:^{
    [self _invalidateLayer];
  }];
  // The background color or the corners may have changed.
  [self _updateSuperviewShadowPath];
}

- (void)_invalidateLayer
{
  CALayer *layer = self.effectiveContentView.layer;

  if (CGSizeEqualToSize(layer.bounds.size, CGSizeZero)) {
    // Unlike a background color, a filled path isn't clipped to the layer's bounds.
    if ([_backgroundColorLayer isKindOfClass:[CAShapeLayer class]]) {
      ((CAShapeLayer *)_backgroundColorLayer).path = nil;
    }
    return;
  }

  const auto borderMetrics = _props->resolveBorderMetrics(_layoutMetrics);
  const bool hasLayersToKeep =
      _props->outlineWidth != 0 || !_props->boxShadow.empty() || !_props->backgroundImage.empty();
  BOOL canKeepLayers = NO;
  if (hasLayersToKeep) {
    if (_layerInputs) {
      // A trait change that doesn't change any layer color (such as the private vibrancy trait on
      // iOS 26+ when the View joins a window) doesn't need new layers.
      canKeepLayers = _layerInputs->traitCollection != nil &&
          (![self.traitCollection hasDifferentColorAppearanceComparedToTraitCollection:_layerInputs->traitCollection] ||
           ![self layerColorsDifferBetweenTraitCollection:_layerInputs->traitCollection
                                       andTraitCollection:self.traitCollection]);
    } else {
      _layerInputs = std::make_unique<RCTLayerInputs>();
    }
    _layerInputs->traitCollection = self.traitCollection;
  } else {
    _layerInputs.reset();
  }

  // Stage 1. Shadow Path
  BOOL const layerHasShadow = layer.shadowOpacity > 0 && CGColorGetAlpha(layer.shadowColor) > 0;
  if (layerHasShadow) {
    if (CGColorGetAlpha(_backgroundColor.CGColor) > 0.999) {
      // If view has a solid background color, calculate shadow path from border.
      const RCTCornerInsets cornerInsets =
          RCTGetCornerInsets(RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii), UIEdgeInsetsZero);
      CGPathRef shadowPath = RCTPathCreateWithRoundedRect(self.bounds, cornerInsets, nil, NO);
      layer.shadowPath = shadowPath;
      CGPathRelease(shadowPath);
    } else if (CGPathRef childShadowPath = [self _copyShadowPathFromCoveringChild]) {
      // The only content is a child that covers the view with a solid, clipped
      // rounded rect, so the shadow has the child's shape.
      layer.shadowPath = childShadowPath;
      CGPathRelease(childShadowPath);
    } else {
      // Can't accurately calculate box shadow, so fall back to pixel-based shadow.
      layer.shadowPath = nil;

      RCTLogAdvice(
          @"View #%ld of type %@ has a shadow set but cannot calculate "
           "shadow efficiently. Consider setting a solid background color to "
           "fix this or applying the shadow to a more specific component.",
          (long)self.tag,
          [self class]);
    }
  } else {
    layer.shadowPath = nil;
  }

#if !TARGET_OS_TV && defined(__IPHONE_OS_VERSION_MAX_ALLOWED) && \
    __IPHONE_OS_VERSION_MAX_ALLOWED >= 170000 /* __IPHONE_17_0 */
  // Stage 1.5. Cursor / Hover Effects
  if (@available(iOS 17.0, *)) {
    UIHoverStyle *hoverStyle = nil;
    if (_props->cursor == Cursor::Pointer) {
      const RCTCornerInsets cornerInsets =
          RCTGetCornerInsets(RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii), UIEdgeInsetsZero);
#if TARGET_OS_IOS
      // Due to an Apple bug, it seems on iOS, UIShapes made with `[UIShape shapeWithBezierPath:]`
      // evaluate their shape on the superviews' coordinate space. This leads to the hover shape
      // rendering incorrectly on iOS, iOS apps in compatibility mode on visionOS, but not on visionOS.
      // To work around this, for iOS, we can calculate the border path based on `view.frame` (the
      // superview's coordinate space) instead of view.bounds.
      CGPathRef borderPath = RCTPathCreateWithRoundedRect(self.frame, cornerInsets, NULL, NO);
#else // TARGET_OS_VISION
      CGPathRef borderPath = RCTPathCreateWithRoundedRect(self.bounds, cornerInsets, NULL, NO);
#endif
      UIBezierPath *bezierPath = [UIBezierPath bezierPathWithCGPath:borderPath];
      CGPathRelease(borderPath);
      UIShape *shape = [UIShape shapeWithBezierPath:bezierPath];

      hoverStyle = [UIHoverStyle styleWithEffect:[UIHoverAutomaticEffect effect] shape:shape];
    }
    [self setHoverStyle:hoverStyle];
  }
#endif
  // A border Core Animation can draw: one width, one color, solid, equal circular corners.
  const bool isSimpleBorder = borderMetrics.borderColors.isUniform() && borderMetrics.borderWidths.isUniform() &&
      borderMetrics.borderStyles.isUniform() && borderMetrics.borderStyles.left == BorderStyle::Solid &&
      areBorderRadiiCircular(borderMetrics.borderRadii);
  const bool useCoreAnimationBorderRendering =
      isSimpleBorder &&
      (
          // iOS draws borders in front of the content whereas CSS draws them behind
          // the content. For this reason, only use iOS border drawing when clipping
          // or when the border is hidden.
          borderMetrics.borderWidths.left == 0 || self.currentContainerView.clipsToBounds ||
          (colorComponentsFromColor(borderMetrics.borderColors.left).alpha == 0 &&
           (*borderMetrics.borderColors.left).getUIColor() != nullptr));
  // Otherwise a simple border is drawn by `_borderLayer` itself, which sits behind the
  // children. Only borders Core Animation can't draw need a border image.
  const bool useBorderLayerBorder =
      isSimpleBorder && !useCoreAnimationBorderRendering && ReactNativeFeatureFlags::enableIOSViewNativeUniformBorder();

  // background color
  UIColor *backgroundColor = [_backgroundColor resolvedColorWithTraitCollection:self.traitCollection];
  // The reason we sometimes do not set self.layer's backgroundColor is because
  // we want to support non-uniform border radii, which apple does not natively
  // support. To get this behavior we need to create a CGPath in the shape that
  // we want. If we mask self.layer to this path, we would be clipping subviews
  // which we may not want to do. The generalized solution in this case is just
  // create a new layer
  if (useCoreAnimationBorderRendering) {
    [_backgroundColorLayer removeFromSuperlayer];
    _backgroundColorLayer = nil;
    layer.backgroundColor = backgroundColor.CGColor;
  } else {
    layer.backgroundColor = nil;
    if (backgroundColor == nil || CGColorGetAlpha(backgroundColor.CGColor) == 0) {
      // Nothing to paint, so no layer (and no mask for uneven corners) is needed.
      [_backgroundColorLayer removeFromSuperlayer];
      _backgroundColorLayer = nil;
    } else {
      if (!_backgroundColorLayer) {
        _backgroundColorLayer = [CALayer layer];
        _backgroundColorLayer.zPosition = BACKGROUND_COLOR_ZPOSITION;
        CALayer *keptBackgroundImageLayer = _backgroundImageLayers.firstObject;
        if (keptBackgroundImageLayer.superlayer == layer) {
          // Background image layers kept from an earlier pass share its zPosition, so it goes below them.
          [layer insertSublayer:_backgroundColorLayer below:keptBackgroundImageLayer];
        } else {
          [layer addSublayer:_backgroundColorLayer];
        }
      }
      [self shapeLayerToMatchView:_backgroundColorLayer borderMetrics:borderMetrics];
      CALayer *mask = _backgroundColorLayer.mask;
      if ([mask isKindOfClass:[CAShapeLayer class]]) {
        // Fill the mask's shape instead of masking a filled layer to it: a mask makes Core Animation
        // render the layer offscreen, in its own render pass. Only these Views get a shape layer.
        if (![_backgroundColorLayer isKindOfClass:[CAShapeLayer class]]) {
          CAShapeLayer *shapeLayer = [CAShapeLayer layer];
          shapeLayer.zPosition = _backgroundColorLayer.zPosition;
          shapeLayer.frame = _backgroundColorLayer.frame;
          [_backgroundColorLayer.superlayer replaceSublayer:_backgroundColorLayer with:shapeLayer];
          _backgroundColorLayer = shapeLayer;
        }
        CAShapeLayer *shapeLayer = (CAShapeLayer *)_backgroundColorLayer;
        shapeLayer.path = ((CAShapeLayer *)mask).path;
        shapeLayer.mask = nil;
        shapeLayer.cornerRadius = 0;
        shapeLayer.backgroundColor = nil;
        shapeLayer.fillColor = backgroundColor.CGColor;
      } else {
        if ([_backgroundColorLayer isKindOfClass:[CAShapeLayer class]]) {
          ((CAShapeLayer *)_backgroundColorLayer).path = nil;
          ((CAShapeLayer *)_backgroundColorLayer).fillColor = nil;
        }
        _backgroundColorLayer.backgroundColor = backgroundColor.CGColor;
      }
      [_backgroundColorLayer removeAllAnimations];
    }
  }

  // borders
  if (useCoreAnimationBorderRendering) {
    [_borderLayer removeFromSuperlayer];
    _borderLayer = nil;

    layer.borderWidth = (CGFloat)borderMetrics.borderWidths.left;
    UIColor *borderColor = RCTUIColorFromSharedColor(borderMetrics.borderColors.left);
    layer.borderColor = borderColor.CGColor;
    layer.cornerRadius = (CGFloat)borderMetrics.borderRadii.topLeft.horizontal;
    layer.maskedCorners = kRCTAllCorners;
    layer.cornerCurve = CornerCurveFromBorderCurve(borderMetrics.borderCurves.topLeft);
  } else {
    if (!_borderLayer) {
      CAShapeLayer *borderLayer = [CAShapeLayer new];
      borderLayer.zPosition = BACKGROUND_COLOR_ZPOSITION + 1;
      borderLayer.frame = layer.bounds;
      borderLayer.magnificationFilter = kCAFilterNearest;
      [layer addSublayer:borderLayer];
      _borderLayer = borderLayer;
    }

    layer.borderWidth = 0;
    layer.borderColor = nil;
    layer.cornerRadius = 0;
    layer.maskedCorners = kRCTAllCorners;

    if (useBorderLayerBorder) {
      _borderLayer.contents = nil;
      _borderLayer.path = nil;
      // Rounded to the pixel grid, like the border image.
      _borderLayer.borderWidth = RCTRoundPixelValue((CGFloat)borderMetrics.borderWidths.left);
      _borderLayer.borderColor = RCTUIColorFromSharedColor(borderMetrics.borderColors.left).CGColor;
      _borderLayer.cornerRadius = (CGFloat)borderMetrics.borderRadii.topLeft.horizontal;
      _borderLayer.cornerCurve = CornerCurveFromBorderCurve(borderMetrics.borderCurves.topLeft);
      // `_borderLayer` isn't a view's layer, so these changes would animate implicitly.
      [_borderLayer removeAllAnimations];
    } else {
      _borderLayer.borderWidth = 0;
      _borderLayer.borderColor = nil;
      _borderLayer.cornerRadius = 0;

      RCTBorderColors borderColors = RCTCreateRCTBorderColorsFromBorderColors(borderMetrics.borderColors);

      RCTAddContourEffectToLayer(
          _borderLayer,
          RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii),
          borderColors,
          RCTUIEdgeInsetsFromEdgeInsets(borderMetrics.borderWidths),
          RCTBorderStyleFromBorderStyle(borderMetrics.borderStyles.left));
    }
  }

  // outline
  const RCTOutlineLayerInputs outlineInputs{
      .width = _props->outlineWidth,
      .offset = _props->outlineOffset,
      .style = _props->outlineStyle,
      .color = _props->outlineColor,
      .borderRadii = borderMetrics.borderRadii,
      .size = RCTSizeFromCGSize(layer.bounds.size),
  };
  if (canKeepLayers && _props->outlineWidth != 0 && _outlineLayer.superlayer == layer &&
      _layerInputs->outline == outlineInputs) {
    // The outline layer is up to date.
  } else {
    if (_layerInputs) {
      _layerInputs->outline = outlineInputs;
    }
    [_outlineLayer removeFromSuperlayer];
    _outlineLayer = nil;
    if (_props->outlineWidth != 0) {
      if (!_outlineLayer) {
        CAShapeLayer *outlineLayer = [CAShapeLayer new];
        outlineLayer.magnificationFilter = kCAFilterNearest;
        outlineLayer.zPosition = BACKGROUND_COLOR_ZPOSITION + 2;

        [layer addSublayer:outlineLayer];
        _outlineLayer = outlineLayer;
      }
      _outlineLayer.frame = CGRectInset(
          layer.bounds, -_props->outlineOffset - _props->outlineWidth, -_props->outlineOffset - _props->outlineWidth);

      // Core Animation borders can only draw solid contours with one radius, so dotted and dashed
      // outlines and uneven corners go through RCTAddContourEffectToLayer, the same way such borders
      // do. So does a rounded outline off the pixel grid, since the image snaps its edges to pixels.
      const Float borderRadius = borderMetrics.borderRadii.topLeft.horizontal;
      if (_props->outlineStyle == OutlineStyle::Solid && areBorderRadiiCircular(borderMetrics.borderRadii) &&
          (borderRadius == 0 ||
           (RCTRoundPixelValue(_props->outlineWidth) == _props->outlineWidth &&
            RCTRoundPixelValue(_props->outlineOffset) == _props->outlineOffset))) {
        UIColor *outlineColor = RCTUIColorFromSharedColor(_props->outlineColor);
        _outlineLayer.borderWidth = _props->outlineWidth;
        _outlineLayer.borderColor = outlineColor.CGColor;
        // The outer radius of the outline image (RCTCreateOutlineCornerRadiiFromBorderRadii), with its
        // circular corners.
        _outlineLayer.cornerRadius =
            borderRadius == 0 ? 0 : MAX(0, borderRadius + _props->outlineWidth + _props->outlineOffset);
        _outlineLayer.cornerCurve = kCACornerCurveCircular;
        [_outlineLayer removeAllAnimations];
      } else {
        UIColor *outlineColor = RCTUIColorFromSharedColor(_props->outlineColor);

        RCTAddContourEffectToLayer(
            _outlineLayer,
            RCTCreateOutlineCornerRadiiFromBorderRadii(
                borderMetrics.borderRadii, _props->outlineWidth, _props->outlineOffset),
            RCTBorderColors{outlineColor, outlineColor, outlineColor, outlineColor},
            UIEdgeInsets{_props->outlineWidth, _props->outlineWidth, _props->outlineWidth, _props->outlineWidth},
            RCTBorderStyleFromOutlineStyle(_props->outlineStyle));
      }
    }
  }

  // filter
  [_filterLayer removeFromSuperlayer];
  _filterLayer = nil;
  if (_swiftUIWrapper != nullptr) {
    [_swiftUIWrapper beginFilterUpdates];
    [_swiftUIWrapper resetStyles];
  }
  self.layer.opacity = (float)_props->opacity;
  if (!_props->filter.empty()) {
    float multiplicativeBrightness = 1;
    bool hasBrightnessFilter = false;
    for (const auto &primitive : _props->filter) {
      if (primitive.type == FilterType::DropShadow) {
        if (_swiftUIWrapper != nullptr && std::holds_alternative<DropShadowParams>(primitive.parameters)) {
          const auto &dropShadowParams = std::get<DropShadowParams>(primitive.parameters);
          UIColor *shadowColor = RCTUIColorFromSharedColor(dropShadowParams.color);
          [_swiftUIWrapper addDropShadow:@(dropShadowParams.standardDeviation)
                                       x:@(dropShadowParams.offsetX)
                                       y:@(dropShadowParams.offsetY)
                                   color:shadowColor];
        }
      } else if (std::holds_alternative<Float>(primitive.parameters)) {
        if (primitive.type == FilterType::Brightness) {
          multiplicativeBrightness *= std::get<Float>(primitive.parameters);
          hasBrightnessFilter = true;
        } else if (primitive.type == FilterType::Opacity) {
          self.layer.opacity *= std::get<Float>(primitive.parameters);
        } else if (primitive.type == FilterType::Blur) {
          if (_swiftUIWrapper != nullptr) {
            Float blurRadius = std::get<Float>(primitive.parameters);
            [_swiftUIWrapper addBlurRadius:@(blurRadius)];
          }
        } else if (primitive.type == FilterType::Grayscale) {
          if (_swiftUIWrapper != nullptr) {
            Float grayscale = std::get<Float>(primitive.parameters);
            [_swiftUIWrapper addGrayscale:@(grayscale)];
          }
        } else if (primitive.type == FilterType::Saturate) {
          if (_swiftUIWrapper != nullptr) {
            Float saturation = std::get<Float>(primitive.parameters);
            [_swiftUIWrapper addSaturation:@(saturation)];
          }
        } else if (primitive.type == FilterType::Contrast) {
          if (_swiftUIWrapper != nullptr) {
            Float contrast = std::get<Float>(primitive.parameters);
            [_swiftUIWrapper addContrast:@(contrast)];
          }
        } else if (primitive.type == FilterType::HueRotate) {
          if (_swiftUIWrapper != nullptr) {
            Float hueRotateDegrees = std::get<Float>(primitive.parameters);
            [_swiftUIWrapper addHueRotate:@(hueRotateDegrees)];
          }
        }
      }
    }

    if (hasBrightnessFilter) {
      _filterLayer = [CALayer layer];
      [self shapeLayerToMatchView:_filterLayer borderMetrics:borderMetrics];
      _filterLayer.compositingFilter = @"multiplyBlendMode";
      _filterLayer.backgroundColor = [UIColor colorWithRed:multiplicativeBrightness
                                                     green:multiplicativeBrightness
                                                      blue:multiplicativeBrightness
                                                     alpha:self.layer.opacity]
                                         .CGColor;
      // So that this layer is always above any potential sublayers this view may
      // add
      _filterLayer.zPosition = CGFLOAT_MAX;
      [layer addSublayer:_filterLayer];
    }
  }
  if (_swiftUIWrapper != nullptr) {
    [_swiftUIWrapper commitFilterUpdates];
  }

  // background image
  const RCTBackgroundImageLayerInputs backgroundImageInputs{
      .backgroundImage = _props->backgroundImage,
      .backgroundSize = _props->backgroundSize,
      .backgroundPosition = _props->backgroundPosition,
      .backgroundRepeat = _props->backgroundRepeat,
      .borderRadii = borderMetrics.borderRadii,
      .borderCurves = borderMetrics.borderCurves,
      .paddingFrame = _layoutMetrics.getPaddingFrame(),
      .size = RCTSizeFromCGSize(self.layer.bounds.size),
  };
  // A url image may finish loading later, so layers for url images are always built again.
  const bool hasURLBackgroundImage = std::ranges::any_of(_props->backgroundImage, [](const auto &backgroundImage) {
    return std::holds_alternative<URLBackgroundImage>(backgroundImage);
  });
  if (canKeepLayers && !hasURLBackgroundImage && !_props->backgroundImage.empty() && _backgroundImageLayers.count > 0 &&
      RCTLayersAreSublayersOf(_backgroundImageLayers, layer) &&
      _layerInputs->backgroundImage == backgroundImageInputs) {
    // The background image layers are up to date.
  } else {
    if (_layerInputs) {
      _layerInputs->backgroundImage = backgroundImageInputs;
    }
    [self clearExistingBackgroundImageLayers];
    if (!_props->backgroundImage.empty()) {
      const auto borderMetricsBI = _props->resolveBorderMetrics(_layoutMetrics);

      // background-origin: padding-box
      CGRect backgroundPositioningArea = RCTCGRectFromRect(_layoutMetrics.getPaddingFrame());
      // background-clip: border-box
      CGRect backgroundPaintingArea = self.layer.bounds;

      size_t imageIndex = _props->backgroundImage.size() - 1;
      // iterate in reverse to match CSS specification
      for (const auto &backgroundImage : std::ranges::reverse_view(_props->backgroundImage)) {
        BackgroundSize backgroundSize = BackgroundSizeLengthPercentage{};
        if (!_props->backgroundSize.empty()) {
          backgroundSize = _props->backgroundSize[imageIndex % _props->backgroundSize.size()];
        }

        BackgroundPosition backgroundPosition;
        if (!_props->backgroundPosition.empty()) {
          backgroundPosition = _props->backgroundPosition[imageIndex % _props->backgroundPosition.size()];
        }

        BackgroundRepeat backgroundRepeat;
        if (!_props->backgroundRepeat.empty()) {
          backgroundRepeat = _props->backgroundRepeat[imageIndex % _props->backgroundRepeat.size()];
        }

        CGSize itemIntrinsicSize = backgroundPositioningArea.size;
        BOOL itemHasIntrinsicRatio = NO;
        UIImage *urlImage = nil;
        if (const auto *urlBackgroundImage = std::get_if<URLBackgroundImage>(&backgroundImage)) {
          urlImage = [_backgroundImageURLLoader imageForURI:urlBackgroundImage->uri];
          // Bundled assets send their natural size in layout units. A plain url
          // has none, so use the size of the decoded image.
          if (urlBackgroundImage->intrinsicWidth > 0 && urlBackgroundImage->intrinsicHeight > 0) {
            itemIntrinsicSize = CGSizeMake(urlBackgroundImage->intrinsicWidth, urlBackgroundImage->intrinsicHeight);
            itemHasIntrinsicRatio = YES;
          } else if (urlImage != nil) {
            itemIntrinsicSize = urlImage.size;
            itemHasIntrinsicRatio = YES;
          }
        }

        CGSize backgroundImageSize = [RCTBackgroundImageUtils calculateBackgroundImageSize:backgroundPositioningArea
                                                                         itemIntrinsicSize:itemIntrinsicSize
                                                                     itemHasIntrinsicRatio:itemHasIntrinsicRatio
                                                                            backgroundSize:backgroundSize
                                                                          backgroundRepeat:backgroundRepeat];

        CALayer *itemLayer = nil;

        if (std::holds_alternative<ConicGradient>(backgroundImage)) {
          const auto &conicGradient = std::get<ConicGradient>(backgroundImage);
          itemLayer = [RCTConicGradient gradientLayerWithSize:backgroundImageSize gradient:conicGradient];
        } else if (std::holds_alternative<LinearGradient>(backgroundImage)) {
          const auto &linearGradient = std::get<LinearGradient>(backgroundImage);
          itemLayer = [RCTLinearGradient gradientLayerWithSize:backgroundImageSize gradient:linearGradient];
        } else if (std::holds_alternative<RadialGradient>(backgroundImage)) {
          const auto &radialGradient = std::get<RadialGradient>(backgroundImage);
          itemLayer = [RCTRadialGradient gradientLayerWithSize:backgroundImageSize gradient:radialGradient];
        } else if (urlImage != nil) {
          itemLayer = [RCTBackgroundImageUtils createURLImageLayerWithImage:urlImage size:backgroundImageSize];
        }

        if (itemLayer != nil) {
          CALayer *backgroundImageLayer =
              [RCTBackgroundImageUtils createBackgroundImageLayerWithSize:backgroundPositioningArea
                                                             paintingArea:backgroundPaintingArea
                                                                 itemSize:backgroundImageSize
                                                       backgroundPosition:backgroundPosition
                                                         backgroundRepeat:backgroundRepeat
                                                                itemLayer:itemLayer];
          [self shapeLayerToMatchView:backgroundImageLayer borderMetrics:borderMetricsBI];
          backgroundImageLayer.masksToBounds = YES;
          backgroundImageLayer.zPosition = BACKGROUND_COLOR_ZPOSITION;
          [layer addSublayer:backgroundImageLayer];
          [_backgroundImageLayers addObject:backgroundImageLayer];
        }

        imageIndex--;
      }
    }
  }

  // box shadow
  // A border drawn by RCTAddContourEffectToLayer, as an image or a dashed path, has circular
  // corners whatever the border curve. A ring touching it has to be circular too: a continuous
  // inset ring leaves a gap where the background shows, and a continuous outset ring covers part
  // of the border.
  const bool hasCircularCornerBorder = !useCoreAnimationBorderRendering && !useBorderLayerBorder &&
      !(borderMetrics.borderWidths.isUniform() && borderMetrics.borderWidths.left == 0);
  const RCTBoxShadowLayerInputs boxShadowInputs{
      .boxShadow = _props->boxShadow,
      .borderRadii = borderMetrics.borderRadii,
      .borderWidths = borderMetrics.borderWidths,
      .borderCurves = borderMetrics.borderCurves,
      .circularCorners = hasCircularCornerBorder,
      .size = RCTSizeFromCGSize(self.layer.bounds.size),
  };
  if (canKeepLayers && !_props->boxShadow.empty() && _boxShadowLayers.count == _props->boxShadow.size() &&
      RCTLayersAreSublayersOf(_boxShadowLayers, layer) && _layerInputs->boxShadow == boxShadowInputs) {
    // The box shadow layers are up to date.
  } else {
    if (_layerInputs) {
      _layerInputs->boxShadow = boxShadowInputs;
    }
    for (CALayer *boxShadowLayer in _boxShadowLayers) {
      [boxShadowLayer removeFromSuperlayer];
    }
    [_boxShadowLayers removeAllObjects];
    if (!_props->boxShadow.empty()) {
      if (!_boxShadowLayers) {
        _boxShadowLayers = [NSMutableArray new];
      }
      const CALayerCornerCurve shadowCornerCurve = hasCircularCornerBorder
          ? kCACornerCurveCircular
          : CornerCurveFromBorderCurve(borderMetrics.borderCurves.topLeft);
      for (auto it = _props->boxShadow.rbegin(); it != _props->boxShadow.rend(); ++it) {
        CALayer *shadowLayer = RCTGetBoxShadowLayerWithCornerCurve(
            *it,
            RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii),
            RCTUIEdgeInsetsFromEdgeInsets(borderMetrics.borderWidths),
            self.layer.bounds.size,
            shadowCornerCurve);
        // Below the border and the children, as CSS paints box shadows
        // (https://drafts.csswg.org/css-backgrounds-3/#shadow-layers). Outset shadows sit above the
        // background, unlike CSS, but are masked to outside the border box.
        shadowLayer.zPosition = BACKGROUND_COLOR_ZPOSITION + 0.5;
        [layer addSublayer:shadowLayer];
        [_boxShadowLayers addObject:shadowLayer];
      }
    }
  }

  // clipping
  self.currentContainerView.layer.mask = nil;
  if (_hasRoundedImageViews && !self.currentContainerView.clipsToBounds) {
    for (UIView *subview in self.currentContainerView.subviews) {
      if ([subview isKindOfClass:[UIImageView class]]) {
        subview.layer.mask = nil;
        RCTRestoreImageViewCornerRadius(subview);
      }
    }
    _hasRoundedImageViews = NO;
  }
  if (self.currentContainerView.clipsToBounds) {
    BOOL clipToPaddingBox = ReactNativeFeatureFlags::enableIOSViewClipToPaddingBox();
    // Matches the curve of a border drawn as an image, which is always circular.
    const CALayerCornerCurve clipCornerCurve = hasCircularCornerBorder
        ? kCACornerCurveCircular
        : CornerCurveFromBorderCurve(borderMetrics.borderCurves.topLeft);
    CGFloat maskedRadius = 0;
    CACornerMask maskedCorners = kRCTAllCorners;
    if (!clipToPaddingBox) {
      if (areBorderRadiiCircular(borderMetrics.borderRadii)) {
        self.currentContainerView.layer.cornerRadius = borderMetrics.borderRadii.topLeft.horizontal;
        self.currentContainerView.layer.maskedCorners = kRCTAllCorners;
        self.currentContainerView.layer.cornerCurve = clipCornerCurve;
      } else if (RCTGetMaskedCorners(borderMetrics.borderRadii, self.bounds.size, &maskedRadius, &maskedCorners)) {
        self.currentContainerView.layer.cornerRadius = maskedRadius;
        self.currentContainerView.layer.maskedCorners = maskedCorners;
        self.currentContainerView.layer.cornerCurve = kCACornerCurveCircular;
      } else {
        CALayer *maskLayer =
            [self createMaskLayer:self.bounds
                     cornerInsets:RCTGetCornerInsets(
                                      RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii), UIEdgeInsetsZero)];
        self.currentContainerView.layer.mask = maskLayer;
        self.currentContainerView.layer.cornerRadius = 0;
        self.currentContainerView.layer.maskedCorners = kRCTAllCorners;
      }

      BOOL hasBorder = !borderMetrics.borderWidths.isUniform() || borderMetrics.borderWidths.left != 0;
      // With one border width and four equal circular corners, the image's shape is a rounded rect
      // with the radius less the border width. A corner radius clips the image view's contents
      // without the offscreen render pass a mask takes.
      BOOL clipsImagesWithCornerRadius =
          borderMetrics.borderWidths.isUniform() && areBorderRadiiCircular(borderMetrics.borderRadii);
      CGFloat imageCornerRadius =
          MAX(0, (CGFloat)borderMetrics.borderRadii.topLeft.horizontal - (CGFloat)borderMetrics.borderWidths.left);
      for (UIView *subview in self.currentContainerView.subviews) {
        if ([subview isKindOfClass:[UIImageView class]]) {
          // Without a border, the container already clips an image view that covers it to this shape.
          // A mask would only make Core Animation render the image offscreen.
          // The outset allows for rounding errors in the frame.
          CGRect imageFrame = CGRectInset(subview.frame, -0.01, -0.01);
          if (!hasBorder && CGRectContainsRect(imageFrame, self.currentContainerView.bounds)) {
            subview.layer.mask = nil;
            RCTRestoreImageViewCornerRadius(subview);
            continue;
          }

          // Core Animation limits a corner radius to half the shorter side, where the mask keeps it,
          // so a larger one would draw a different shape.
          CGSize imageSize = subview.bounds.size;
          if (clipsImagesWithCornerRadius && 2 * imageCornerRadius <= MIN(imageSize.width, imageSize.height) + 0.01) {
            RCTRoundImageView(subview, imageCornerRadius);
            _hasRoundedImageViews = YES;
            continue;
          }
          RCTRestoreImageViewCornerRadius(subview);

          RCTCornerInsets cornerInsets = RCTGetCornerInsets(
              RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii),
              RCTUIEdgeInsetsFromEdgeInsets(borderMetrics.borderWidths));

          // If the subview is an image view, we have to apply the mask directly to the image view's layer,
          // otherwise the image might overflow with the border radius.
          subview.layer.mask = [self createMaskLayer:subview.bounds cornerInsets:cornerInsets];
        }
      }
    } else if (
        !areBorderRadiiCircular(borderMetrics.borderRadii) && borderMetrics.borderWidths.isUniform() &&
        borderMetrics.borderWidths.left == 0 &&
        RCTGetMaskedCorners(borderMetrics.borderRadii, self.bounds.size, &maskedRadius, &maskedCorners)) {
      // Without a border, the padding box is the border box.
      self.currentContainerView.layer.cornerRadius = maskedRadius;
      self.currentContainerView.layer.maskedCorners = maskedCorners;
      self.currentContainerView.layer.cornerCurve = kCACornerCurveCircular;
    } else if (
        !borderMetrics.borderWidths.isUniform() || borderMetrics.borderWidths.left != 0 ||
        !areBorderRadiiCircular(borderMetrics.borderRadii)) {
      CALayer *maskLayer = [self createMaskLayer:RCTCGRectFromRect(_layoutMetrics.getPaddingFrame())
                                    cornerInsets:RCTGetCornerInsets(
                                                     RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii),
                                                     RCTUIEdgeInsetsFromEdgeInsets(borderMetrics.borderWidths))];
      self.currentContainerView.layer.mask = maskLayer;
      self.currentContainerView.layer.cornerRadius = 0;
      self.currentContainerView.layer.maskedCorners = kRCTAllCorners;
    } else {
      self.currentContainerView.layer.cornerRadius = borderMetrics.borderRadii.topLeft.horizontal;
      self.currentContainerView.layer.maskedCorners = kRCTAllCorners;
      self.currentContainerView.layer.cornerCurve = clipCornerCurve;
    }
  }
}

// Shapes the given layer to match the shape of this View's layer. This is
// basically just accounting for size, position, and border radius.
- (void)shapeLayerToMatchView:(CALayer *)layer borderMetrics:(BorderMetrics)borderMetrics
{
  // Bounds is needed here to account for scaling transforms properly and ensure
  // we do not scale twice
  layer.frame = CGRectMake(0, 0, self.layer.bounds.size.width, self.layer.bounds.size.height);
  CGFloat maskedRadius = 0;
  CACornerMask maskedCorners = kRCTAllCorners;
  if (areBorderRadiiCircular(borderMetrics.borderRadii)) {
    layer.mask = nil;
    layer.cornerRadius = borderMetrics.borderRadii.topLeft.horizontal;
    layer.maskedCorners = kRCTAllCorners;
    layer.cornerCurve = CornerCurveFromBorderCurve(borderMetrics.borderCurves.topLeft);
  } else if (RCTGetMaskedCorners(borderMetrics.borderRadii, self.bounds.size, &maskedRadius, &maskedCorners)) {
    // Same shape as the mask path below, without the offscreen pass a mask costs.
    layer.mask = nil;
    layer.cornerRadius = maskedRadius;
    layer.maskedCorners = maskedCorners;
    layer.cornerCurve = kCACornerCurveCircular;
  } else {
    CAShapeLayer *maskLayer = [self
        createMaskLayer:self.bounds
           cornerInsets:RCTGetCornerInsets(RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii), UIEdgeInsetsZero)];
    layer.mask = maskLayer;
    layer.cornerRadius = 0;
  }
}

- (CAShapeLayer *)createMaskLayer:(CGRect)bounds cornerInsets:(RCTCornerInsets)cornerInsets
{
  CGPathRef path = RCTPathCreateWithRoundedRect(bounds, cornerInsets, nil, NO);
  CAShapeLayer *maskLayer = [CAShapeLayer layer];
  maskLayer.path = path;
  CGPathRelease(path);
  return maskLayer;
}

- (void)setBackgroundImageManager:(std::shared_ptr<ImageManager>)imageManager
{
  _imageManager = std::move(imageManager);
}

- (void)updateBackgroundImageURLRequests
{
  bool hasURLBackgroundImage = std::ranges::any_of(_props->backgroundImage, [](const auto &backgroundImage) {
    return std::holds_alternative<URLBackgroundImage>(backgroundImage);
  });
  if (!hasURLBackgroundImage || !_imageManager) {
    // Releasing it cancels all loads
    _backgroundImageURLLoader = nil;
    return;
  }

  if (_backgroundImageURLLoader == nil) {
    __weak RCTViewComponentView *weakSelf = self;
    _backgroundImageURLLoader = [[RCTBackgroundImageURLLoader alloc] initWithImageManager:_imageManager
                                                                                   onLoad:^{
                                                                                     [weakSelf invalidateLayer];
                                                                                   }];
  }

  const auto &eventTarget = _eventEmitter ? _eventEmitter->getEventTarget() : nullptr;
  [_backgroundImageURLLoader loadBackgroundImages:_props->backgroundImage
                                        surfaceId:eventTarget ? eventTarget->getSurfaceId() : -1];
}

- (void)clearExistingBackgroundImageLayers
{
  if (_backgroundImageLayers == nil) {
    _backgroundImageLayers = [NSMutableArray new];
    return;
  }
  for (CALayer *backgroundImageLayer in _backgroundImageLayers) {
    [backgroundImageLayer removeFromSuperlayer];
  }
  [_backgroundImageLayers removeAllObjects];
}

#pragma mark - Accessibility

- (NSObject *)accessibilityElement
{
  return self;
}

- (void)didMoveToSuperview
{
  // At this point we are guaranteed to have subviews, if we are going to have them
  if (ReactNativeFeatureFlags::enableAccessibilityOrder()) {
    [self updateAccessibilityElements];
  }
}

- (void)updateAccessibilityElements
{
  if ([_accessibilityOrderNativeIDs count] == 0) {
    self.accessibilityElements = nil;
    return;
  }

  NSMutableDictionary<NSString *, UIView *> *nativeIdToView = [NSMutableDictionary new];
  [RCTViewComponentView collectAccessibilityElements:self
                                      intoDictionary:nativeIdToView
                                           nativeIds:_accessibilityOrderNativeIDs];

  NSMutableArray *accessibilityElements = [NSMutableArray new];
  for (const auto &childId : _props->accessibilityOrder) {
    NSString *nsStringChildId = RCTNSStringFromString(childId);

    UIView *viewWithMatchingNativeId = [nativeIdToView objectForKey:nsStringChildId];
    if (viewWithMatchingNativeId != nil) {
      [accessibilityElements addObject:viewWithMatchingNativeId];
    }
  }

  self.accessibilityElements = accessibilityElements;
}

+ (void)collectAccessibilityElements:(UIView *)view
                      intoDictionary:(NSMutableDictionary<NSString *, UIView *> *)dict
                           nativeIds:(NSSet<NSString *> *)nativeIds
{
  for (UIView *subview in view.subviews) {
    if ([subview isKindOfClass:[RCTViewComponentView class]] &&
        [nativeIds containsObject:((RCTViewComponentView *)subview).nativeId]) {
      [dict setObject:subview forKey:((RCTViewComponentView *)subview).nativeId];
    }
    [RCTViewComponentView collectAccessibilityElements:subview intoDictionary:dict nativeIds:nativeIds];
  }
}

static NSString *RCTRecursiveAccessibilityLabel(UIView *view)
{
  // Result string is initialized lazily to prevent useless but costly allocations.
  NSMutableString *result = nil;
  for (UIView *subview in view.subviews) {
    // Skip subviews that have accessibilityElementsHidden set to YES
    if (subview.accessibilityElementsHidden) {
      continue;
    }
    NSString *label = subview.accessibilityLabel;
    if (!label) {
      label = RCTRecursiveAccessibilityLabel(subview);
    }
    if (label && label.length > 0) {
      if (result == nil) {
        result = [NSMutableString string];
      }
      if (result.length > 0) {
        [result appendString:@", "];
      }
      [result appendString:label];
    }
  }
  return result;
}

- (NSString *)accessibilityLabel
{
  NSString *label = super.accessibilityLabel;
  if (label) {
    return label;
  }

  if (self.isAccessibilityElement) {
    return RCTRecursiveAccessibilityLabel(self.currentContainerView);
  }
  return nil;
}

- (NSString *)accessibilityLabelForCoopting
{
  return super.accessibilityLabel;
}

- (BOOL)wantsToCooptLabel
{
  return !super.accessibilityLabel && super.isAccessibilityElement;
}

- (BOOL)canBecomeFocused
{
#if !TARGET_OS_TV
  return _focusable || RCTViewIsInteractiveAccessibilityElement(self, static_cast<const ViewProps &>(*_props));
#else
  return _focusable;
#endif
}

- (BOOL)isAccessibilityElement
{
  if (self.contentView != nil) {
    return self.contentView.isAccessibilityElement;
  }

  return [super isAccessibilityElement];
}

- (NSString *)accessibilityValue
{
  const auto &props = static_cast<const ViewProps &>(*_props);
  const auto accessibilityState = props.accessibilityState.value_or(AccessibilityState{});

  // Handle Switch.
  if ((self.accessibilityTraits & AccessibilityTraitSwitch) == AccessibilityTraitSwitch) {
    if (accessibilityState.checked == AccessibilityState::Checked) {
      return @"1";
    } else if (accessibilityState.checked == AccessibilityState::Unchecked) {
      return @"0";
    }
  }

  NSMutableArray *valueComponents = [NSMutableArray new];
  NSString *roleString = (props.role.value_or(Role::None) != Role::None)
      ? [NSString stringWithUTF8String:toString(*props.role).c_str()]
      : [NSString stringWithUTF8String:props.accessibilityRole.c_str()];

  // In iOS, checkbox and radio buttons aren't recognized as traits. However,
  // because our apps use checkbox and radio buttons often, we should announce
  // these to screenreader users.  (They should already be familiar with them
  // from using web).
  if ([roleString isEqualToString:@"checkbox"]) {
    [valueComponents addObject:RCTLocalizedString("checkbox", "checkable interactive control")];
  }

  if ([roleString isEqualToString:@"radio"]) {
    [valueComponents
        addObject:
            RCTLocalizedString(
                "radio button",
                "a checkable input that when associated with other radio buttons, only one of which can be checked at a time")];
  }

  // Handle states which haven't already been handled.
  if (accessibilityState.checked == AccessibilityState::Checked) {
    [valueComponents
        addObject:RCTLocalizedString("checked", "a checkbox, radio button, or other widget which is checked")];
  }
  if (accessibilityState.checked == AccessibilityState::Unchecked) {
    [valueComponents
        addObject:RCTLocalizedString("unchecked", "a checkbox, radio button, or other widget which is unchecked")];
  }
  if (accessibilityState.checked == AccessibilityState::Mixed) {
    [valueComponents
        addObject:RCTLocalizedString(
                      "mixed", "a checkbox, radio button, or other widget which is both checked and unchecked")];
  }
  if (const auto expanded = accessibilityState.expanded; expanded.has_value()) {
    if (expanded.value()) {
      [valueComponents addObject:RCTLocalizedString(
                                     "expanded", "a menu, dialog, accordian panel, or other widget which is expanded")];
    } else {
      [valueComponents
          addObject:RCTLocalizedString(
                        "collapsed", "a menu, dialog, accordian panel, or other widget which is collapsed")];
    }
  }

  if (accessibilityState.busy) {
    [valueComponents addObject:RCTLocalizedString("busy", "an element currently being updated or modified")];
  }

  // Using super.accessibilityValue:
  // 1. to access the value that is set to accessibilityValue in updateProps
  // 2. can't access from self.accessibilityElement because it resolves to self
  if (super.accessibilityValue) {
    [valueComponents addObject:super.accessibilityValue];
  }

  if (valueComponents.count > 0) {
    return [valueComponents componentsJoinedByString:@", "];
  }

  return nil;
}

#pragma mark - Accessibility Events

- (BOOL)shouldGroupAccessibilityChildren
{
  return YES;
}

- (NSArray<UIAccessibilityCustomAction *> *)accessibilityCustomActions
{
  const auto &accessibilityActions = _props->accessibilityActions;

  if (accessibilityActions.empty()) {
    return nil;
  }

  NSMutableArray<UIAccessibilityCustomAction *> *customActions = [NSMutableArray array];
  for (const auto &accessibilityAction : accessibilityActions) {
    NSString *actionName = RCTNSStringFromString(accessibilityAction.name);
    NSString *actionLabel = actionName;

    if (accessibilityAction.label.has_value()) {
      actionLabel = RCTNSStringFromString(accessibilityAction.label.value());
    }

    [customActions
        addObject:[[UIAccessibilityCustomAction alloc] initWithName:actionLabel
                                                             target:self
                                                           selector:@selector(didActivateAccessibilityCustomAction:)]];
  }

  return [customActions copy];
}

- (BOOL)accessibilityActivate
{
  if (_eventEmitter && _props->onAccessibilityTap) {
    _eventEmitter->onAccessibilityTap();
    return YES;
  } else {
    return NO;
  }
}

- (BOOL)accessibilityPerformMagicTap
{
  if (_eventEmitter && _props->onAccessibilityMagicTap) {
    _eventEmitter->onAccessibilityMagicTap();
    return YES;
  } else {
    return NO;
  }
}

- (BOOL)accessibilityPerformEscape
{
  if (_eventEmitter && _props->onAccessibilityEscape) {
    _eventEmitter->onAccessibilityEscape();
    return YES;
  } else {
    return NO;
  }
}

- (void)accessibilityIncrement
{
  if (_eventEmitter && _props->onAccessibilityAction) {
    _eventEmitter->onAccessibilityAction("increment");
  }
}

- (void)accessibilityDecrement
{
  if (_eventEmitter && _props->onAccessibilityAction) {
    _eventEmitter->onAccessibilityAction("decrement");
  }
}

- (BOOL)didActivateAccessibilityCustomAction:(UIAccessibilityCustomAction *)action
{
  if (_eventEmitter && _props->onAccessibilityAction) {
    // iOS defines the name as the localized label, so iterate through accessibilityActions to find the matching
    // non-localized action name when passing to JS. This allows for standard action names across platforms.
    NSString *actionName = action.name;
    for (const auto &accessibilityAction : _props->accessibilityActions) {
      if (accessibilityAction.label.has_value() &&
          [RCTNSStringFromString(accessibilityAction.label.value()) isEqualToString:action.name]) {
        actionName = RCTNSStringFromString(accessibilityAction.name);
        break;
      }
    }
    _eventEmitter->onAccessibilityAction(RCTStringFromNSString(actionName));
    return YES;
  } else {
    return NO;
  }
}

- (SharedTouchEventEmitter)touchEventEmitterAtPoint:(CGPoint)point
{
  return _eventEmitter;
}

- (NSString *)componentViewName_DO_NOT_USE_THIS_IS_BROKEN
{
  return RCTNSStringFromString([[self class] componentDescriptorProvider].name);
}

- (BOOL)styleNeedsSwiftUIContainer
{
  if (_props->filter.empty()) {
    return NO;
  }

  // A filter must not affect layout, but UIHostingController insets its content by the safe area.
  // To disable the insets we use `safeAreaRegions` which is only available in iOS 16.4 and tvOS 16.4.
  if (@available(iOS 16.4, tvOS 16.4, *)) {
    for (const auto &primitive : _props->filter) {
      if (primitive.type == FilterType::Blur || primitive.type == FilterType::Grayscale ||
          primitive.type == FilterType::DropShadow || primitive.type == FilterType::Saturate ||
          primitive.type == FilterType::Contrast || primitive.type == FilterType::HueRotate) {
        return YES;
      }
    }
  }

  return NO;
}

- (void)transferVisualPropertiesFromView:(UIView *)sourceView toView:(UIView *)destinationView
{
  // shadow
  destinationView.layer.shadowColor = sourceView.layer.shadowColor;
  sourceView.layer.shadowColor = nil;
  destinationView.layer.shadowOffset = sourceView.layer.shadowOffset;
  sourceView.layer.shadowOffset = CGSizeZero;
  destinationView.layer.shadowOpacity = sourceView.layer.shadowOpacity;
  sourceView.layer.shadowOpacity = 0;
  destinationView.layer.shadowRadius = sourceView.layer.shadowRadius;
  sourceView.layer.shadowRadius = 0;

  // background
  destinationView.layer.backgroundColor = sourceView.layer.backgroundColor;
  sourceView.layer.backgroundColor = nil;
  if (_backgroundColorLayer != nullptr) {
    [destinationView.layer addSublayer:_backgroundColorLayer];
  }

  // border
  destinationView.layer.borderColor = sourceView.layer.borderColor;
  sourceView.layer.borderColor = nil;
  destinationView.layer.borderWidth = sourceView.layer.borderWidth;
  sourceView.layer.borderWidth = 0;

  // corner
  destinationView.layer.cornerRadius = sourceView.layer.cornerRadius;
  destinationView.layer.maskedCorners = sourceView.layer.maskedCorners;
  sourceView.layer.cornerRadius = 0;
  destinationView.layer.cornerCurve = sourceView.layer.cornerCurve;

  // custom layers
  if (_borderLayer != nullptr) {
    [destinationView.layer addSublayer:_borderLayer];
  }
  if (_outlineLayer != nullptr) {
    [destinationView.layer addSublayer:_outlineLayer];
  }
  if (_filterLayer != nullptr) {
    [destinationView.layer addSublayer:_filterLayer];
  }
  for (CALayer *layer in _backgroundImageLayers) {
    [destinationView.layer addSublayer:layer];
  }
  for (CALayer *layer in _boxShadowLayers) {
    [destinationView.layer addSublayer:layer];
  }
}

#pragma mark - Focus Events

- (BOOL)canBecomeFirstResponder
{
  return ReactNativeFeatureFlags::enableImperativeFocus();
}

- (void)handleCommand:(const NSString *)commandName args:(const NSArray *)args
{
  if ([commandName isEqualToString:@"focus"]) {
    [self focus];
    return;
  }

  if ([commandName isEqualToString:@"blur"]) {
    [self blur];
    return;
  }
}

#if TARGET_OS_TV
/// Finds the containing RCTSurfaceHostingProxyRootView by walking up the view
/// hierarchy.
- (RCTSurfaceHostingProxyRootView *)containingRootView
{
  UIView *view = self;
  while (view != nil) {
    if ([view isKindOfClass:[RCTSurfaceHostingProxyRootView class]]) {
      return (RCTSurfaceHostingProxyRootView *)view;
    }
    view = view.superview;
  }
  return nil;
}
#endif

- (UIView *)viewToFocus
{
  return self;
}

- (void)focus
{
  UIView *viewToFocus = [self viewToFocus];

#if TARGET_OS_TV
  RCTSurfaceHostingProxyRootView *rootView = [self containingRootView];
  if (rootView == nil) {
    return;
  }

  rootView.reactPreferredFocusedView = viewToFocus;
  [rootView setNeedsFocusUpdate];
  [rootView updateFocusIfNeeded];
#else
  [viewToFocus becomeFirstResponder];
#endif
}

- (void)blur
{
  [self resignFirstResponder];
}

- (BOOL)becomeFirstResponder
{
  if (![super becomeFirstResponder]) {
    return NO;
  }

  if (_eventEmitter && ReactNativeFeatureFlags::enableImperativeFocus()) {
    _eventEmitter->onFocus();
  }

  return YES;
}

- (BOOL)resignFirstResponder
{
  if (![super resignFirstResponder]) {
    return NO;
  }

  if (_eventEmitter && ReactNativeFeatureFlags::enableImperativeFocus()) {
    _eventEmitter->onBlur();
  }

  return YES;
}

#if TARGET_OS_TV

- (void)didUpdateFocusInContext:(UIFocusUpdateContext *)context
       withAnimationCoordinator:(UIFocusAnimationCoordinator *)coordinator
{
  if (context.previouslyFocusedView == context.nextFocusedView) {
    return;
  }

  // Do not resignFirstRespodner if we lost focus, let whoever took focus
  // becomeFirstResponder thereby resigning for us. If we resign here,
  // first responder will be assigned to some ancestor view and they
  // can temporarily call onFocus/onBlur
  if (context.nextFocusedView == self) {
    [self becomeFirstResponder];
  } else if (context.previouslyFocusedView == self && context.nextFocusedView == nil) {
    [self resignFirstResponder];
  }

  [super didUpdateFocusInContext:context withAnimationCoordinator:coordinator];
}

#endif

@end

#ifdef __cplusplus
extern "C" {
#endif

// Can't the import generated Plugin.h because plugins are not in this BUCK target
Class<RCTComponentViewProtocol> RCTViewCls(void);

#ifdef __cplusplus
}
#endif

Class<RCTComponentViewProtocol> RCTViewCls(void)
{
  return RCTViewComponentView.class;
}
