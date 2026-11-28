/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {RenderRootOptions} from '../../Renderer/shims/ReactNativeTypes';

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import {dangerouslyResetForTesting} from '../../../src/private/featureflags/ReactNativeFeatureFlagsBase';
import ExceptionsManager from '../../Core/ExceptionsManager';
import * as React from 'react';

const renderApplication = require('../renderApplication').default;
const render = require('@react-native/jest-preset/jest/renderer');

// Use the production container to observe the release surface after an error
jest.mock('../AppContainer', () => jest.requireActual('../AppContainer-prod'));

// Capture the element and error handlers that `renderApplication` passes to
// Fabric, and render the element with the test renderer instead
const mockFabricRender = jest.fn();
jest.mock('../../Renderer/shims/ReactFabric', () => ({
  render: mockFabricRender,
}));

describe('renderApplication', () => {
  afterEach(() => {
    mockFabricRender.mockClear();
    jest.restoreAllMocks();
    dangerouslyResetForTesting();
  });

  test('leaves the root View empty and reports a non-fatal error when enabled', async () => {
    ReactNativeFeatureFlags.override({enableRootErrorBoundary: () => true});
    const error = new Error('Thrown while rendering');
    const handleException = jest
      .spyOn(ExceptionsManager, 'handleException')
      .mockImplementation(() => {});
    // Silence React's default caught-error log from the test renderer
    jest.spyOn(console, 'error').mockImplementation(() => {});

    const {element, options} = renderApplicationWithError(error);
    const renderer = await render.create(element);
    const output = renderer.toJSON();
    await render.unmount(renderer);
    // Call the caught-error handler that Fabric receives, because the test
    // renderer does not accept error handlers
    options.onCaughtError?.(error, {});

    expect(output).toMatchObject({type: 'View', children: null});
    expect(handleException).toHaveBeenCalledWith(error, false);
  });

  test('leaves the render error uncaught by default', async () => {
    const error = new Error('Thrown while rendering');
    const {element} = renderApplicationWithError(error);

    // The test renderer rethrows errors that reach the uncaught error path
    await expect(render.create(element)).rejects.toBe(error);
  });
});

function renderApplicationWithError(error: Error): {
  element: React.MixedElement,
  options: RenderRootOptions,
} {
  function RootComponent(): React.Node {
    throw error;
  }

  renderApplication({RootComponent, initialProps: {}, rootTag: 1});
  const [element, , , , options] = mockFabricRender.mock.calls[0];
  return {element, options};
}
