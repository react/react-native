/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {BlobData} from '../../Blob/BlobTypes';
import type File from '../../Blob/File';
import type {TextInputDataTransfer as TextInputDataTransferType} from './TextInput.flow';

export type NativeTextInputClipboardData = Readonly<{
  types: ReadonlyArray<string>,
  text?: ?string,
  files: ReadonlyArray<BlobData>,
  ...
}>;

export default class TextInputDataTransfer implements TextInputDataTransferType {
  readonly types: ReadonlyArray<string>;

  readonly files: ReadonlyArray<File>;

  _text: ?string;

  constructor(clipboardData: NativeTextInputClipboardData) {
    this.types = Object.freeze([...clipboardData.types]);
    this._text = clipboardData.text;
    this.files = Object.freeze(clipboardData.files.map(createFile));
  }

  getData(format: string): string {
    const normalizedFormat = format.toLowerCase();
    if (
      (normalizedFormat === 'text/plain' || normalizedFormat === 'text') &&
      this._text != null
    ) {
      return this._text;
    }
    return '';
  }
}

// TODO: Native stores each pasted file in the Blob module before it sends the
// event, and only this function attaches the collector that frees the blob. If
// the input unmounts, or `onPaste` is removed, before JS handles the event, the
// blob is never freed. The blob lifetime should follow the event payload.
function createFile(data: BlobData): File {
  const BlobManager = require('../../Blob/BlobManager').default;
  const FileClass = require('../../Blob/File').default;
  const blob = BlobManager.createFromOptions(data);
  const file: File = Object.create(FileClass.prototype);
  file.data = blob.data;
  return file;
}
