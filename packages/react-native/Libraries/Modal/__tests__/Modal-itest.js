/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef} from 'react';
import {FlatList, Modal, View} from 'react-native';

const DEFAULT_MODAL_CHILD_VIEW = (
  <rn-view backgroundColor="rgba(255, 255, 255, 1)" flex="1" left="0" top="0" />
);

describe('<Modal>', () => {
  let root: Fantom.Root;

  beforeEach(() => {
    root = Fantom.createRoot();
  });

  afterEach(() => {
    root.destroy();
    // Flush any remaining tasks that may have been scheduled during the
    // render (e.g. passive effects from AppContainer in __DEV__ mode).
    // This prevents flaky "MessageQueue is not empty" failures from the
    // global afterEach validation hook.
    Fantom.runWorkLoop();
  });
  describe('props', () => {
    it('renders a Modal with the default values when no props are passed', () => {
      Fantom.runTask(() => {
        root.render(<Modal />);
      });

      expect(root.getRenderedOutput().toJSX()).toEqual(
        <rn-modalHostView positionType="absolute" visible="true">
          {DEFAULT_MODAL_CHILD_VIEW}
        </rn-modalHostView>,
      );
    });

    describe('allowOutsidePressDismissal', () => {
      it('forwards outside-press dismissal and resets when removed', () => {
        Fantom.runTask(() => {
          root.render(<Modal allowOutsidePressDismissal={true} />);
        });

        expect(
          root
            .getRenderedOutput({props: ['allowOutsidePressDismissal']})
            .toJSX(),
        ).toEqual(
          <rn-modalHostView allowOutsidePressDismissal="true">
            <rn-view />
          </rn-modalHostView>,
        );

        Fantom.runTask(() => {
          root.render(<Modal />);
        });

        expect(
          root
            .getRenderedOutput({props: ['allowOutsidePressDismissal']})
            .toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });

    describe('contentSized', () => {
      it('wraps content to the screen bounds rather than the declaring parent', () => {
        const modalRef = createRef<HostInstance>();
        const contentRef = createRef<HostInstance>();
        const itemStyle = {width: 100, height: 20};

        Fantom.runTask(() => {
          root.render(
            <View style={{width: 50}}>
              <Modal ref={modalRef} contentSized={true}>
                <View
                  ref={contentRef}
                  style={{flexDirection: 'row', flexWrap: 'wrap'}}>
                  <View style={itemStyle} />
                  <View style={itemStyle} />
                  <View style={itemStyle} />
                </View>
              </Modal>
            </View>,
          );
        });
        Fantom.runOnUIThread(() => {
          Fantom.enqueueModalSizeUpdate(modalRef, {width: 180, height: 240});
        });
        Fantom.runWorkLoop();

        const content = nullthrows(contentRef.current);
        const narrowScreen = content.getBoundingClientRect();
        expect(narrowScreen.width).toBeGreaterThan(50);
        expect(narrowScreen.width).toBeLessThanOrEqual(180);

        Fantom.runOnUIThread(() => {
          Fantom.enqueueModalSizeUpdate(modalRef, {width: 360, height: 240});
        });
        Fantom.runWorkLoop();

        const wideScreen = content.getBoundingClientRect();
        expect(wideScreen.width).toBeGreaterThan(narrowScreen.width);
        expect(wideScreen.height).toBeLessThan(narrowScreen.height);
      });

      it('sizes the window around intrinsic content independently of its declaring view', () => {
        const modalRef = createRef<HostInstance>();
        const contentRef = createRef<HostInstance>();

        Fantom.runTask(() => {
          root.render(
            <View style={{width: 60, height: 44}}>
              <Modal ref={modalRef} contentSized={true}>
                <View
                  ref={contentRef}
                  style={{alignSelf: 'flex-start', flexShrink: 1}}>
                  <View style={{width: 180, height: 96}} />
                  <View style={{width: 90, height: 44}} />
                </View>
              </Modal>
            </View>,
          );
        });
        Fantom.runOnUIThread(() => {
          Fantom.enqueueModalSizeUpdate(modalRef, {width: 320, height: 240});
        });
        Fantom.runWorkLoop();

        const windowFrame = nullthrows(
          nullthrows(modalRef.current).firstElementChild,
        ).getBoundingClientRect();
        const contentFrame = nullthrows(
          contentRef.current,
        ).getBoundingClientRect();
        expect([windowFrame.width, windowFrame.height]).toEqual([180, 140]);
        expect([contentFrame.width, contentFrame.height]).toEqual([180, 140]);
      });

      it('fills an explicitly sized container with flex content', () => {
        const modalRef = createRef<HostInstance>();
        const contentRef = createRef<HostInstance>();

        Fantom.runTask(() => {
          root.render(
            <Modal
              ref={modalRef}
              contentSized={true}
              style={{width: 160, height: 100}}>
              <View ref={contentRef} collapsable={false} style={{flex: 1}} />
            </Modal>,
          );
        });
        Fantom.runOnUIThread(() => {
          Fantom.enqueueModalSizeUpdate(modalRef, {width: 320, height: 240});
        });
        Fantom.runWorkLoop();

        const {width, height} = nullthrows(
          contentRef.current,
        ).getBoundingClientRect();
        expect([width, height]).toEqual([160, 100]);
      });

      it('caps the window at the presenting bounds on both axes', () => {
        const modalRef = createRef<HostInstance>();

        Fantom.runTask(() => {
          root.render(
            <View style={{width: 60, height: 44}}>
              <Modal
                ref={modalRef}
                contentSized={true}
                style={{width: 360, height: 300}}
              />
            </View>,
          );
        });
        Fantom.runOnUIThread(() => {
          Fantom.enqueueModalSizeUpdate(modalRef, {width: 320, height: 240});
        });
        Fantom.runWorkLoop();

        const {width, height} = nullthrows(
          nullthrows(modalRef.current).firstElementChild,
        ).getBoundingClientRect();
        expect([width, height]).toEqual([320, 240]);
      });

      it('forwards window prop changes while content remains empty', () => {
        const modalRef = createRef<HostInstance>();
        const contentRef = createRef<HostInstance>();
        const renderModal = (updated: boolean) => (
          <Modal
            ref={modalRef}
            contentSized={true}
            transparent={updated}
            animationType={updated ? 'fade' : 'none'}>
            <View
              ref={contentRef}
              collapsable={false}
              style={{width: 100, height: 0}}
            />
          </Modal>
        );

        Fantom.runTask(() => root.render(renderModal(false)));
        Fantom.runOnUIThread(() => {
          Fantom.enqueueModalSizeUpdate(modalRef, {width: 180, height: 240});
        });
        Fantom.runWorkLoop();
        Fantom.runTask(() => root.render(renderModal(true)));

        expect(
          nullthrows(contentRef.current).getBoundingClientRect().height,
        ).toBe(0);
        expect(
          root
            .getRenderedOutput({props: ['animationType', 'transparent']})
            .toJSX(),
        ).toEqual(
          <rn-modalHostView animationType="fade" transparent="true">
            <rn-view>
              <rn-view />
            </rn-view>
          </rn-modalHostView>,
        );
      });

      it('forwards content sizing and resets when removed', () => {
        Fantom.runTask(() => {
          root.render(<Modal contentSized={true} />);
        });

        expect(
          root.getRenderedOutput({props: ['contentSized']}).toJSX(),
        ).toEqual(
          <rn-modalHostView contentSized="true">
            <rn-view />
          </rn-modalHostView>,
        );

        Fantom.runTask(() => {
          root.render(<Modal />);
        });

        expect(
          root.getRenderedOutput({props: ['contentSized']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });

      it('does not apply the default container style', () => {
        Fantom.runTask(() => {
          root.render(<Modal contentSized={true} />);
        });

        expect(
          root
            .getRenderedOutput({
              props: ['backgroundColor', 'flex', 'left', 'top'],
            })
            .toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });

      it('keeps a style backgroundColor', () => {
        Fantom.runTask(() => {
          root.render(
            <Modal contentSized={true} style={{backgroundColor: 'red'}} />,
          );
        });

        expect(
          root.getRenderedOutput({props: ['backgroundColor']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view backgroundColor="rgba(255, 0, 0, 1)" />
          </rn-modalHostView>,
        );
      });
    });

    describe('animationType', () => {
      it('renders a Modal with animationType="none" by default', () => {
        Fantom.runTask(() => {
          root.render(<Modal animationType="none" />);
        });

        expect(
          root.getRenderedOutput({props: ['animationType']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });

      (['slide', 'fade'] as const).forEach(animationType => {
        it(`renders a Modal with animationType="${animationType}"`, () => {
          Fantom.runTask(() => {
            root.render(<Modal animationType={animationType} />);
          });

          expect(
            root.getRenderedOutput({props: ['animationType']}).toJSX(),
          ).toEqual(
            <rn-modalHostView animationType={animationType}>
              <rn-view />
            </rn-modalHostView>,
          );
        });
      });
    });

    describe('presentationStyle', () => {
      it('renders a Modal with presentationStyle="fullScreen" by default', () => {
        Fantom.runTask(() => {
          root.render(<Modal presentationStyle="fullScreen" />);
        });

        expect(
          root.getRenderedOutput({props: ['presentationStyle']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });

      (['pageSheet', 'formSheet', 'overFullScreen'] as const).forEach(
        presentationStyle => {
          it(`renders a Modal with presentationStyle="${presentationStyle}"`, () => {
            Fantom.runTask(() => {
              root.render(<Modal presentationStyle={presentationStyle} />);
            });

            expect(
              root.getRenderedOutput({props: ['presentationStyle']}).toJSX(),
            ).toEqual(
              <rn-modalHostView presentationStyle={presentationStyle}>
                <rn-view />
              </rn-modalHostView>,
            );
          });
        },
      );
    });
    describe('transparent', () => {
      it('renders a Modal with transparent="true"', () => {
        Fantom.runTask(() => {
          root.render(<Modal transparent={true} />);
        });

        expect(
          root
            .getRenderedOutput({props: ['transparent', 'presentationStyle']})
            .toJSX(),
        ).toEqual(
          <rn-modalHostView
            transparent="true"
            presentationStyle="overFullScreen">
            <rn-view />
          </rn-modalHostView>,
        );
      });

      it('renders a Modal with transparent="false"', () => {
        Fantom.runTask(() => {
          root.render(<Modal transparent={false} />);
        });

        expect(
          root
            .getRenderedOutput({props: ['transparent', 'presentationStyle']})
            .toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });
    describe('statusBarTranslucent', () => {
      it('renders a Modal with statusBarTranslucent="true"', () => {
        Fantom.runTask(() => {
          root.render(<Modal statusBarTranslucent={true} />);
        });

        expect(
          root.getRenderedOutput({props: ['statusBarTranslucent']}).toJSX(),
        ).toEqual(
          <rn-modalHostView statusBarTranslucent="true">
            <rn-view />
          </rn-modalHostView>,
        );
      });
      it('renders a Modal with statusBarTranslucent="false"', () => {
        Fantom.runTask(() => {
          root.render(<Modal statusBarTranslucent={false} />);
        });

        expect(
          root.getRenderedOutput({props: ['statusBarTranslucent']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });
    describe('navigationBarTranslucent', () => {
      it('renders a Modal with navigationBarTranslucent="true" and statusBarTranslucent="true"', () => {
        Fantom.runTask(() => {
          // navigationBarTranslucent=true with statusBarTranslucent=false is not supported
          // and it emits a warning.
          root.render(
            <Modal
              navigationBarTranslucent={true}
              statusBarTranslucent={true}
            />,
          );
        });

        expect(
          root
            .getRenderedOutput({
              props: ['navigationBarTranslucent', 'statusBarTranslucent'],
            })
            .toJSX(),
        ).toEqual(
          <rn-modalHostView
            navigationBarTranslucent="true"
            statusBarTranslucent="true">
            <rn-view />
          </rn-modalHostView>,
        );
      });
      it('renders a Modal with navigationBarTranslucent="false"', () => {
        Fantom.runTask(() => {
          root.render(<Modal navigationBarTranslucent={false} />);
        });

        expect(
          root
            .getRenderedOutput({
              props: ['navigationBarTranslucent', 'statusBarTranslucent'],
            })
            .toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });

    describe('hardwareAccelerated', () => {
      it('renders a Modal with hardwareAccelerated="true"', () => {
        Fantom.runTask(() => {
          root.render(<Modal hardwareAccelerated={true} />);
        });

        expect(
          root.getRenderedOutput({props: ['hardwareAccelerated']}).toJSX(),
        ).toEqual(
          <rn-modalHostView hardwareAccelerated="true">
            <rn-view />
          </rn-modalHostView>,
        );
      });
      it('renders a Modal with hardwareAccelerated="false"', () => {
        Fantom.runTask(() => {
          root.render(<Modal hardwareAccelerated={false} />);
        });

        expect(
          root.getRenderedOutput({props: ['hardwareAccelerated']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });

    describe('visible', () => {
      it('renders a Modal with visible="true"', () => {
        Fantom.runTask(() => {
          root.render(<Modal visible={true} />);
        });

        expect(root.getRenderedOutput({props: ['visible']}).toJSX()).toEqual(
          <rn-modalHostView visible="true">
            <rn-view />
          </rn-modalHostView>,
        );
      });
      it('renders nothing when visible="false"', () => {
        Fantom.runTask(() => {
          root.render(<Modal visible={false} />);
        });

        expect(root.getRenderedOutput({props: ['visible']}).toJSX()).toBeNull();
      });
    });

    describe('allowSwipeDismissal', () => {
      it('renders a Modal with allowSwipeDismissal="true"', () => {
        Fantom.runTask(() => {
          root.render(<Modal allowSwipeDismissal={true} />);
        });

        expect(
          root.getRenderedOutput({props: ['allowSwipeDismissal']}).toJSX(),
        ).toEqual(
          <rn-modalHostView allowSwipeDismissal="true">
            <rn-view />
          </rn-modalHostView>,
        );
      });
      it('renders a Modal with allowSwipeDismissal="false"', () => {
        Fantom.runTask(() => {
          root.render(<Modal allowSwipeDismissal={false} />);
        });

        expect(
          root.getRenderedOutput({props: ['allowSwipeDismissal']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });

    describe('accessibilityLabel', () => {
      it('renders a Modal without accessibilityLabel by default', () => {
        Fantom.runTask(() => {
          root.render(<Modal />);
        });

        expect(
          root.getRenderedOutput({props: ['accessibilityLabel']}).toJSX(),
        ).toEqual(
          <rn-modalHostView>
            <rn-view />
          </rn-modalHostView>,
        );
      });

      it('forwards accessibilityLabel to the host', () => {
        Fantom.runTask(() => {
          root.render(<Modal accessibilityLabel="Delete photo?" />);
        });

        expect(
          root.getRenderedOutput({props: ['accessibilityLabel']}).toJSX(),
        ).toEqual(
          <rn-modalHostView accessibilityLabel="Delete photo?">
            <rn-view />
          </rn-modalHostView>,
        );
      });

      it('prefers aria-label over accessibilityLabel', () => {
        Fantom.runTask(() => {
          root.render(
            <Modal accessibilityLabel="Delete" aria-label="Delete photo?" />,
          );
        });

        expect(
          root.getRenderedOutput({props: ['accessibilityLabel']}).toJSX(),
        ).toEqual(
          <rn-modalHostView accessibilityLabel="Delete photo?">
            <rn-view />
          </rn-modalHostView>,
        );
      });
    });
    // ... more props
  });
  describe('with <FlatList>', () => {
    const innerList = (
      <FlatList data={[{key: 'inner'}]} renderItem={() => <View />} />
    );

    function renderInListItem(children: React.Node): void {
      Fantom.runTask(() => {
        root.render(
          <FlatList data={[{key: 'outer'}]} renderItem={() => children} />,
        );
      });
    }

    it('nests a list in an outer list when no Modal separates them', () => {
      renderInListItem(innerList);

      // A nested list with the outer list's orientation renders a View instead
      // of a ScrollView of its own
      expect(root.getRenderedOutput({props: []}).toJSX()).toEqual(
        <rn-scrollView>
          <rn-view>
            <rn-view />
          </rn-view>
        </rn-scrollView>,
      );
    });

    it('does not nest a list inside a Modal in a list behind it', () => {
      renderInListItem(<Modal>{innerList}</Modal>);

      expect(root.getRenderedOutput({props: []}).toJSX()).toEqual(
        <rn-scrollView>
          <rn-view>
            <rn-modalHostView>
              <rn-view>
                <rn-scrollView>
                  <rn-view />
                </rn-scrollView>
              </rn-view>
            </rn-modalHostView>
          </rn-view>
        </rn-scrollView>,
      );
    });

    it('nests a list in an outer list inside the same Modal', () => {
      Fantom.runTask(() => {
        root.render(
          <Modal>
            <FlatList data={[{key: 'outer'}]} renderItem={() => innerList} />
          </Modal>,
        );
      });

      expect(root.getRenderedOutput({props: []}).toJSX()).toEqual(
        <rn-modalHostView>
          <rn-view>
            <rn-scrollView>
              <rn-view>
                <rn-view />
              </rn-view>
            </rn-scrollView>
          </rn-view>
        </rn-modalHostView>,
      );
    });

    it('does not nest a list inside a nested Modal in a list in an outer Modal', () => {
      Fantom.runTask(() => {
        root.render(
          <Modal>
            <FlatList
              data={[{key: 'outer'}]}
              renderItem={() => <Modal>{innerList}</Modal>}
            />
          </Modal>,
        );
      });

      expect(root.getRenderedOutput({props: []}).toJSX()).toEqual(
        <rn-modalHostView>
          <rn-view>
            <rn-scrollView>
              <rn-view>
                <rn-modalHostView>
                  <rn-view>
                    <rn-scrollView>
                      <rn-view />
                    </rn-scrollView>
                  </rn-view>
                </rn-modalHostView>
              </rn-view>
            </rn-scrollView>
          </rn-view>
        </rn-modalHostView>,
      );
    });
  });

  describe('ref', () => {
    describe('exampleMethod()', () => {
      // more describe('<context>') or tests with it('<behaviour>')
    });
    // ... more methods
    describe('instance', () => {
      it('uses the "RN:ModalHostView" tag name', () => {
        const elementRef = createRef<HostInstance>();
        Fantom.runTask(() => {
          root.render(<Modal ref={elementRef} />);
        });

        expect(elementRef.current).toBeInstanceOf(HTMLElement);
        const element = nullthrows(elementRef.current);
        expect(element.tagName).toBe('RN:ModalHostView');
      });
    });
  });
});
