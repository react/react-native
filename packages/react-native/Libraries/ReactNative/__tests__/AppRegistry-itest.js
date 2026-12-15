/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_mode *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {createRef, useLayoutEffect} from 'react';
import {AppRegistry, View} from 'react-native';

class ErrorBoundary extends React.Component<
  {children: React.Node},
  {failed: boolean},
> {
  state: {failed: boolean} = {failed: false};

  static getDerivedStateFromError(): {failed: boolean} {
    return {failed: true};
  }

  render(): React.Node {
    return this.state.failed ? null : this.props.children;
  }
}

it('renders a registered component with the initial props passed to runApplication', () => {
  component App(testID: string) {
    return <View testID={testID} />;
  }

  const appKey = 'AppWithInitialProps';
  AppRegistry.registerComponent(appKey, () => App);
  const root = Fantom.createRoot();
  try {
    Fantom.runTask(() => {
      AppRegistry.runApplication(appKey, {
        initialProps: {testID: 'registered-app'},
        rootTag: root.getRootTag(),
      });
    });

    expect(root.getRenderedOutput({props: ['^testID$']}).toJSX())
      .toMatchInlineSnapshot(`
        <rn-view
          testID="registered-app"
        />
      `);
  } finally {
    root.destroy();
  }
});

it('registers and runs both components and custom runnables', () => {
  component ConfiguredApp() {
    return <View testID="configured-app" />;
  }

  const configuredRun = jest.fn();
  const standaloneRun = jest.fn();
  AppRegistry.registerConfig([
    {appKey: 'ConfiguredApp', component: () => ConfiguredApp},
    {appKey: 'ConfiguredRunnable', run: configuredRun},
  ]);
  expect(
    AppRegistry.registerRunnable('StandaloneRunnable', standaloneRun),
  ).toBe('StandaloneRunnable');

  const root = Fantom.createRoot();
  try {
    const appParameters: Parameters<typeof AppRegistry.runApplication>[1] = {
      initialProps: {example: true},
      rootTag: root.getRootTag(),
    };
    Fantom.runTask(() => {
      AppRegistry.runApplication('ConfiguredApp', appParameters);
      AppRegistry.runApplication('ConfiguredRunnable', appParameters);
      AppRegistry.runApplication('StandaloneRunnable', appParameters);
    });

    expect(root.getRenderedOutput({props: ['^testID$']}).toJSX())
      .toMatchInlineSnapshot(`
        <rn-view
          testID="configured-app"
        />
      `);
    expect(configuredRun.mock.calls.map(([params]) => params)).toEqual([
      appParameters,
    ]);
    expect(standaloneRun.mock.calls.map(([params]) => params)).toEqual([
      appParameters,
    ]);
  } finally {
    root.destroy();
  }
});

it('exposes registered sections through the public registry queries', () => {
  component Empty() {
    return null;
  }

  const sectionKey = 'PublicSection';
  const appKey = 'RegularApp';
  AppRegistry.registerSection(sectionKey, () => Empty);
  AppRegistry.registerComponent(appKey, () => Empty);

  expect(AppRegistry.getAppKeys()).toContain(sectionKey);
  expect(AppRegistry.getAppKeys()).toContain(appKey);
  expect(AppRegistry.getSectionKeys()).toContain(sectionKey);
  expect(AppRegistry.getSectionKeys()).not.toContain(appKey);

  const runnable = AppRegistry.getRunnable(sectionKey);
  expect(typeof runnable).toBe('function');
  expect(AppRegistry.getSections()[sectionKey]).toBe(runnable);
  expect(AppRegistry.getSections()[appKey]).toBeUndefined();
  const registry = AppRegistry.getRegistry();
  expect(registry.sections).toContain(sectionKey);
  expect(registry.runnables[sectionKey]).toBe(runnable);
  expect(registry.runnables[appKey]).toBe(AppRegistry.getRunnable(appKey));
});

it('warns about the deprecated boolean without changing how sections are registered', () => {
  component Empty() {
    return null;
  }

  const mockWarn = jest.fn();
  const originalWarn = console.warn;
  Object.defineProperty(console, 'warn', {value: mockWarn});
  try {
    AppRegistry.registerSection('ExplicitSection', () => Empty);
    AppRegistry.registerConfig([
      {appKey: 'ConfiguredSection', component: () => Empty, section: true},
    ]);
    expect(mockWarn).not.toHaveBeenCalled();

    expect(
      AppRegistry.registerComponent('LegacySection', () => Empty, true),
    ).toBe('LegacySection');
    expect(
      AppRegistry.registerComponent('LegacyComponent', () => Empty, false),
    ).toBe('LegacyComponent');
    expect(mockWarn).toHaveBeenCalledTimes(2);
    for (const [message] of mockWarn.mock.calls) {
      expect(message).toContain('Use AppRegistry.registerSection');
    }
  } finally {
    Object.defineProperty(console, 'warn', {value: originalWarn});
  }

  const sectionKeys = AppRegistry.getSectionKeys();
  expect(sectionKeys).toContain('ExplicitSection');
  expect(sectionKeys).toContain('ConfiguredSection');
  expect(sectionKeys).toContain('LegacySection');
  expect(sectionKeys).not.toContain('LegacyComponent');
  expect(AppRegistry.getAppKeys()).toContain('LegacyComponent');
});

it('updates surface props without remounting the registered app', () => {
  const onMount = jest.fn();
  const viewRef = createRef<React.ElementRef<typeof View>>();
  component App(testID: string) {
    useLayoutEffect(() => {
      onMount();
    }, []);
    return <View ref={viewRef} testID={testID} />;
  }

  const appKey = 'AppWithSurfaceUpdates';
  AppRegistry.registerComponent(appKey, () => App);
  const root = Fantom.createRoot();
  try {
    const rootTag = root.getRootTag();
    Fantom.runTask(() => {
      AppRegistry.runApplication(appKey, {
        initialProps: {testID: 'before-update'},
        rootTag,
      });
    });
    const initialView = viewRef.current;
    expect(initialView).not.toBeNull();

    Fantom.runTask(() => {
      AppRegistry.setSurfaceProps(appKey, {
        initialProps: {testID: 'after-update'},
        rootTag,
      });
    });

    expect(root.getRenderedOutput({props: ['^testID$']}).toJSX())
      .toMatchInlineSnapshot(`
        <rn-view
          testID="after-update"
        />
      `);
    expect(viewRef.current).toBe(initialView);
    expect(onMount).toHaveBeenCalledTimes(1);
  } finally {
    root.destroy();
  }
});

it('applies the app wrapper, root view style, and component instrumentation', () => {
  const viewRef = createRef<React.ElementRef<typeof View>>();
  component OriginalApp() {
    return null;
  }
  component InstrumentedApp() {
    return (
      <View ref={viewRef} style={{height: '100%'}} testID="instrumented-app" />
    );
  }
  component Wrapper(children: React.Node) {
    return (
      <View collapsable={false} style={{height: '100%'}} testID="app-wrapper">
        {children}
      </View>
    );
  }
  component Passthrough(children: React.Node) {
    return children;
  }

  AppRegistry.setWrapperComponentProvider(() => Wrapper);
  AppRegistry.setRootViewStyleProvider(() => ({height: 64}));
  AppRegistry.setComponentProviderInstrumentationHook(() => InstrumentedApp);

  const appKey = 'AppWithRootProviders';
  AppRegistry.registerComponent(appKey, () => OriginalApp);
  const root = Fantom.createRoot();
  try {
    Fantom.runTask(() => {
      AppRegistry.runApplication(appKey, {
        initialProps: {},
        rootTag: root.getRootTag(),
      });
    });

    expect(root.getRenderedOutput({props: ['^testID$']}).toJSX())
      .toMatchInlineSnapshot(`
        <rn-view
          testID="app-wrapper"
        >
          <rn-view
            testID="instrumented-app"
          />
        </rn-view>
      `);
    expect(viewRef.current?.getBoundingClientRect().height).toBe(64);
  } finally {
    root.destroy();
    AppRegistry.setWrapperComponentProvider(() => Passthrough);
    AppRegistry.setRootViewStyleProvider(() => null);
    AppRegistry.setComponentProviderInstrumentationHook(provider => provider());
  }
});

it('passes start data to registered headless tasks and cancels a cancellable task', () => {
  const run = jest.fn((_data: unknown) => Promise.resolve());
  const runCancellable = jest.fn((_data: unknown) => Promise.resolve());
  const cancel = jest.fn();
  AppRegistry.registerHeadlessTask('PublicHeadlessTask', () => run);
  AppRegistry.registerCancellableHeadlessTask(
    'PublicCancellableTask',
    () => runCancellable,
    () => cancel,
  );

  const data = {message: 'headless payload'};
  Fantom.runTask(() => {
    AppRegistry.startHeadlessTask(1, 'PublicHeadlessTask', data);
    AppRegistry.startHeadlessTask(2, 'PublicCancellableTask', data);
    AppRegistry.cancelHeadlessTask(2, 'PublicCancellableTask');
  });

  expect(run).toHaveBeenCalledWith(data);
  expect(runCancellable).toHaveBeenCalledWith(data);
  expect(cancel).toHaveBeenCalledTimes(1);
});

function captureConsoleErrors(callback: () => void): Array<unknown> {
  const original = console.error;
  const forward = console.error.bind(console);
  const errors: Array<unknown> = [];
  Object.defineProperty(console, 'error', {
    value: (...args: Array<unknown>) => {
      errors.push(args[0]);
      forward(...args);
    },
  });
  try {
    callback();
  } finally {
    Object.defineProperty(console, 'error', {value: original});
  }
  return errors;
}

it('reports that the legacy unmount API is unsupported in Fabric', () => {
  const root = Fantom.createRoot();
  try {
    const errors = captureConsoleErrors(() => {
      Fantom.runTask(() => {
        AppRegistry.unmountApplicationComponentAtRootTag(root.getRootTag());
      });
    });

    expect(errors).toContain(
      'Unexpected call to unmountApplicationComponentAtRootTag in Fabric.',
    );
  } finally {
    root.destroy();
  }
});

it('reports a caught render error as nonfatal when the handler is undefined', () => {
  const error = new Error('caught render error');
  component BrokenChild() {
    throw error;
  }
  component App() {
    return (
      <ErrorBoundary>
        <BrokenChild />
      </ErrorBoundary>
    );
  }

  const appKey = 'AppWithErrorBoundary';
  AppRegistry.registerComponent(appKey, () => App, {
    onCaughtError: undefined,
  });
  const root = Fantom.createRoot();
  try {
    const errors = captureConsoleErrors(() => {
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => {
          AppRegistry.runApplication(appKey, {
            initialProps: {},
            rootTag: root.getRootTag(),
          });
        });
      });

      // Development logs caught render errors; production also reports them
      // to the native error reporter.
      if (__DEV__) {
        expect(reports).toEqual([]);
      } else {
        expect(reports).toHaveLength(1);
        expect(reports[0].message).toContain(error.message);
        expect(reports[0].isFatal).toBe(false);
      }
    });
    expect(errors).toContain(error);
  } finally {
    root.destroy();
  }
});

for (const registrationMethod of [
  'registerComponent',
  'registerConfig',
  'registerSection',
]) {
  it(`uses the Fabric root error handler supplied to ${registrationMethod}`, () => {
    const error = new Error('uncaught render error');
    const onUncaughtError = jest.fn();
    component BrokenApp() {
      throw error;
    }

    const appKey = `AppWithRootOptions-${registrationMethod}`;
    const componentProvider = () => BrokenApp;
    const renderRootOptions = {onUncaughtError};
    const getExperimentalOption = jest.fn();
    Object.defineProperty(renderRootOptions, 'onDefaultTransitionIndicator', {
      enumerable: true,
      get: getExperimentalOption,
    });
    if (registrationMethod === 'registerComponent') {
      AppRegistry.registerComponent(
        appKey,
        componentProvider,
        renderRootOptions,
      );
    } else if (registrationMethod === 'registerSection') {
      AppRegistry.registerSection(appKey, componentProvider, renderRootOptions);
      expect(AppRegistry.getSectionKeys()).toContain(appKey);
    } else {
      AppRegistry.registerConfig([
        {appKey, component: componentProvider, renderRootOptions},
      ]);
    }

    const root = Fantom.createRoot();
    try {
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => {
          AppRegistry.runApplication(appKey, {
            initialProps: {},
            rootTag: root.getRootTag(),
          });
        });
      });

      expect(onUncaughtError).toHaveBeenCalledTimes(1);
      expect(onUncaughtError.mock.calls[0][0]).toBe(error);
      expect(reports).toEqual([]);
      expect(getExperimentalOption).not.toHaveBeenCalled();
    } finally {
      root.destroy();
    }
  });
}
