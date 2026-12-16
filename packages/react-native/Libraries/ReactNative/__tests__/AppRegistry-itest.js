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
import {createRef, useId, useLayoutEffect} from 'react';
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

describe('AppRegistry', () => {
  describe('getRegistry', () => {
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
  });

  describe('registerComponent', () => {
    describe('when the deprecated section argument is supplied', () => {
      const originalConsoleWarn = console.warn;

      afterEach(() => {
        Object.defineProperty(console, 'warn', {value: originalConsoleWarn});
      });

      it('warns without changing which apps are sections', () => {
        component Empty() {
          return null;
        }

        const mockWarn = jest.fn();
        Object.defineProperty(console, 'warn', {value: mockWarn});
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

        const sectionKeys = AppRegistry.getSectionKeys();
        expect(sectionKeys).toContain('ExplicitSection');
        expect(sectionKeys).toContain('ConfiguredSection');
        expect(sectionKeys).toContain('LegacySection');
        expect(sectionKeys).not.toContain('LegacyComponent');
        expect(AppRegistry.getAppKeys()).toContain('LegacyComponent');
      });
    });
  });

  describe('startHeadlessTask / cancelHeadlessTask', () => {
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
  });

  describe('application surfaces', () => {
    let appRoot: Fantom.Root | null = null;

    function createRoot(): Fantom.Root {
      const root = Fantom.createRoot();
      appRoot = root;
      return root;
    }

    afterEach(() => {
      const root = appRoot;
      appRoot = null;
      root?.destroy();
    });

    describe('runApplication', () => {
      // The OSS Fabric renderer is synced separately from the internal build.
      if (!Fantom.getConstants().isOSS) {
        it('prefixes IDs generated by useId for a configured root', () => {
          const onRender = jest.fn();
          component App() {
            const id = useId();
            useLayoutEffect(() => {
              onRender(id);
            }, [id]);
            return null;
          }

          const appKey = 'AppWithIdentifierPrefix';
          const identifierPrefix = 'app-registry-test-';
          AppRegistry.registerComponent(appKey, () => App, {identifierPrefix});
          const root = createRoot();
          Fantom.runTask(() => {
            AppRegistry.runApplication(appKey, {
              initialProps: {},
              rootTag: root.getRootTag(),
            });
          });

          expect(onRender).toHaveBeenCalledTimes(1);
          expect(onRender.mock.calls[0][0]).toContain(identifierPrefix);
        });
      }

      it('passes initial props to the registered component', () => {
        component App(testID: string) {
          return <View testID={testID} />;
        }

        const appKey = 'AppWithInitialProps';
        AppRegistry.registerComponent(appKey, () => App);
        const root = createRoot();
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
      });
    });

    describe('registerConfig / registerRunnable', () => {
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

        const root = createRoot();
        const appParameters: Parameters<typeof AppRegistry.runApplication>[1] =
          {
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
      });
    });

    describe('setSurfaceProps', () => {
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
        const root = createRoot();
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
      });
    });

    describe('root providers', () => {
      component Passthrough(children: React.Node) {
        return children;
      }

      afterEach(() => {
        AppRegistry.setWrapperComponentProvider(() => Passthrough);
        AppRegistry.setRootViewStyleProvider(() => null);
        AppRegistry.setComponentProviderInstrumentationHook(provider =>
          provider(),
        );
      });

      describe('when wrapper, style and instrumentation providers are set', () => {
        it('applies the app wrapper, root view style, and component instrumentation', () => {
          const viewRef = createRef<React.ElementRef<typeof View>>();
          component OriginalApp() {
            return null;
          }
          component InstrumentedApp() {
            return (
              <View
                ref={viewRef}
                style={{height: '100%'}}
                testID="instrumented-app"
              />
            );
          }
          component Wrapper(children: React.Node) {
            return (
              <View
                collapsable={false}
                style={{height: '100%'}}
                testID="app-wrapper">
                {children}
              </View>
            );
          }

          AppRegistry.setWrapperComponentProvider(() => Wrapper);
          AppRegistry.setRootViewStyleProvider(() => ({height: 64}));
          AppRegistry.setComponentProviderInstrumentationHook(
            () => InstrumentedApp,
          );

          const appKey = 'AppWithRootProviders';
          AppRegistry.registerComponent(appKey, () => OriginalApp);
          const root = createRoot();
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
        });
      });
    });

    for (const registrationMethod of [
      'registerComponent',
      'registerConfig',
      'registerSection',
    ]) {
      describe(registrationMethod, () => {
        describe('when onUncaughtError is provided', () => {
          it('calls the supplied handler without reporting the error to native', () => {
            const error = new Error('uncaught render error');
            const onUncaughtError = jest.fn();
            component BrokenApp() {
              throw error;
            }

            const appKey = `AppWithRootOptions-${registrationMethod}`;
            const componentProvider = () => BrokenApp;
            const renderRootOptions = {onUncaughtError};
            const getExperimentalOption = jest.fn();
            Object.defineProperty(
              renderRootOptions,
              'onDefaultTransitionIndicator',
              {
                enumerable: true,
                get: getExperimentalOption,
              },
            );
            if (registrationMethod === 'registerComponent') {
              AppRegistry.registerComponent(
                appKey,
                componentProvider,
                renderRootOptions,
              );
            } else if (registrationMethod === 'registerSection') {
              AppRegistry.registerSection(
                appKey,
                componentProvider,
                renderRootOptions,
              );
              expect(AppRegistry.getSectionKeys()).toContain(appKey);
            } else {
              AppRegistry.registerConfig([
                {appKey, component: componentProvider, renderRootOptions},
              ]);
            }

            const root = createRoot();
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
          });
        });
      });
    }

    describe('when an error is reported to the console', () => {
      const originalConsoleError = console.error;

      afterEach(() => {
        Object.defineProperty(console, 'error', {value: originalConsoleError});
      });

      function captureConsoleErrors(): Array<unknown> {
        const forward = console.error.bind(console);
        const errors: Array<unknown> = [];
        Object.defineProperty(console, 'error', {
          value: (...args: Array<unknown>) => {
            errors.push(args[0]);
            forward(...args);
          },
        });
        return errors;
      }

      describe('unmountApplicationComponentAtRootTag', () => {
        it('reports that the legacy unmount API is unsupported in Fabric', () => {
          const root = createRoot();
          const errors = captureConsoleErrors();
          Fantom.runTask(() => {
            AppRegistry.unmountApplicationComponentAtRootTag(root.getRootTag());
          });

          expect(errors).toContain(
            'Unexpected call to unmountApplicationComponentAtRootTag in Fabric.',
          );
        });
      });

      describe('when onCaughtError is undefined', () => {
        it('uses default handling for a caught render error', () => {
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
          const root = createRoot();
          const errors = captureConsoleErrors();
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
          expect(errors).toContain(error);
        });
      });
    });
  });
});
