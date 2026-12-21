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

jest.mock('node:child_process', () => ({execFileSync: jest.fn()}));

const IDENTITY = '0123456789ABCDEF0123456789ABCDEF01234567';
const OTHER_IDENTITY = '89ABCDEF0123456789ABCDEF0123456789ABCDEF';

describe('resolveAppleSigningIdentity', () => {
  let errorLog;

  beforeEach(() => {
    execFileSync.mockReset();
    execFileSync.mockReturnValueOnce('');
    errorLog = jest.spyOn(console, 'error').mockImplementation(() => {});
  });

  afterEach(() => {
    errorLog.mockRestore();
  });

  it('selects the imported certificate by fingerprint instead of a hard-coded name', () => {
    execFileSync.mockReturnValueOnce(
      `  1) ${IDENTITY} "Apple Distribution: React Native (TEAM123)"\n     1 valid identities found\n`,
    );

    expect(resolveAppleSigningIdentity()).toBe(IDENTITY);
    expect(execFileSync).toHaveBeenLastCalledWith(
      'security',
      ['find-identity', '-v', '-p', 'codesigning', 'signing_temp.keychain'],
      {encoding: 'utf8'},
    );
  });

  it('fails when an expired certificate has no valid identity', () => {
    execFileSync.mockReturnValueOnce('     0 valid identities found\n');

    expect(resolveAppleSigningIdentity).toThrow(
      /found 0.*expiry\/trust.*REACT_ORG_CODE_SIGNING_P12_CERT/,
    );
  });

  it('does not accept an identity reported with a certificate expiry error', () => {
    execFileSync.mockReturnValueOnce(
      `  1) ${IDENTITY} "React Org" (CSSMERR_TP_CERT_EXPIRED)\n     0 valid identities found\n`,
    );

    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('rejects ambiguous signing identities instead of selecting an arbitrary certificate', () => {
    execFileSync.mockReturnValueOnce(
      `  1) ${IDENTITY} "First"\n  2) ${OTHER_IDENTITY} "Second"\n     2 valid identities found\n`,
    );

    expect(resolveAppleSigningIdentity).toThrow(/found 2/);
  });

  it('ignores unrelated text containing a fingerprint', () => {
    execFileSync.mockReturnValueOnce(`No identity: ${IDENTITY}\n`);

    expect(resolveAppleSigningIdentity).toThrow(/found 0/);
  });

  it('normalizes lowercase fingerprints and duplicate entries for the same certificate', () => {
    execFileSync.mockReturnValueOnce(
      `  1) ${IDENTITY.toLowerCase()} "React Org"\n  2) ${IDENTITY} "React Org"\n`,
    );

    expect(resolveAppleSigningIdentity()).toBe(IDENTITY);
  });

  it('propagates keychain lookup errors', () => {
    execFileSync.mockImplementationOnce(() => {
      throw new Error('Unable to open keychain');
    });

    expect(resolveAppleSigningIdentity).toThrow('Unable to open keychain');
  });
});
