/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import type {FeatureFlagDefinitions, OSSReleaseStageValue} from '../../types';

import {
  DO_NOT_MODIFY_COMMENT,
  getCxxJsOnlyOverrideFromValue,
  getCxxTypeFromDefaultValue,
  getCxxValueFromDefaultValue,
} from '../../utils';
import signedsource from 'signedsource';

function getClassName(ossReleaseStage: OSSReleaseStageValue): string {
  if (ossReleaseStage === 'experimental') {
    return 'ReactNativeFeatureFlagsOverridesOSSExperimental';
  } else if (ossReleaseStage === 'canary') {
    return 'ReactNativeFeatureFlagsOverridesOSSCanary';
  }

  return 'ReactNativeFeatureFlagsOverridesOSSStable';
}

function getParentClassName(ossReleaseStage: OSSReleaseStageValue): string {
  if (ossReleaseStage === 'experimental') {
    return 'ReactNativeFeatureFlagsOverridesOSSCanary';
  } else if (ossReleaseStage === 'canary') {
    return 'ReactNativeFeatureFlagsOverridesOSSStable';
  }

  return 'ReactNativeFeatureFlagsProvider';
}

function getJsOnlyFlagOverrides(
  definitions: FeatureFlagDefinitions,
  ossReleaseStage: OSSReleaseStageValue,
): ?string {
  const jsOnlyFlags = Object.entries(definitions.jsOnly).filter(
    ([flagName, flagConfig]) => flagConfig.ossReleaseStage === ossReleaseStage,
  );
  if (jsOnlyFlags.length === 0) {
    return null;
  }

  return `  ReactNativeFeatureFlagsJsOnlyOverrides jsOnlyFlagOverrides() override {
    auto overrides = ${getParentClassName(ossReleaseStage)}::jsOnlyFlagOverrides();
${jsOnlyFlags
  .map(
    ([flagName, flagConfig]) =>
      `    overrides["${flagName}"] = ${getCxxJsOnlyOverrideFromValue(
        flagConfig.metadata.expectedReleaseValue,
      )};`,
  )
  .join('\n')}
    return overrides;
  }`;
}

export default function (
  definitions: FeatureFlagDefinitions,
  ossReleaseStage: OSSReleaseStageValue,
): string {
  return signedsource.signFile(`/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * ${signedsource.getSigningToken()}
 */

${DO_NOT_MODIFY_COMMENT}

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/featureflags/${getParentClassName(ossReleaseStage)}.h>

namespace facebook::react {

class ${getClassName(ossReleaseStage)} : public ${getParentClassName(ossReleaseStage)} {
 public:
    ${getClassName(ossReleaseStage)}() = default;

${[
  ...Object.entries(definitions.common).map(([flagName, flagConfig]) => {
    if (flagConfig.ossReleaseStage === ossReleaseStage) {
      return `  ${getCxxTypeFromDefaultValue(
        flagConfig.metadata.expectedReleaseValue,
      )} ${flagName}() override {
    return ${getCxxValueFromDefaultValue(flagConfig.metadata.expectedReleaseValue)};
  }`;
    }
  }),
  getJsOnlyFlagOverrides(definitions, ossReleaseStage),
]
  .filter(Boolean)
  .join('\n\n')}
};

} // namespace facebook::react
`);
}
