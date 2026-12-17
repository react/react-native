/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

import type {BlobPart} from './Blob';
import type {BlobOptions} from './BlobTypes';

import setWebInterfaceToStringTag from '../../src/private/webapis/webidl/setWebInterfaceToStringTag';
import Blob from './Blob';

const invariant = require('invariant');

/**
 * The File interface provides information about files.
 */
class File extends Blob {
  /**
   * Constructor for JS consumers.
   */
  constructor(
    parts: ReadonlyArray<BlobPart>,
    name: string,
    options?: BlobOptions,
  ) {
    invariant(
      parts != null && name != null,
      'Failed to construct `File`: Must pass both `parts` and `name` arguments.',
    );

    super(parts, options);
    this.data.name = name;
  }

  /**
   * Name of the file.
   */
  // $FlowFixMe[unsafe-getters-setters]
  get name(): string {
    invariant(this.data.name != null, 'Files must have a name set.');
    return this.data.name;
  }

  /*
   * Last modified time of the file.
   */
  // $FlowFixMe[unsafe-getters-setters]
  get lastModified(): number {
    return this.data.lastModified || 0;
  }
}

setWebInterfaceToStringTag(File.prototype, 'File');

export default File;
