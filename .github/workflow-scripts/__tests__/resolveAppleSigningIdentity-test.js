/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const {resolveAppleSigningIdentity} = require('../resolveAppleSigningIdentity');
const {execFileSync} = require('node:child_process');
const {X509Certificate} = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

jest.mock('node:child_process', () => ({execFileSync: jest.fn()}));

const fixture = name =>
  fs.readFileSync(
    path.join(__dirname, '__fixtures__', 'apple-signing', name + '.pem'),
    'utf8',
  );
const FIRST = fixture('first');
const SECOND = fixture('second');
const UNTRUSTED = fixture('untrusted');
const fingerprint = pem =>
  new X509Certificate(pem).fingerprint.replaceAll(':', '');
const IDENTITY = fingerprint(FIRST);
const OTHER_IDENTITY = fingerprint(SECOND);
const identityLine = (identity, error = '') =>
  `  1) ${identity} "Rotated signing certificate"${error}\n`;

function mockKeychain(certificates, valid, matching = valid) {
  execFileSync
    .mockReturnValueOnce(certificates)
    .mockReturnValueOnce(valid)
    .mockReturnValueOnce(matching);
}

describe('resolveAppleSigningIdentity', () => {
  beforeEach(() => {
    execFileSync.mockReset();
    jest.useFakeTimers();
    jest.setSystemTime(new Date('2026-12-22T00:00:00Z'));
    jest.spyOn(console, 'error').mockImplementation(() => {});
    jest.spyOn(console, 'log').mockImplementation(() => {});
  });

  afterEach(() => {
    jest.restoreAllMocks();
    jest.useRealTimers();
  });

  it('selects the imported certificate by fingerprint instead of a hard-coded name', () => {
    mockKeychain(FIRST, identityLine(IDENTITY));
    expect(resolveAppleSigningIdentity()).toBe(IDENTITY);
    expect(execFileSync).toHaveBeenLastCalledWith(
      'security',
      ['find-identity', '-p', 'codesigning', 'signing_temp.keychain'],
      {encoding: 'utf8'},
    );
  });

  it('accepts a current self-signed certificate that macOS omits from the trusted identity list', () => {
    mockKeychain(
      FIRST,
      '0 valid identities found',
      identityLine(IDENTITY, ' (CSSMERR_TP_NOT_TRUSTED)'),
    );
    expect(resolveAppleSigningIdentity()).toBe(IDENTITY);
  });

  it('rejects an untrusted certificate issued by someone else', () => {
    mockKeychain(
      UNTRUSTED,
      '0 valid identities found',
      identityLine(fingerprint(UNTRUSTED), ' (CSSMERR_TP_NOT_TRUSTED)'),
    );
    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('rejects an expired certificate even if it appears in the identity list', () => {
    jest.setSystemTime(new Date('2028-01-01T00:00:00Z'));
    mockKeychain(FIRST, identityLine(IDENTITY));
    expect(resolveAppleSigningIdentity).toThrow(
      /found 0.*expiry\/trust.*REACT_ORG_CODE_SIGNING_P12_CERT/,
    );
  });

  it('rejects a certificate that is not valid yet', () => {
    jest.setSystemTime(new Date('2025-01-01T00:00:00Z'));
    mockKeychain(FIRST, identityLine(IDENTITY));
    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('does not accept identities with revocation or expiry errors', () => {
    mockKeychain(
      FIRST,
      '0 valid identities found',
      identityLine(IDENTITY, ' (CSSMERR_TP_CERT_EXPIRED)'),
    );
    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('rejects ambiguous signing identities instead of selecting an arbitrary certificate', () => {
    mockKeychain(
      FIRST + SECOND,
      identityLine(IDENTITY) + identityLine(OTHER_IDENTITY),
    );
    expect(resolveAppleSigningIdentity).toThrow(/found 2/);
  });

  it('requires a matching private key, not just a current certificate', () => {
    mockKeychain(FIRST, '0 valid identities found');
    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('ignores unrelated text containing a fingerprint', () => {
    mockKeychain(FIRST, `No identity: ${IDENTITY}\n`);
    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('normalizes lowercase fingerprints and duplicate entries for the same certificate', () => {
    mockKeychain(
      FIRST,
      identityLine(IDENTITY.toLowerCase()) + identityLine(IDENTITY),
    );
    expect(resolveAppleSigningIdentity()).toBe(IDENTITY);
  });

  it('checks the cryptographic self-signature before accepting an untrusted identity', () => {
    jest.spyOn(X509Certificate.prototype, 'verify').mockReturnValue(false);
    mockKeychain(
      FIRST,
      '0 valid identities found',
      identityLine(IDENTITY, ' (CSSMERR_TP_NOT_TRUSTED)'),
    );
    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('propagates keychain lookup errors', () => {
    execFileSync.mockImplementationOnce(() => {
      throw new Error('Unable to open keychain');
    });
    expect(resolveAppleSigningIdentity).toThrow('Unable to open keychain');
  });
});
