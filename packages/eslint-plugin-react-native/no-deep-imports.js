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

const {publicAPIMapping} = require('./utils.js');

module.exports = {
  meta: {
    type: 'problem',
    docs: {
      description: 'Disallow deep imports from react native',
    },
    messages: {
      deepImport:
        "'{{importPath}}' React Native deep imports are deprecated. Please use the top level import instead.",
      useReplacementSource:
        "'{{importPath}}' is deprecated. Please import '{{replacementSource}}' instead.",
      movedToPackage:
        "'{{importPath}}' moved to '{{packageName}}'. Please import it from '{{packageName}}' instead.",
    },
    schema: [],
    fixable: 'code',
  },

  create: function (context) {
    return {
      ImportDeclaration(node) {
        if (
          !isDeepReactNativeImport(node.source) ||
          isSecondaryEntryPoint(node.source) ||
          isFbInternalImport(node.source)
        ) {
          return;
        }
        if (reportReplacementSource(node.source)) {
          return;
        }
        const mapping = getMapping(node.source);
        const targetPackage = mapping?.packageName ?? 'react-native';
        if (isDefaultImport(node)) {
          if (mapping?.default) {
            const localName = node.specifiers[0].local.name;
            const specifier =
              localName === mapping.default
                ? mapping.default
                : `${mapping.default} as ${localName}`;
            // Keep `import type` and `import typeof`, which import only types
            const kind =
              node.importKind === 'type' || node.importKind === 'typeof'
                ? `${node.importKind} `
                : '';
            context.report({
              ...getReport(node.source, mapping),
              fix(fixer) {
                return fixer.replaceText(
                  node,
                  `import ${kind}{${specifier}} from '${targetPackage}';`,
                );
              },
            });
          } else {
            context.report(getReport(node.source, mapping));
          }
        } else if (isTypeImport(node)) {
          const importsOnlyPublicTypes =
            mapping?.types != null &&
            node.specifiers.every(
              specifier =>
                specifier.type === 'ImportSpecifier' &&
                mapping.types.includes(specifier.imported.name),
            );
          if (importsOnlyPublicTypes) {
            // Replace only the source, which keeps any aliases
            context.report({
              ...getReport(node.source, mapping),
              fix(fixer) {
                return fixer.replaceText(node.source, `'${targetPackage}'`);
              },
            });
          } else if (mapping?.types != null || mapping?.packageName != null) {
            context.report(getReport(node.source, mapping));
          }
        } else {
          context.report(getReport(node.source, mapping));
        }
      },
      CallExpression(node) {
        if (
          !isDeepRequire(node) ||
          isSecondaryEntryPoint(node.arguments[0]) ||
          isFbInternalImport(node.arguments[0])
        ) {
          return;
        }

        const source = node.arguments[0];
        if (reportReplacementSource(source)) {
          return;
        }

        const parent = node.parent;
        const mapping = getMapping(source);

        if (
          parent.type === 'VariableDeclarator' &&
          parent.id.type === 'Identifier' &&
          mapping?.default &&
          // Report moved modules without a fix: each exported its component as
          // `default`, so code that required it may read `.default` from the
          // result
          mapping.packageName == null
        ) {
          context.report({
            ...getReport(source, mapping),
            fix(fixer) {
              return fixer.replaceText(
                parent,
                `{${mapping.default}} = require('react-native')`,
              );
            },
          });
        } else {
          context.report(getReport(source, mapping));
        }
      },
    };

    function reportReplacementSource(source) {
      const mapping = getMapping(source);
      if (!mapping || !mapping.replacementSource) {
        return false;
      }
      context.report({
        node: source,
        messageId: 'useReplacementSource',
        data: {
          importPath: source.value,
          replacementSource: mapping.replacementSource,
        },
        fix(fixer) {
          return fixer.replaceText(source, `'${mapping.replacementSource}'`);
        },
      });
      return true;
    }

    function getMapping(source) {
      return publicAPIMapping[source.value.slice('react-native/'.length)];
    }

    function getReport(source, mapping) {
      if (mapping?.packageName != null) {
        return {
          node: source,
          messageId: 'movedToPackage',
          data: {
            importPath: source.value,
            packageName: mapping.packageName,
          },
        };
      }
      return {
        node: source,
        messageId: 'deepImport',
        data: {
          importPath: source.value,
        },
      };
    }

    function isDefaultImport(node) {
      return (
        node.specifiers.length === 1 &&
        node.specifiers.some(
          specifier => specifier.type === 'ImportDefaultSpecifier',
        )
      );
    }

    function isTypeImport(node) {
      return node.type === 'ImportDeclaration' && node.importKind === 'type';
    }

    function isDeepRequire(node) {
      return (
        node.callee.type === 'Identifier' &&
        node.callee.name === 'require' &&
        node.arguments.length === 1 &&
        node.arguments[0].type === 'Literal' &&
        typeof node.arguments[0].value === 'string' &&
        isDeepReactNativeImport(node.arguments[0])
      );
    }

    function isDeepReactNativeImport(source) {
      if (source.type !== 'Literal' || typeof source.value !== 'string') {
        return false;
      }

      const importPath = source.value;
      const parts = importPath.split('/');
      return parts.length > 1 && parts[0] === 'react-native';
    }

    function isSecondaryEntryPoint(source) {
      if (source.type !== 'Literal' || typeof source.value !== 'string') {
        return false;
      }

      return (
        source.value === 'react-native/asset-registry' ||
        source.value === 'react-native/react-private-interface' ||
        source.value === 'react-native/setup-env' ||
        source.value === 'react-native/unstable-internals-do-not-use' ||
        source.value === 'react-native/package.json'
      );
    }

    function isFbInternalImport(source) {
      if (source.type !== 'Literal' || typeof source.value !== 'string') {
        return false;
      }

      return source.value.startsWith('react-native/src/fb_internal/');
    }
  },
};
