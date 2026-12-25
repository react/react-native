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

import type {CardMethod} from './CustomElementCards';

import {cardMethods, renderCards} from './CustomElementCards';
import * as Fantom from '@react-native/fantom';

const NUMBER_OF_CARDS = 1000;

const initialTestIDs = Array.from(
  {length: NUMBER_OF_CARDS},
  (_, i) => `card-${i}`,
);
const updatedTestIDs = Array.from(
  {length: NUMBER_OF_CARDS},
  (_, i) => `item-${i}`,
);

type Scenario = Readonly<{
  name: string,
  // Renders what the measured update starts from, or nothing for a first render
  setUp: ?(root: Fantom.Root, method: CardMethod) => void,
  update: (root: Fantom.Root, method: CardMethod) => void,
}>;

function renderInitial(root: Fantom.Root, method: CardMethod): void {
  Fantom.runTask(() => {
    root.render(renderCards(method, 'outlined', initialTestIDs));
  });
}

const scenarios: ReadonlyArray<Scenario> = [
  {name: 'mount', setUp: null, update: renderInitial},
  {
    name: 'change variant',
    setUp: renderInitial,
    update: (root, method) => {
      Fantom.runTask(() => {
        root.render(renderCards(method, 'filled', initialTestIDs));
      });
    },
  },
  {
    name: 'change testID',
    setUp: renderInitial,
    update: (root, method) => {
      Fantom.runTask(() => {
        root.render(renderCards(method, 'outlined', updatedTestIDs));
      });
    },
  },
  {
    name: 'unmount',
    setUp: renderInitial,
    update: root => {
      Fantom.runTask(() => {
        root.render(<></>);
      });
    },
  },
];

const cases: Array<[Scenario, CardMethod]> = scenarios.flatMap(scenario =>
  cardMethods.map(method => [scenario, method]),
);

let root: Fantom.Root;

// Each case measures one update of all the cards, from building the React
// elements through rendering, committing, layout and mounting
Fantom.unstable_benchmark
  .suite('Custom elements', {minIterations: 50, minWarmupIterations: 3})
  .test.each(
    cases,
    ([scenario, method]) =>
      `${scenario.name} ${NUMBER_OF_CARDS} cards (${method.name})`,
    ([scenario, method]) => {
      scenario.update(root, method);
    },
    ([scenario, method]) => ({
      beforeEach: () => {
        root = Fantom.createRoot();
        scenario.setUp?.(root, method);
      },
      afterEach: () => {
        root.destroy();
      },
    }),
  );
