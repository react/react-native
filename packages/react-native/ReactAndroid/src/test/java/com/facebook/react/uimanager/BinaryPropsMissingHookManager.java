/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager;

import android.view.View;

public class BinaryPropsMissingHookManager extends SimpleViewManager<View> {
  public static class Dependency {}

  public void unused(Dependency dependency) {}

  @Override
  public String getName() {
    return "MissingHookDependency";
  }

  @Override
  protected View createViewInstance(ThemedReactContext context) {
    return new View(context);
  }

  @Override
  protected ViewManagerDelegate<View> getDelegate() {
    return new BaseViewManagerDelegate<View, BinaryPropsMissingHookManager>(this) {
      @Override
      public boolean supportsBinaryProps() {
        return true;
      }
    };
  }
}
