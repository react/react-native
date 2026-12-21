/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <vector>

#import <React/Graphics.h>
#import <React/RCTBorderDrawing.h>
#import <React/RCTDefines.h>
#import <UIKit/UIKit.h>

RCT_EXTERN CALayer *RCTGetBoxShadowLayer(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize);

/**
 * Same as RCTGetBoxShadowLayer, with the corner curve of the view the shadow belongs to. With
 * kCACornerCurveContinuous and uniform corner radii, the shadow follows the same continuous corners Core Animation
 * draws for the view (`borderCurve: 'continuous'`).
 */
RCT_EXTERN CALayer *RCTGetBoxShadowLayerWithCornerCurve(
    const facebook::react::BoxShadow &shadow,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize,
    CALayerCornerCurve cornerCurve);

/**
 * Sets the layer's own shadow properties to an outset box shadow, with no mask. Only for a layer whose opaque
 * background hides the part of the shadow under it.
 */
RCT_EXTERN void
RCTApplyOutsetBoxShadowToLayer(const facebook::react::BoxShadow &shadow, RCTCornerRadii cornerRadii, CALayer *layer);
