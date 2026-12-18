/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewStyleProp} from '../StyleSheet/StyleSheet';
import type {RootTag} from '../Types/RootTagTypes';
import type {DisplayModeType} from './DisplayMode';
import type {IPerformanceLogger} from './IPerformanceLogger.flow';

import * as React from 'react';

// $FlowFixMe[unclear-type]
type HeadlessTask = (taskData: any) => Promise<void>;
export type TaskProvider = () => HeadlessTask;

// $FlowFixMe[unclear-type]
export type ComponentProvider = () => React.ComponentType<any>;
export type ComponentProviderInstrumentationHook = (
  component_: ComponentProvider,
  scopedPerformanceLogger: IPerformanceLogger,
  // $FlowFixMe[unclear-type]
) => React.ComponentType<any>;
export type RootConfig = Readonly<{
  identifierPrefix?: string,
  onCaughtError?: (
    error: unknown,
    errorInfo: {
      readonly componentStack?: ?string,
      readonly errorBoundary?: ?React.Component<unknown, unknown>,
    },
  ) => void,
  onRecoverableError?: (
    error: unknown,
    errorInfo: {readonly componentStack?: ?string},
  ) => void,
  onUncaughtError?: (
    error: unknown,
    errorInfo: {readonly componentStack?: ?string},
  ) => void,
}>;

export type AppConfig = {
  appKey: string,
  component?: ComponentProvider,
  run?: Runnable,
  section?: boolean,
  renderRootOptions?: RootConfig,
  ...
};
export type AppParameters = {
  initialProps: Readonly<{[key: string]: unknown, ...}>,
  rootTag: RootTag,
};
export type Runnable = (
  appParameters: AppParameters,
  displayMode: DisplayModeType,
) => void;
export type Runnables = {[appKey: string]: Runnable};
export type Registry = {
  sections: ReadonlyArray<string>,
  runnables: Runnables,
  ...
};
export type WrapperComponentProvider = (
  appParameters?: AppParameters,
  appKey?: string,
  // $FlowFixMe[unclear-type]
) => React.ComponentType<any>;
export type RootViewStyleProvider = (
  appParameters: AppParameters,
) => ViewStyleProp;
