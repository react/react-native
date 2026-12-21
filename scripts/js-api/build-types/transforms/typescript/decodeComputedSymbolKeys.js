/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {PluginObj} from '@babel/core';
import type {
  ClassMethod,
  ClassProperty,
  TSDeclareMethod,
  TSMethodSignature,
  TSPropertySignature,
} from '@babel/types';

import * as t from '@babel/types';

const SYMBOL_KEY_PATTERN = /^\$\$SYMBOL_KEY__([A-Za-z_$][A-Za-z0-9_$]*)\$\$$/;

function decodeSymbolKey(
  node:
    | TSDeclareMethod
    | TSMethodSignature
    | TSPropertySignature
    | ClassMethod
    | ClassProperty,
): void {
  if (node.computed === true || !t.isIdentifier(node.key)) {
    return;
  }

  const match = SYMBOL_KEY_PATTERN.exec(node.key.name);
  if (match == null) {
    return;
  }

  node.computed = true;
  node.key = t.memberExpression(t.identifier('Symbol'), t.identifier(match[1]));
}

/**
 * Stopgap post-transform paired with `transforms/flow/encodeComputedSymbolKeys`.
 *
 * Restores placeholder identifiers emitted for `[Symbol.<name>]` back into
 * computed `Symbol.<name>` member expressions in the generated TypeScript AST.
 */
const visitor: PluginObj<unknown> = {
  visitor: {
    TSDeclareMethod(path) {
      decodeSymbolKey(path.node);
    },
    TSMethodSignature(path) {
      decodeSymbolKey(path.node);
    },
    TSPropertySignature(path) {
      decodeSymbolKey(path.node);
    },
    ClassMethod(path) {
      decodeSymbolKey(path.node);
    },
    ClassProperty(path) {
      decodeSymbolKey(path.node);
    },
  },
};

module.exports = visitor;
