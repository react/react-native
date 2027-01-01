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
 * The layers for all box shadows of a view, in the order to add them as sublayers. Two or more outset shadows that
 * each need a mask share one layer with one mask: Core Animation renders each masked layer in its own offscreen pass,
 * so this takes one pass instead of one per shadow.
 */
RCT_EXTERN NSArray<CALayer *> *RCTGetBoxShadowLayers(
    const std::vector<facebook::react::BoxShadow> &shadows,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CGSize layerSize,
    CALayerCornerCurve cornerCurve);
