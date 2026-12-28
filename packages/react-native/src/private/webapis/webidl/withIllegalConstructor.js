/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

const internalConstructors: WeakMap<
  interface {},
  Class<interface {}>,
> = new WeakMap();

export default function withIllegalConstructor(
  implementation: Class<interface {}>,
  name: ?string,
  reason: string = 'Illegal constructor',
): () => empty {
  const implementationName = Object.getOwnPropertyDescriptor(
    implementation,
    'name',
  )?.value;
  const interfaceName =
    name ?? (typeof implementationName === 'string' ? implementationName : '');
  function publicConstructor(): empty {
    throw new TypeError(`Failed to construct '${interfaceName}': ${reason}`);
  }

  publicConstructor.prototype = implementation.prototype;
  const keys: ReadonlyArray<string | symbol> = [
    ...Object.getOwnPropertyNames(implementation),
    ...Object.getOwnPropertySymbols(implementation),
  ];
  for (const key of keys) {
    if (
      typeof key === 'string' &&
      (key === 'prototype' || key === 'name' || key === 'length')
    ) {
      continue;
    }
    const descriptor = Object.getOwnPropertyDescriptor(implementation, key);
    if (descriptor != null) {
      Object.defineProperty(publicConstructor, key, descriptor);
    }
  }
  Object.defineProperty(publicConstructor, 'name', {value: interfaceName});
  Object.defineProperty(implementation.prototype, 'constructor', {
    value: publicConstructor,
    configurable: true,
    writable: true,
  });
  internalConstructors.set(publicConstructor, implementation);
  return publicConstructor;
}

// Use only to extend a Web API implementation from another internal module.
export function getInternalConstructor(
  publicConstructor: Class<interface {}>,
): Class<interface {}> {
  const implementation = internalConstructors.get(publicConstructor);
  if (implementation == null) {
    throw new TypeError(
      'Expected a constructor wrapped by withIllegalConstructor',
    );
  }
  return implementation;
}
