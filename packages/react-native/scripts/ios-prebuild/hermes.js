/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow
 * @format
 */

const {validateHermesVersion} = require('./hermes-version');
const {
  createLogger,
  getMavenRepositoryUrls,
  isMavenArtifactVersionPublished,
} = require('./utils');
const {execFileSync} = require('node:child_process');
const {createHash} = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const stream = require('node:stream');
const {setTimeout: delay} = require('node:timers/promises');
const {promisify} = require('node:util');

const pipeline = promisify(stream.pipeline);
const hermesLog = createLogger('Hermes');
/** @type {Map<string, boolean>} */
const artifactExistenceCache = new Map();

/**
 * Downloads hermes artifacts from the specified version and build type.
 *
 * Version resolution (in order):
 * 1. `HERMES_ENGINE_TARBALL_PATH` env var → use that local file directly
 * 2. `HERMES_VERSION` env var:
 *    - `"latest-v1"` (default) → resolve latest version from npm's `latest-v1` dist-tag
 *    - any semver string → use that exact version from Maven Central
 * The resolved version is downloaded from Maven Central (stable) or from a
 * Maven snapshot repo as fallback.
 *
 * @type {(reactNativeVersion: string, buildType: import('./types').BuildFlavor) => Promise<string>}
 */
async function prepareHermesArtifactsAsync(reactNativeVersion, buildType) {
  hermesLog(`Preparing Hermes...`);

  // See if the user has set the HERMES_ENGINE_TARBALL_PATH environment variable
  let localPath = process.env.HERMES_ENGINE_TARBALL_PATH ?? '';

  // Create artifacts folder
  /** @type {string} */
  const artifactsPath = path.resolve(
    process.cwd(),
    '.build',
    'artifacts',
    'hermes',
  );

  // Ensure that the artifacts folder exists
  fs.mkdirSync(artifactsPath, {recursive: true});

  // Path for keeping track of the current version in the artifacts folder
  const versionFilePath = path.join(artifactsPath, 'version.txt');

  // Only check if the artifacts folder exists if we are not using a local tarball
  if (!localPath) {
    // Resolve the version from the environment variable or use the default version
    let resolvedVersion = process.env.HERMES_VERSION ?? 'latest-v1';

    if (resolvedVersion === 'latest-v1') {
      // TODO: rename 'latest-v1' to 'latest' once V1 is the only Hermes on npm
      hermesLog('Using latest-v1 tarball');
      const hermesVersion = await getLatestHermesVersionFromNPM();
      resolvedVersion = hermesVersion;
    }

    resolvedVersion = validateHermesVersion(resolvedVersion);

    // Check if the Hermes artifacts are already downloaded
    if (
      checkExistingVersion(
        versionFilePath,
        resolvedVersion,
        buildType,
        artifactsPath,
      )
    ) {
      return artifactsPath;
    }

    const sourceType = await hermesSourceType(resolvedVersion, buildType);
    localPath = await resolveSourceFromSourceType(
      sourceType,
      resolvedVersion,
      buildType,
      artifactsPath,
    );
  } else {
    hermesLog('Using local tarball, skipping artifacts folder check');
    // Delete version.txt if it exists
    if (fs.existsSync(versionFilePath)) {
      fs.unlinkSync(versionFilePath);
    }
  }

  // Extract the tar.gz
  execFileSync('tar', ['-xzf', localPath, '-C', artifactsPath], {
    stdio: 'inherit',
  });

  // Delete the tarball after extraction
  if (!process.env.HERMES_ENGINE_TARBALL_PATH) {
    fs.unlinkSync(localPath);
  }

  return artifactsPath;
}

/** @type {() => Promise<string>} */
async function getLatestHermesVersionFromNPM() {
  // TODO: rename 'latest-v1' to 'latest' once V1 is the only Hermes on npm
  /** @type {Response} */
  const npmResponse = await fetch(
    'https://registry.npmjs.org/hermes-compiler/latest-v1',
    {signal: AbortSignal.timeout(60000)},
  );

  if (!npmResponse.ok) {
    throw new Error(
      `Couldn't get a response from NPM: ${npmResponse.status} ${npmResponse.statusText}`,
    );
  }

  const json = await npmResponse.json();
  const latestVersion = validateHermesVersion(json.version);
  hermesLog(`Using version ${latestVersion}`);
  return latestVersion;
}

/** @type {{
  readonly DOWNLOAD_PREBUILD_TARBALL: "download_prebuild_tarball",
  readonly LOCAL_PREBUILT_TARBALL: "local_prebuilt_tarball"
}} */
const HermesEngineSourceTypes = {
  LOCAL_PREBUILT_TARBALL: 'local_prebuilt_tarball',
  DOWNLOAD_PREBUILD_TARBALL: 'download_prebuild_tarball',
};

/**
 * Checks if the Hermes artifacts are already downloaded and up to date with the specified version.
 * Returns true if the artifacts are up to date, false otherwise.
 */
function checkExistingVersion(
  /** @type {string} */ versionFilePath,
  /** @type {string} */ version,
  /** @type {import('./types').BuildFlavor} */ buildType,
  /** @type {string} */ artifactsPath,
) {
  const resolvedVersion = `${version}-${buildType}`;
  const hermesXCFramework = path.join(
    artifactsPath,
    'destroot',
    'Library',
    'Frameworks',
    'universal',
    'hermesvm.xcframework',
  );

  if (fs.existsSync(versionFilePath) && fs.existsSync(hermesXCFramework)) {
    const versionFileContent = fs.readFileSync(versionFilePath, 'utf8');
    if (versionFileContent.trim() === resolvedVersion) {
      hermesLog(
        `Hermes artifacts already downloaded and up to date: ${artifactsPath}`,
      );
      return true;
    }
  }
  // If the version file does not exist or the version does not match, delete the artifacts folder
  fs.rmSync(artifactsPath, {recursive: true, force: true});
  hermesLog(
    `Hermes artifacts folder already exists, but version does not match. Deleting: ${artifactsPath}`,
  );
  // Lets create the version.txt file
  fs.mkdirSync(artifactsPath, {recursive: true});
  fs.writeFileSync(versionFilePath, resolvedVersion, 'utf8');
  hermesLog(
    `Hermes artifacts folder created: ${artifactsPath} with version: ${resolvedVersion}`,
  );
  return false;
}

/** @type {() => boolean} */
function hermesEngineTarballEnvvarDefined() {
  return !!process.env.HERMES_ENGINE_TARBALL_PATH;
}

/** @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<string | null | undefined>} */
async function findExistingTarballUrl(version, buildType) {
  if (!isMavenArtifactVersionPublished(version)) {
    return null;
  }

  const candidates = getTarballUrls(version, buildType);
  for (const url of candidates) {
    if (await hermesArtifactExists(url)) {
      return url;
    }
  }
  return null;
}

/** @type {(version: string, buildType: import('./types').BuildFlavor) => Array<string>} */
function getTarballUrls(version, buildType) {
  const namespace = 'com/facebook/hermes';
  return getMavenRepositoryUrls().map(
    mavenRepoUrl =>
      `${mavenRepoUrl}/${namespace}/hermes-ios/${version}/hermes-ios-${version}-hermes-ios-${buildType.toLowerCase()}.tar.gz`,
  );
}

/**
 * Checks if a Hermes artifact exists at the given URL using fetch instead of curl
 *
 * @type {(tarballUrl: string) => Promise<boolean>}
 */
async function hermesArtifactExists(tarballUrl) {
  const cached = artifactExistenceCache.get(tarballUrl);
  if (cached != null) {
    return cached;
  }

  try {
    /** @type {Response} */
    const response = await fetch(tarballUrl, {
      signal: AbortSignal.timeout(60000),
      method: 'HEAD',
    });

    const exists = response.status === 200;
    artifactExistenceCache.set(tarballUrl, exists);
    return exists;
  } catch (e) {
    artifactExistenceCache.set(tarballUrl, false);
    return false;
  }
}

/**
 * Determines the source type for Hermes based on availability
 *
 * @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<'local_prebuilt_tarball' | 'download_prebuild_tarball'>}
 */
async function hermesSourceType(version, buildType) {
  if (hermesEngineTarballEnvvarDefined()) {
    hermesLog('Using local prebuild tarball');
    return HermesEngineSourceTypes.LOCAL_PREBUILT_TARBALL;
  }

  if ((await findExistingTarballUrl(version, buildType)) != null) {
    hermesLog(`Using download prebuild ${buildType} tarball`);
    return HermesEngineSourceTypes.DOWNLOAD_PREBUILD_TARBALL;
  }

  hermesLog(
    `No prebuilt tarball found for version ${version}. Falling back to DOWNLOAD_PREBUILD_TARBALL, which may fail.`,
  );
  return HermesEngineSourceTypes.DOWNLOAD_PREBUILD_TARBALL;
}

/** @type {(sourceType: 'local_prebuilt_tarball' | 'download_prebuild_tarball', version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function resolveSourceFromSourceType(
  sourceType,
  version,
  buildType,
  artifactsPath,
) {
  switch (sourceType) {
    case HermesEngineSourceTypes.LOCAL_PREBUILT_TARBALL:
      return localPrebuiltTarball();
    case HermesEngineSourceTypes.DOWNLOAD_PREBUILD_TARBALL:
      return downloadPrebuildTarball(version, buildType, artifactsPath);
    default:
      abort(
        `[Hermes] Unsupported or invalid source type provided: ${sourceType}`,
      );
      return '';
  }
}

/** @type {() => string} */
function localPrebuiltTarball() {
  const tarballPath = process.env.HERMES_ENGINE_TARBALL_PATH;
  if (tarballPath && fs.existsSync(tarballPath)) {
    hermesLog(
      `Using pre-built binary from local path defined by HERMES_ENGINE_TARBALL_PATH envvar: ${tarballPath}`,
    );
    return tarballPath;
  }
  abort(
    `[Hermes] HERMES_ENGINE_TARBALL_PATH is set, but points to a non-existing file: "${tarballPath ?? 'unknown'}"\nIf you don't want to use tarball, run 'unset HERMES_ENGINE_TARBALL_PATH'`,
  );
  return '';
}

/** @type {(version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function downloadPrebuildTarball(version, buildType, artifactsPath) {
  return downloadStableHermes(version, buildType, artifactsPath);
}

/** @type {(version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function downloadStableHermes(version, buildType, artifactsPath) {
  const failures = [];
  for (const tarballUrl of getTarballUrls(version, buildType)) {
    try {
      return await downloadHermesTarball(
        tarballUrl,
        version,
        buildType,
        artifactsPath,
      );
    } catch (error) {
      failures.push(error.message);
      hermesLog(`Could not verify ${tarballUrl}; trying the next repository.`);
    }
  }
  abort(
    `No repository supplied a verified Hermes archive: ${failures.join('; ')}`,
  );
  return '';
}

/** @type {(tarballUrl: string) => Promise<Response>} */
async function fetchHermesTarball(tarballUrl) {
  const fetchArchive = () =>
    fetch(tarballUrl, {signal: AbortSignal.timeout(120000)});

  try {
    return await fetchArchive();
  } catch (error) {
    const cause = error instanceof TypeError ? error.cause : null;
    if (
      cause == null ||
      typeof cause !== 'object' ||
      !('code' in cause) ||
      (cause.code !== 'UND_ERR_CONNECT_TIMEOUT' &&
        cause.code !== 'EAI_AGAIN' &&
        cause.code !== 'ETIMEDOUT')
    ) {
      throw error;
    }

    hermesLog(
      `Hermes tarball connection failed (${cause.code}); retrying once.`,
      'warning',
    );
    await delay(1000);
    return fetchArchive();
  }
}

/**
 * Downloads a Hermes tarball using fetch instead of curl
 */
/** @type {(tarballUrl: string, version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function downloadHermesTarball(
  tarballUrl,
  version,
  buildType,
  artifactsPath,
) {
  const destPath = buildType
    ? `${artifactsPath}/hermes-ios-${version}-${buildType}.tar.gz`
    : `${artifactsPath}/hermes-ios-${version}.tar.gz`;

  if (!fs.existsSync(destPath)) {
    const tmpFile = `${artifactsPath}/hermes-ios.download`;
    try {
      fs.mkdirSync(artifactsPath, {recursive: true});
      if (!isMavenArtifactVersionPublished(version)) {
        throw new Error(
          `Maven artifacts are not published for the development version ${version}`,
        );
      }
      hermesLog(`Downloading Hermes tarball from ${tarballUrl}`);

      const response = await fetchHermesTarball(tarballUrl);

      if (!response.ok) {
        throw new Error(
          `Failed to download: ${response.status} ${response.statusText}`,
        );
      }

      // Use Node.js stream pipeline to safely pipe the response body to the file
      if (response.body) {
        const fileStream = fs.createWriteStream(tmpFile);
        await pipeline(response.body, fileStream);
      } else {
        // For older fetch implementations that don't support response.body as a stream
        const buffer = await response.arrayBuffer();

        fs.writeFileSync(tmpFile, Buffer.from(buffer));
      }

      // Verify Maven's SHA-256 sidecar before committing or extracting the archive.
      /** @type {Response} */
      const checksumResponse = await fetch(`${tarballUrl}.sha256`, {
        signal: AbortSignal.timeout(60000),
      });
      if (!checksumResponse.ok) {
        throw new Error(
          `Failed to download Hermes checksum: ${checksumResponse.status}`,
        );
      }
      const expectedChecksum = (await checksumResponse.text()).trim();
      if (!/^[a-fA-F0-9]{64}$/.test(expectedChecksum)) {
        throw new Error('Invalid Hermes SHA-256 checksum');
      }
      const hash = createHash('sha256');
      await pipeline(fs.createReadStream(tmpFile), hash);
      if (hash.digest('hex') !== expectedChecksum.toLowerCase()) {
        throw new Error('Hermes archive SHA-256 checksum mismatch');
      }

      // Move the temporary file to the destination path
      fs.renameSync(tmpFile, destPath);
    } catch (e) {
      // Clean up the temporary file if it exists
      if (fs.existsSync(tmpFile)) {
        fs.unlinkSync(tmpFile);
      }
      abort(
        `Failed to download Hermes tarball from ${tarballUrl}: ${e.message}`,
      );
    }
  }
  return destPath;
}

function abort(/** @type {string} */ message) {
  hermesLog(message, 'error');
  throw new Error(message);
}

module.exports = {
  prepareHermesArtifactsAsync,
};
