/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {RootTag} from '../../../../../Libraries/ReactNative/RootTag';
import type {ViewConfig} from '../../../../../Libraries/Renderer/shims/ReactNativeTypes';
import type EventTarget from '../events/EventTarget';
import type HTMLCollection from '../oldstylecollections/HTMLCollection';
import type {ReactNativeDocumentInstanceHandle} from './internals/ReactNativeDocumentInstanceHandle';
import type ReactNativeElement from './ReactNativeElement';

import setWebInterfaceToStringTag from '../../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor, {
  getInternalConstructor,
} from '../../webidl/withIllegalConstructor';
import {EVENT_TARGET_GET_THE_PARENT_KEY} from '../events/internals/EventTargetInternals';
import {createHTMLCollection} from '../oldstylecollections/HTMLCollection';
import {getPublicInstanceFromInstanceHandle} from './internals/NodeInternals';
import {
  createReactNativeDocumentElementInstanceHandle,
  setNativeElementReferenceForReactNativeDocumentElementInstanceHandle,
  setPublicInstanceForReactNativeDocumentElementInstanceHandle,
} from './internals/ReactNativeDocumentElementInstanceHandle';
import {createReactNativeDocumentInstanceHandle} from './internals/ReactNativeDocumentInstanceHandle';
import {createReactNativeElement} from './ReactNativeElement';
import ReadOnlyElement from './ReadOnlyElement';
import ReadOnlyNode from './ReadOnlyNode';
import NativeDOM from './specs/NativeDOM';

const ReadOnlyNodeBase: typeof ReadOnlyNode =
  getInternalConstructor(ReadOnlyNode);

declare var window: EventTarget;

class ReactNativeDocument extends ReadOnlyNodeBase {
  _rootTag: RootTag;
  _documentElement: ReactNativeElement;

  constructor(
    rootTag: RootTag,
    instanceHandle: ReactNativeDocumentInstanceHandle,
  ) {
    super(instanceHandle, null);
    this._rootTag = rootTag;
    this._documentElement = createDocumentElement(rootTag, this);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get childElementCount(): number {
    // just `documentElement`.
    return 1;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get children(): HTMLCollection<ReadOnlyElement> {
    return createHTMLCollection([this.documentElement]);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get documentElement(): ReactNativeElement {
    return this._documentElement;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get firstElementChild(): ReadOnlyElement | null {
    return this.documentElement;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get lastElementChild(): ReadOnlyElement | null {
    return this.documentElement;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get nodeName(): string {
    return '#document';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get nodeType(): number {
    return ReadOnlyNode.DOCUMENT_NODE;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get nodeValue(): null {
    return null;
  }

  // $FlowExpectedError[incompatible-type] This is defined as returning string in Node, but it's actually null in Document.
  // $FlowFixMe[unsafe-getters-setters]
  get textContent(): null {
    return null;
  }

  // Make `window` (the global object) the document's parent in the
  // EventTarget tree, so that events dispatched on any descendant node
  // bubble all the way up to `window`.
  // $FlowExpectedError[unsupported-syntax]
  [EVENT_TARGET_GET_THE_PARENT_KEY](): EventTarget {
    return window;
  }

  getElementById(id: string): ReadOnlyElement | null {
    const elementByIdInstanceHandle = NativeDOM.getElementById(
      this._rootTag,
      id,
    );

    if (elementByIdInstanceHandle == null) {
      return null;
    }

    const elementById = getPublicInstanceFromInstanceHandle(
      elementByIdInstanceHandle,
    );

    return elementById instanceof ReadOnlyElement ? elementById : null;
  }
}

function createDocumentElement(
  rootTag: RootTag,
  ownerDocument: ReactNativeDocument,
): ReactNativeElement {
  // In the case of the document object, React does not create an instance
  // handle for it, so we create a custom one.
  const instanceHandle = createReactNativeDocumentElementInstanceHandle();

  // $FlowExpectedError[incompatible-type]
  const rootTagIsNumber: number = rootTag;
  // $FlowExpectedError[incompatible-type]
  const viewConfig: ViewConfig = null;

  const documentElement = createReactNativeElement(
    rootTagIsNumber,
    viewConfig,
    instanceHandle,
    ownerDocument,
  );

  // The root shadow node was created ahead of time without an instance
  // handle, so we need to link them now.
  const rootShadowNode = NativeDOM.linkRootNode(rootTag, instanceHandle);
  setNativeElementReferenceForReactNativeDocumentElementInstanceHandle(
    instanceHandle,
    rootShadowNode,
  );
  setPublicInstanceForReactNativeDocumentElementInstanceHandle(
    instanceHandle,
    documentElement,
  );

  return documentElement;
}

export function createReactNativeDocument(
  rootTag: RootTag,
): ReactNativeDocument {
  const instanceHandle = createReactNativeDocumentInstanceHandle(rootTag);
  const document = new ReactNativeDocument(rootTag, instanceHandle);
  return document;
}

export default withIllegalConstructor(
  ReactNativeDocument,
  'Document',
  'Nodes cannot be imperatively created in React Native',
) as typeof ReactNativeDocument;

setWebInterfaceToStringTag(ReactNativeDocument.prototype, 'Document');
