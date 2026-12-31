/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {DebuggerShellPreparationResult} from '../types/DevToolLauncher';

const {
  unstable_prepareDebuggerShell,
  unstable_spawnDebuggerShellWithArgs,
} = require('@react-native/debugger-shell');
const open = require('open');

const {apps, openApp} = open;

const POWERSHELL_EXPANSION_CHARS = /[$`"]/;

function assertSafeLaunchUrl(url: string): string {
  let parsed: URL;
  try {
    parsed = new URL(url);
  } catch {
    throw new Error(`Invalid URL: ${url}`);
  }
  if (parsed.protocol !== 'http:' && parsed.protocol !== 'https:') {
    throw new Error(`Unsupported URL protocol: ${parsed.protocol}`);
  }
  if (POWERSHELL_EXPANSION_CHARS.test(url)) {
    throw new Error('URL contains disallowed shell metacharacters');
  }
  return parsed.href;
}

/**
 * Default `DevToolLauncher` implementation which handles opening apps on the
 * local machine.
 */
const DefaultToolLauncher = {
  launchDebuggerAppWindow: async (
    url: string,
    options?: Readonly<{
      allowInTests?: boolean,
    }>,
  ): Promise<void> => {
    if (process.env.NODE_ENV === 'test' && options?.allowInTests !== true) {
      assertMockedInTests();
    }

    const safeUrl = assertSafeLaunchUrl(url);

    // NOTE: Since 0.88 this is a simplified approach, since app launching is
    // now handled by `launchDebuggerShell`. Frameworks may still override
    // `DevToolLauncher` with an improved fallback stack.
    try {
      const subprocess = await openApp(apps.chrome, {
        arguments: [`--app=${safeUrl}`],
        newInstance: true,
      });
      await new Promise<void>((resolve, reject) => {
        subprocess.once('error', reject);
        subprocess.once('exit', code => {
          code === 0
            ? resolve()
            : reject(new Error(`openApp exited with code ${code}`));
        });
      });
    } catch (e: unknown) {
      // Fall back to default browser - the frontend will warn if the browser
      // is not supported.
      await open(safeUrl);
    }
  },

  async launchDebuggerShell(url: string, windowKey: string): Promise<void> {
    if (process.env.NODE_ENV === 'test') {
      assertMockedInTests();
    }

    return await unstable_spawnDebuggerShellWithArgs([
      '--frontendUrl=' + url,
      '--windowKey=' + windowKey,
    ]);
  },

  async prepareDebuggerShell(
    prebuiltBinaryPath?: ?string,
  ): Promise<DebuggerShellPreparationResult> {
    if (process.env.NODE_ENV === 'test') {
      assertMockedInTests();
    }

    return await unstable_prepareDebuggerShell();
  },
};

function assertMockedInTests(): void {
  if (process.env.NODE_ENV === 'test') {
    throw new Error(
      'DefaultToolLauncher must be mocked or overridden in tests. ' +
        "Add jest.mock('../utils/DefaultAppLauncher') to test setup.",
    );
  }
}

export default DefaultToolLauncher;
