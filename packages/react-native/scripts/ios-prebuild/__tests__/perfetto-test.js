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

const {preparePerfettoArtifactsAsync} = require('../perfetto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const SDK_CONTENTS /*: {[name: string]: string} */ = {
  'perfetto.h': '// perfetto.h\n',
  'perfetto.cc': '// perfetto.cc\n',
};

const PINNED_SHA256 /*: {[name: string]: string} */ = {
  'perfetto.h':
    'f27d9f53e6ae6a9562d7002f3ee82e03060f10a3383b63adc07cba936854895c',
  'perfetto.cc':
    '394915dd1e60258b13e559614017121ace6efb61186817d7832d441908456401',
};

// The tests serve small stand-ins for the SDK files, so hashing a stand-in
// reports the checksum mapped to its contents.
let mockChecksums /*: {[contents: string]: string} */ = {};

/*:: type MockHash = {
  update: (chunk: Buffer) => MockHash,
  digest: () => string,
}; */

jest.mock('node:crypto', () => ({
  ...jest.requireActual('node:crypto'),
  createHash: () => {
    let data = '';
    const hash /*: MockHash */ = {
      update(chunk /*: Buffer */) {
        data += chunk.toString();
        return hash;
      },
      digest: () => mockChecksums[data] ?? '',
    };
    return hash;
  },
}));

function checksumsFor(sha256ByFile /*: {[name: string]: string} */) {
  return Object.fromEntries(
    Object.keys(SDK_CONTENTS).map(name => [
      SDK_CONTENTS[name],
      sha256ByFile[name],
    ]),
  );
}

describe('preparePerfettoArtifactsAsync', () => {
  let buildFolder /*: string */ = '';
  let fetchSpy /*: JestMockFn<[string], Promise<Response>> */ = jest.fn();

  beforeEach(() => {
    buildFolder = fs.mkdtempSync(path.join(os.tmpdir(), 'perfetto-test-'));
    fetchSpy = jest
      .spyOn(global, 'fetch')
      .mockImplementation(async (url /*: string */) => {
        const name = path.basename(url);
        return new Response(SDK_CONTENTS[name]);
      });
    mockChecksums = checksumsFor(PINNED_SHA256);
  });

  afterEach(() => {
    jest.restoreAllMocks();
    fs.rmSync(buildFolder, {recursive: true, force: true});
  });

  it('downloads the SDK files of the pinned version', async () => {
    const sdkPath = await preparePerfettoArtifactsAsync(buildFolder);

    expect(sdkPath).toBe(
      path.join(buildFolder, 'artifacts', 'perfetto', 'sdk'),
    );
    expect(fetchSpy.mock.calls.map(([url]) => url)).toEqual([
      'https://raw.githubusercontent.com/google/perfetto/v46.0/sdk/perfetto.h',
      'https://raw.githubusercontent.com/google/perfetto/v46.0/sdk/perfetto.cc',
    ]);
    expect(fs.readFileSync(path.join(sdkPath, 'perfetto.h'), 'utf8')).toBe(
      SDK_CONTENTS['perfetto.h'],
    );
    expect(fs.readFileSync(path.join(sdkPath, 'perfetto.cc'), 'utf8')).toBe(
      SDK_CONTENTS['perfetto.cc'],
    );
  });

  it('does not download the SDK again when it is already there', async () => {
    await preparePerfettoArtifactsAsync(buildFolder);
    fetchSpy.mockClear();

    await preparePerfettoArtifactsAsync(buildFolder);

    expect(fetchSpy).not.toHaveBeenCalled();
  });

  it('rejects a file whose checksum does not match', async () => {
    mockChecksums = checksumsFor({
      ...PINNED_SHA256,
      'perfetto.cc': 'not-the-pinned-checksum',
    });

    await expect(preparePerfettoArtifactsAsync(buildFolder)).rejects.toThrow(
      'perfetto.cc does not match its expected SHA-256 checksum',
    );
  });
});
