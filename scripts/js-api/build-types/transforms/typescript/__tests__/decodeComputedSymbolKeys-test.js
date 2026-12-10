/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

const decodeComputedSymbolKeys = require('../decodeComputedSymbolKeys');
const babel = require('@babel/core');

async function translate(code: string): Promise<string> {
  const result = await babel.transformAsync(code, {
    plugins: ['@babel/plugin-syntax-typescript', decodeComputedSymbolKeys],
  });

  return result.code;
}

describe('decodeComputedSymbolKeys', () => {
  test('restores placeholder identifiers to computed [Symbol.*] keys', async () => {
    const code = `
declare class Foo<T> {
  $$SYMBOL_KEY__iterator$$(): IteratorObject<T>;
  static get $$SYMBOL_KEY__species$$(): typeof Foo;
  readonly $$SYMBOL_KEY__toStringTag$$: string;
}
interface Bar<T> {
  $$SYMBOL_KEY__asyncIterator$$(): AsyncIterator<T>;
  readonly $$SYMBOL_KEY__toStringTag$$?: string | undefined;
}
type Baz = {
  $$SYMBOL_KEY__dispose$$(): void;
  regular(): void;
};
`;
    const result = await translate(code);
    expect(result).toContain('[Symbol.iterator](): IteratorObject<T>;');
    expect(result).toContain('static get [Symbol.species](): typeof Foo;');
    expect(result).toContain('readonly [Symbol.toStringTag]: string;');
    expect(result).toContain('[Symbol.asyncIterator](): AsyncIterator<T>;');
    expect(result).toContain(
      'readonly [Symbol.toStringTag]?: string | undefined;',
    );
    expect(result).toContain('[Symbol.dispose](): void;');
    expect(result).toContain('regular(): void;');
    expect(result).not.toContain('$$SYMBOL_KEY__');
  });
});
