/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager;

import android.view.View;

class BinaryPropsLegacyDelegate
    extends BaseViewManagerDelegate<View, BinaryPropsSettersTest.FallbackManager> {
  private final ViewManagerPropertyUpdater.GenericViewManagerDelegate<View> mapDelegate;

  BinaryPropsLegacyDelegate(BinaryPropsSettersTest.FallbackManager manager) {
    super(manager);
    mapDelegate = new ViewManagerPropertyUpdater.GenericViewManagerDelegate<>(manager);
  }

  @Override
  public void setProperty(View view, String name, Object value) {
    mapDelegate.setProperty(view, name, value);
  }
}
