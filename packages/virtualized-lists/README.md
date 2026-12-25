# @react-native/virtualized-lists

[![npm]](https://www.npmjs.com/package/@react-native/virtualized-lists) [![npm downloads]](https://www.npmjs.com/package/@react-native/virtualized-lists)

[npm]: https://img.shields.io/npm/v/@react-native/virtualized-lists.svg?color=blue
[npm downloads]: https://img.shields.io/npm/dm/@react-native/virtualized-lists.svg

React Native's list components: `FlatList` and `SectionList`, their `Animated` versions `AnimatedFlatList` and `AnimatedSectionList`, and the virtualized list primitives they are built on, `VirtualizedList` and `VirtualizedSectionList`.

`react-native` also exports these components, but those exports are deprecated, and a later release removes them. Apps import the components from this package instead.

## Installation

Install the version of this package that equals your app's `react-native` version. This command reads the version from your app's `react-native` package, installs the same one and saves it as an exact version:

```sh
npm install --save-exact @react-native/virtualized-lists@$(node -p "require('react-native/package.json').version")
```

For example, an app on `react-native@0.90.0` installs `@react-native/virtualized-lists@0.90.0`. The versions must match exactly because this package uses React Native internals that can change in any release.

## Usage

```js
import {FlatList, SectionList} from '@react-native/virtualized-lists';
```

The package also exports the types of these components, such as `FlatListProps`, `SectionListProps` and `ListRenderItemInfo`.

## Moving from `react-native`

To move an app off `react-native`'s deprecated exports of these components, install this package as above, then import the lists from it instead of from `react-native`:

```diff
-import {FlatList, Text} from 'react-native';
+import {FlatList} from '@react-native/virtualized-lists';
+import {Text} from 'react-native';
```

Replace `Animated.FlatList` and `Animated.SectionList` with `AnimatedFlatList` and `AnimatedSectionList` from this package:

```diff
+import {AnimatedFlatList} from '@react-native/virtualized-lists';

-<Animated.FlatList data={data} renderItem={renderItem} />
+<AnimatedFlatList data={data} renderItem={renderItem} />
```

## Libraries

A library that renders a list declares this package in its `peerDependencies`, not its `dependencies`, so the app has one copy of it. A list from one copy inside a list from another copy renders its own scroll view instead of nesting in the outer list.
