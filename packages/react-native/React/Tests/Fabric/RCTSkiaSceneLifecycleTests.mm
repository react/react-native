/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <Metal/Metal.h>
#import <XCTest/XCTest.h>
#import <objc/runtime.h>

#import "../../Fabric/Mounting/ComponentViews/Switch/RCTSwitchComponentView.h"
#import "../../Fabric/Mounting/ComponentViews/TextInput/RCTTextInputComponentView.h"
#import "../../Fabric/Mounting/RCTComponentViewRegistry.h"
#import "../../Fabric/Surface/RCTSkiaFabricInternals.h"
#import "../../Fabric/Surface/RCTSkiaMetalRenderer.h"
#import "../../Fabric/Surface/RCTSkiaFrameInputState.h"

#include <react/renderer/components/image/ImageShadowNode.h>
#include <react/utils/ManagedObjectWrapper.h>
#include <react/renderer/components/iostextinput/TextInputComponentDescriptor.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/switch/AppleSwitchComponentDescriptor.h>
#include <react/renderer/components/text/SkiaSurface.h>
#include <react/renderer/components/view/ViewShadowNode.h>

@interface RCTSkiaScene (LifecycleTests)
- (void)displayFrame;
- (id)frameAtTime:(CFTimeInterval)time;
@end

namespace {
using namespace facebook::react;
class TestMountBatch final : public MountingOverrideDelegate {
 public:
  ShadowViewMutationList mutations;
  bool shouldOverridePullTransaction() const override { return true; }
  std::optional<MountingTransaction> pullTransaction(
      SurfaceId id, MountingTransaction::Number number, const TransactionTelemetry &telemetry,
      ShadowViewMutationList) const override
  {
    return MountingTransaction{id, number, ShadowViewMutationList(mutations), telemetry};
  }
};
auto mountImage(SurfaceId surface)
{
  ImageSource source;
  source.uri = "test://conversion";
  ImageRequest request(source, nullptr);
  auto coordinator = request.getSharedObserverCoordinator();
  ShadowView node;
  node.surfaceId = surface;
  node.tag = 42;
  node.componentHandle = ImageShadowNode::Handle();
  node.props = std::make_shared<ImageProps>();
  node.eventEmitter = std::make_shared<ImageEventEmitter>(nullptr, EventDispatcher::Weak{});
  node.state = std::make_shared<ImageShadowNode::ConcreteState>(
      std::make_shared<const ImageState>(source, std::move(request), ImageRequestParams{}), ShadowNodeFamily::Weak{});
  node.layoutMetrics.frame.size = {257, 256};
  ShadowViewMutationList projected;
  skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(node),
                            ShadowViewMutation::InsertMutation(surface, node, 0)}, {}}, projected);
  return coordinator;
}
} // namespace

// Observe the frame inside the actual Insert/Remove instruction on the UI thread.
@interface RCTSkiaMountTestRegistry : RCTComponentViewRegistry
@property (nonatomic, copy) void (^onLookup)(facebook::react::Tag);
@end

@implementation RCTSkiaMountTestRegistry
- (const RCTComponentViewDescriptor &)componentViewDescriptorWithTag:(facebook::react::Tag)tag
{
  if (_onLookup)
    _onLookup(tag);
  return [super componentViewDescriptorWithTag:tag];
}
@end

@interface RCTSkiaContextReleaseProbe : NSObject
@property (nonatomic, copy) void (^didRelease)(void);
@end

@implementation RCTSkiaContextReleaseProbe
- (void)dealloc
{
  _didRelease();
}
@end

@interface RCTSkiaConversionProbeImage : UIImage
@property (nonatomic, copy) void (^onDraw)(CGContextRef);
@end

@implementation RCTSkiaConversionProbeImage
- (CGSize)size { return CGSizeMake(257, 256); }
- (CGFloat)scale { return 1; }
- (void)drawInRect:(CGRect)rect
{
  CGContextRef context = UIGraphicsGetCurrentContext();
  self.onDraw(context);
  CGContextSetRGBFillColor(context, 1, 0, 0, 1);
  CGContextFillRect(context, rect);
}
@end

@interface RCTSkiaSceneLifecycleTests : XCTestCase
@end

@implementation RCTSkiaSceneLifecycleTests

- (void)testConcurrentImageResponsesShareDecodedPixelsWithinTheSameTraits
{
  using namespace facebook::react;
  UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat defaultFormat];
  format.scale = 1;
  auto renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(257, 256) format:format];
  auto solidImage = ^UIImage *(UIColor *color) {
    return [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
      [color setFill];
      [context fillRect:CGRectMake(0, 0, 257, 256)];
    }];
  };
  const auto response = ImageResponse(wrapManagedObject(solidImage(UIColor.redColor)), nullptr);
  auto light = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight];
  auto dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];
  const auto baseline = skia::rasterWorkingSet().images.decodedBytes;
  const size_t imageBytes = 257 * 256 * 4;
  auto registry = [RCTComponentViewRegistry new];
  UIView *rootA = [UIView new], *rootB = [UIView new], *rootC = [UIView new];
  constexpr SurfaceId a = -23701, b = -23702, c = -23703;
  auto first = [[RCTSkiaScene alloc] initWithRoot:rootA registry:registry surfaceId:a useMetal:NO];
  auto second = [[RCTSkiaScene alloc] initWithRoot:rootB registry:registry surfaceId:b useMetal:NO];
  auto third = [[RCTSkiaScene alloc] initWithRoot:rootC registry:registry surfaceId:c useMetal:NO];
  auto firstRequest = mountImage(a);
  auto secondRequest = mountImage(b);
  dispatch_apply(2, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(size_t index) {
    [light performAsCurrentTraitCollection:^{
      (index ? secondRequest : firstRequest)->nativeImageResponseComplete(response);
    }];
  });
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline + imageBytes);
  [dark performAsCurrentTraitCollection:^{ mountImage(c)->nativeImageResponseComplete(response); }];
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline + 2 * imageBytes);
  [first stop];
  first = [[RCTSkiaScene alloc] initWithRoot:rootA registry:registry surfaceId:a useMetal:NO];
  [light performAsCurrentTraitCollection:^{ mountImage(a)->nativeImageResponseComplete(response); }];
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline + 2 * imageBytes);
  [third stop];
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline + imageBytes);
  [first stop];
  // The same URI can deliver another native image.
  first = [[RCTSkiaScene alloc] initWithRoot:rootA registry:registry surfaceId:a useMetal:NO];
  auto replacement = ImageResponse(wrapManagedObject(solidImage(UIColor.blueColor)), nullptr);
  [light performAsCurrentTraitCollection:^{ mountImage(a)->nativeImageResponseComplete(replacement); }];
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline + 2 * imageBytes);
  for (SurfaceId surface : {a, b}) {
    auto entries = skia::frame(surface, surface);
    XCTAssertGreaterThan(entries.size(), 4u);
    if (entries.size() > 4) {
      uint8_t pixel[4] = {};
      XCTAssertTrue(skia::rasterNode(surface, 42, entries[4], pixel, 1, 1, 4, 1, 128, 128));
      XCTAssertEqual(pixel[0], surface == b ? 255 : 0);
      XCTAssertEqual(pixel[1], 0);
      XCTAssertEqual(pixel[2], surface == a ? 255 : 0);
      XCTAssertEqual(pixel[3], 255);
    }
  }
  [first stop];
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline + imageBytes);
  [second stop];
  XCTAssertEqual(skia::rasterWorkingSet().images.decodedBytes, baseline);
}

- (void)testImageConversionChargesBitmapStrideDuringDrawing
{
  using namespace facebook::react;
  constexpr SurfaceId surface = -23401;
  auto registry = [RCTComponentViewRegistry new];
  UIView *root = [UIView new];
  auto scene = [[RCTSkiaScene alloc] initWithRoot:root registry:registry surfaceId:surface useMetal:NO];
  auto coordinator = mountImage(surface);

  const auto baseline = skia::rasterWorkingSet();
  auto image = [RCTSkiaConversionProbeImage new];
  __block size_t storageBytes = 0;
  __block CGContextRef retainedContext = nullptr;
  image.onDraw = ^(CGContextRef context) {
    retainedContext = CGContextRetain(context);
    storageBytes = CGBitmapContextGetBytesPerRow(context) * CGBitmapContextGetHeight(context);
    const auto drawing = skia::rasterWorkingSet();
    XCTAssertEqual(drawing.cpuRasterBytes, baseline.cpuRasterBytes);
    XCTAssertEqual(drawing.imageConversionBytes, baseline.imageConversionBytes + storageBytes);
    XCTAssertEqual(drawing.availableBytes(), baseline.availableBytes() - storageBytes);
  };
  coordinator->nativeImageResponseComplete(ImageResponse(wrapManagedObject(image), nullptr));
  XCTAssertEqual(storageBytes, 257u * 256 * 4);
  const auto completed = skia::rasterWorkingSet();
  XCTAssertEqual(completed.imageConversionBytes, baseline.imageConversionBytes + storageBytes);
  XCTAssertEqual(completed.images.decodedBytes, baseline.images.decodedBytes + 257u * 256 * 4);
  [scene stop];
  XCTAssertEqual(skia::rasterWorkingSet().imageConversionBytes, baseline.imageConversionBytes + storageBytes);
  CGContextRelease(retainedContext);
  XCTAssertEqual(skia::rasterWorkingSet().availableBytes(), baseline.availableBytes());
}

- (void)testThrowingImageRestoresDrawingContextAndPixelBudget
{
  using namespace facebook::react;
  constexpr SurfaceId surface = -23402;
  auto scene = [[RCTSkiaScene alloc] initWithRoot:[UIView new]
                                         registry:[RCTComponentViewRegistry new]
                                        surfaceId:surface
                                         useMetal:NO];
  auto coordinator = mountImage(surface);
  auto image = [RCTSkiaConversionProbeImage new];
  image.onDraw = ^(CGContextRef) {
    [NSException raise:NSInternalInconsistencyException format:@"Image draw failed"];
  };
  auto renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(1, 1)];
  const auto baseline = skia::rasterWorkingSet();
  [renderer imageWithActions:^(UIGraphicsImageRendererContext *outer) {
    XCTAssertThrowsSpecificNamed(coordinator->nativeImageResponseComplete(ImageResponse(wrapManagedObject(image), nullptr)),
                                 NSException, NSInternalInconsistencyException);
    XCTAssertEqual(UIGraphicsGetCurrentContext(), outer.CGContext);
    XCTAssertEqual(skia::rasterWorkingSet().imageConversionBytes, baseline.imageConversionBytes);
    XCTAssertEqual(skia::rasterWorkingSet().cpuRasterBytes, baseline.cpuRasterBytes);
  }];
  [scene stop];
}

- (void)testLastMetalSceneReleasesSharedBackendOnMainThread
{
  XCTSkipUnless(facebook::react::skia::available(), @"Requires the Skia surface backend");
  XCTSkipUnless(MTLCreateSystemDefaultDevice(), @"Requires a Metal device");
  UIView *rootA = [UIView new];
  UIView *rootB = [UIView new];
  auto registry = [RCTComponentViewRegistry new];
  __block NSUInteger releases = 0;
  __block BOOL onMainThread = NO;
  __weak NSObject *backend;
  RCTSkiaScene *first;
  RCTSkiaScene *second;
  @autoreleasepool {
    first = [[RCTSkiaScene alloc] initWithRoot:rootA registry:registry surfaceId:-221 useMetal:YES];
    second = [[RCTSkiaScene alloc] initWithRoot:rootB registry:registry surfaceId:-222 useMetal:YES];
    NSObject *shared = [first valueForKeyPath:@"metal.backend"];
    XCTAssertNotNil(shared);
    if (!shared) {
      [first stop];
      [second stop];
      return;
    }
    XCTAssertEqual(shared, [second valueForKeyPath:@"metal.backend"]);
    backend = shared;
    auto probe = [RCTSkiaContextReleaseProbe new];
    probe.didRelease = ^{
      ++releases;
      onMainThread = NSThread.isMainThread;
    };
    objc_setAssociatedObject(shared, @selector(testLastMetalSceneReleasesSharedBackendOnMainThread),
                             probe, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  }
  @autoreleasepool {
    [first stop];
    XCTAssertNotNil(backend);
    XCTAssertEqual(releases, 0u);
  }
  @autoreleasepool {
    [second stop];
  }
  XCTAssertNil(backend);
  XCTAssertEqual(releases, 1u);
  XCTAssertTrue(onMainThread);
}

- (void)testPendingMetalFrameKeepsTheOldestPublishedInputFrameSelectable
{
  using namespace facebook::react;
  XCTSkipUnless(MTLCreateSystemDefaultDevice(), @"Requires a Metal device");
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
  [UIApplication.sharedApplication.delegate.window.rootViewController.view addSubview:root];
  constexpr SurfaceId surface = -20401;
  RCTSkiaScene *scene = [[RCTSkiaScene alloc] initWithRoot:root registry:[RCTComponentViewRegistry new]
                                                surfaceId:surface useMetal:NO];
  ShadowView node;
  node.surfaceId = surface;
  node.tag = 20402;
  node.componentHandle = ViewShadowNode::Handle();
  auto props = std::make_shared<ViewProps>();
  props->backgroundColor = whiteColor();
  node.props = props;
  node.layoutMetrics.frame.size = {12, 12};
  ShadowViewMutationList projected;
  skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(node),
                            ShadowViewMutation::InsertMutation(surface, node, 0)}, {}}, projected);
  [scene displayFrame];
  RCTSkiaFrameInputState *state = [scene valueForKey:@"publication"];
  auto first = state.latestPublishedReceipt;
  auto time = [state publicationTimeForReceipt:first];
  for (int i = 1; i < 7; ++i)
    [scene displayFrame];
  // The first Metal draw warms the layer and publishes the eighth CPU frame.
  [scene setValue:[RCTSkiaMetalRenderer renderer] forKey:@"metal"];
  [scene displayFrame];
  XCTAssertEqual(state.historyCount, 8u);
  XCTAssertEqual([scene frameAtTime:time], first.frame);
  [scene displayFrame];
#if TARGET_OS_SIMULATOR
  // The simulator reports zero presentation time synchronously, invalidating the history.
  XCTAssertTrue(state.unknown);
  XCTAssertEqual(state.submittedCount, 0u);
  XCTAssertNil([scene frameAtTime:time]);
  [scene displayFrame];
  XCTAssertFalse(state.unknown);
  XCTAssertEqual([state publicationForReceipt:state.latestPublishedReceipt], RCTSkiaInputPublicationCPUApplied);
  XCTAssertNil([scene frameAtTime:time]);
#else
  XCTAssertEqual(state.submittedCount, 1u);
  XCTAssertEqual([state publicationForReceipt:first], RCTSkiaInputPublicationCPUApplied);
  XCTAssertEqual([scene frameAtTime:time], first.frame);
#endif
  [scene stop];
  [root removeFromSuperview];
}

- (void)testResizedMetalScenePublishesCurrentPixelsUntilItsNewLayerIsReady
{
  using namespace facebook::react;
  UIWindow *window = UIApplication.sharedApplication.delegate.window;
  XCTAssertNotNil(window.rootViewController.view);
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
  [window.rootViewController.view addSubview:root];
  constexpr SurfaceId surface = -10301;
  RCTSkiaScene *scene = [[RCTSkiaScene alloc] initWithRoot:root registry:[RCTComponentViewRegistry new]
                                                surfaceId:surface useMetal:YES];
  ShadowView node;
  node.surfaceId = surface;
  node.tag = 1032;
  node.componentHandle = ViewShadowNode::Handle();
  ShadowViewMutationList projected;
  int revision = 0;
  for (int width : {12, 24, 8}) {
    auto previous = node;
    auto props = std::make_shared<ViewProps>();
    const bool white = width != 24;
    props->backgroundColor = white ? whiteColor() : blackColor();
    node.props = props;
    node.layoutMetrics.frame.size = {static_cast<Float>(width), 12};
    ShadowViewMutationList mutations;
    if (++revision == 1) {
      mutations = {ShadowViewMutation::CreateMutation(node), ShadowViewMutation::InsertMutation(surface, node, 0)};
    } else {
      mutations = {ShadowViewMutation::UpdateMutation(previous, node, surface)};
    }
    skia::mount({surface, revision, std::move(mutations), {}}, projected);
    [scene displayFrame];

    CGImageRef image = nullptr;
    for (CALayer *layer in root.layer.sublayers) {
      if (layer.contents && CFGetTypeID((__bridge CFTypeRef)layer.contents) == CGImageGetTypeID()) {
        image = (__bridge CGImageRef)layer.contents;
        break;
      }
    }
    XCTAssertNotEqual(image, nullptr, @"Missing CPU transition at width %d", width);
    if (!image) break;
    size_t w = width * window.screen.scale;
    size_t h = 12 * window.screen.scale;
    XCTAssertEqual(CGImageGetWidth(image), w);
    XCTAssertEqual(CGImageGetHeight(image), h);
    // Read the entire published image in a known pixel format, including the newly exposed edge.
    std::vector<uint8_t> pixels(w * h * 4);
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef bitmap = CGBitmapContextCreate(pixels.data(), w, h, 8, w * 4, rgb,
        kCGBitmapByteOrder32Big | uint32_t(kCGImageAlphaPremultipliedLast));
    CGColorSpaceRelease(rgb);
    XCTAssertNotEqual(bitmap, nullptr);
    if (!bitmap) break;
    CGContextDrawImage(bitmap, CGRectMake(0, 0, w, h), image);
    CGContextRelease(bitmap);
    std::vector<uint8_t> expected(pixels.size(), white ? 255 : 0);
    for (size_t alpha = 3; alpha < expected.size(); alpha += 4) expected[alpha] = 255;
    XCTAssertTrue(pixels == expected, @"Incorrect CPU pixels at width %d", width);

    [scene displayFrame];
    XCTAssertEqual(root.layer.sublayers.count, 1u);
    XCTAssertTrue([root.layer.sublayers.firstObject isKindOfClass:CAMetalLayer.class]);
  }
  [scene stop];
  [root removeFromSuperview];
}

- (void)testCPUFallbackPixelsStayChargedUntilTheImageIsReleased
{
  using namespace facebook::react;
  XCTSkipUnless(skia::available(), @"Requires the Skia surface backend");
  [CATransaction flush];
  const size_t room = skia::availableRasterBytes();
  const auto baseline = skia::rasterWorkingSet();
  CGImageRef held = nullptr;
  @autoreleasepool {
    UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
    constexpr SurfaceId surface = -8401;
    RCTSkiaScene *scene = [[RCTSkiaScene alloc] initWithRoot:root registry:[RCTComponentViewRegistry new]
                                                  surfaceId:surface useMetal:NO];
    ShadowView node;
    node.surfaceId = surface;
    node.tag = 842;
    node.componentHandle = ViewShadowNode::Handle();
    auto props = std::make_shared<ViewProps>();
    props->backgroundColor = whiteColor();
    node.props = props;
    node.layoutMetrics.frame.size = {32, 32};
    ShadowViewMutationList projected;
    skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(node),
                              ShadowViewMutation::InsertMutation(surface, node, 0)}, {}}, projected);
    bool reserved = skia::tryReserveRasterBytes(room);
    XCTAssertTrue(reserved);
    [scene displayFrame];
    if (reserved) {
      XCTAssertEqual(skia::rasterWorkingSet().platformReservationBytes, baseline.platformReservationBytes + room);
      skia::releaseRasterBytes(room);
    }
    id contents = root.layer.sublayers.firstObject.contents;
    if (contents && CFGetTypeID((__bridge CFTypeRef)contents) == CGImageGetTypeID()) {
      held = CGImageRetain((__bridge CGImageRef)contents);
    }
    [scene stop];
  }
  XCTAssertNotEqual(held, nullptr);
  if (!held) return;
  [CATransaction flush];
  size_t bytes = CGImageGetBytesPerRow(held) * CGImageGetHeight(held);
  XCTAssertGreaterThan(bytes, 0u);
  XCTAssertEqual(skia::availableRasterBytes() + bytes, room);
  auto usage = skia::rasterWorkingSet();
  XCTAssertEqual(usage.cpuRasterBytes, baseline.cpuRasterBytes + bytes);
  XCTAssertEqual(usage.platformReservationBytes, baseline.platformReservationBytes);
  CGImageRelease(held);
  XCTAssertEqual(skia::rasterWorkingSet().cpuRasterBytes, baseline.cpuRasterBytes);
  XCTAssertEqual(skia::availableRasterBytes(), room);
}

- (void)testPercentageCornerClipFollowsBothAxes
{
  using namespace facebook::react;
  constexpr SurfaceId surface = -23403;
  for (auto size : {facebook::react::Size{112, 48}, facebook::react::Size{48, 96}}) {
    skia::attach(surface, [] {}, {});
    ShadowView parent;
    parent.surfaceId = surface;
    parent.tag = 40;
    parent.componentHandle = ViewShadowNode::Handle();
    parent.layoutMetrics.frame.size = size;
    auto props = std::make_shared<ViewProps>();
    props->yogaStyle.setOverflow(facebook::yoga::Overflow::Hidden);
    props->borderRadii.all = ValueUnit(50, UnitType::Percent);
    parent.props = props;
    auto child = parent;
    child.tag = 42;
    auto fill = std::make_shared<ViewProps>();
    fill->backgroundColor = blackColor();
    child.props = fill;
    ShadowViewMutationList projected;
    skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(parent),
                             ShadowViewMutation::CreateMutation(child),
                             ShadowViewMutation::InsertMutation(surface, parent, 0),
                             ShadowViewMutation::InsertMutation(parent.tag, child, 0)}, {}}, projected);
    skia::HitFrameHandle hit;
    skia::FrameHandle token;
    auto entries = skia::frame(surface, surface, hit, token);
    UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, size.width, size.height)];
    auto plan = skia::composition::FrameDrawPlan::capture(surface, surface, token, entries, root, @{}, @[], root.bounds, 1, {});
    skia::detach(surface);
    XCTAssertTrue(plan && plan->operations().size() == 1);
    if (!plan || plan->operations().size() != 1) return;
    const auto &op = std::get<skia::composition::DrawOperation>(plan->operations().front());
    UIBezierPath *clip = op.placement.paths.copyPaths().firstObject;
    XCTAssertNotNil(clip);
    UIBezierPath *ellipse = [UIBezierPath bezierPathWithOvalInRect:root.bounds];
    NSUInteger differences = 0;
    for (int y = 0; y < size.height; ++y) {
      for (int x = 0; x < size.width; ++x) {
        CGPoint point = CGPointMake(x + 0.5, y + 0.5);
        differences += [clip containsPoint:point] != [ellipse containsPoint:point];
      }
    }
    XCTAssertEqual(differences, 0u);
  }
}

- (void)testMetalImageCacheReturnsHeadroomAfterMemoryWarning
{
  using namespace facebook::react;
  const auto baseline = skia::rasterWorkingSet();
  @autoreleasepool {
    RCTSkiaMetalRenderer *metal = [RCTSkiaMetalRenderer renderer];
    XCTSkipUnless(metal, @"Requires a Metal renderer");
    constexpr SurfaceId surface = -28101;
    UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 257, 256)];
    auto scene = [[RCTSkiaScene alloc] initWithRoot:root registry:[RCTComponentViewRegistry new]
                                          surfaceId:surface useMetal:NO];
    auto format = [UIGraphicsImageRendererFormat defaultFormat];
    format.scale = 1;
    auto renderer = [[UIGraphicsImageRenderer alloc] initWithSize:root.bounds.size format:format];
    UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
      [UIColor.redColor setFill];
      [context fillRect:root.bounds];
    }];
    mountImage(surface)->nativeImageResponseComplete(ImageResponse(wrapManagedObject(image), nullptr));
    skia::FrameHandle frame;
    skia::HitFrameHandle hits;
    auto entries = skia::frame(surface, surface, hits, frame);
    auto plan = skia::composition::FrameDrawPlan::capture(
        surface, surface, frame, entries, root, @{}, @[], root.bounds, 1, {});
    XCTAssertTrue(bool(plan));
    if (plan) {
      auto batches = plan->metalBatches(1, skia::RasterWorkingSet::budgetBytes);
      XCTAssertTrue(batches && batches->size() == 1);
      if (batches && batches->size() == 1) {
        [metal warmLayers:*batches];
        XCTAssertTrue([metal prepareFrame:*plan batches:*batches]);
        [metal discardPrepared];
        auto warm = skia::rasterWorkingSet();
        XCTAssertGreaterThan(warm.ganeshCacheBytes, baseline.ganeshCacheBytes);
        [NSNotificationCenter.defaultCenter postNotificationName:UIApplicationDidReceiveMemoryWarningNotification object:nil];
        auto trimmed = skia::rasterWorkingSet();
        XCTAssertLessThan(trimmed.ganeshCacheBytes, warm.ganeshCacheBytes);
        XCTAssertGreaterThan(trimmed.availableBytes(), warm.availableBytes());

        // A second draw repopulates the image cache. Leave the next target one
        // byte of process headroom so it can only proceed by reclaiming cache.
        XCTAssertTrue([metal prepareFrame:*plan batches:*batches]);
        [metal discardPrepared];
        [metal removeLayers];
        UIView *small = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 32, 32)];
        std::vector<skia::composition::MetalBatch> empty = {{small, 0, small.bounds, small.bounds.size, {}}};
        [metal warmLayers:empty];
        size_t held = skia::availableRasterBytes() - 1;
        BOOL reserved = skia::tryReserveRasterBytes(held);
        XCTAssertTrue(reserved);
        if (reserved) {
          @try {
            auto beforeAdmission = skia::rasterWorkingSet();
            XCTAssertTrue([metal prepareFrame:*plan batches:empty]);
            [metal discardPrepared];
            XCTAssertLessThan(skia::rasterWorkingSet().ganeshCacheBytes, beforeAdmission.ganeshCacheBytes);
          } @finally {
            skia::releaseRasterBytes(held);
          }
        }
      }
    }
    [scene stop];
  }
  XCTAssertEqual(skia::rasterWorkingSet().ganeshCacheBytes, baseline.ganeshCacheBytes);
}

- (void)testPreparedDrawableBudgetReturnsOnDiscardAndPartialPreparation
{
  using namespace facebook::react::skia;
  RCTSkiaMetalRenderer *metal = [RCTSkiaMetalRenderer renderer];
  XCTSkipUnless(metal, @"Requires a Metal renderer");
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 128, 128)];
  auto plan = composition::FrameDrawPlan::capture(
      0, 0, {}, {0}, root, @{}, @[], root.bounds, 1, {.current = [] { return true; }});
  XCTAssertTrue(bool(plan));
  if (!plan) return;
  // An empty batch clears and blits a real texture without retaining scene resources.
  std::vector<composition::MetalBatch> batches = {{root, 0, root.bounds, root.bounds.size, {}}};
  [metal warmLayers:batches];
  auto before = availableRasterBytes();
  const auto baseline = rasterWorkingSet();
  XCTAssertTrue([metal prepareFrame:*plan batches:batches]);
  auto prepared = availableRasterBytes();
  auto usage = rasterWorkingSet();
  XCTAssertEqual(usage.platformReservationBytes - baseline.platformReservationBytes, before - prepared);
  XCTAssertEqual(usage.cpuRasterBytes, baseline.cpuRasterBytes);
  [metal discardPrepared];
  XCTAssertLessThan(prepared, before);
  XCTAssertEqual(availableRasterBytes(), before);
  XCTAssertEqual(rasterWorkingSet().platformReservationBytes, baseline.platformReservationBytes);
  if (prepared >= before) return;

  // Only the display buffer fits. Give back its reservation when the offscreen target fails.
  bool reserved = tryReserveRasterBytes(prepared);
  XCTAssertTrue(reserved);
  if (!reserved) return;
  XCTAssertFalse([metal prepareFrame:*plan batches:batches]);
  XCTAssertEqual(availableRasterBytes(), before - prepared);
  releaseRasterBytes(prepared);

  // A standalone target may be larger than Metal's heap estimate. A failed
  // top-up must return both the estimated charge and the drawable's charge.
  id<MTLDevice> device = MTLCreateSystemDefaultDevice();
  MTLTextureDescriptor *descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
      width:128 height:128 mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  size_t heapBytes = [device heapTextureSizeAndAlignWithDescriptor:descriptor].size;
  size_t actualBytes = [device newTextureWithDescriptor:descriptor].allocatedSize;
  size_t targetRoom = MAX(heapBytes, actualBytes);
  XCTAssertGreaterThan(targetRoom, 0u);
  XCTAssertLessThan(targetRoom, prepared);
  if (!targetRoom || targetRoom >= prepared) return;
  for (size_t room : {targetRoom - 1, targetRoom}) {
    size_t held = prepared - room;
    bool didReserve = tryReserveRasterBytes(held);
    XCTAssertTrue(didReserve);
    if (!didReserve) return;
    XCTAssertEqual([metal prepareFrame:*plan batches:batches], room == targetRoom);
    [metal discardPrepared];
    XCTAssertEqual(availableRasterBytes(), before - held);
    releaseRasterBytes(held);
  }

  XCTAssertTrue([metal prepareFrame:*plan batches:batches]);
  [metal removeLayers];
  XCTAssertEqual(availableRasterBytes(), before);
}

- (void)testMetalDamageCoversOldAndNewDrawsInTexturePixels
{
  namespace composition = facebook::react::skia::composition;
  CGRect a = CGRectMake(13.25, 8.5, 5, 4), b = CGRectMake(26, 10, 8, 7);
  composition::MetalDrawState first{40, 1, CGAffineTransformIdentity, a, a, 1};
  composition::MetalDrawState second{41, 1, CGAffineTransformIdentity, b, b, 1};
  composition::MetalFrameContents stored{{}, CGRectMake(10, 5, 64, 32), 2, {first, second}};
  XCTAssertTrue(CGRectIsEmpty(stored.changedPixels(stored)));

  auto next = stored;
  next.draws[0].revision++;
  XCTAssertTrue(CGRectEqualToRect(stored.changedPixels(next), CGRectMake(5, 6, 13, 10)));
  next.draws[0].visible = CGRectOffset(a, 6, 2);
  XCTAssertTrue(CGRectEqualToRect(stored.changedPixels(next), CGRectMake(5, 6, 25, 14)));
  next.draws.pop_back();
  XCTAssertTrue(CGRectEqualToRect(stored.changedPixels(next), CGRectMake(5, 6, 44, 19)));
  next.draws = {second, first};
  XCTAssertTrue(CGRectEqualToRect(stored.changedPixels(next), CGRectMake(5, 6, 44, 19)));

  // A small foreground edit reveals pixels from an unchanged filtered draw.
  auto filter = second;
  filter.visible = CGRectMake(14, 8, 30, 16);
  filter.needsFullReplay = true;
  stored.draws = {filter, first};
  next = stored;
  next.draws[1].opacity = 0.5;
  XCTAssertTrue(CGRectEqualToRect(stored.changedPixels(next), CGRectMake(5, 6, 63, 32)));
}

- (void)testMetalDamageForInsertionAndRemovalBeforeUnchangedDraws
{
  namespace composition = facebook::react::skia::composition;
  CGRect frame = CGRectMake(0, 0, 64, 32);
  CGRect edit = CGRectMake(8, 4, 8, 8);
  CGRect far = CGRectMake(56, 20, 8, 8);
  composition::MetalDrawState background{1, 1, CGAffineTransformIdentity, frame, frame, 1};
  composition::MetalDrawState inserted{2, 1, CGAffineTransformIdentity, edit, edit, 1};
  composition::MetalDrawState last{3, 1, CGAffineTransformIdentity, far, far, 1};
  composition::MetalFrameContents before{{}, frame, 1, {background, last}};
  composition::MetalFrameContents after{{}, frame, 1, {background, inserted, last}};
  CGRect editPixels = CGRectInset(edit, -1, -1);
  XCTAssertTrue(CGRectEqualToRect(before.changedPixels(after), editPixels));
  XCTAssertTrue(CGRectEqualToRect(after.changedPixels(before), editPixels));

  // An edit to the shifted draw itself still damages its distant pixels.
  after.draws.back().revision++;
  XCTAssertTrue(CGRectContainsRect(before.changedPixels(after), far));
}

- (void)testIndependentStagingTextureIsReusedAndYieldsToPressureOrInactivity
{
  using namespace facebook::react::skia;
  RCTSkiaMetalRenderer *metal = [RCTSkiaMetalRenderer renderer];
  XCTSkipUnless(metal, @"Requires a Metal renderer");
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 32, 32)];
  auto plan = composition::FrameDrawPlan::capture(
      0, 0, {}, {0}, root, @{}, @[], root.bounds, 1, {.current = [] { return true; }});
  XCTAssertTrue(bool(plan));
  if (!plan) return;

  std::vector<composition::MetalBatch> batches = {{root, 0, root.bounds, root.bounds.size, {}, true}};
  [metal warmLayers:batches];
  const size_t room = availableRasterBytes();
  const auto baseline = rasterWorkingSet();
  __weak id first;
  size_t peak = 0;
  for (int frame = 0; frame < 2; ++frame) {
    @autoreleasepool {
      XCTAssertTrue([metal prepareFrame:*plan batches:batches]);
      peak = room - availableRasterBytes();
      auto prepared = rasterWorkingSet();
      XCTAssertGreaterThan(prepared.cachedMetalTargetBytes, baseline.cachedMetalTargetBytes);
      XCTAssertEqual(prepared.inFlightMetalTargetBytes, baseline.inFlightMetalTargetBytes);
      XCTAssertGreaterThan(prepared.platformReservationBytes, baseline.platformReservationBytes);
      XCTAssertEqual(peak, prepared.cachedMetalTargetBytes - baseline.cachedMetalTargetBytes +
          prepared.platformReservationBytes - baseline.platformReservationBytes);
      [metal discardPrepared];
      auto cached = rasterWorkingSet();
      XCTAssertEqual(cached.cachedMetalTargetBytes, prepared.cachedMetalTargetBytes);
      XCTAssertEqual(cached.platformReservationBytes, baseline.platformReservationBytes);
      id current = [metal valueForKey:@"retainedTarget"];
      XCTAssertNotNil(current);
      if (frame == 0)
        first = current;
      else
        XCTAssertEqual(first, current);
      XCTAssertLessThan(availableRasterBytes(), room);
    }
  }
  RCTSkiaMetalRenderer *peer = [RCTSkiaMetalRenderer renderer];
  // The only cached target is 32x32. Evicting it cannot fund a 256x256 drawable.
  UIView *largeRoot = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 256, 256)];
  std::vector<composition::MetalBatch> large = {{largeRoot, 0, largeRoot.bounds, largeRoot.bounds.size, {}}};
  std::vector<composition::MetalBatch> pair = {
      {largeRoot, 0, root.bounds, root.bounds.size, {}},
      {largeRoot, 1, root.bounds, root.bounds.size, {}}};
  [peer warmLayers:large];
  const size_t pinned = availableRasterBytes();
  BOOL didPin = tryReserveRasterBytes(pinned);
  XCTAssertTrue(didPin);
  if (!didPin) return;
  @try {
    XCTAssertFalse([peer prepareFrame:*plan batches:large]);
    // Reclaiming the cached target covers one drawable, but cannot fund both.
    [peer warmLayers:pair];
    XCTAssertFalse([peer prepareFrame:*plan batches:pair]);
    XCTAssertNotNil(first);
    @autoreleasepool {
      XCTAssertEqual([metal valueForKey:@"retainedTarget"], first);
    }
    XCTAssertEqual(availableRasterBytes(), 0u);
  } @finally {
    releaseRasterBytes(pinned);
  }
  XCTAssertTrue([peer prepareFrame:*plan batches:pair]);
  [peer discardPrepared];
  UIView *peerRoot = [[UIView alloc] initWithFrame:root.bounds];
  std::vector<composition::MetalBatch> peerBatches = {{peerRoot, 0, peerRoot.bounds, peerRoot.bounds.size, {}}};
  [peer warmLayers:peerBatches];
  // Leave the peer one byte short of the drawable and staging texture together.
  const size_t available = availableRasterBytes();
  XCTAssertGreaterThan(peak, 0u);
  XCTAssertGreaterThan(available, peak);
  if (!peak || available <= peak) return;
  const size_t held = available - peak + 1;
  BOOL reserved = tryReserveRasterBytes(held);
  XCTAssertTrue(reserved);
  if (!reserved) return;
  @try {
    XCTAssertTrue([peer prepareFrame:*plan batches:peerBatches]);
    [peer discardPrepared];
    XCTAssertNil(first);
    XCTAssertEqual(rasterWorkingSet().cachedMetalTargetBytes, baseline.cachedMetalTargetBytes);
  } @finally {
    releaseRasterBytes(held);
  }
  XCTAssertEqual(availableRasterBytes(), room);
  @autoreleasepool {
    XCTAssertTrue([metal prepareFrame:*plan batches:batches]);
    [metal discardPrepared];
    first = [metal valueForKey:@"retainedTarget"];
    XCTAssertNotNil(first);
  }
  NSPredicate *released = [NSPredicate predicateWithBlock:^BOOL(id, NSDictionary *) {
    return first == nil;
  }];
  [self expectationForPredicate:released evaluatedWithObject:nil handler:nil];
  [self waitForExpectationsWithTimeout:3 handler:nil];
  XCTAssertEqual(availableRasterBytes(), room);
  XCTAssertEqual(rasterWorkingSet().cachedMetalTargetBytes, baseline.cachedMetalTargetBytes);

  // An outstanding reference can outlive the renderer that cached the target.
  @autoreleasepool {
    __attribute__((objc_precise_lifetime)) id target;
    __weak RCTSkiaMetalRenderer *owner;
    size_t cacheBytes = 0;
    @autoreleasepool {
      RCTSkiaMetalRenderer *temporary = [RCTSkiaMetalRenderer renderer];
      owner = temporary;
      [temporary warmLayers:batches];
      XCTAssertTrue([temporary prepareFrame:*plan batches:batches]);
      [temporary discardPrepared];
      target = [temporary valueForKey:@"retainedTarget"];
      cacheBytes = rasterWorkingSet().cachedMetalTargetBytes - baseline.cachedMetalTargetBytes;
    }
    XCTAssertNil(owner);
    XCTAssertNotNil(target);
    XCTAssertGreaterThan(cacheBytes, 0u);
    auto usage = rasterWorkingSet();
    XCTAssertEqual(usage.cachedMetalTargetBytes, baseline.cachedMetalTargetBytes);
    XCTAssertEqual(usage.platformReservationBytes, baseline.platformReservationBytes + cacheBytes);
  }
  XCTAssertEqual(availableRasterBytes(), room);
}

- (void)testAbandonedFrameChargesItsTargetUntilTheGPUFinishes
{
  using namespace facebook::react;
  auto metal = [RCTSkiaMetalRenderer renderer];
  XCTSkipUnless(metal, @"Requires a Metal renderer");
  constexpr SurfaceId surface = -37701;
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 128, 128)];
  skia::attach(surface, [] {}, {});
  ShadowView node;
  node.surfaceId = surface;
  node.tag = 42;
  node.componentHandle = ViewShadowNode::Handle();
  node.layoutMetrics.frame.size = {128, 128};
  auto props = std::make_shared<ViewProps>();
  props->backgroundColor = blackColor();
  node.props = props;
  ShadowViewMutationList projected;
  skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(node),
                            ShadowViewMutation::InsertMutation(surface, node, 0)}, {}}, projected);
  skia::FrameHandle token;
  skia::HitFrameHandle hits;
  auto entries = skia::frame(surface, surface, hits, token);
  // Let preparation reach drawNode after its source scene has retired.
  auto plan = skia::composition::FrameDrawPlan::capture(
      surface, surface, token, entries, root, @{}, @[], root.bounds, 1, {.current = [] { return true; }});
  skia::detach(surface);
  XCTAssertTrue(bool(plan));
  if (!plan) return;
  auto batches = plan->metalBatches(1, skia::RasterWorkingSet::budgetBytes);
  XCTAssertTrue(batches && batches->size() == 1);
  if (!batches || batches->size() != 1) return;
  batches->front().independent = false;
  [metal warmLayers:*batches];
  id<MTLCommandQueue> queue = [metal valueForKeyPath:@"backend.queue"];
  id<MTLSharedEvent> gate = [queue.device newSharedEvent];
  XCTSkipUnless(gate, @"Requires Metal shared events");
  id<MTLCommandBuffer> wait = [queue commandBuffer];
  [wait encodeWaitForEvent:gate value:1];
  [wait commit];
  // A regression that reaches the synchronous blit must still let the test exit.
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
    gate.signaledValue = 1;
  });
  const auto baseline = skia::rasterWorkingSet();
  @try {
    XCTAssertFalse([metal prepareFrame:*plan batches:*batches]);
    auto pending = skia::rasterWorkingSet();
    XCTAssertGreaterThan(pending.inFlightMetalTargetBytes, baseline.inFlightMetalTargetBytes);
    XCTAssertEqual(pending.platformReservationBytes, baseline.platformReservationBytes);
    XCTAssertEqual(pending.cachedMetalTargetBytes, baseline.cachedMetalTargetBytes);
    XCTAssertEqual(pending.availableBytes() + pending.inFlightMetalTargetBytes + pending.ganeshCacheBytes,
                   baseline.availableBytes() + baseline.inFlightMetalTargetBytes + baseline.ganeshCacheBytes);
  } @finally {
    gate.signaledValue = 1;
  }
  // The next successful blit drains Ganesh's completion callbacks.
  batches->front().draws.clear();
  XCTAssertTrue([metal prepareFrame:*plan batches:*batches]);
  [metal discardPrepared];
  XCTAssertEqual(skia::rasterWorkingSet().inFlightMetalTargetBytes, baseline.inFlightMetalTargetBytes);
  XCTAssertEqual(skia::rasterWorkingSet().platformReservationBytes, baseline.platformReservationBytes);
}

- (void)testMetalPresentationRetainsDrawableBudgetUntilFeedback
{
  using namespace facebook::react::skia;
  XCTSkipIf(TARGET_OS_SIMULATOR, @"Requires drawable presentation feedback");
  auto metal = [RCTSkiaMetalRenderer renderer];
  XCTSkipUnless(metal, @"Requires a Metal renderer");
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 128, 128)];
  [UIApplication.sharedApplication.delegate.window.rootViewController.view addSubview:root];
  XCTAssertNotNil(root.window);
  auto plan = composition::FrameDrawPlan::capture(
      0, 0, {}, {0}, root, @{}, @[], root.bounds, 1, {.current = [] { return true; }});
  XCTAssertTrue(bool(plan));
  if (!plan) return;
  std::vector<composition::MetalBatch> batches = {{root, 0, root.bounds, root.bounds.size, {}, true}};
  [metal warmLayers:batches];
  [CATransaction flush];
  const auto baseline = rasterWorkingSet();
  BOOL ready = [metal prepareFrame:*plan batches:batches];
  XCTAssertTrue(ready);
  if (ready) {
    const auto prepared = rasterWorkingSet();
    id<MTLCommandQueue> queue = [metal valueForKeyPath:@"backend.queue"];
    id<MTLSharedEvent> gate = [queue.device newSharedEvent];
    XCTAssertNotNil(gate);
    id<MTLCommandBuffer> wait = [queue commandBuffer];
    [wait encodeWaitForEvent:gate value:1];
    [wait commit];

    XCTestExpectation *feedback = [self expectationWithDescription:@"Presented drawable"];
    [metal presentPrepared:^(CFTimeInterval time) {
      XCTAssertGreaterThan(time, 0);
      [feedback fulfill];
    }];
    const auto pending = rasterWorkingSet();
    const auto submitted = pending.inFlightMetalDrawableBytes - baseline.inFlightMetalDrawableBytes;
    XCTAssertGreaterThan(pending.inFlightMetalDrawableBytes, baseline.inFlightMetalDrawableBytes);
    XCTAssertEqual(submitted, prepared.platformReservationBytes - pending.platformReservationBytes);
    XCTAssertEqual(pending.availableBytes(), prepared.availableBytes());
    NSPredicate *expired = [NSPredicate predicateWithBlock:^BOOL(id, NSDictionary *) {
      return rasterWorkingSet().cachedMetalTargetBytes == baseline.cachedMetalTargetBytes;
    }];
    XCTestExpectation *expiry = [[XCTNSPredicateExpectation alloc] initWithPredicate:expired object:nil];
    [self waitForExpectations:@[expiry] timeout:3];
    XCTAssertEqual(rasterWorkingSet().inFlightMetalDrawableBytes, pending.inFlightMetalDrawableBytes);
    gate.signaledValue = 1;
    [CATransaction flush];
    [self waitForExpectations:@[feedback] timeout:5];
    XCTAssertEqual(rasterWorkingSet().inFlightMetalDrawableBytes, baseline.inFlightMetalDrawableBytes);
    XCTAssertEqual(availableRasterBytes(), baseline.availableBytes());
  }
  [root removeFromSuperview];
}

- (void)testRecoveryReusesLayerOnlyAfterItsFirstSingleDrawableWasSkipped
{
  using namespace facebook::react::skia;
  XCTSkipIf(TARGET_OS_SIMULATOR, @"Requires drawable presentation feedback");
  RCTSkiaMetalRenderer *metal = [RCTSkiaMetalRenderer renderer];
  XCTSkipUnless(metal, @"Requires a Metal renderer");
  // An unattached layer cannot present on screen.
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 32, 32)];
  auto plan = composition::FrameDrawPlan::capture(
      0, 0, {}, {0}, root, @{}, @[], root.bounds, 1, {.current = [] { return true; }});
  XCTAssertTrue(bool(plan));
  if (!plan) return;
  for (bool independent : {true, false}) {
    std::vector<composition::MetalBatch> batches = {{root, 0, root.bounds, root.bounds.size, {}, independent}};
    [metal warmLayers:batches];
    CALayer *original = root.layer.sublayers.lastObject;
    XCTAssertNotNil(original);
    for (int attempt = 0; attempt < 2; ++attempt) {
      BOOL prepared = [metal prepareFrame:*plan batches:batches];
      XCTAssertTrue(prepared);
      if (!prepared) return;
      XCTestExpectation *feedback = [self expectationWithDescription:@"Drawable skipped"];
      [metal presentPrepared:^(CFTimeInterval time) {
        XCTAssertEqual(time, 0);
        [feedback fulfill];
      }];
      [self waitForExpectations:@[feedback] timeout:5];
      [metal warmLayers:batches];
      XCTAssertEqual(root.layer.sublayers.lastObject == original, attempt == 0);
    }
  }
}

- (void)testMetalContentHostsShareTheirSurfaceAllowanceWhileAnotherSurfaceIsInFlight
{
  using namespace facebook::react::skia;
  auto first = [RCTSkiaMetalRenderer renderer];
  XCTSkipUnless(first, @"Requires a Metal renderer");
  auto content = [RCTSkiaMetalRenderer rendererSharingSurfaceWith:first];
  auto peer = [RCTSkiaMetalRenderer renderer];
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 128, 128)];
  auto plan = composition::FrameDrawPlan::capture(
      0, 0, {}, {0}, root, @{}, @[], root.bounds, 1, {.current = [] { return true; }});
  XCTAssertTrue(bool(plan));
  if (!plan) return;
  std::vector<composition::MetalBatch> small = {{root, 0, root.bounds, root.bounds.size, {}}};
  // The display buffer and offscreen target together require at least 32 MiB.
  auto large = small;
  large.front().pixels = CGSizeMake(2048, 2048);
  [first warmLayers:small];
  [content warmLayers:large];
  auto reusable = small;
  reusable.front().independent = true;
  [peer warmLayers:reusable];
  auto before = availableRasterBytes();
  XCTAssertTrue([first prepareFrame:*plan batches:small]);
  XCTAssertTrue([content prepareFrame:*plan batches:large]);
  [content discardPrepared];
  XCTAssertTrue([peer prepareFrame:*plan batches:reusable]);
  __weak id peerTarget = [peer valueForKey:@"retainedTarget"];
  XCTAssertNotNil(peerTarget);
  auto withPeer = availableRasterBytes();
  XCTAssertFalse([content prepareFrame:*plan batches:large]);
  // The peer still owns a prepared drawable. Dropping its cached target
  // cannot increase the requesting surface's share.
  XCTAssertNotNil([peer valueForKey:@"retainedTarget"]);
  XCTAssertEqual(availableRasterBytes(), withPeer);
  [peer discardPrepared];
  XCTAssertTrue([content prepareFrame:*plan batches:large]);
  [content removeLayers];
  [first removeLayers];
  [peer removeLayers];
  XCTAssertEqual(availableRasterBytes(), before);
}

- (void)testStoppingRetiredScenePreservesReplacementWithSameSurfaceId
{
  using namespace facebook::react;
  XCTSkipUnless(skia::available(), @"Requires the Skia surface backend");
  constexpr SurfaceId surface = -219;
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
  RCTComponentViewRegistry *registry = [RCTComponentViewRegistry new];
  RCTSkiaScene *oldScene = [[RCTSkiaScene alloc] initWithRoot:root registry:registry surfaceId:surface useMetal:NO];
  [oldScene stop];
  XCTAssertFalse(skia::contains(surface));

  RCTSkiaScene *newScene = [[RCTSkiaScene alloc] initWithRoot:root registry:registry surfaceId:surface useMetal:NO];
  [oldScene stop];
  XCTAssertTrue(skia::contains(surface));
  // An attached empty surface can publish a valid input frame.
  [newScene displayFrame];
  XCTAssertNotNil([newScene frameAtTime:CACurrentMediaTime()]);
  [newScene stop];
  XCTAssertNil([newScene frameAtTime:CACurrentMediaTime()]);
  XCTAssertFalse(skia::contains(surface));
}

- (void)testReplacingLiveRootRetiresItsInputBeforeDelayedStop
{
  using namespace facebook::react;
  XCTSkipUnless(skia::available(), @"Requires the Skia surface backend");
  constexpr SurfaceId surface = -220;
  RCTComponentViewRegistry *registry = [RCTComponentViewRegistry new];
  UIView *oldRoot = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
  UIView *newRoot = [[UIView alloc] initWithFrame:oldRoot.frame];
  RCTSkiaScene *first = [[RCTSkiaScene alloc] initWithRoot:oldRoot registry:registry surfaceId:surface useMetal:NO];
  [first displayFrame];
  XCTAssertNotNil([first frameAtTime:CACurrentMediaTime()]);

  RCTSkiaScene *replacement = [[RCTSkiaScene alloc] initWithRoot:newRoot registry:registry surfaceId:surface useMetal:NO];
  XCTAssertEqual(oldRoot.gestureRecognizers.count, 0u);
  XCTAssertNil([first frameAtTime:CACurrentMediaTime()]);
  [first stop];
  XCTAssertTrue(skia::contains(surface));
  [replacement displayFrame];
  XCTAssertNotNil([replacement frameAtTime:CACurrentMediaTime()]);
  [replacement stop];
  XCTAssertFalse(skia::contains(surface));
}

- (void)testDelayedContainerDetachPreservesTheReplacementViewport
{
  using namespace facebook::react;
  XCTSkipUnless(skia::available(), @"Requires the Skia surface backend");
  constexpr SurfaceId surface = -221;
  RCTMountingManager *manager = [RCTMountingManager new];
  UIView *first = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
  UIView *replacement = [[UIView alloc] initWithFrame:first.frame];

  for (BOOL useSkia : {YES, NO}) {
    [manager attachSurfaceToView:first surfaceId:surface useSkia:YES useMetal:NO];
    [manager detachSurfaceFromView:first surfaceId:surface];
    [manager attachSurfaceToView:replacement surfaceId:surface useSkia:useSkia useMetal:NO];
    auto registry = manager.componentViewRegistry;
    RCTViewComponentView *root = (RCTViewComponentView *)[registry findComponentViewWithTag:surface];
    [manager detachSurfaceFromView:first surfaceId:surface];
    XCTAssertEqual(root.superview, replacement);
    XCTAssertEqual([registry findComponentViewWithTag:surface], root);
    if (useSkia) {
      XCTAssertTrue(skia::contains(surface));
      [root.skiaScene displayFrame];
      XCTAssertNotNil([root.skiaScene frameAtTime:CACurrentMediaTime()]);
    }
    [manager detachSurfaceFromView:replacement surfaceId:surface];
    XCTAssertNil([registry findComponentViewWithTag:surface]);
    XCTAssertFalse(skia::contains(surface));
  }
}

- (void)testVirtualAccessibilityElementTracksMountsBeforeDisplay
{
  using namespace facebook::react;
  constexpr SurfaceId surface = -11501;
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 80)];
  RCTSkiaScene *scene = [[RCTSkiaScene alloc] initWithRoot:root registry:[RCTComponentViewRegistry new]
                                                surfaceId:surface useMetal:NO];
  ShadowView button;
  button.surfaceId = surface;
  button.tag = 11502;
  button.componentHandle = ViewShadowNode::Handle();
  auto props = std::make_shared<ViewProps>();
  props->accessible = true;
  props->accessibilityLabel = "Show replies";
  props->accessibilityTraits = AccessibilityTraits::Button;
  button.props = props;
  button.layoutMetrics.frame = {{4, 6}, {48, 24}};
  ShadowViewMutationList projected;
  skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(button),
                            ShadowViewMutation::InsertMutation(surface, button, 0)}, {}}, projected);

  UIAccessibilityElement *element = [scene accessibilityElementForTag:button.tag];
  XCTAssertNotNil(element);
  XCTAssertEqual(root.accessibilityElements.count, 1u);
  XCTAssertEqual(root.accessibilityElements.firstObject, element);
  XCTAssertEqualObjects(element.accessibilityLabel, @"Show replies");
  XCTAssertTrue(element.accessibilityTraits & UIAccessibilityTraitButton);
  XCTAssertTrue(CGRectEqualToRect(element.accessibilityFrameInContainerSpace, CGRectMake(4, 6, 48, 24)));

  auto updated = button;
  auto updatedProps = std::make_shared<ViewProps>(*props);
  updatedProps->accessibilityLabel = "Hide replies";
  updated.props = updatedProps;
  updated.layoutMetrics.frame.origin = {15, 20};
  skia::mount({surface, 2, {ShadowViewMutation::UpdateMutation(button, updated, surface)}, {}}, projected);
  XCTAssertEqual([scene accessibilityElementForTag:button.tag], element);
  XCTAssertEqualObjects(element.accessibilityLabel, @"Hide replies");
  XCTAssertTrue(CGRectEqualToRect(element.accessibilityFrameInContainerSpace, CGRectMake(15, 20, 48, 24)));

  skia::mount({surface, 3, {ShadowViewMutation::RemoveMutation(surface, updated, 0),
                            ShadowViewMutation::DeleteMutation(updated)}, {}}, projected);
  XCTAssertNil([scene accessibilityElementForTag:button.tag]);
  XCTAssertEqual(root.accessibilityElements.count, 0u);
  [scene stop];
}

- (void)testProjectedTextInputPreservesMarkedTextAcrossLayout
{
  using namespace facebook::react;
  constexpr SurfaceId surface = 11601;
  constexpr Tag tag = 11602;
  ComponentDescriptorParameters params{.eventDispatcher = {}, .contextContainer = std::make_shared<ContextContainer>(),
                                       .flavor = nullptr};
  RootComponentDescriptor roots(params);
  TextInputComponentDescriptor inputs(params);
  auto rootNode = std::static_pointer_cast<RootShadowNode>(roots.createShadowNode(
      {.props = RootShadowNode::defaultSharedProps()}, roots.createFamily({surface, surface, nullptr})));
  auto inputNode = inputs.createShadowNode({.props = TextInputShadowNode::defaultSharedProps()},
                                           inputs.createFamily({tag, surface, nullptr}));
  ShadowView input(*inputNode);
  input.layoutMetrics.frame = {{4, 6}, {100, 32}};
  auto coordinator = std::make_shared<MountingCoordinator>(ShadowTreeRevision{rootNode, 1, {}});
  auto batch = std::make_shared<TestMountBatch>();
  coordinator->setMountingOverrideDelegate(batch);

  auto registry = [RCTComponentViewRegistry new];
  [registry.componentViewFactory registerComponentViewClass:RCTTextInputComponentView.class];
  auto manager = [RCTMountingManager new];
  manager.componentViewRegistry = registry;
  UIView *container = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 180, 100)];
  [UIApplication.sharedApplication.delegate.window.rootViewController.view addSubview:container];
  [manager attachSurfaceToView:container surfaceId:surface useSkia:YES useMetal:NO];
  RCTViewComponentView *root = (RCTViewComponentView *)[registry findComponentViewWithTag:surface];
  root.frame = container.bounds;
  batch->mutations = {ShadowViewMutation::CreateMutation(input), ShadowViewMutation::InsertMutation(surface, input, 0)};
  [manager scheduleTransaction:coordinator];
  [root.skiaScene displayFrame];
  RCTTextInputComponentView *view = (RCTTextInputComponentView *)[registry findComponentViewWithTag:tag];
  UITextField *field = (UITextField *)view.accessibilityElement;
  XCTAssertTrue([field isKindOfClass:UITextField.class]);
  XCTAssertTrue([field becomeFirstResponder]);
  [field setMarkedText:@"ni" selectedRange:NSMakeRange(1, 0)];
  XCTAssertEqualObjects([field textInRange:field.markedTextRange], @"ni");

  auto moved = input;
  moved.layoutMetrics.frame.origin = {24, 36};
  batch->mutations = {ShadowViewMutation::UpdateMutation(input, moved, surface)};
  [manager scheduleTransaction:coordinator];
  [root.skiaScene displayFrame];
  XCTAssertTrue(CGRectEqualToRect([view convertRect:view.bounds toView:root], CGRectMake(24, 36, 100, 32)));
  XCTAssertTrue(field.isFirstResponder);
  XCTAssertEqualObjects([field textInRange:field.markedTextRange], @"ni");
  XCTAssertTrue(field.selectedTextRange.isEmpty);
  XCTAssertEqual([field offsetFromPosition:field.beginningOfDocument toPosition:field.selectedTextRange.start], 1);
  [field unmarkText];
  XCTAssertNil(field.markedTextRange);
  XCTAssertEqualObjects(field.text, @"ni");
  [field resignFirstResponder];
  batch->mutations = {ShadowViewMutation::RemoveMutation(surface, moved, 0), ShadowViewMutation::DeleteMutation(moved)};
  [manager scheduleTransaction:coordinator];
  [manager detachSurfaceFromView:container surfaceId:surface];
  [container removeFromSuperview];
}

- (void)testProjectedSwitchBatchBlocksPublicationUntilUIKitMountCompletes
{
  using namespace facebook::react;
  XCTSkipUnless(skia::available(), @"Requires the Skia surface backend");
  constexpr SurfaceId surface = 601;
  constexpr Tag tag = 602;
  auto context = std::make_shared<ContextContainer>();
  ComponentDescriptorParameters params{.eventDispatcher = {}, .contextContainer = context, .flavor = nullptr};
  RootComponentDescriptor roots(params);
  SwitchComponentDescriptor switches(params);
  auto empty = std::static_pointer_cast<RootShadowNode>(roots.createShadowNode(
      {.props = RootShadowNode::defaultSharedProps()}, roots.createFamily({surface, surface, nullptr})));
  auto props = std::make_shared<SwitchProps>();
  props->collapsable = false;
  auto child = switches.createShadowNode({.props = props}, switches.createFamily({tag, surface, nullptr}));
  ShadowView island(*child);
  auto coordinator = std::make_shared<MountingCoordinator>(ShadowTreeRevision{empty, 1, {}});
  auto batch = std::make_shared<TestMountBatch>();
  coordinator->setMountingOverrideDelegate(batch);

  auto registry = [RCTSkiaMountTestRegistry new];
  [registry.componentViewFactory registerComponentViewClass:[RCTSwitchComponentView class]];
  auto manager = [RCTMountingManager new];
  manager.componentViewRegistry = registry;
  UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 80)];
  [manager attachSurfaceToView:root surfaceId:surface useSkia:YES useMetal:NO];
  auto status = [] {
    skia::HitFrameHandle hit;
    skia::FrameHandle frame;
    skia::frame(surface, surface, hit, frame);
    return skia::frameStatus(surface, surface, frame);
  };
  __block NSUInteger blocked = 0;
  registry.onLookup = ^(Tag lookup) {
    if (lookup == tag && status() == skia::FrameStatus::AwaitingNativeMount)
      ++blocked;
  };
  batch->mutations = {ShadowViewMutation::CreateMutation(island), ShadowViewMutation::InsertMutation(surface, island, 0)};
  [manager scheduleTransaction:coordinator];
  XCTAssertGreaterThan(blocked, 0u);
  XCTAssertNotNil([registry findComponentViewWithTag:tag].superview);
  XCTAssertTrue(status() == skia::FrameStatus::Current);
  blocked = 0;
  batch->mutations = {ShadowViewMutation::RemoveMutation(surface, island, 0), ShadowViewMutation::DeleteMutation(island)};
  [manager scheduleTransaction:coordinator];
  XCTAssertGreaterThan(blocked, 0u);
  XCTAssertNil([registry findComponentViewWithTag:tag]);
  XCTAssertTrue(status() == skia::FrameStatus::Current);
  registry.onLookup = nil;
  [manager detachSurfaceFromView:root surfaceId:surface];
}

@end
