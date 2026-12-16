/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {
  AnyAttributeType,
  AttributeConfiguration,
} from '../../Renderer/shims/ReactNativeTypes';

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import ReactNativeStyleAttributes from '../../Components/View/ReactNativeStyleAttributes';
import flattenStyle from '../../StyleSheet/flattenStyle';
import deepDiffer from '../../Utilities/differ/deepDiffer';

const emptyObject = {};

/**
 * Create a payload that contains all the updates between two sets of props.
 *
 * These helpers are all encapsulated into a single module, because they use
 * mutation as a performance optimization which leads to subtle shared
 * dependencies between the code paths. To avoid this mutable state leaking
 * across modules, I've kept them isolated to this module.
 */

type NestedNode = Array<NestedNode> | {[key: string]: unknown};

// Tracks removed keys
let removedKeys: {[key: string]: boolean} | null = null;
let removedKeyCount = 0;

const deepDifferOptions = {
  unsafelyIgnoreFunctions: true,
};

// The top-level prop that holds the conditional style values, by prop name.
// Native parses the media queries and resolves the values.
const CONDITIONAL_PROPS_KEY = '$conditional';

// A processed conditional style value. It stays under its own prop while the
// payload is built, so that a later value for the same prop replaces it, and
// moves to `$conditional` at the end.
class ConditionalStyleValue {
  definition: {[key: string]: unknown};

  constructor(definition: {[key: string]: unknown}) {
    this.definition = definition;
  }
}

// Set when the current payload has a `ConditionalStyleValue`.
let hasConditionalStyleValues = false;

// The value of `enableConditionalStyleValues`, read once by `create` or
// `diff`. Feature flags do not change after they are read.
let conditionalStyleValuesEnabled: boolean | null = null;

// A conditional style value is an object with a `default` key, such as
// `{default: 1, '@media (prefers-color-scheme: dark)': 0.5}`. An object with a
// media query but no `default` is also found here, so that the prop gets no
// value instead of an object it cannot use. Callers check
// `typeof value === 'object'` first, so that other values do not pay for a
// function call.
function isConditionalStyleValue(
  value: unknown,
): implies value is {readonly [key: string]: unknown} {
  if (typeof value !== 'object' || value === null || Array.isArray(value)) {
    return false;
  }
  if ('default' in value) {
    return true;
  }
  for (const key in value) {
    if (key[0] === '@') {
      return true;
    }
  }
  return false;
}

// Returns `null` (no value) for a conditional style value without `default`.
function processConditionalStyleValue(
  value: {readonly [key: string]: unknown},
  attributeConfig: AnyAttributeType | void,
  propKey: string,
): ConditionalStyleValue | null {
  if (!('default' in value)) {
    if (__DEV__) {
      console.error(
        `The conditional style value of "${propKey}" has no "default" key. ` +
          'Add the value to use when no media query matches, such as ' +
          '{default: 1, "@media (prefers-color-scheme: dark)": 0.5}.',
      );
    }
    return null;
  }
  const process =
    typeof attributeConfig === 'object' &&
    typeof attributeConfig.process === 'function'
      ? attributeConfig.process
      : null;
  const definition: {[key: string]: unknown} = {};
  for (const key in value) {
    if (__DEV__ && key !== 'default' && key[0] !== '@') {
      console.error(
        `The conditional style value of "${propKey}" has the key "${key}". ` +
          'Use "default" or a media query, such as ' +
          '"@media (prefers-color-scheme: dark)".',
      );
    }
    const item = value[key];
    // `process` returns `undefined` for an invalid value.
    definition[key] =
      item == null || process == null
        ? (item ?? null)
        : (process(item) ?? null);
  }
  hasConditionalStyleValues = true;
  return new ConditionalStyleValue(definition);
}

// Moves the conditional style values of the payload to `$conditional`.
function moveConditionalStyleValues(
  payload: null | {[key: string]: unknown},
): null | {[key: string]: unknown} {
  hasConditionalStyleValues = false;
  if (payload == null) {
    return payload;
  }
  let conditionalProps: null | {[key: string]: unknown} = null;
  for (const propKey in payload) {
    const value = payload[propKey];
    if (value instanceof ConditionalStyleValue) {
      if (conditionalProps == null) {
        conditionalProps = {} as {[key: string]: unknown};
      }
      conditionalProps[propKey] = value.definition;
      delete payload[propKey];
    }
  }
  if (conditionalProps != null) {
    payload[CONDITIONAL_PROPS_KEY] = conditionalProps;
  }
  return payload;
}

function defaultDiffer(prevProp: unknown, nextProp: unknown): boolean {
  if (typeof nextProp !== 'object' || nextProp === null) {
    // Scalars have already been checked for equality
    return true;
  } else {
    // For objects and arrays, the default diffing algorithm is a deep compare
    return deepDiffer(prevProp, nextProp, deepDifferOptions);
  }
}

// Native uses the last media query that matches, so the key order of a
// conditional style value is part of its value.
function conditionalStyleValueDiffer(
  prevProp: unknown,
  nextProp: unknown,
): boolean {
  if (
    typeof prevProp !== 'object' ||
    prevProp === null ||
    Array.isArray(prevProp) ||
    typeof nextProp !== 'object' ||
    nextProp === null
  ) {
    return true;
  }
  const prevKeys = Object.keys(prevProp);
  let i = 0;
  for (const key in nextProp) {
    if (
      key !== prevKeys[i++] ||
      deepDiffer(prevProp[key], nextProp[key], deepDifferOptions)
    ) {
      return true;
    }
  }
  return i !== prevKeys.length;
}

function restoreDeletedValuesInNestedArray(
  updatePayload: {[key: string]: unknown},
  node: NestedNode,
  validAttributes: AttributeConfiguration,
) {
  if (Array.isArray(node)) {
    let i = node.length;
    while (i-- && removedKeyCount > 0) {
      restoreDeletedValuesInNestedArray(
        updatePayload,
        node[i],
        validAttributes,
      );
    }
  } else if (node && removedKeyCount > 0) {
    const obj = node;
    // Only style values can be conditional.
    const checkConditional =
      conditionalStyleValuesEnabled === true &&
      (validAttributes as unknown) === ReactNativeStyleAttributes;
    for (const propKey in removedKeys) {
      // $FlowFixMe[incompatible-use] removedKeys is always non-null
      if (!removedKeys[propKey]) {
        continue;
      }
      let nextProp = obj[propKey];
      if (nextProp === undefined) {
        continue;
      }

      const attributeConfig = validAttributes[propKey];
      if (!attributeConfig) {
        continue; // not a valid native prop
      }

      if (typeof nextProp === 'function') {
        nextProp = true;
      }
      if (typeof nextProp === 'undefined') {
        nextProp = null;
      }

      if (
        checkConditional &&
        typeof nextProp === 'object' &&
        isConditionalStyleValue(nextProp)
      ) {
        updatePayload[propKey] = processConditionalStyleValue(
          nextProp,
          attributeConfig,
          propKey,
        );
      } else if (typeof attributeConfig !== 'object') {
        // case: !Object is the default case
        updatePayload[propKey] = nextProp;
      } else if (
        typeof attributeConfig.diff === 'function' ||
        typeof attributeConfig.process === 'function'
      ) {
        // case: CustomAttributeConfiguration
        const nextValue =
          typeof attributeConfig.process === 'function'
            ? attributeConfig.process(nextProp)
            : nextProp;
        updatePayload[propKey] = nextValue;
      }
      // $FlowFixMe[incompatible-use] found when upgrading Flow
      removedKeys[propKey] = false;
      removedKeyCount--;
    }
  }
}

function diffNestedArrayProperty(
  updatePayloadInput: null | {[key: string]: unknown},
  prevArray: Array<NestedNode>,
  nextArray: Array<NestedNode>,
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  let updatePayload = updatePayloadInput;
  const minLength =
    prevArray.length < nextArray.length ? prevArray.length : nextArray.length;
  let i;
  for (i = 0; i < minLength; i++) {
    // Diff any items in the array in the forward direction. Repeated keys
    // will be overwritten by later values.
    updatePayload = diffNestedProperty(
      updatePayload,
      prevArray[i],
      nextArray[i],
      validAttributes,
    );
  }
  for (; i < prevArray.length; i++) {
    // Clear out all remaining properties.
    updatePayload = clearNestedProperty(
      updatePayload,
      prevArray[i],
      validAttributes,
    );
  }
  for (; i < nextArray.length; i++) {
    // Add all remaining properties
    const nextProp = nextArray[i];
    if (!nextProp) {
      continue;
    }
    updatePayload = addNestedProperty(updatePayload, nextProp, validAttributes);
  }
  return updatePayload;
}

function diffNestedProperty(
  updatePayload: null | {[key: string]: unknown},
  prevProp: NestedNode,
  nextProp: NestedNode,
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  if (!updatePayload && prevProp === nextProp) {
    // If no properties have been added, then we can bail out quickly on object
    // equality.
    return updatePayload;
  }

  if (!prevProp || !nextProp) {
    if (nextProp) {
      return addNestedProperty(updatePayload, nextProp, validAttributes);
    }
    if (prevProp) {
      return clearNestedProperty(updatePayload, prevProp, validAttributes);
    }
    return updatePayload;
  }

  if (!Array.isArray(prevProp) && !Array.isArray(nextProp)) {
    // Both are leaves, we can diff the leaves.
    return diffProperties(updatePayload, prevProp, nextProp, validAttributes);
  }

  if (Array.isArray(prevProp) && Array.isArray(nextProp)) {
    // Both are arrays, we can diff the arrays.
    return diffNestedArrayProperty(
      updatePayload,
      prevProp,
      nextProp,
      validAttributes,
    );
  }

  if (Array.isArray(prevProp)) {
    return diffProperties(
      updatePayload,
      // $FlowFixMe[incompatible-type] flattenStyle is reused to flatten a nested style array here
      flattenStyle(prevProp),
      // $FlowFixMe[incompatible-type] a non-array nested node is a plain props object here
      nextProp,
      validAttributes,
    );
  }

  return diffProperties(
    updatePayload,
    prevProp,
    // $FlowFixMe[incompatible-type] flattenStyle is reused to flatten a nested style array here
    flattenStyle(nextProp),
    validAttributes,
  );
}

/**
 * clearNestedProperty takes a single set of props and valid attributes. It
 * adds a null sentinel to the updatePayload, for each prop key.
 */
function clearNestedProperty(
  updatePayloadInput: null | {[key: string]: unknown},
  prevProp: NestedNode,
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  let updatePayload = updatePayloadInput;
  if (!prevProp) {
    return updatePayload;
  }

  if (!Array.isArray(prevProp)) {
    // Add each property of the leaf.
    return clearProperties(updatePayload, prevProp, validAttributes);
  }

  for (let i = 0; i < prevProp.length; i++) {
    // Add all the properties of the array.
    updatePayload = clearNestedProperty(
      updatePayload,
      prevProp[i],
      validAttributes,
    );
  }
  return updatePayload;
}

/**
 * diffProperties takes two sets of props and a set of valid attributes
 * and write to updatePayload the values that changed or were deleted.
 * If no updatePayload is provided, a new one is created and returned if
 * anything changed.
 */
function diffProperties(
  updatePayloadInput: null | {[key: string]: unknown},
  prevProps: {[key: string]: unknown},
  nextProps: {[key: string]: unknown},
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  if (updatePayloadInput === null && prevProps === nextProps) {
    return null;
  }

  let updatePayload = updatePayloadInput;
  let attributeConfig;
  let nextProp: unknown;
  let prevProp: unknown;
  // Only style values can be conditional.
  const checkConditional =
    conditionalStyleValuesEnabled === true &&
    (validAttributes as unknown) === ReactNativeStyleAttributes;

  for (const propKey in nextProps) {
    attributeConfig = validAttributes[propKey];
    if (!attributeConfig) {
      continue; // not a valid native prop
    }

    prevProp = prevProps[propKey];
    nextProp = nextProps[propKey];

    if (typeof nextProp === 'function') {
      const attributeConfigHasProcess =
        typeof attributeConfig === 'object' &&
        typeof attributeConfig.process === 'function';
      if (!attributeConfigHasProcess) {
        // functions are converted to booleans as markers that the associated
        // events should be sent from native.
        nextProp = true;
        // If nextProp is not a function, then don't bother changing prevProp
        // since nextProp will win and go into the updatePayload regardless.
        if (typeof prevProp === 'function') {
          prevProp = true;
        }
      }
    }

    // An explicit value of undefined is treated as a null because it overrides
    // any other preceding value.
    if (typeof nextProp === 'undefined') {
      nextProp = null;
      if (typeof prevProp === 'undefined') {
        prevProp = null;
      }
    }

    if (removedKeys) {
      removedKeys[propKey] = false;
    }

    if (updatePayload && updatePayload[propKey] !== undefined) {
      // Something else already triggered an update to this key because another
      // value diffed. Since we're now later in the nested arrays our value is
      // more important so we need to calculate it and override the existing
      // value. It doesn't matter if nothing changed, we'll set it anyway.

      // Pattern match on: attributeConfig
      if (
        checkConditional &&
        typeof nextProp === 'object' &&
        isConditionalStyleValue(nextProp)
      ) {
        updatePayload[propKey] = processConditionalStyleValue(
          nextProp,
          attributeConfig,
          propKey,
        );
      } else if (typeof attributeConfig !== 'object') {
        // case: !Object is the default case
        updatePayload[propKey] = nextProp;
      } else if (
        typeof attributeConfig.diff === 'function' ||
        typeof attributeConfig.process === 'function'
      ) {
        // case: CustomAttributeConfiguration
        const nextValue =
          typeof attributeConfig.process === 'function'
            ? attributeConfig.process(nextProp)
            : nextProp;
        updatePayload[propKey] = nextValue;
      }
      continue;
    }

    if (prevProp === nextProp) {
      continue; // nothing changed
    }

    // Pattern match on: attributeConfig
    if (typeof attributeConfig !== 'object') {
      // case: !Object is the default case
      const isNextConditional =
        checkConditional &&
        typeof nextProp === 'object' &&
        isConditionalStyleValue(nextProp);
      if (
        isNextConditional
          ? conditionalStyleValueDiffer(prevProp, nextProp)
          : defaultDiffer(prevProp, nextProp)
      ) {
        // a normal leaf has changed
        (updatePayload || (updatePayload = {} as {[key: string]: unknown}))[
          propKey
        ] = isNextConditional
          ? processConditionalStyleValue(
              // $FlowFixMe[incompatible-type] `isNextConditional` checked it
              nextProp,
              attributeConfig,
              propKey,
            )
          : nextProp;
      }
    } else if (
      typeof attributeConfig.diff === 'function' ||
      typeof attributeConfig.process === 'function'
    ) {
      // case: CustomAttributeConfiguration
      // A custom `diff` does not know conditional style values.
      const isNextConditional =
        checkConditional &&
        typeof nextProp === 'object' &&
        isConditionalStyleValue(nextProp);
      const isConditional =
        isNextConditional ||
        (checkConditional &&
          typeof prevProp === 'object' &&
          isConditionalStyleValue(prevProp));
      const shouldUpdate =
        prevProp === undefined ||
        (isNextConditional
          ? conditionalStyleValueDiffer(prevProp, nextProp)
          : !isConditional && typeof attributeConfig.diff === 'function'
            ? attributeConfig.diff(prevProp, nextProp)
            : defaultDiffer(prevProp, nextProp));
      if (shouldUpdate) {
        const nextValue = isNextConditional
          ? processConditionalStyleValue(
              // $FlowFixMe[incompatible-type] `isNextConditional` checked it
              nextProp,
              attributeConfig,
              propKey,
            )
          : typeof attributeConfig.process === 'function'
            ? attributeConfig.process(nextProp)
            : nextProp;
        (updatePayload || (updatePayload = {} as {[key: string]: unknown}))[
          propKey
        ] = nextValue;
      }
    } else {
      // default: fallthrough case when nested properties are defined
      removedKeys = null;
      removedKeyCount = 0;
      // We think that attributeConfig is not CustomAttributeConfiguration at
      // this point so we assume it must be AttributeConfiguration.
      updatePayload = diffNestedProperty(
        updatePayload,
        // $FlowFixMe[incompatible-type] prop values are typed `unknown` but are nodes in this nested-config path
        prevProp,
        // $FlowFixMe[incompatible-type] prop values are typed `unknown` but are nodes in this nested-config path
        nextProp,
        // $FlowFixMe[unclear-type] AttributeConfiguration/AnyAttributeType are defined upstream with $FlowFixMe
        attributeConfig as any as AttributeConfiguration,
      );
      if (removedKeyCount > 0 && updatePayload) {
        restoreDeletedValuesInNestedArray(
          updatePayload,
          // $FlowFixMe[incompatible-type] prop values are typed `unknown` but are nodes in this nested-config path
          nextProp,
          // $FlowFixMe[unclear-type] AttributeConfiguration/AnyAttributeType are defined upstream with $FlowFixMe
          attributeConfig as any as AttributeConfiguration,
        );
        removedKeys = null;
      }
    }
  }

  // Also iterate through all the previous props to catch any that have been
  // removed and make sure native gets the signal so it can reset them to the
  // default.
  for (const propKey in prevProps) {
    if (nextProps[propKey] !== undefined) {
      continue; // we've already covered this key in the previous pass
    }
    attributeConfig = validAttributes[propKey];
    if (!attributeConfig) {
      continue; // not a valid native prop
    }

    if (updatePayload && updatePayload[propKey] !== undefined) {
      // This was already updated to a diff result earlier.
      continue;
    }

    prevProp = prevProps[propKey];
    if (prevProp === undefined) {
      continue; // was already empty anyway
    }
    // Pattern match on: attributeConfig
    if (
      typeof attributeConfig !== 'object' ||
      typeof attributeConfig.diff === 'function' ||
      typeof attributeConfig.process === 'function'
    ) {
      // case: CustomAttributeConfiguration | !Object
      // Flag the leaf property for removal by sending a sentinel.
      (updatePayload || (updatePayload = {} as {[key: string]: unknown}))[
        propKey
      ] = null;
      if (!removedKeys) {
        removedKeys = {} as {[key: string]: boolean};
      }
      if (!removedKeys[propKey]) {
        removedKeys[propKey] = true;
        removedKeyCount++;
      }
    } else {
      // default:
      // This is a nested attribute configuration where all the properties
      // were removed so we need to go through and clear out all of them.
      updatePayload = clearNestedProperty(
        updatePayload,
        // $FlowFixMe[incompatible-type] prop values are typed `unknown` but are nodes in this nested-config path
        prevProp,
        // $FlowFixMe[unclear-type] AttributeConfiguration/AnyAttributeType are defined upstream with $FlowFixMe
        attributeConfig as any as AttributeConfiguration,
      );
    }
  }
  return updatePayload;
}

function addNestedProperty(
  payloadInput: null | {[key: string]: unknown},
  props: NestedNode,
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  let payload = payloadInput;
  // Flatten nested style props.
  if (Array.isArray(props)) {
    for (let i = 0; i < props.length; i++) {
      payload = addNestedProperty(payload, props[i], validAttributes);
    }
    return payload;
  }

  // Only style values can be conditional.
  const checkConditional =
    conditionalStyleValuesEnabled === true &&
    (validAttributes as unknown) === ReactNativeStyleAttributes;
  for (const propKey in props) {
    const prop = props[propKey];

    const attributeConfig = validAttributes[
      propKey
      // $FlowFixMe[unclear-type] AttributeConfiguration/AnyAttributeType are defined upstream with $FlowFixMe
    ] as any as AttributeConfiguration;

    if (attributeConfig == null) {
      continue;
    }

    let newValue;

    if (prop === undefined) {
      // Discard the prop if it was previously defined.
      if (payload && payload[propKey] !== undefined) {
        newValue = null;
      } else {
        continue;
      }
    } else if (
      checkConditional &&
      typeof prop === 'object' &&
      isConditionalStyleValue(prop)
    ) {
      newValue = processConditionalStyleValue(
        prop,
        validAttributes[propKey],
        propKey,
      );
    } else if (typeof attributeConfig === 'object') {
      if (typeof attributeConfig.process === 'function') {
        // An atomic prop with custom processing.
        newValue = attributeConfig.process(prop);
      } else if (typeof attributeConfig.diff === 'function') {
        // An atomic prop with custom diffing. We don't need to do diffing when adding props.
        newValue = prop;
      }
    } else {
      if (typeof prop === 'function') {
        // A function prop. It represents an event handler. Pass it to native as 'true'.
        newValue = true;
      } else {
        // An atomic prop. Doesn't need to be flattened.
        newValue = prop;
      }
    }

    if (newValue !== undefined) {
      if (!payload) {
        payload = {} as {[key: string]: unknown};
      }
      payload[propKey] = newValue;
      continue;
    }

    payload = addNestedProperty(
      payload,
      // $FlowFixMe[incompatible-type] prop values are typed `unknown` but are nodes here
      prop,
      attributeConfig,
    );
  }

  return payload;
}

/**
 * clearProperties clears all the previous props by adding a null sentinel
 * to the payload for each valid key.
 */
function clearProperties(
  updatePayload: null | {[key: string]: unknown},
  prevProps: {[key: string]: unknown},
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  return diffProperties(updatePayload, prevProps, emptyObject, validAttributes);
}

export function create(
  props: NestedNode,
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  if (conditionalStyleValuesEnabled === null) {
    conditionalStyleValuesEnabled =
      ReactNativeFeatureFlags.enableConditionalStyleValues();
  }
  const payload = addNestedProperty(null, props, validAttributes);
  return hasConditionalStyleValues
    ? moveConditionalStyleValues(payload)
    : payload;
}

export function diff(
  prevProps: {[key: string]: unknown},
  nextProps: {[key: string]: unknown},
  validAttributes: AttributeConfiguration,
): null | {[key: string]: unknown} {
  if (conditionalStyleValuesEnabled === null) {
    conditionalStyleValuesEnabled =
      ReactNativeFeatureFlags.enableConditionalStyleValues();
  }
  const payload = diffProperties(
    null, // updatePayload
    prevProps,
    nextProps,
    validAttributes,
  );
  return hasConditionalStyleValues
    ? moveConditionalStyleValues(payload)
    : payload;
}
