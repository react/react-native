/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {TurboModule} from '../../../../Libraries/TurboModule/RCTExport';

import * as TurboModuleRegistry from '../../../../Libraries/TurboModule/TurboModuleRegistry';

export interface Spec extends TurboModule {
  readonly encode: (
    data: ArrayBuffer,
    byteOffset: number,
    byteLength: number,
  ) => string;
  readonly decode: (text: string, output: ArrayBuffer) => void;
}

export default TurboModuleRegistry.get<Spec>('NativeBase64Cxx') as ?Spec;
