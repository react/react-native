/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

const Platform = require('../../../Utilities/Platform').default;
const SafeAreaView = require('../SafeAreaView').default;
const {create} = require('@react-native/jest-preset/jest/renderer');
const React = require('react');

// On iOS, `SafeAreaView` renders its native component directly instead of
// going through `View`, so it has to resolve the web-style props itself.
// Fantom runs as Android, so this is covered with Jest.
describe('SafeAreaView (iOS)', () => {
  it('runs on iOS', () => {
    expect(Platform.OS).toBe('ios');
  });

  it('resolves aria-hidden to accessibilityElementsHidden', async () => {
    const component = await create(<SafeAreaView aria-hidden={true} />);
    const props = component.toJSON()?.props;
    expect(props?.['aria-hidden']).toBeUndefined();
    expect(props?.accessibilityElementsHidden).toBe(true);
    expect(props?.importantForAccessibility).toBe('no-hide-descendants');
  });

  it('resolves aria-label to accessibilityLabel', async () => {
    const component = await create(
      <SafeAreaView accessible={true} aria-label="Label" />,
    );
    const props = component.toJSON()?.props;
    expect(props?.['aria-label']).toBeUndefined();
    expect(props?.accessibilityLabel).toBe('Label');
  });

  it('resolves the other web-style props', async () => {
    const component = await create(
      <SafeAreaView
        aria-busy={true}
        aria-live="off"
        aria-modal={true}
        aria-valuenow={3}
        id="safe-area"
        tabIndex={0}
      />,
    );
    const props = component.toJSON()?.props;
    expect(props?.accessibilityState).toEqual({
      busy: true,
      checked: undefined,
      disabled: undefined,
      expanded: undefined,
      selected: undefined,
    });
    expect(props?.accessibilityLiveRegion).toBe('none');
    expect(props?.accessibilityViewIsModal).toBe(true);
    expect(props?.accessibilityValue).toEqual({
      max: undefined,
      min: undefined,
      now: 3,
      text: undefined,
    });
    expect(props?.nativeID).toBe('safe-area');
    expect(props?.focusable).toBe(true);
  });

  it('keeps accessibility props given directly', async () => {
    const component = await create(
      <SafeAreaView
        accessibilityElementsHidden={true}
        accessibilityLabel="A"
      />,
    );
    const props = component.toJSON()?.props;
    expect(props?.accessibilityElementsHidden).toBe(true);
    expect(props?.accessibilityLabel).toBe('A');
  });
});
