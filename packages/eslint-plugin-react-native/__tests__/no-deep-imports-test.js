/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const rule = require('../no-deep-imports.js');
const {publicAPIMapping} = require('../utils.js');
const ESLintTester = require('./eslint-tester.js');

const eslintTester = new ESLintTester();

test('resolve all public API paths', () => {
  for (const subpath of Object.keys(publicAPIMapping)) {
    require.resolve('react-native/' + subpath);
  }
});

eslintTester.run('../no-deep-imports', rule, {
  valid: [
    "import {View} from 'react-native';",
    "const {View} = require('react-native');",
    "import Foo from 'react-native-foo';",
    "import Foo from 'react-native-foo/Foo';",
    "import Foo from 'react/native/Foo';",
    "import Foo from 'react-native/src/fb_internal/Foo'",
    "require('react-native/src/fb_internal/Foo')",
    "import 'react-native/setup-env';",
    "require('react-native/setup-env');",
    "import {BatchedBridge} from 'react-native/react-private-interface';",
    "require('react-native/react-private-interface');",
    "import {version} from 'react-native/package.json';",
    "require('react-native/package.json');",
  ],
  invalid: [
    {
      code: "import View from 'react-native/Libraries/Components/View/View';",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Components/View/View'},
        },
      ],
      output: "import {View} from 'react-native';",
    },
    {
      code: "const View = require('react-native/Libraries/Components/View/View');",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Components/View/View'},
        },
      ],
      output: "const {View} = require('react-native');",
    },
    {
      code: "var View = require('react-native/Libraries/Components/View/View');",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Components/View/View'},
        },
      ],
      output: "var {View} = require('react-native');",
    },
    {
      code: "import Foo from 'react-native/Libraries/Components/Foo';",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Components/Foo'},
        },
      ],
      output: null,
    },
    {
      code: "import {Foo} from 'react-native/Libraries/Components/Foo';",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Components/Foo'},
        },
      ],
      output: null,
    },
    {
      code: "const {Foo} = require('react-native/Libraries/Foo');",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Foo'},
        },
      ],
      output: null,
    },
    {
      code: "if(require('react-native/Libraries/Foo')) {};",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Foo'},
        },
      ],
      output: null,
    },
    {
      code: "import type {RootTag} from 'react-native/Libraries/Types/RootTagTypes';",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Types/RootTagTypes'},
        },
      ],
      output: "import type {RootTag} from 'react-native';",
    },
    {
      code: "import type {ModalBaseProps, Foo} from 'react-native/Libraries/Modal/Modal';",
      errors: [
        {
          messageId: 'deepImport',
          data: {importPath: 'react-native/Libraries/Modal/Modal'},
        },
      ],
      output: null,
    },
    {
      code: "import 'react-native/Libraries/Core/InitializeCore';",
      errors: [
        {
          messageId: 'useReplacementSource',
          data: {
            importPath: 'react-native/Libraries/Core/InitializeCore',
            replacementSource: 'react-native/setup-env',
          },
        },
      ],
      output: "import 'react-native/setup-env';",
    },
    {
      code: "require('react-native/Libraries/Core/InitializeCore');",
      errors: [
        {
          messageId: 'useReplacementSource',
          data: {
            importPath: 'react-native/Libraries/Core/InitializeCore',
            replacementSource: 'react-native/setup-env',
          },
        },
      ],
      output: "require('react-native/setup-env');",
    },
    {
      code: "import FlatList from 'react-native/Libraries/Lists/FlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/FlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output: "import {FlatList} from '@react-native/virtualized-lists';",
    },
    {
      code: "import List from 'react-native/Libraries/Lists/FlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/FlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output:
        "import {FlatList as List} from '@react-native/virtualized-lists';",
    },
    {
      code: "import type FeedList from 'react-native/Libraries/Lists/FlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/FlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output:
        "import type {FlatList as FeedList} from '@react-native/virtualized-lists';",
    },
    {
      code: "import typeof FeedList from 'react-native/Libraries/Lists/FlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/FlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output:
        "import typeof {FlatList as FeedList} from '@react-native/virtualized-lists';",
    },
    {
      code: "const SectionList = require('react-native/Libraries/Lists/SectionList');",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/SectionList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output: null,
    },
    {
      code: "import type {SectionBase, SectionListProps} from 'react-native/Libraries/Lists/SectionList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/SectionList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output:
        "import type {SectionBase, SectionListProps} from '@react-native/virtualized-lists';",
    },
    {
      code: "import type {FlatListProps as FeedProps} from 'react-native/Libraries/Lists/FlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/FlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output:
        "import type {FlatListProps as FeedProps} from '@react-native/virtualized-lists';",
    },
    {
      code: "import type {Foo} from 'react-native/Libraries/Lists/FlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath: 'react-native/Libraries/Lists/FlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output: null,
    },
    {
      code: "import AnimatedFlatList from 'react-native/Libraries/Animated/components/AnimatedFlatList';",
      errors: [
        {
          messageId: 'movedToPackage',
          data: {
            importPath:
              'react-native/Libraries/Animated/components/AnimatedFlatList',
            packageName: '@react-native/virtualized-lists',
          },
        },
      ],
      output:
        "import {AnimatedFlatList} from '@react-native/virtualized-lists';",
    },
  ],
});
