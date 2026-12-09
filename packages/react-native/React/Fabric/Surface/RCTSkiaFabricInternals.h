/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/PrivateGuard.h>

#import "RCTSkiaSurfaceView.h"

#ifdef __cplusplus
#import <React/RCTMountingManager.h>
#import <React/RCTViewComponentView.h>

NS_ASSUME_NONNULL_BEGIN

@interface RCTMountingManager ()
- (void)attachSurfaceToView:(UIView *)view
                  surfaceId:(facebook::react::SurfaceId)surfaceId
                    useSkia:(BOOL)useSkia
                   useMetal:(BOOL)useMetal;
- (void)dispatchCommand:(ReactTag)reactTag
              surfaceId:(facebook::react::SurfaceId)surfaceId
            commandName:(NSString *)commandName
                   args:(NSArray *)args;
- (void)sendAccessibilityEvent:(ReactTag)reactTag
                     surfaceId:(facebook::react::SurfaceId)surfaceId
                     eventType:(NSString *)eventType;
- (facebook::react::ComponentHandle)componentHandleForMountedTag:(ReactTag)tag;
@end

@interface RCTViewComponentView ()
@property (nonatomic, weak, nullable) RCTSkiaScene *skiaScene;
@end

NS_ASSUME_NONNULL_END
#endif

@class RCTComponentViewRegistry;

NS_ASSUME_NONNULL_BEGIN

@interface RCTSkiaScene ()
- (instancetype)initWithRoot:(UIView *)root
                    registry:(RCTComponentViewRegistry *)registry
                   surfaceId:(int)surfaceId
                    useMetal:(BOOL)useMetal;
+ (BOOL)clipMask:(nullable CALayer *)mask containsLocalPoint:(CGPoint)point;
// Returns NO when UIKit still owns a touch on this instance.
+ (BOOL)prepareToRecycleComponentView:(UIView *)view;
- (void)willMount;
- (void)didMount;
@property (nonatomic, readonly) int surfaceId;
- (BOOL)suppressesTouch:(UITouch *)touch;
- (void)observeNativeTouches:(NSSet<UITouch *> *)touches;
- (void)endNativeTouches:(NSSet<UITouch *> *)touches;
+ (nullable instancetype)sceneContainingView:(nullable UIView *)view withinRoot:(nullable UIView *)root;
// Returns the visible virtual accessibility element, or nil if the tag is absent.
- (nullable UIAccessibilityElement *)accessibilityElementForTag:(int)tag;
- (nullable UIView *)hitTest:(CGPoint)point withEvent:(nullable UIEvent *)event defaultView:(nullable UIView *)view;
- (BOOL)beginVirtualTouch:(UITouch *)touch pagePoint:(CGPoint)page;
- (void)invalidate;
- (void)stop;
@end

NS_ASSUME_NONNULL_END
