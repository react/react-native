/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {retry} = require('../retry');
const {spawnSync} = require('node:child_process');

jest.mock('node:child_process', () => ({spawnSync: jest.fn()}));

describe('network command retries', () => {
  beforeEach(() => {
    spawnSync.mockReset();
    jest.spyOn(console, 'warn').mockImplementation(() => {});
  });

  afterEach(() => jest.restoreAllMocks());

  it('cleans up a failed operation before starting the next attempt', async () => {
    const cleanup = jest.fn();
    spawnSync
      .mockImplementationOnce(() => ({status: 1}))
      .mockImplementationOnce(() => {
        expect(cleanup).toHaveBeenCalledTimes(1);
        return {status: 0};
      });
    expect(
      await retry('git', {}, 3, 0, ['clone', 'url', 'directory'], cleanup),
    ).toBe(true);
    expect(spawnSync).toHaveBeenCalledTimes(2);
  });

  it('stops after exhausting the attempts and cleans up only between them', async () => {
    const cleanup = jest.fn();
    spawnSync.mockReturnValue({status: 1});
    expect(await retry('git', {}, 3, 0, ['clone'], cleanup)).toBe(false);
    expect(spawnSync).toHaveBeenCalledTimes(3);
    expect(cleanup).toHaveBeenCalledTimes(2);
  });

  it('does not retry or clean up a successful operation', async () => {
    const cleanup = jest.fn();
    spawnSync.mockReturnValue({status: 0});
    expect(await retry('git', {}, 3, 0, ['clone'], cleanup)).toBe(true);
    expect(spawnSync).toHaveBeenCalledTimes(1);
    expect(cleanup).not.toHaveBeenCalled();
  });

  it('preserves callers that do not provide a cleanup callback', async () => {
    spawnSync.mockReturnValueOnce({status: 1}).mockReturnValueOnce({status: 0});
    expect(await retry('npm', {}, 3, 0, ['install'])).toBe(true);
    expect(spawnSync).toHaveBeenCalledTimes(2);
  });
});
