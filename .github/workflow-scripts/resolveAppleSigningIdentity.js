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

const {execFileSync} = require('node:child_process');
const {X509Certificate} = require('node:crypto');
const {appendFileSync} = require('node:fs');

const SIGNING_KEYCHAIN = 'signing_temp.keychain';

function resolveAppleSigningIdentity() {
  // This keychain contains only the certificate imported by Setup Keychain.
  // Report public certificate metadata, including expiry, without exporting keys.
  const certificates = execFileSync(
    'security',
    ['find-certificate', '-a', '-p', SIGNING_KEYCHAIN],
    {encoding: 'utf8'},
  );
  for (const pem of certificates.match(
    /-----BEGIN CERTIFICATE-----[\s\S]*?-----END CERTIFICATE-----/g,
  ) ?? []) {
    const certificate = new X509Certificate(pem);
    console.log(
      `Signing certificate: ${certificate.subject.replaceAll('\n', ', ')}; issuer: ${certificate.issuer.replaceAll('\n', ', ')}; valid from ${certificate.validFrom} until ${certificate.validTo}`,
    );
  }

  const response = execFileSync(
    'security',
    ['find-identity', '-v', '-p', 'codesigning', SIGNING_KEYCHAIN],
    {encoding: 'utf8'},
  );
  // -v excludes expired/untrusted certificates and certificates without a key.
  const identities = [
    ...new Set(
      [
        ...response.matchAll(/^\s*\d+\)\s+([a-fA-F0-9]{40})\s+"[^"]+"\s*$/gm),
      ].map(match => match[1].toUpperCase()),
    ),
  ];
  if (identities.length !== 1) {
    console.error(response.trim());
    throw new Error(
      `Expected one valid code-signing identity in ${SIGNING_KEYCHAIN}, found ${identities.length}. Check the certificate expiry/trust and private key, and update REACT_ORG_CODE_SIGNING_P12_CERT and REACT_ORG_CODE_SIGNING_P12_CERT_PWD as needed.`,
    );
  }
  return identities[0];
}

if (require.main === module) {
  const identity = resolveAppleSigningIdentity();
  console.log(`Using code-signing identity ${identity}`);
  if (process.env.GITHUB_OUTPUT) {
    appendFileSync(process.env.GITHUB_OUTPUT, `identity=${identity}\n`);
  }
}

module.exports = {resolveAppleSigningIdentity};
