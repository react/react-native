/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

jest.mock('../RNTesterList', () => ({
  APIs: [],
  Components: [],
  Modules: {},
}));

import {
  RNTesterNavigationActionsType,
  RNTesterNavigationReducer,
} from '../RNTesterNavigationReducer';
import {Screens, initialNavigationState} from '../testerStateUtils';

describe('RNTesterNavigationReducer', () => {
  it('updates listFilters independently per screen and preserves them across navigation', () => {
    let state = RNTesterNavigationReducer(initialNavigationState, {
      type: RNTesterNavigationActionsType.LIST_FILTER_CHANGE,
      data: {screen: Screens.COMPONENTS, filterText: 'Flat', category: 'UI'},
    });

    expect(state.listFilters).toEqual({
      components: {filterText: 'Flat', category: 'UI'},
      apis: {filterText: '', category: ''},
    });

    state = RNTesterNavigationReducer(state, {
      type: RNTesterNavigationActionsType.LIST_FILTER_CHANGE,
      data: {screen: Screens.APIS, filterText: 'Alert'},
    });

    expect(state.listFilters).toEqual({
      components: {filterText: 'Flat', category: 'UI'},
      apis: {filterText: 'Alert', category: ''},
    });

    state = RNTesterNavigationReducer(state, {
      type: RNTesterNavigationActionsType.MODULE_CARD_PRESS,
      data: {
        exampleType: 'components',
        key: 'FlatListExampleIndex',
        title: 'FlatList',
      },
    });
    state = RNTesterNavigationReducer(state, {
      type: RNTesterNavigationActionsType.BACK_BUTTON_PRESS,
    });

    expect(state.activeModuleKey).toBeNull();
    expect(state.listFilters).toEqual({
      components: {filterText: 'Flat', category: 'UI'},
      apis: {filterText: 'Alert', category: ''},
    });
  });
});
