/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {TransformVisitor} from 'flow-transform';
import type {ParseResult} from 'flow-transform/dist/transform/parse';
import type {TransformASTResult} from 'flow-transform/dist/transform/transformAST';

const {t} = require('flow-transform');
const {transformAST} = require('flow-transform/dist/transform/transformAST');

const SYMBOL_KEY_PREFIX = '$$SYMBOL_KEY__';
const SYMBOL_KEY_SUFFIX = '$$';

const visitors: TransformVisitor = context => ({
  ObjectTypeProperty(node): void {
    if (
      node.computed !== true ||
      node.key.type !== 'MemberExpression' ||
      node.key.computed !== false ||
      node.key.object.type !== 'Identifier' ||
      node.key.object.name !== 'Symbol' ||
      node.key.property.type !== 'Identifier'
    ) {
      return;
    }

    const encodedKey = t.Identifier({
      name: `${SYMBOL_KEY_PREFIX}${node.key.property.name}${SYMBOL_KEY_SUFFIX}`,
    });

    context.modifyNodeInPlace(node, {
      computed: undefined,
      key: encodedKey,
    });
  },
});

/**
 * Stopgap pre-transform for `flow-api-translator` versions that do not yet
 * support computed `[Symbol.*]` keys on object/interface/class type members.
 *
 * Encodes `[Symbol.<name>]` as a placeholder identifier that passes through
 * `flow-api-translator` untouched and is restored to `[Symbol.<name>]` by
 * `transforms/typescript/decodeComputedSymbolKeys`.
 */
async function encodeComputedSymbolKeys(
  source: ParseResult,
): Promise<TransformASTResult> {
  return transformAST(source, visitors);
}

module.exports = encodeComputedSymbolKeys;
