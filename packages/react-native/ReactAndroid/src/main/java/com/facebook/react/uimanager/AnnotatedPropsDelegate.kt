/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

/**
 * Marks a [ViewManagerDelegate] that sets exactly the props its view manager declares with
 * [com.facebook.react.uimanager.annotations.ReactProp] and
 * [com.facebook.react.uimanager.annotations.ReactPropGroup]. [ViewManager.getNativeProps] reports
 * those props for a manager with such a delegate even when
 * `skipNativePropsForViewManagerWithDelegateAndroid` is on.
 */
internal interface AnnotatedPropsDelegate
