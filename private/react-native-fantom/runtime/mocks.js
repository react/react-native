/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

export const MOCK_FN_TAG: symbol = Symbol('mock function');

export function isMockFunction(fn: unknown): boolean {
  return (
    typeof fn === 'function' &&
    Object.getOwnPropertyDescriptor(fn, MOCK_FN_TAG)?.value === true
  );
}

// The type is defined this way because if we get a mixed value, we return
// a generic mock function, and if we get a typed function, we get a typed mock.
export const ensureMockFunction: (<TArgs extends Array<unknown>, TReturn>(
  fn: (...rest: TArgs) => TReturn,
) => JestMockFn<TArgs, TReturn>) &
  ((fn: unknown) => JestMockFn<Array<unknown>, unknown>) = fn => {
  if (!isMockFunction(fn)) {
    throw new Error(
      `Expected ${String(fn)} to be a mock function, but it wasn't`,
    );
  }

  // $FlowExpectedError[incompatible-type]
  return fn;
};

// Invalidate mock state lazily so the global APIs do not keep mocks alive.
let clearGeneration = 0;
let resetGeneration = 0;

export function clearAllMocks(): void {
  clearGeneration++;
}

export function resetAllMocks(): void {
  clearAllMocks();
  resetGeneration++;
}

export function createMockFunction<TArgs extends Array<unknown>, TReturn>(
  implementation?: (...rest: TArgs) => TReturn,
): JestMockFn<TArgs, TReturn> {
  return createMockWithHooks(implementation);
}

function createMockWithHooks<TArgs extends Array<unknown>, TReturn>(
  initialImplementation?: (...rest: TArgs) => TReturn,
  restoreOriginal?: () => void,
  construction?: {
    invoke: (args: TArgs, derivedTarget: unknown) => TReturn,
    prototype: unknown,
  },
): JestMockFn<TArgs, TReturn> {
  let implementation: ?(...rest: TArgs) => TReturn = initialImplementation;
  let restore = restoreOriginal;

  const createMockState = (): JestMockFn<TArgs, TReturn>['mock'] => ({
    calls: [],
    // $FlowExpectedError[incompatible-type]
    lastCall: undefined,
    instances: [],
    contexts: [],
    results: [],
  });
  let mock = createMockState();
  let lastClear = clearGeneration;
  let lastReset = resetGeneration;

  function clear(): void {
    mock = createMockState();
    lastClear = clearGeneration;
  }

  function reset(): void {
    clear();
    implementation = undefined;
    lastReset = resetGeneration;
  }

  function synchronize(): void {
    if (lastReset !== resetGeneration) {
      reset();
    } else if (lastClear !== clearGeneration) {
      clear();
    }
  }

  const mockFunction = function (this: unknown, ...args: TArgs): TReturn {
    synchronize();
    const state = mock;
    const newTarget = new.target;
    let constructedInstance: TReturn | void;
    let result: JestMockFn<TArgs, TReturn>['mock']['results'][number] = {
      isThrow: false,
      // $FlowExpectedError[incompatible-type]
      value: undefined,
    };

    if (implementation != null) {
      try {
        if (
          newTarget != null &&
          construction != null &&
          implementation === initialImplementation
        ) {
          result.value = construction.invoke(
            args,
            newTarget === mockFunction ? undefined : newTarget,
          );
          constructedInstance = result.value;
        } else {
          result.value = implementation.apply(this, args);
        }
      } catch (error) {
        result.isThrow = true;
        result.value = error;
      }
    }

    state.calls.push(args);
    state.lastCall = args;
    const context = constructedInstance ?? this;
    // $FlowExpectedError[incompatible-type]
    state.instances.push(newTarget != null ? context : undefined);
    state.contexts.push(context);
    state.results.push(result);

    if (result.isThrow) {
      throw result.value;
    }

    return result.value;
  };

  if (construction?.prototype != null) {
    Object.defineProperty(mockFunction, 'prototype', {
      value: construction.prototype,
    });
  }
  Object.defineProperty(mockFunction, 'mock', {
    configurable: true,
    enumerable: true,
    get: () => {
      synchronize();
      return mock;
    },
    set: (next: JestMockFn<TArgs, TReturn>['mock']) => {
      synchronize();
      mock = next;
    },
  });
  Object.defineProperty(mockFunction, MOCK_FN_TAG, {value: true});
  mockFunction.mockClear = (): ((...rest: TArgs) => TReturn) => {
    synchronize();
    clear();
    return mockFunction;
  };
  mockFunction.mockReset = (): ((...rest: TArgs) => TReturn) => {
    reset();
    return mockFunction;
  };
  mockFunction.mockImplementation = (
    nextImplementation: (...rest: TArgs) => TReturn,
  ): ((...rest: TArgs) => TReturn) => {
    synchronize();
    implementation = nextImplementation;
    return mockFunction;
  };
  mockFunction.mockReturnValue = (
    value: TReturn,
  ): ((...rest: TArgs) => TReturn) =>
    mockFunction.mockImplementation(() => value);
  mockFunction.mockRestore = (): void => {
    reset();
    restore?.();
    restore = undefined;
  };

  // $FlowExpectedError[incompatible-type]
  return mockFunction;
}

type MockTarget = {[key: string | symbol]: unknown, ...};
type MockKey = string | symbol;
type SpyImplementation = interface {
  (this: unknown, ...args: Array<unknown>): unknown,
  new(...args: Array<unknown>): interface {},
};
type PropertySlot = 'value' | 'get' | 'set';
type SpiedProperty = {
  readonly ownDescriptor: PropertyDescriptor | void,
  slots: Set<PropertySlot>,
};

const spiedProperties = new WeakMap<MockTarget, Map<MockKey, SpiedProperty>>();

const replacedProperties = new WeakMap<
  MockTarget,
  Map<MockKey, JestReplacedProperty<unknown>>,
>();
const mockRestorers = new Set<() => void>();

export function restoreAllMocks(): void {
  for (const restore of Array.from(mockRestorers).reverse()) {
    restore();
  }
}

function getInheritedPropertyDescriptor(
  object: MockTarget,
  key: MockKey,
): PropertyDescriptor | void {
  let prototype: interface {} | null = Object.getPrototypeOf(object);
  while (prototype != null) {
    const descriptor = Object.getOwnPropertyDescriptor(prototype, key);
    if (descriptor != null) {
      return descriptor;
    }
    prototype = Object.getPrototypeOf(prototype);
  }
}

export function spyOn(
  object: MockTarget,
  key: MockKey,
  accessType?: 'get' | 'set',
): JestMockFn<Array<unknown>, unknown> {
  if (
    object == null ||
    (typeof object !== 'object' && typeof object !== 'function')
  ) {
    throw new Error('jest.spyOn expects an object or function');
  }
  if (
    accessType !== undefined &&
    accessType !== 'get' &&
    accessType !== 'set'
  ) {
    throw new Error('jest.spyOn access type must be "get" or "set"');
  }

  const ownDescriptor = Object.getOwnPropertyDescriptor(object, key);
  const descriptor =
    ownDescriptor ?? getInheritedPropertyDescriptor(object, key);
  if (descriptor == null) {
    throw new Error(`Property ${String(key)} does not exist`);
  }

  const getter = descriptor.get;
  const spyOnGetterResult = accessType === undefined && getter != null;
  const slot: PropertySlot =
    accessType ?? (spyOnGetterResult ? 'get' : 'value');
  const method: SpyImplementation | void = spyOnGetterResult
    ? getter?.call(object)
    : descriptor.value;
  const original: ((this: unknown, ...args: Array<unknown>) => unknown) | void =
    accessType === undefined ? method : descriptor[accessType];
  if (typeof original !== 'function') {
    throw new Error(
      accessType === undefined
        ? `Property ${String(key)} is not a function`
        : `Property ${String(key)} does not have a ${accessType} accessor`,
    );
  }
  if (isMockFunction(original)) {
    return ensureMockFunction(original);
  }

  const properties = spiedProperties.get(object) ?? new Map();
  const property = properties.get(key) ?? {ownDescriptor, slots: new Set()};
  if (property.slots.has(slot)) {
    throw new Error(`Property ${String(key)} already has a spy on its ${slot}`);
  }

  const originalSlot = descriptor[slot];
  function restore(): void {
    if (!mockRestorers.has(restore)) {
      return;
    }
    if (property.slots.size === 1) {
      restoreProperty(object, key, property.ownDescriptor);
      properties.delete(key);
    } else {
      // The other accessor is still spied on.
      Object.defineProperty(object, key, {[slot]: originalSlot});
    }
    property.slots.delete(slot);
    mockRestorers.delete(restore);
  }

  const prototype: unknown = Object.getOwnPropertyDescriptor(
    original,
    'prototype',
  )?.value;
  const mock = createMockWithHooks(
    function (this: unknown, ...args: Array<unknown>): unknown {
      return original.apply(this, args);
    },
    restore,
    accessType === undefined && typeof method === 'function'
      ? {
          invoke(args, derivedTarget) {
            const instance = new method(...args);
            // Hermes does not always expose Reflect.construct. Keep a derived
            // prototype without changing an object returned by the constructor.
            if (
              typeof derivedTarget === 'function' &&
              Object.getPrototypeOf(instance) === prototype
            ) {
              const derivedPrototype = Object.getOwnPropertyDescriptor(
                derivedTarget,
                'prototype',
              )?.value;
              if (derivedPrototype != null) {
                Object.setPrototypeOf(instance, derivedPrototype);
              }
            }
            return instance;
          },
          prototype,
        }
      : undefined,
  );

  const flags = {
    configurable: ownDescriptor == null || descriptor.configurable,
    enumerable: descriptor.enumerable,
  };
  if (slot === 'value') {
    Object.defineProperty(object, key, {
      ...flags,
      writable: descriptor.writable,
      value: mock,
    });
  } else {
    const accessor = spyOnGetterResult ? () => mock : mock;
    Object.defineProperty(object, key, {
      ...flags,
      get: slot === 'get' ? accessor : descriptor.get,
      set: slot === 'set' ? accessor : descriptor.set,
    });
  }
  property.slots.add(slot);
  properties.set(key, property);
  spiedProperties.set(object, properties);
  mockRestorers.add(restore);
  return mock;
}

function restoreProperty(
  object: MockTarget,
  key: MockKey,
  descriptor: PropertyDescriptor | void,
): void {
  if (descriptor == null) {
    delete object[key];
  } else {
    Object.defineProperty(object, key, descriptor);
  }
}

export function replaceProperty(
  object: MockTarget,
  key: MockKey,
  value: unknown,
): JestReplacedProperty<unknown> {
  if (
    object == null ||
    (typeof object !== 'object' && typeof object !== 'function')
  ) {
    throw new Error('jest.replaceProperty expects an object or function');
  }

  const properties = replacedProperties.get(object) ?? new Map();
  const existing = properties.get(key);
  if (existing != null) {
    return existing.replaceValue(value);
  }

  const ownDescriptor = Object.getOwnPropertyDescriptor(object, key);
  const descriptor =
    ownDescriptor ?? getInheritedPropertyDescriptor(object, key);
  const name = String(key);
  if (descriptor == null) {
    throw new Error(`Property ${name} does not exist`);
  }
  if (descriptor.configurable !== true) {
    throw new Error(`Property ${name} is not configurable`);
  }
  if ('get' in descriptor || 'set' in descriptor) {
    throw new Error(`Property ${name} is an accessor; use jest.spyOn instead`);
  }
  if (typeof descriptor.value === 'function') {
    throw new Error(`Property ${name} is a function; use jest.spyOn instead`);
  }
  if (descriptor.writable !== true) {
    throw new Error(`Property ${name} is not writable`);
  }

  function restore(): void {
    if (mockRestorers.has(restore)) {
      restoreProperty(object, key, ownDescriptor);
      properties.delete(key);
      mockRestorers.delete(restore);
    }
  }

  function applyValue(nextValue: unknown): void {
    const attributes =
      Object.getOwnPropertyDescriptor(object, key) == null
        ? {configurable: true, enumerable: true, writable: true}
        : {};
    Object.defineProperty(object, key, {...attributes, value: nextValue});
  }

  const replacement: JestReplacedProperty<unknown> = {
    replaceValue(nextValue) {
      if (!mockRestorers.has(restore)) {
        throw new Error(`Property ${name} has already been restored`);
      }
      applyValue(nextValue);
      return replacement;
    },
    restore,
  };
  applyValue(value);
  properties.set(key, replacement);
  replacedProperties.set(object, properties);
  mockRestorers.add(restore);
  return replacement;
}
