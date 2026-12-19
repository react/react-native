/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags useSharedAnimatedBackend:true updateRuntimeShadowNodeReferencesOnCommitThread:* optimizedAnimatedPropUpdates:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {Component, createRef, memo, useEffect, useMemo, useState} from 'react';
import {Animated, Easing, View, useAnimatedValue} from 'react-native';

// marginLeft (and the other margin props) are only on the native animated
// allowlist when the shared backend is enabled. This verifies the prop is
// supported natively out of the box under useSharedAnimatedBackend.
describe('Animated', () => {
  describe('Animated.View', () => {
    it('animates marginLeft', () => {
      const viewRef = createRef<HostInstance>();

      let _animatedMarginLeft;
      let _marginLeftAnimation;

      function MyApp() {
        const animatedMarginLeft = useAnimatedValue(0);
        _animatedMarginLeft = animatedMarginLeft;
        return (
          <Animated.View
            ref={viewRef}
            style={[
              {
                width: 100,
                height: 100,
                marginLeft: animatedMarginLeft,
              },
            ]}
          />
        );
      }

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      Fantom.runTask(() => {
        _marginLeftAnimation = Animated.timing(_animatedMarginLeft, {
          toValue: 100,
          duration: 200,
          useNativeDriver: true,
        }).start();
      });

      Fantom.unstable_produceFramesForDuration(100);

      expect(root.getRenderedOutput({props: ['marginLeft']}).toJSX()).toEqual(
        <rn-view marginLeft="50" />,
      );

      Fantom.unstable_produceFramesForDuration(100);

      // TODO: this shouldn't be necessary since animation should be stopped after duration
      Fantom.runTask(() => {
        _marginLeftAnimation?.stop();
      });

      expect(root.getRenderedOutput({props: ['marginLeft']}).toJSX()).toEqual(
        <rn-view marginLeft="100" />,
      );
    });

    describe('when a sibling animates layout', () => {
      it('updates a non-layout prop without a layout commit', () => {
        const movingRef = createRef<HostInstance>();

        let _translateX;
        let _translateXAnimation;
        let _siblingHeight;
        let _siblingHeightAnimation;

        function MyApp() {
          const translateX = useAnimatedValue(0);
          const siblingHeight = useAnimatedValue(10);
          _translateX = translateX;
          _siblingHeight = siblingHeight;
          return (
            <View collapsable={false}>
              <Animated.View
                ref={movingRef}
                style={{width: 100, height: 100, transform: [{translateX}]}}
              />
              <Animated.View style={{width: 100, height: siblingHeight}} />
            </View>
          );
        }

        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<MyApp />);
        });

        Fantom.runTask(() => {
          _translateXAnimation = Animated.timing(_translateX, {
            toValue: 100,
            duration: 200,
            useNativeDriver: true,
          }).start();
          _siblingHeightAnimation = Animated.timing(_siblingHeight, {
            toValue: 110,
            duration: 200,
            useNativeDriver: true,
          }).start();
        });

        Fantom.unstable_produceFramesForDuration(100);

        // The sibling's height went through a commit; the transform did not.
        expect(root.getRenderedOutput({props: ['height']}).toJSX()).toEqual(
          <rn-view>
            <rn-view key={0} height="100" />
            <rn-view key={1} height="60" />
          </rn-view>,
        );
        expect(
          Fantom.unstable_getDirectManipulationProps(
            nullthrows(movingRef.current),
          ).transform,
        ).toEqual([{translateX: 50}]);

        Fantom.runTask(() => {
          _translateXAnimation?.stop();
          _siblingHeightAnimation?.stop();
        });
      });

      it('preserves the animated opacity after re-rendering', () => {
        let _opacity;
        let _opacityAnimation;
        let _siblingHeight;
        let _siblingHeightAnimation;
        let _setWidth;

        function MyApp() {
          const opacity = useAnimatedValue(0);
          const siblingHeight = useAnimatedValue(10);
          const [width, setWidth] = useState(100);
          _opacity = opacity;
          _siblingHeight = siblingHeight;
          _setWidth = setWidth;
          return (
            <View collapsable={false}>
              <Animated.View style={{width, height: 100, opacity}} />
              <Animated.View style={{width: 100, height: siblingHeight}} />
            </View>
          );
        }

        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<MyApp />);
        });

        Fantom.runTask(() => {
          _opacityAnimation = Animated.timing(_opacity, {
            toValue: 0.5,
            duration: 1000,
            useNativeDriver: true,
          }).start();
          _siblingHeightAnimation = Animated.timing(_siblingHeight, {
            toValue: 110,
            duration: 1000,
            useNativeDriver: true,
          }).start();
        });

        Fantom.unstable_produceFramesForDuration(500);

        Fantom.runTask(() => {
          _setWidth(150);
        });

        expect(
          root
            .getRenderedOutput({props: ['opacity', 'width', 'height']})
            .toJSX(),
        ).toEqual(
          <rn-view>
            <rn-view key={0} opacity="0.25" width="150" height="100" />
            <rn-view key={1} width="100" height="60" />
          </rn-view>,
        );

        Fantom.runTask(() => {
          _opacityAnimation?.stop();
          _siblingHeightAnimation?.stop();
        });
      });
    });

    it('keeps writing non-layout props directly after starting a layout animation', () => {
      const viewRef = createRef<HostInstance>();

      let _opacity;
      let _opacityAnimation;
      let _height;
      let _heightAnimation;

      function MyApp() {
        const opacity = useAnimatedValue(0);
        const height = useAnimatedValue(10);
        _opacity = opacity;
        _height = height;
        return (
          <Animated.View ref={viewRef} style={{width: 100, height, opacity}} />
        );
      }

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      const viewElement = nullthrows(viewRef.current);

      Fantom.runTask(() => {
        _opacityAnimation = Animated.timing(_opacity, {
          toValue: 0.5,
          duration: 1000,
          easing: Easing.linear,
          useNativeDriver: true,
        }).start();
      });

      Fantom.unstable_produceFramesForDuration(500);

      expect(
        Fantom.unstable_getDirectManipulationProps(viewElement).opacity,
      ).toBeCloseTo(0.25, 0.001);

      Fantom.runTask(() => {
        _heightAnimation = Animated.timing(_height, {
          toValue: 110,
          duration: 1000,
          easing: Easing.linear,
          useNativeDriver: true,
        }).start();
      });

      Fantom.unstable_produceFramesForDuration(250);

      expect(root.getRenderedOutput({props: ['height']}).toJSX()).toEqual(
        <rn-view height="35" />,
      );
      expect(
        Fantom.unstable_getDirectManipulationProps(viewElement).opacity,
      ).toBeCloseTo(0.375, 0.001);

      Fantom.runTask(() => {
        _opacityAnimation?.stop();
        _heightAnimation?.stop();
      });
    });

    it('animates opacity', () => {
      let _opacity;
      let _opacityAnimation;
      const viewRef = createRef<HostInstance>();

      function MyApp() {
        const opacity = useAnimatedValue(1);
        _opacity = opacity;
        return (
          <Animated.View
            ref={viewRef}
            style={[
              {
                width: 100,
                height: 100,
                opacity: opacity,
              },
            ]}
          />
        );
      }

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      const viewElement = nullthrows(viewRef.current);

      expect(viewElement.getBoundingClientRect().x).toBe(0);

      Fantom.runTask(() => {
        _opacityAnimation = Animated.timing(_opacity, {
          toValue: 0,
          duration: 30,
          useNativeDriver: true,
        }).start();
      });

      Fantom.unstable_produceFramesForDuration(30);
      expect(
        Fantom.unstable_getDirectManipulationProps(viewElement).opacity,
      ).toBe(0);

      // TODO: this shouldn't be necessary since animation should be stopped after duration
      Fantom.runTask(() => {
        _opacityAnimation?.stop();
      });

      expect(root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
        <rn-view opacity="0" />,
      );
    });

    // ScrollView's ref is the host instance, so it resolves directly (sanity check
    // that the fix doesn't regress it).
    // A class composite uses the findShadowNodeByTag fallback path in #connectShadowNode.
    it('animates layout props', () => {
      const viewRef = createRef<HostInstance>();

      let _animatedHeight;
      let _heightAnimation;

      function MyApp() {
        const animatedHeight = useAnimatedValue(0);
        _animatedHeight = animatedHeight;
        return (
          <Animated.View
            ref={viewRef}
            style={[
              {
                width: 100,
                height: animatedHeight,
              },
            ]}
          />
        );
      }

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      Fantom.runTask(() => {
        _heightAnimation = Animated.timing(_animatedHeight, {
          toValue: 100,
          duration: 200,
          useNativeDriver: true,
        }).start();
      });

      Fantom.unstable_produceFramesForDuration(100);

      // TODO: getFabricUpdateProps is not working with the cloneMutliple method
      // expect(Fantom.unstable_getFabricUpdateProps(viewElement).height).toBe(100);
      expect(root.getRenderedOutput({props: ['height']}).toJSX()).toEqual(
        <rn-view height="50" />,
      );

      Fantom.unstable_produceFramesForDuration(100);

      // TODO: this shouldn't be necessary since animation should be stopped after duration
      Fantom.runTask(() => {
        _heightAnimation?.stop();
      });

      expect(root.getRenderedOutput({props: ['height']}).toJSX()).toEqual(
        <rn-view height="100" />,
      );
    });

    describe('when the component re-renders', () => {
      it('preserves a layout animation', () => {
        const viewRef = createRef<HostInstance>();

        let _animatedHeight;
        let _heightAnimation;
        let _setWidth;

        function MyApp() {
          const animatedHeight = useAnimatedValue(0);
          const [width, setWidth] = useState(100);
          _animatedHeight = animatedHeight;
          _setWidth = setWidth;
          return (
            <Animated.View
              ref={viewRef}
              style={[
                {
                  width: width,
                  height: animatedHeight,
                },
              ]}
            />
          );
        }

        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<MyApp />);
        });

        Fantom.runTask(() => {
          _heightAnimation = Animated.timing(_animatedHeight, {
            toValue: 100,
            duration: 1000,
            useNativeDriver: true,
          }).start();
        });

        Fantom.unstable_produceFramesForDuration(500);
        expect(
          root.getRenderedOutput({props: ['height', 'width']}).toJSX(),
        ).toEqual(<rn-view height="50" width="100" />);

        Fantom.runTask(() => {
          _setWidth(200);
        });

        // TODO: getFabricUpdateProps is not working with the cloneMutliple method
        // expect(Fantom.unstable_getFabricUpdateProps(viewElement).height).toBe(50);
        expect(
          root.getRenderedOutput({props: ['height', 'width']}).toJSX(),
        ).toEqual(<rn-view height="50" width="200" />);

        Fantom.unstable_produceFramesForDuration(500);

        // TODO: this shouldn't be necessary since animation should be stopped after duration
        Fantom.runTask(() => {
          _heightAnimation?.stop();
        });

        expect(
          root.getRenderedOutput({props: ['height', 'width']}).toJSX(),
        ).toEqual(<rn-view height="100" width="200" />);

        Fantom.runTask(() => {
          _setWidth(300);
        });

        expect(
          root.getRenderedOutput({props: ['height', 'width']}).toJSX(),
        ).toEqual(<rn-view height="100" width="300" />);
      });

      it('preserves a non-layout animation', () => {
        const viewRef = createRef<HostInstance>();

        let _animatedOpacity;
        let _opacityAnimation;
        let _setWidth;

        function MyApp() {
          const animatedOpacity = useAnimatedValue(0);
          const [width, setWidth] = useState(100);
          _animatedOpacity = animatedOpacity;
          _setWidth = setWidth;
          return (
            <Animated.View
              ref={viewRef}
              style={[
                {
                  width: width,
                  opacity: animatedOpacity,
                },
              ]}
            />
          );
        }

        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<MyApp />);
        });

        const viewElement = nullthrows(viewRef.current);

        Fantom.runTask(() => {
          _opacityAnimation = Animated.timing(_animatedOpacity, {
            toValue: 0.5,
            duration: 1000,
            useNativeDriver: true,
          }).start();
        });

        Fantom.unstable_produceFramesForDuration(500);

        // TODO: rendered output should be <rn-view opacity="0,5" width="100" /> at this point, but synchronous updates are not captured by fantom
        expect(root.getRenderedOutput({props: ['width']}).toJSX()).toEqual(
          <rn-view width="100" />,
        );

        expect(
          Fantom.unstable_getDirectManipulationProps(viewElement).opacity,
        ).toBeCloseTo(0.25, 0.001);

        // Re-render
        Fantom.runTask(() => {
          _setWidth(150);
        });

        expect(
          root.getRenderedOutput({props: ['opacity', 'width']}).toJSX(),
        ).toEqual(<rn-view opacity="0.25" width="150" />);

        Fantom.runTask(() => {
          _setWidth(200);
        });

        // TODO: getFabricUpdateProps is not working with the cloneMutliple method
        // expect(Fantom.unstable_getFabricUpdateProps(viewElement).height).toBe(50);
        expect(
          root.getRenderedOutput({props: ['opacity', 'width']}).toJSX(),
        ).toEqual(<rn-view opacity="0.25" width="200" />);

        Fantom.unstable_produceFramesForDuration(500);

        // TODO: this shouldn't be necessary since animation should be stopped after duration
        Fantom.runTask(() => {
          _opacityAnimation?.stop();
        });

        // TODO: T246961305 rendered output should be <rn-view opacity="1" /> at this point
        expect(root.getRenderedOutput({props: ['width']}).toJSX()).toEqual(
          <rn-view width="200" />,
        );

        expect(
          Fantom.unstable_getDirectManipulationProps(viewElement).opacity,
        ).toBe(0.5);

        // Re-render
        Fantom.runTask(() => {
          _setWidth(300);
        });

        expect(
          root.getRenderedOutput({props: ['opacity', 'width']}).toJSX(),
        ).toEqual(<rn-view opacity="0.5" width="300" />);
      });

      it('preserves layout animations across many components', () => {
        const viewRef = createRef<HostInstance>();

        let _animatedHeight;
        let _heightAnimation;
        let _setWidth;
        const N = 100;

        function AnimatedComponent() {
          const animatedHeight = useAnimatedValue(0);

          useEffect(() => {
            Animated.timing(animatedHeight, {
              toValue: 100,
              duration: 1000,
              useNativeDriver: true,
            }).start();
          });
          return (
            <Animated.View
              ref={viewRef}
              style={[
                {
                  width: 100,
                  height: animatedHeight,
                },
              ]}
            />
          );
        }

        function MyApp() {
          const animatedHeight = useAnimatedValue(0);
          const [width, setWidth] = useState(100);
          _animatedHeight = animatedHeight;
          _setWidth = setWidth;
          return (
            <Animated.View
              ref={viewRef}
              style={[
                {
                  width: width,
                  height: animatedHeight,
                },
              ]}>
              {Array.from({length: N}, (_, i) => (
                <AnimatedComponent key={i} />
              ))}
            </Animated.View>
          );
        }

        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<MyApp />);
        });

        Fantom.runTask(() => {
          _heightAnimation = Animated.timing(_animatedHeight, {
            toValue: 100,
            duration: 1000,
            useNativeDriver: true,
          }).start();
        });

        Fantom.unstable_produceFramesForDuration(500);
        expect(
          root.getRenderedOutput({props: ['height', 'width']}).toJSX(),
        ).toEqual(
          <rn-view height="50" width="100">
            {Array.from({length: N}, (_, i) => (
              <rn-view key={i} height="50" width="100" />
            ))}
          </rn-view>,
        );

        Fantom.runTask(() => {
          _setWidth(200);
        });

        // TODO: this shouldn't be necessary since animation should be stopped after duration
        Fantom.runTask(() => {
          _heightAnimation?.stop();
        });

        // TODO: getFabricUpdateProps is not working with the cloneMutliple method
        // expect(Fantom.unstable_getFabricUpdateProps(viewElement).height).toBe(50);
        expect(
          root.getRenderedOutput({props: ['height', 'width']}).toJSX(),
        ).toEqual(
          <rn-view height="50" width="200">
            {Array.from({length: N}, (_, i) => (
              <rn-view key={i} height="50" width="100" />
            ))}
          </rn-view>,
        );
      });
    });

    it('animates width, height and opacity together', () => {
      const viewRef = createRef<HostInstance>();

      let _animatedWidth;
      let _animatedHeight;
      let _animatedOpacity;
      let _parallelAnimation;

      function MyApp() {
        const animatedWidth = useAnimatedValue(100);
        const animatedHeight = useAnimatedValue(100);
        const animatedOpacity = useAnimatedValue(1);
        _animatedWidth = animatedWidth;
        _animatedHeight = animatedHeight;
        _animatedOpacity = animatedOpacity;
        return (
          <Animated.View
            ref={viewRef}
            style={[
              {
                width: animatedWidth,
                height: animatedHeight,
                opacity: animatedOpacity,
              },
            ]}
          />
        );
      }

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      Fantom.runTask(() => {
        _parallelAnimation = Animated.parallel([
          Animated.timing(_animatedWidth, {
            toValue: 200,
            duration: 100,
            useNativeDriver: true,
          }),
          Animated.timing(_animatedHeight, {
            toValue: 200,
            duration: 100,
            useNativeDriver: true,
          }),
          Animated.timing(_animatedOpacity, {
            toValue: 0.5,
            duration: 100,
            useNativeDriver: true,
          }),
        ]).start();
      });

      Fantom.unstable_produceFramesForDuration(100);

      // TODO: this shouldn't be necessary since animation should be stopped after duration
      Fantom.runTask(() => {
        _parallelAnimation?.stop();
      });

      expect(
        root.getRenderedOutput({props: ['width', 'height', 'opacity']}).toJSX(),
      ).toEqual(<rn-view height="200" opacity="0.5" width="200" />);
    });

    it('synchronizes animated width with a re-render of a memoized view', () => {
      const viewRef = createRef<HostInstance>();

      let _widthAnimation;
      let _setState;

      function useAnimation() {
        const animatedValue = useAnimatedValue(100);

        useEffect(() => {
          const animation = Animated.timing(animatedValue, {
            toValue: 200,
            duration: 1000,
            useNativeDriver: true,
          });
          _widthAnimation = animation;
          animation.start();

          return () => {
            animation.stop();
          };
        }, [animatedValue]);

        return animatedValue;
      }

      const AnimatedComponent = memo(() => {
        const animatedValue = useAnimation();

        const animatedStyle = useMemo(() => {
          return {
            width: animatedValue,
          };
        }, [animatedValue]);

        return (
          <Animated.View
            ref={viewRef}
            style={[{backgroundColor: 'green', height: 100}, animatedStyle]}
          />
        );
      });

      function MyApp() {
        const [state, setState] = useState(0);
        _setState = setState;

        return (
          <>
            <View key={state} />
            <AnimatedComponent />
          </>
        );
      }

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      expect(
        root.getRenderedOutput({props: ['width', 'height']}).toJSX(),
      ).toEqual(<rn-view height="100" width="100" />);

      Fantom.unstable_produceFramesForDuration(1000);

      // TODO: this shouldn't be necessary since animation should be stopped after duration
      Fantom.runTask(() => {
        _widthAnimation?.stop();
      });

      expect(root.getRenderedOutput({props: ['width']}).toJSX()).toEqual(
        <rn-view width="200" />,
      );

      // Trigger rerender after animation completes to see if animation state gets overwritten
      Fantom.runTask(() => {
        _setState(s => 1 - s);
      });

      expect(root.getRenderedOutput({props: ['width']}).toJSX()).toEqual(
        <rn-view width="200" />,
      );
    });
  });

  describe('Animated.ScrollView', () => {
    it('animates ScrollView opacity', () => {
      let _opacity;
      let _opacityAnimation;

      function MyApp() {
        const opacity = useAnimatedValue(1);
        _opacity = opacity;
        return (
          <Animated.ScrollView style={{opacity}}>
            <View style={{width: 100, height: 100}} />
          </Animated.ScrollView>
        );
      }

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      Fantom.runTask(() => {
        _opacityAnimation = Animated.timing(_opacity, {
          toValue: 0,
          duration: 30,
          useNativeDriver: true,
        }).start();
      });
      Fantom.unstable_produceFramesForDuration(30);
      Fantom.runTask(() => {
        _opacityAnimation?.stop();
      });

      expect(
        JSON.stringify(root.getRenderedOutput({props: ['opacity']}).toJSON()),
      ).toContain('"opacity":"0"');
    });
  });

  describe('Animated.FlatList', () => {
    it('animates FlatList opacity', () => {
      let _opacity;
      let _opacityAnimation;

      function MyApp() {
        const opacity = useAnimatedValue(1);
        _opacity = opacity;
        return (
          <Animated.FlatList
            data={[] as Array<string>}
            renderItem={() => null}
            style={{opacity}}
          />
        );
      }

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      Fantom.runTask(() => {
        _opacityAnimation = Animated.timing(_opacity, {
          toValue: 0,
          duration: 30,
          useNativeDriver: true,
        }).start();
      });
      Fantom.unstable_produceFramesForDuration(30);
      Fantom.runTask(() => {
        _opacityAnimation?.stop();
      });

      expect(
        JSON.stringify(root.getRenderedOutput({props: ['opacity']}).toJSON()),
      ).toContain('"opacity":"0"');
    });
  });

  describe('createAnimatedComponent', () => {
    it('animates opacity on a host wrapped by a class component', () => {
      let _opacity;
      let _opacityAnimation;

      class HostWrapper extends Component<{style?: $FlowFixMe}> {
        render(): React.Node {
          return <View style={this.props.style} />;
        }
      }
      const AnimatedHostWrapper = Animated.createAnimatedComponent(HostWrapper);

      function MyApp() {
        const opacity = useAnimatedValue(1);
        _opacity = opacity;
        return (
          <AnimatedHostWrapper style={{width: 100, height: 100, opacity}} />
        );
      }

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<MyApp />);
      });

      Fantom.runTask(() => {
        _opacityAnimation = Animated.timing(_opacity, {
          toValue: 0,
          duration: 30,
          useNativeDriver: true,
        }).start();
      });
      Fantom.unstable_produceFramesForDuration(30);
      Fantom.runTask(() => {
        _opacityAnimation?.stop();
      });

      expect(root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
        <rn-view opacity="0" />,
      );
    });
  });

  describe('event', () => {
    describe('when a native scroll event arrives between animation frames', () => {
      let mockClock: Fantom.HighResTimeStampMock | null = null;
      let animation: ReturnType<typeof Animated.timing> | null = null;

      afterEach(() => {
        const runningAnimation = animation;
        const clock = mockClock;
        animation = null;
        mockClock = null;

        if (runningAnimation != null) {
          Fantom.runTask(() => runningAnimation.stop());
          // Flush the work queued by stopping the animation.
          Fantom.runWorkLoop();
        }
        clock?.uninstall();
      });

      // A native scroll event pushes its values outside the frame loop. It must not
      // step running time-based animations: frames step them with the frame time, so
      // stepping them at the push's own time as well would move them whenever the
      // two times differ.

      it('updates the scroll-linked value without advancing the timing animation', () => {
        const scrollViewRef = createRef<HostInstance>();
        const viewRef = createRef<HostInstance>();
        const scrollFollowerRef = createRef<HostInstance>();
        let _translateX;

        component MyApp() {
          const scrollY = useAnimatedValue(0);
          const translateX = useAnimatedValue(0);
          _translateX = translateX;
          return (
            <View style={{flex: 1}}>
              <Animated.View
                ref={viewRef}
                style={{width: 10, height: 10, transform: [{translateX}]}}
              />
              <Animated.View
                ref={scrollFollowerRef}
                style={{
                  width: 10,
                  height: 10,
                  transform: [{translateY: scrollY}],
                }}
              />
              <Animated.ScrollView
                ref={scrollViewRef}
                onScroll={Animated.event(
                  [{nativeEvent: {contentOffset: {y: scrollY}}}],
                  {useNativeDriver: true},
                )}>
                <View style={{height: 1000, width: 100}} />
              </Animated.ScrollView>
            </View>
          );
        }

        // Stamp pushes far later than the frame clock, as on device, where a push
        // between frames runs later than the next frame's vsync time.
        const clock = Fantom.installHighResTimeStampMock();
        mockClock = clock;
        clock.setTime(1e12);
        const root = Fantom.createRoot();
        Fantom.runTask(() => {
          root.render(<MyApp />);
        });
        const scrollViewElement = nullthrows(scrollViewRef.current);
        const viewElement = nullthrows(viewRef.current);
        const scrollFollowerElement = nullthrows(scrollFollowerRef.current);

        const getTransformValue = (
          element: HostInstance,
          key: string,
        ): number => {
          const transform =
            Fantom.unstable_getDirectManipulationProps(element).transform;
          const first = Array.isArray(transform) ? transform[0] : null;
          if (
            first == null ||
            typeof first !== 'object' ||
            typeof first[key] !== 'number'
          ) {
            throw new Error(`Expected a numeric ${key} transform`);
          }
          return first[key];
        };
        const getTranslateX = (): number =>
          getTransformValue(viewElement, 'translateX');

        Fantom.runTask(() => {
          const timing = Animated.timing(nullthrows(_translateX), {
            toValue: 100,
            duration: 1000,
            easing: Easing.linear,
            useNativeDriver: true,
          });
          animation = timing;
          timing.start();
        });
        Fantom.unstable_produceFramesForDuration(500);

        const beforeScroll = getTranslateX();
        expect(beforeScroll).toBeGreaterThan(0);
        expect(beforeScroll).toBeLessThan(100);

        Fantom.scrollTo(scrollViewElement, {x: 0, y: 10});
        // The scroll event reached the native graph...
        expect(getTransformValue(scrollFollowerElement, 'translateY')).toBe(10);
        // ...and left the running timing animation where the frames put it.
        expect(getTranslateX()).toBe(beforeScroll);

        Fantom.unstable_produceFramesForDuration(100);
        expect(getTranslateX()).toBeGreaterThan(beforeScroll);
        expect(getTranslateX()).toBeLessThan(100);
      });
    });
  });
});

describe('static value set after a native-driver animation', () => {
  function runFadeThenStatic(staticOpacity: number | void) {
    let _fade;
    let _animation;
    let _setFading;

    function MyApp() {
      const fade = useAnimatedValue(1);
      const [fading, setFading] = useState(false);
      _fade = fade;
      _setFading = setFading;
      return (
        <Animated.View
          style={[
            {width: 100, height: 100},
            fading
              ? {opacity: fade}
              : staticOpacity != null
                ? {opacity: staticOpacity}
                : null,
          ]}
        />
      );
    }

    const root = Fantom.createRoot();

    Fantom.runTask(() => {
      root.render(<MyApp />);
    });

    Fantom.runTask(() => {
      _setFading(true);
    });

    Fantom.runTask(() => {
      _animation = Animated.timing(_fade, {
        toValue: 0.2,
        duration: 100,
        useNativeDriver: true,
      }).start();
    });

    Fantom.unstable_produceFramesForDuration(100);

    // Same as switching to a static style in the start() callback.
    Fantom.runTask(() => {
      _animation?.stop();
      _setFading(false);
    });

    // Flush the work queued by stopping the animation.
    Fantom.runWorkLoop();

    return root;
  }

  test('a new static value replaces the animated value', () => {
    const root = runFadeThenStatic(0.6);

    expect(root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view opacity="0.6" />,
    );
  });

  test('going back to the pre-animation value replaces the animated value', () => {
    const root = runFadeThenStatic(1);

    expect(root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view />,
    );
  });

  test('removing the animated prop resets it to the default', () => {
    const root = runFadeThenStatic(undefined);

    expect(root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view />,
    );
  });
});

describe('switching from a native-driver animation to static styles', () => {
  // $FlowFixMe[unclear-type] Any style a test switches between.
  type Style = any;
  type StyleFor = (value: Animated.Value, animating: boolean) => Style;

  // The expected output: the same style without an animation.
  function renderStatic(style: Style, props: Array<string>) {
    const root = Fantom.createRoot();
    Fantom.runTask(() => {
      root.render(
        <View collapsable={false} style={[{width: 100, height: 100}, style]} />,
      );
    });
    return JSON.stringify(root.getRenderedOutput({props}).toJSON());
  }

  function setUp(styleFor: StyleFor, viewCount: number = 1) {
    let _value;
    let _setAnimating;
    const _setAnimatingByView: Array<(animating: boolean) => void> = [];

    function Box({index}: {index: number}) {
      const [animating, setAnimating] = useState(false);
      _setAnimatingByView[index] = setAnimating;
      return (
        <Animated.View
          collapsable={false}
          style={[
            {width: 100, height: 100},
            styleFor(nullthrows(_value), animating),
          ]}
        />
      );
    }

    function MyApp() {
      _value = useAnimatedValue(0);
      const [, rerender] = useState(0);
      _setAnimating = rerender;
      return (
        <>
          {Array.from({length: viewCount}, (_, index) => (
            <Box key={index} index={index} />
          ))}
        </>
      );
    }

    const root = Fantom.createRoot();
    Fantom.runTask(() => {
      root.render(<MyApp />);
    });

    return {
      root,
      value: () => nullthrows(_value),
      setAnimating: (animating: boolean, index: number = 0) =>
        _setAnimatingByView[index](animating),
      rerender: () => nullthrows(_setAnimating)(n => n + 1),
    };
  }

  function animate(
    value: Animated.Value,
    toValue: number,
    duration: number,
    runFor: number = duration,
  ) {
    let animation;
    Fantom.runTask(() => {
      animation = Animated.timing(value, {
        toValue,
        duration,
        easing: Easing.linear,
        useNativeDriver: true,
      });
      animation.start();
    });
    Fantom.unstable_produceFramesForDuration(runFor);
    // The last frame shows up after the queued work runs.
    Fantom.runWorkLoop();
    return nullthrows(animation);
  }

  function fadeThenSwitch(
    styleFor: StyleFor,
    {runFor = 100}: {runFor?: number} = {},
  ) {
    const app = setUp(styleFor);
    Fantom.runTask(() => app.setAnimating(true));
    const animation = animate(app.value(), 1, 100, runFor);
    Fantom.runTask(() => {
      animation.stop();
      app.setAnimating(false);
    });
    Fantom.runWorkLoop();
    return app;
  }

  const cases: Array<[string, StyleFor, Style, Array<string>]> = [
    [
      'transform to a static transform',
      (v, a) => ({
        transform: [
          {
            translateX: a
              ? v.interpolate({inputRange: [0, 1], outputRange: [0, 50]})
              : 10,
          },
        ],
      }),
      {transform: [{translateX: 10}]},
      ['transform'],
    ],
    [
      'transform removed',
      (v, a) =>
        a
          ? {
              transform: [
                {
                  translateX: v.interpolate({
                    inputRange: [0, 1],
                    outputRange: [0, 50],
                  }),
                },
              ],
            }
          : {},
      {},
      ['transform'],
    ],
    [
      'interpolated color to a static color',
      (v, a) => ({
        backgroundColor: a
          ? v.interpolate({inputRange: [0, 1], outputRange: ['red', 'blue']})
          : 'green',
      }),
      {backgroundColor: 'green'},
      ['backgroundColor'],
    ],
    [
      'interpolated color removed',
      (v, a) =>
        a
          ? {
              backgroundColor: v.interpolate({
                inputRange: [0, 1],
                outputRange: ['red', 'blue'],
              }),
            }
          : {},
      {},
      ['backgroundColor'],
    ],
    [
      'layout prop to a static value',
      (v, a) => ({
        marginLeft: a
          ? v.interpolate({inputRange: [0, 1], outputRange: [0, 50]})
          : 5,
      }),
      {marginLeft: 5},
      ['marginLeft'],
    ],
    [
      'border width to a static value',
      (v, a) => ({
        borderWidth: a
          ? v.interpolate({inputRange: [0, 1], outputRange: [0, 20]})
          : 4,
      }),
      {borderWidth: 4},
      ['borderWidth'],
    ],
    [
      'layout prop removed',
      (v, a) =>
        a
          ? {rowGap: v.interpolate({inputRange: [0, 1], outputRange: [0, 20]})}
          : {},
      {},
      ['rowGap'],
    ],
    [
      'interpolated opacity to a static value',
      (v, a) => ({
        opacity: a
          ? v.interpolate({inputRange: [0, 1], outputRange: [1, 0.2]})
          : 0.6,
      }),
      {opacity: 0.6},
      ['opacity'],
    ],
  ];

  for (const [name, styleFor, staticStyle, props] of cases) {
    test(name, () => {
      const {root} = fadeThenSwitch(styleFor);
      expect(JSON.stringify(root.getRenderedOutput({props}).toJSON())).toEqual(
        renderStatic(staticStyle, props),
      );
    });
  }

  test('switching halfway through the animation', () => {
    const {root} = fadeThenSwitch((v, a) => ({opacity: a ? v : 0.6}), {
      runFor: 50,
    });
    expect(root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view opacity="0.6" />,
    );
  });

  test('a prop that stays animated keeps animating', () => {
    const app = fadeThenSwitch((v, a) => ({
      opacity: a ? v : 0.6,
      transform: [
        {
          translateX: v.interpolate({
            inputRange: [0, 2],
            outputRange: [0, 100],
          }),
        },
      ],
    }));
    animate(app.value(), 2, 100);
    expect(
      app.root.getRenderedOutput({props: ['opacity', 'transform']}).toJSON(),
    ).toEqual(
      JSON.parse(
        renderStatic({opacity: 0.6, transform: [{translateX: 100}]}, [
          'opacity',
          'transform',
        ]),
      ),
    );
  });

  test('another view driven by the same value keeps animating', () => {
    const app = setUp((v, a) => ({opacity: a ? v : 0.6}), 2);
    Fantom.runTask(() => {
      app.setAnimating(true, 0);
      app.setAnimating(true, 1);
    });
    const animation = animate(app.value(), 0.2, 100);
    Fantom.runTask(() => {
      animation.stop();
      app.setAnimating(false, 0);
    });
    Fantom.runWorkLoop();
    expect(
      JSON.stringify(app.root.getRenderedOutput({props: ['opacity']}).toJSON()),
    ).toEqual(
      '[{"type":"View","props":{"opacity":"0.6"},"children":[]},{"type":"View","props":{"opacity":"0.2"},"children":[]}]',
    );

    animate(app.value(), 0.8, 100);
    expect(
      JSON.stringify(app.root.getRenderedOutput({props: ['opacity']}).toJSON()),
    ).toEqual(
      '[{"type":"View","props":{"opacity":"0.6"},"children":[]},{"type":"View","props":{"opacity":"0.8"},"children":[]}]',
    );
  });

  test('re-rendering while animating keeps the animated value', () => {
    const app = setUp((v, a) => ({opacity: a ? v : 0.6}));
    Fantom.runTask(() => app.setAnimating(true));
    animate(app.value(), 0.2, 100, 50);
    Fantom.runTask(() => app.rerender());
    Fantom.unstable_produceFramesForDuration(50);
    Fantom.runWorkLoop();
    expect(app.root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view opacity="0.2" />,
    );
  });

  test('animating and switching back twice', () => {
    const app = fadeThenSwitch((v, a) => ({opacity: a ? v : 0.6}));
    Fantom.runTask(() => {
      app.value().setValue(0);
      app.setAnimating(true);
    });
    const animation = animate(app.value(), 0.3, 100);
    expect(app.root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view opacity="0.3" />,
    );
    Fantom.runTask(() => {
      animation.stop();
      app.setAnimating(false);
    });
    Fantom.runWorkLoop();
    expect(app.root.getRenderedOutput({props: ['opacity']}).toJSX()).toEqual(
      <rn-view opacity="0.6" />,
    );
  });
});
