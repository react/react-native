/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict-local
 * @format
 */

/** @type {<T extends import('metro/private/Assets').AssetData>(asset: T) => {...T, fantomFiles: Array<string>, ...}} */
module.exports = function assetPlugin(asset) {
  return {...asset, fantomFiles: asset.files};
};
