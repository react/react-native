/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import type {FeatureFlagDefinitions, FeatureFlagValue} from '../../types';

import {
  DO_NOT_MODIFY_COMMENT,
  getKotlinTypeFromDefaultValue,
} from '../../utils';
import signedsource from 'signedsource';

function getKotlinDynamicTypeFromDefaultValue(
  defaultValue: FeatureFlagValue,
): string {
  return typeof defaultValue === 'number'
    ? 'Number'
    : getKotlinTypeFromDefaultValue(defaultValue);
}

function getKotlinValueFromAny(defaultValue: FeatureFlagValue): string {
  return typeof defaultValue === 'number'
    ? '(it as Number).toDouble()'
    : `it as ${getKotlinTypeFromDefaultValue(defaultValue)}`;
}

export default function (definitions: FeatureFlagDefinitions): string {
  return signedsource.signFile(`/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * ${signedsource.getSigningToken()}
 */

${DO_NOT_MODIFY_COMMENT}

package com.facebook.react.internal.featureflags

import kotlin.reflect.KClass

/**
 * A [ReactNativeFeatureFlagsProvider] that takes flag values from [values], keyed by flag name,
 * and falls back to [base] for the flags not defined in it. A value of the wrong type throws when
 * its flag is read.
 */
public class ReactNativeFeatureFlagsDynamicProvider(
    private val values: Map<String, Any>,
    private val base: ReactNativeFeatureFlagsProvider = ReactNativeFeatureFlagsDefaults(),
) : ReactNativeFeatureFlagsProvider {
  public val unknownFlagNames: Set<String>
    get() = values.keys - flagTypes.keys - jsOnlyFlagTypes.keys

  public val mistypedFlagNames: Set<String>
    get() =
        values
            .filterKeys { (flagTypes[it] ?: jsOnlyFlagTypes[it])?.isInstance(values[it]) == false }
            .keys

  override fun jsOnlyFlagOverrides(): Map<String, Any> =
      base.jsOnlyFlagOverrides() +
          values
              .filterKeys { it in jsOnlyFlagTypes }
              .mapValues { (_, value) -> if (value is Number) value.toDouble() else value }

${Object.entries(definitions.common)
  .map(
    ([flagName, flagConfig]) =>
      `  override fun ${flagName}(): ${getKotlinTypeFromDefaultValue(
        flagConfig.defaultValue,
      )} =
      values["${flagName}"]?.let { ${getKotlinValueFromAny(
        flagConfig.defaultValue,
      )} } ?: base.${flagName}()`,
  )
  .join('\n\n')}

  private companion object {
    private val flagTypes: Map<String, KClass<*>> =
        mapOf(
${Object.entries(definitions.common)
  .map(
    ([flagName, flagConfig]) =>
      `            "${flagName}" to ${getKotlinDynamicTypeFromDefaultValue(flagConfig.defaultValue)}::class,`,
  )
  .join('\n')}
        )

    private val jsOnlyFlagTypes: Map<String, KClass<*>> =
        mapOf(
${Object.entries(definitions.jsOnly)
  .map(
    ([flagName, flagConfig]) =>
      `            "${flagName}" to ${getKotlinDynamicTypeFromDefaultValue(flagConfig.defaultValue)}::class,`,
  )
  .join('\n')}
        )
  }
}
`);
}
