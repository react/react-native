/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/cxxstableapi/FrameworksGuard.h>

#import <UIKit/UIKit.h>

// Native gesture integrations resolve virtual tags in the presented scene.
@interface RCTSkiaScene : NSObject
+ (instancetype)sceneForGestureTag:(NSNumber *)tag;
@property (nonatomic, weak, readonly) UIView *gestureHost;
- (BOOL)resolveGestureTag:(NSNumber *)tag
                  atPoint:(CGPoint)point
                transform:(CGAffineTransform *)transform
                   bounds:(CGRect *)bounds;
@end
