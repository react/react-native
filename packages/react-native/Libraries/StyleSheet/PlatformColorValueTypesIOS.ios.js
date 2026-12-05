/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ColorValue} from './StyleSheet';

import {DynamicColorIOSPrivate} from './PlatformColorValueTypes.ios';

/**
 * DynamicColorIOS is deprecated and will be removed in a future release.
 * Use the `prefers-color-scheme` and `prefers-contrast` media queries instead.
 * @deprecated
 */
export type DynamicColorIOSTuple = {
  light: ColorValue,
  dark: ColorValue,
  highContrastLight?: ColorValue,
  highContrastDark?: ColorValue,
};

/**
 * Specify color to display depending on the current system appearance settings
 *
 * DynamicColorIOS is deprecated and will be removed in a future release.
 * Use the `prefers-color-scheme` and `prefers-contrast` media queries instead.
 *
 * @param tuple Colors you want to use for "light mode" and "dark mode"
 * @platform ios
 * @deprecated
 */
export const DynamicColorIOS = (tuple: DynamicColorIOSTuple): ColorValue => {
  return DynamicColorIOSPrivate({
    light: tuple.light,
    dark: tuple.dark,
    highContrastLight: tuple.highContrastLight,
    highContrastDark: tuple.highContrastDark,
  });
};
