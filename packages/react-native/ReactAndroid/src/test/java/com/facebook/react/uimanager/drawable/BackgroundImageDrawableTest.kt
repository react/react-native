/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.drawable

import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.style.BackgroundRepeat
import com.facebook.react.uimanager.style.BackgroundRepeatKeyword
import com.facebook.react.uimanager.style.BackgroundSize
import com.facebook.react.uimanager.style.BackgroundSizeLengthPercentage
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test

class BackgroundImageDrawableTest {
  @Test
  fun autoYAxisKeepsContainerHeight() {
    val size =
        BackgroundSize.LengthPercentageAuto(
            BackgroundSizeLengthPercentage(
                LengthPercentage(10f, LengthPercentageType.PERCENT),
                null,
            ),
        )

    val result = calculateBackgroundImageSize(200f, 100f, 200f, 100f, size, null)

    assertThat(result).isEqualTo(20f to 100f)
  }

  @Test
  fun explicitAxesAreResolvedIndependently() {
    val size =
        BackgroundSize.LengthPercentageAuto(
            BackgroundSizeLengthPercentage(
                LengthPercentage(25f, LengthPercentageType.PERCENT),
                LengthPercentage(12f, LengthPercentageType.PERCENT),
            ),
        )

    val result = calculateBackgroundImageSize(200f, 100f, 200f, 100f, size, null)

    assertThat(result).isEqualTo(50f to 12f)
  }

  @Test
  fun coverFillsTheAreaKeepingTheRatio() {
    val result =
        calculateBackgroundImageSize(
            300f,
            200f,
            100f,
            100f,
            BackgroundSize.Cover,
            null,
            hasIntrinsicRatio = true,
        )

    assertThat(result).isEqualTo(300f to 300f)
  }

  @Test
  fun containFitsInsideTheAreaKeepingTheRatio() {
    val result =
        calculateBackgroundImageSize(
            300f,
            200f,
            100f,
            100f,
            BackgroundSize.Contain,
            null,
            hasIntrinsicRatio = true,
        )

    assertThat(result).isEqualTo(200f to 200f)
  }

  @Test
  fun coverWithoutARatioKeepsTheGivenSize() {
    val result = calculateBackgroundImageSize(300f, 200f, 300f, 200f, BackgroundSize.Cover, null)

    assertThat(result).isEqualTo(300f to 200f)
  }

  @Test
  fun roundOnOneAxisDoesNotRescaleContainOnTheOther() {
    val result =
        calculateBackgroundImageSize(
            300f,
            200f,
            100f,
            100f,
            BackgroundSize.Contain,
            BackgroundRepeat(BackgroundRepeatKeyword.Round, BackgroundRepeatKeyword.NoRepeat),
            hasIntrinsicRatio = true,
        )

    assertThat(result).isEqualTo(150f to 200f)
  }
}
