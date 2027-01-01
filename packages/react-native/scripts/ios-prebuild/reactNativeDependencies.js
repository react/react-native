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

const {
  computeNightlyTarballURL,
  createLogger,
  getMavenRepositoryUrls,
  isMavenArtifactVersionPublished,
} = require('./utils');
const {execSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const stream = require('node:stream');
const {promisify} = require('node:util');

const pipeline = promisify(stream.pipeline);

const dependencyLog = createLogger('ReactNativeDependencies');
/** @type {Map<string, boolean>} */
const artifactExistenceCache = new Map();

/**
 * Downloads ReactNativeDependencies artifacts from the specified version and build type. If you want to specify a specific
 * version of ReactNativeDependencies, use the RN_DEP_VERSION environment variable. The path to the artifacts will be inside
 * the packages/react-native/third-party folder.
 *
 * @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<string>}
 */
async function prepareReactNativeDependenciesArtifactsAsync(
  version,
  buildType,
) {
  dependencyLog(`Preparing ReactNativeDependencies...`);

  // Create artifacts folder
  /** @type {string} */
  const artifactsPath = path.resolve(process.cwd(), 'third-party');

  // Ensure that the artifacts folder exists
  fs.mkdirSync(artifactsPath, {recursive: true});

  // Path for keeping track of the current version in the artifacts folder
  const versionFilePath = path.join(artifactsPath, 'version.txt');

  // Resolve the version from the environment variable or use the default version
  let resolvedVersion = process.env.RN_DEP_VERSION ?? version;

  if (resolvedVersion === 'nightly') {
    dependencyLog('Using latest nightly tarball');
    const rnVersion = await getNightlyVersionFromNPM();
    resolvedVersion = rnVersion;
  }

  // Check if the ReactNativeDependencies artifacts are already downloaded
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

  const sourceType = await reactNativeDependenciesSourceType(
    resolvedVersion,
    buildType,
  );
  const localPath = await resolveSourceFromSourceType(
    sourceType,
    resolvedVersion,
    buildType,
    artifactsPath,
  );

  // Extract the tar.gz
  const tmpPath = '/tmp/react-native-dependencies';
  fs.mkdirSync(tmpPath, {recursive: true});
  execSync(`tar -xzf "${localPath}" -C "${tmpPath}"`, {
    stdio: 'inherit',
  });

  const xcframeworkSource = path.join(
    tmpPath,
    'packages',
    'react-native',
    'third-party',
    'ReactNativeDependencies.xcframework',
  );
  // Copy the extracted files to the artifacts folder
  execSync(`cp -R "${xcframeworkSource}" "${artifactsPath}"`, {
    stdio: 'inherit',
  });

  // The headers-only ReactNativeDependenciesHeaders.xcframework sidecar ships
  // alongside the binary in the same tarball — it is what serves the deps
  // namespaces to SwiftPM (the binary is framework-type; its root Headers/ is
  // invisible to binaryTargets). Absent only in pre-sidecar tarballs (pinned
  // RN_DEP_VERSION): CocoaPods still works (the pod flattens the binary's
  // root Headers/), SwiftPM consumers regain it via ensureHeadersLayout.
  //
  // Slice coverage: this tarball sidecar carries ALL slices the deps prebuild
  // produced. The ensureHeadersLayout fallback (headers-compose.js) rebuilds it
  // from DEFAULT_STUB_SLICES (ios + ios-simulator only) — sufficient for a
  // SwiftPM iOS build, which is the only supported SPM target today. The two
  // paths therefore agree on the iOS slices; the fallback simply omits the
  // extra slices (catalyst/tvos/...) that no SPM consumer needs yet. Headers
  // are slice-uniform, so a consumer never sees divergent content per slice.
  const headersSidecarSource = path.join(
    path.dirname(xcframeworkSource),
    'ReactNativeDependenciesHeaders.xcframework',
  );
  if (fs.existsSync(headersSidecarSource)) {
    execSync(`cp -R "${headersSidecarSource}" "${artifactsPath}"`, {
      stdio: 'inherit',
    });
  } else {
    dependencyLog(
      'ReactNativeDependenciesHeaders.xcframework not present in the tarball ' +
        '(pre-sidecar artifact) — continuing with the binary xcframework only.',
      'warning',
    );
  }

  // Delete the tarball after extraction
  if (!process.env.HERMES_ENGINE_TARBALL_PATH) {
    fs.unlinkSync(localPath);
  }

  return artifactsPath;
}

/** @type {() => Promise<string>} */
async function getNightlyVersionFromNPM() {
  /** @type {Response} */
  const npmResponse = await fetch(
    'https://registry.npmjs.org/react-native/nightly',
  );

  if (!npmResponse.ok) {
    throw new Error(
      `Couldn't get an answer from NPM: ${npmResponse.status} ${npmResponse.statusText}`,
    );
  }

  const json = await npmResponse.json();
  const latestNightly = json.version;
  dependencyLog(`Using version ${latestNightly}`);
  return latestNightly;
}

/** @type {{
  readonly DOWNLOAD_PREBUILD_TARBALL: "download_prebuild_tarball",
  readonly DOWNLOAD_PREBUILT_NIGHTLY_TARBALL: "download_prebuilt_nightly_tarball"
}} */
const ReactNativeDependenciesEngineSourceTypes = {
  DOWNLOAD_PREBUILD_TARBALL: 'download_prebuild_tarball',
  DOWNLOAD_PREBUILT_NIGHTLY_TARBALL: 'download_prebuilt_nightly_tarball',
};

/**
 * Checks if the ReactNativeDependencies artifacts are already downloaded and up to date with the specified version.
 * Returns true if the artifacts are up to date, false otherwise.
 */
function checkExistingVersion(
  /** @type {string} */ versionFilePath,
  /** @type {string} */ version,
  /** @type {import('./types').BuildFlavor} */ buildType,
  /** @type {string} */ artifactsPath,
) {
  const resolvedVersion = `${version}-${buildType}`;
  const rndepXCFramework = path.join(
    artifactsPath,
    'ReactNativeDependencies.xcframework',
  );

  if (fs.existsSync(rndepXCFramework)) {
    if (fs.existsSync(versionFilePath)) {
      const versionFileContent = fs.readFileSync(versionFilePath, 'utf8');
      dependencyLog(`Version found on disk: ${versionFileContent}`);
      if (versionFileContent.trim() === resolvedVersion) {
        dependencyLog(
          `ReactNativeDependencies artifacts already downloaded and up to date: ${artifactsPath}`,
        );
        return true;
      }
    } else {
      dependencyLog(
        `React Native Dependencies found on disk at: ${artifactsPath}.\nNo version file has been found. We are going to use it anyway, but there might be some unexpected behaviors.`,
      );
      // Honor the message above: an artifact without a version marker is a
      // locally-staged one (e.g. a freshly composed deps build). Use it as-is.
      // NOTE: this returns BEFORE the version.txt write below, so a
      // locally-staged artifact never gains a marker — every later run re-hits
      // this branch. That is intentional (don't clobber a hand-staged build),
      // but downstream code must not assume version.txt exists here.
      return true;
    }
  } else {
    dependencyLog('React Native Dependencies not found on disk');
  }

  // If the version file does not exist or the version does not match, delete the artifacts folder
  fs.rmSync(artifactsPath, {recursive: true, force: true});

  // Lets create the version.txt file
  fs.mkdirSync(artifactsPath, {recursive: true});
  fs.writeFileSync(versionFilePath, resolvedVersion, 'utf8');
  dependencyLog(
    `ReactNativeDependencies artifacts folder created: ${artifactsPath} with version: ${resolvedVersion}`,
  );
  return false;
}

/** @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<string>} */
async function getTarballUrl(version, buildType) {
  const existingUrl = await findExistingTarballUrl(version, buildType);
  if (existingUrl != null) {
    return existingUrl;
  }

  return getTarballUrls(version, buildType)[0];
}

/** @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<string | null | undefined>} */
async function findExistingTarballUrl(version, buildType) {
  if (!isMavenArtifactVersionPublished(version)) {
    return null;
  }

  const candidates = getTarballUrls(version, buildType);
  for (const url of candidates) {
    if (await reactNativeDependenciesArtifactExists(url)) {
      return url;
    }
  }
  return null;
}

/** @type {(version: string, buildType: import('./types').BuildFlavor) => Array<string>} */
function getTarballUrls(version, buildType) {
  const namespace = 'com/facebook/react';
  return getMavenRepositoryUrls().map(
    mavenRepoUrl =>
      `${mavenRepoUrl}/${namespace}/react-native-artifacts/${version}/react-native-artifacts-${version}-reactnative-dependencies-${buildType.toLowerCase()}.tar.gz`,
  );
}

/** @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<string>} */
async function getNightlyTarballUrl(version, buildType) {
  const coordinate = 'react-native-artifacts';
  const artifactName = `reactnative-dependencies-${buildType.toLowerCase()}.tar.gz`;

  return await computeNightlyTarballURL(
    version,
    buildType,
    'react',
    coordinate,
    artifactName,
  );
}

/**
 * Checks if a ReactNativeDependencies artifact exists at the given URL using fetch instead of curl
 *
 * @type {(tarballUrl: string) => Promise<boolean>}
 */
async function reactNativeDependenciesArtifactExists(tarballUrl) {
  const cached = artifactExistenceCache.get(tarballUrl);
  if (cached != null) {
    return cached;
  }

  try {
    /** @type {Response} */
    const response = await fetch(tarballUrl, {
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
 * Determines the source type for ReactNativeDependencies based on availability
 *
 * @type {(version: string, buildType: import('./types').BuildFlavor) => Promise<'download_prebuild_tarball' | 'download_prebuilt_nightly_tarball'>}
 */
async function reactNativeDependenciesSourceType(version, buildType) {
  if ((await findExistingTarballUrl(version, buildType)) != null) {
    dependencyLog(`Using download prebuild ${buildType} tarball`);
    return ReactNativeDependenciesEngineSourceTypes.DOWNLOAD_PREBUILD_TARBALL;
  }

  // For nightly tarball, we need to resolve redirects first
  const nightlyUrl = await getNightlyTarballUrl(version, buildType);
  if (await reactNativeDependenciesArtifactExists(nightlyUrl)) {
    dependencyLog('Using download prebuild nightly tarball');
    return ReactNativeDependenciesEngineSourceTypes.DOWNLOAD_PREBUILT_NIGHTLY_TARBALL;
  }

  dependencyLog(
    'Using download prebuild nightly tarball - this is a fallback and might not work.',
  );
  return ReactNativeDependenciesEngineSourceTypes.DOWNLOAD_PREBUILT_NIGHTLY_TARBALL;
}

/** @type {(sourceType: 'download_prebuild_tarball' | 'download_prebuilt_nightly_tarball', version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function resolveSourceFromSourceType(
  sourceType,
  version,
  buildType,
  artifactsPath,
) {
  switch (sourceType) {
    case ReactNativeDependenciesEngineSourceTypes.DOWNLOAD_PREBUILD_TARBALL:
      return downloadPrebuildTarball(version, buildType, artifactsPath);
    case ReactNativeDependenciesEngineSourceTypes.DOWNLOAD_PREBUILT_NIGHTLY_TARBALL:
      return downloadPrebuiltNightlyTarball(version, buildType, artifactsPath);
    default:
      abort(
        `[ReactNativeDependencies] Unsupported or invalid source type provided: ${sourceType}`,
      );
      return '';
  }
}

/** @type {(version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function downloadPrebuildTarball(version, buildType, artifactsPath) {
  const url = await getTarballUrl(version, buildType);
  dependencyLog(`Using release tarball from URL: ${url}`);
  return downloadStableReactNativeDependencies(
    version,
    buildType,
    artifactsPath,
  );
}

/** @type {(version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function downloadPrebuiltNightlyTarball(
  version,
  buildType,
  artifactsPath,
) {
  const url = await getNightlyTarballUrl(version, buildType);
  dependencyLog(`Using nightly tarball from URL: ${url}`);
  return downloadReactNativeDependenciesTarball(
    url,
    version,
    buildType,
    artifactsPath,
  );
}

/** @type {(version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>} */
async function downloadStableReactNativeDependencies(
  version,
  buildType,
  artifactsPath,
) {
  const tarballUrl = await getTarballUrl(version, buildType);
  return downloadReactNativeDependenciesTarball(
    tarballUrl,
    version,
    buildType,
    artifactsPath,
  );
}

/**
 * Downloads a ReactNativeDependencies tarball using fetch instead of curl
 *
 * @type {(tarballUrl: string, version: string, buildType: import('./types').BuildFlavor, artifactsPath: string) => Promise<string>}
 */
async function downloadReactNativeDependenciesTarball(
  tarballUrl,
  version,
  buildType,
  artifactsPath,
) {
  const destPath = buildType
    ? `${artifactsPath}/reactnative-dependencies-${version}-${buildType}.tar.gz`
    : `${artifactsPath}/reactnative-dependencies-${version}.tar.gz`;

  if (!fs.existsSync(destPath)) {
    const tmpFile = `${artifactsPath}/reactnative-dependencies.download`;
    try {
      fs.mkdirSync(artifactsPath, {recursive: true});
      if (!isMavenArtifactVersionPublished(version)) {
        throw new Error(
          `Maven artifacts are not published for the development version ${version}`,
        );
      }
      dependencyLog(
        `Downloading ReactNativeDependencies tarball from ${tarballUrl}`,
      );

      /** @type {Response} */
      const response = await fetch(tarballUrl);

      if (!response.ok) {
        throw new Error(
          `Failed to download: ${response.status} ${response.statusText}`,
        );
      }

      // Create a write stream to the temporary file
      const fileStream = fs.createWriteStream(tmpFile);

      // Use Node.js stream pipeline to safely pipe the response body to the file
      if (response.body) {
        await pipeline(response.body, fileStream);
      } else {
        // For older fetch implementations that don't support response.body as a stream
        const buffer = await response.arrayBuffer();

        fs.writeFileSync(tmpFile, Buffer.from(buffer));
      }

      // Move the temporary file to the destination path
      fs.renameSync(tmpFile, destPath);
    } catch (e) {
      // Clean up the temporary file if it exists
      if (fs.existsSync(tmpFile)) {
        fs.unlinkSync(tmpFile);
      }
      abort(
        `Failed to download ReactNativeDependencies tarball from ${tarballUrl}: ${e.message}`,
      );
    }
  }
  return destPath;
}

function abort(/** @type {string} */ message) {
  dependencyLog(message, 'error');
  throw new Error(message);
}

module.exports = {
  prepareReactNativeDependenciesArtifactsAsync,
};
