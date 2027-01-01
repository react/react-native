/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

jest.mock('node:child_process', () => ({
  ...jest.requireActual('node:child_process'),
  execFileSync: jest.fn(),
}));

const {prepareHermesArtifactsAsync} = require('../hermes');
const {execFileSync} = require('node:child_process');
const {createHash} = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

let directory;
let checksum;
const archive = Buffer.from('Hermes archive fixture');
const originalVersion = process.env.HERMES_VERSION;
const originalTarball = process.env.HERMES_ENGINE_TARBALL_PATH;

beforeEach(() => {
  directory = fs.mkdtempSync(path.join(os.tmpdir(), 'hermes-integrity-'));
  jest.spyOn(process, 'cwd').mockReturnValue(directory);
  checksum = createHash('sha256').update(archive).digest('hex');
  process.env.HERMES_VERSION = '1.2.3';
  delete process.env.HERMES_ENGINE_TARBALL_PATH;
  execFileSync.mockClear();
  jest.spyOn(global, 'fetch').mockImplementation(async (url, options) => {
    if (options?.method === 'HEAD') return {status: 200};
    if (url.endsWith('.sha256')) return {ok: true, text: async () => checksum};
    return {
      ok: true,
      body: null,
      arrayBuffer: async () => Uint8Array.from(archive).buffer,
    };
  });
});

afterEach(() => {
  jest.restoreAllMocks();
  if (originalVersion == null) delete process.env.HERMES_VERSION;
  else process.env.HERMES_VERSION = originalVersion;
  if (originalTarball == null) delete process.env.HERMES_ENGINE_TARBALL_PATH;
  else process.env.HERMES_ENGINE_TARBALL_PATH = originalTarball;
  fs.rmSync(directory, {recursive: true, force: true});
});

it('verifies the Maven SHA-256 sidecar before extracting with argv', async () => {
  const artifacts = await prepareHermesArtifactsAsync('1000.0.0', 'Debug');
  expect(fetch.mock.calls.some(([url]) => url.endsWith('.tar.gz.sha256'))).toBe(
    true,
  );
  expect(execFileSync).toHaveBeenCalledWith(
    'tar',
    [
      '-xzf',
      path.join(artifacts, 'hermes-ios-1.2.3-Debug.tar.gz'),
      '-C',
      artifacts,
    ],
    {stdio: 'inherit'},
  );
});

it.each(['0'.repeat(64), 'not a checksum'])(
  'rejects an unverified archive (%s) before extraction',
  async invalid => {
    checksum = invalid;
    await expect(
      prepareHermesArtifactsAsync('1000.0.0', 'Debug'),
    ).rejects.toThrow(/checksum/i);
    expect(execFileSync).not.toHaveBeenCalled();
    expect(
      fs.existsSync(
        path.join(directory, '.build/artifacts/hermes/hermes-ios.download'),
      ),
    ).toBe(false);
  },
);

it.each([
  ['recovers after a connection timeout', 'UND_ERR_CONNECT_TIMEOUT', 2, true],
  ['stops after a second temporary DNS failure', 'EAI_AGAIN', 2, false],
  ['does not retry certificate errors', 'CERT_HAS_EXPIRED', 1, false],
  ['does not retry a missing archive', null, 1, false],
])('%s', async (_name, code, expectedAttempts, recovers) => {
  jest.replaceProperty(process, 'env', {
    ...process.env,
    ENTERPRISE_REPOSITORY: 'https://example.test/maven2',
  });
  const fetchFixture = fetch.getMockImplementation();
  let attempts = 0;
  fetch.mockImplementation(async (url, options) => {
    if (options?.method !== 'HEAD' && url.endsWith('.tar.gz')) {
      attempts++;
      if (!recovers || attempts === 1) {
        if (code == null) {
          return {ok: false, status: 404, statusText: 'Not Found'};
        }
        throw new TypeError('fetch failed', {
          cause: Object.assign(new Error(code), {code}),
        });
      }
    }
    return fetchFixture(url, options);
  });

  const result = prepareHermesArtifactsAsync('1000.0.0', 'Debug');
  if (recovers) {
    await result;
    expect(execFileSync).toHaveBeenCalledTimes(1);
  } else {
    await expect(result).rejects.toThrow(
      'No repository supplied a verified Hermes archive',
    );
    expect(execFileSync).not.toHaveBeenCalled();
  }
  expect(attempts).toBe(expectedAttempts);
});

it('fails closed if the checksum cannot be downloaded', async () => {
  fetch.mockImplementation(async (url, options) => {
    if (options?.method === 'HEAD') return {status: 200};
    if (url.endsWith('.sha256')) return {ok: false, status: 404};
    return {
      ok: true,
      body: null,
      arrayBuffer: async () => Uint8Array.from(archive).buffer,
    };
  });
  await expect(
    prepareHermesArtifactsAsync('1000.0.0', 'Debug'),
  ).rejects.toThrow('Failed to download Hermes checksum');
  expect(execFileSync).not.toHaveBeenCalled();
});

it.each(['1.2.3$(touch bad)', '1.2.3\nstatus=success', '../escape'])(
  'rejects unsafe runtime version %s before downloading',
  async version => {
    process.env.HERMES_VERSION = version;
    await expect(
      prepareHermesArtifactsAsync('1000.0.0', 'Debug'),
    ).rejects.toThrow('exact semantic version');
    expect(fetch).not.toHaveBeenCalled();
    expect(execFileSync).not.toHaveBeenCalled();
  },
);

it('extracts a trusted local archive whose filename contains shell syntax as a literal path', async () => {
  const source = path.join(directory, 'source');
  fs.mkdirSync(source);
  fs.writeFileSync(path.join(source, 'marker.txt'), 'local artifact');
  const tarball = path.join(directory, 'archive $(touch injected).tar.gz');
  const run = jest.requireActual('node:child_process').execFileSync;
  run('tar', ['-czf', tarball, '-C', source, '.']);
  process.env.HERMES_ENGINE_TARBALL_PATH = tarball;
  execFileSync.mockImplementationOnce((command, args, options) =>
    run(command, args, {...options, cwd: directory}),
  );
  const artifacts = await prepareHermesArtifactsAsync('1000.0.0', 'Debug');
  expect(fs.readFileSync(path.join(artifacts, 'marker.txt'), 'utf8')).toBe(
    'local artifact',
  );
  expect(fs.existsSync(path.join(directory, 'injected'))).toBe(false);
  expect(fetch).not.toHaveBeenCalled();
});

it.each(['missing', 'mismatch'])(
  'falls back to Maven Central when the mirror checksum is %s',
  async failure => {
    jest.replaceProperty(process, 'env', {
      ...process.env,
      ENTERPRISE_REPOSITORY: '',
      RCT_REACT_NATIVE_MAVEN_MIRROR_ENABLED: 'true',
    });
    const repositories = require('../utils').getMavenRepositoryUrls();
    const verifiedChecksum = createHash('sha256').update(archive).digest('hex');
    fetch.mockImplementation(async (url, options) => {
      if (options?.method === 'HEAD') return {status: 200};
      if (url.endsWith('.sha256')) {
        if (url.startsWith(repositories[0]))
          return failure === 'missing'
            ? {ok: false, status: 404}
            : {ok: true, text: async () => '0'.repeat(64)};
        return {ok: true, text: async () => verifiedChecksum};
      }
      return {
        ok: true,
        body: null,
        arrayBuffer: async () => Uint8Array.from(archive).buffer,
      };
    });
    await prepareHermesArtifactsAsync('1000.0.0', 'Debug');
    expect(
      fetch.mock.calls.some(
        ([url]) => url.startsWith(repositories[1]) && url.endsWith('.sha256'),
      ),
    ).toBe(true);
    expect(execFileSync).toHaveBeenCalledTimes(1);
  },
);
