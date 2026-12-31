/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {configureAppMenu} from './AppMenu.js';
import SettingsStore from './SettingsStore.js';

const path = require('node:path');
const util = require('node:util');

// $FlowFixMe[unclear-type] We have no Flow types for the Electron API.
const {BrowserWindow, app, shell, ipcMain} = require('electron') as any;

const appSettings = new SettingsStore();
const windowMetadata = new WeakMap<
  typeof BrowserWindow,
  Readonly<{
    windowKey: string,
  }>,
>();

const POWERSHELL_EXPANSION_CHARS = /[$`"]/;
const FORBIDDEN_KEYS = new Set(['__proto__', 'constructor', 'prototype']);

function isSafeHttpUrl(rawUrl: string): boolean {
  let parsed: URL;
  try {
    parsed = new URL(rawUrl);
  } catch {
    return false;
  }
  return (
    (parsed.protocol === 'http:' || parsed.protocol === 'https:') &&
    !POWERSHELL_EXPANSION_CHARS.test(rawUrl)
  );
}

function isSafeWindowKey(windowKey: string): boolean {
  return windowKey.length > 0 && !FORBIDDEN_KEYS.has(windowKey);
}

function handleLaunchArgs(argv: string[]) {
  const {
    values: {frontendUrl, windowKey},
  } = util.parseArgs({
    options: {
      frontendUrl: {
        type: 'string',
      },
      windowKey: {
        type: 'string',
      },
      // Consumed by Chromium at startup (exposes the Chrome DevTools Protocol
      // for automation); accepted here so that strict parsing doesn't reject it.
      'remote-debugging-port': {
        type: 'string',
      },
    },
    args: argv,
  });

  if (typeof frontendUrl !== 'string' || !isSafeHttpUrl(frontendUrl)) {
    console.error('Refusing to load invalid or unsupported frontendUrl');
    return;
  }
  if (typeof windowKey !== 'string' || !isSafeWindowKey(windowKey)) {
    console.error('Refusing to launch with invalid windowKey');
    return;
  }
  const allowedOrigin = new URL(frontendUrl).origin;

  // Find an existing window for this app and launch configuration.
  let frontendWindow = BrowserWindow.getAllWindows().find(window => {
    const metadata = windowMetadata.get(window);
    if (!metadata) {
      return false;
    }
    return metadata.windowKey === windowKey;
  });

  if (frontendWindow) {
    // If the window is already visible, flash it.
    if (frontendWindow.isVisible()) {
      frontendWindow.flashFrame(true);
      setTimeout(() => {
        frontendWindow.flashFrame(false);
      }, 1000);
    }
  } else {
    frontendWindow = new BrowserWindow({
      ...(getSavedWindowPosition(windowKey) ?? {
        width: 1200,
        height: 600,
      }),
      minWidth: 400,
      minHeight: 300,
      webPreferences: {
        partition: 'persist:react-native-devtools',
        preload: require.resolve('./preload.js'),
        contextIsolation: true,
        nodeIntegration: false,
        sandbox: true,
        webSecurity: true,
        webviewTag: false,
        allowRunningInsecureContent: false,
      },
      // Icon for Linux
      icon: path.join(__dirname, 'resources', 'icon.png'),
      // Enable tabs for this window (macOS 10.12+)
      tabbingIdentifier: 'main',
    });
    // Auto-hide the Windows/Linux menu bar
    frontendWindow.setMenuBarVisibility(false);
    // Observe and update saved window position
    setupWindowResizeListeners(frontendWindow, windowKey);
  }

  // Open links in the default browser instead of in new Electron windows.
  frontendWindow.webContents.setWindowOpenHandler(({url}) => {
    if (isSafeHttpUrl(url)) {
      shell.openExternal(url);
    }
    return {action: 'deny'};
  });

  // Restrict in-window navigation to the frontend's own origin.
  frontendWindow.webContents.on('will-navigate', (event, navigationUrl) => {
    try {
      if (new URL(navigationUrl).origin !== allowedOrigin) {
        event.preventDefault();
        if (isSafeHttpUrl(navigationUrl)) {
          shell.openExternal(navigationUrl);
        }
      }
    } catch {
      event.preventDefault();
    }
  });

  // TODO: If the window contains a live, working frontend instance with a valid connection to the backend,
  // we should avoid this reload and instead send the frontend a message to handle the launch arguments
  // dynamically (e.g. update the launch ID for telemetry purposes, handle deeplinking to a specific CDT panel, etc).
  frontendWindow.loadURL(frontendUrl);

  windowMetadata.set(frontendWindow, {
    windowKey,
  });

  if (process.platform === 'darwin') {
    app.focus({
      steal: true,
    });
  }
  frontendWindow.focus();
}

function getSavedWindowPosition(
  windowKey: string,
): ?{width: number, height: number, x?: number, y?: number} {
  if (!isSafeWindowKey(windowKey)) {
    return null;
  }
  const windowArrangements = appSettings.get('windowArrangements', {});
  return Object.hasOwn(windowArrangements, windowKey)
    ? windowArrangements[windowKey]
    : null;
}

function saveWindowPosition(
  windowKey: string,
  position: {x: number, y: number, width: number, height: number},
) {
  if (!isSafeWindowKey(windowKey)) {
    return;
  }
  const windowArrangements = Object.assign(
    Object.create(null),
    appSettings.get('windowArrangements', {}),
  );
  windowArrangements[windowKey] = position;
  appSettings.set('windowArrangements', windowArrangements);
}

function setupWindowResizeListeners(
  browserWindow: typeof BrowserWindow,
  windowKey: string,
) {
  const savePosition = () => {
    if (!browserWindow.isDestroyed()) {
      const [x, y] = browserWindow.getPosition();
      const [width, height] = browserWindow.getSize();
      saveWindowPosition(windowKey, {x, y, width, height});
    }
  };
  browserWindow.on('moved', savePosition);
  browserWindow.on('resized', savePosition);
  browserWindow.on('closed', savePosition);
}

app.whenReady().then(() => {
  handleLaunchArgs(process.argv.slice(app.isPackaged ? 1 : 2));
  configureAppMenu();

  app.on(
    'second-instance',
    (event, electronArgv, workingDirectory, additionalData) => {
      if (additionalData != null && Array.isArray(additionalData.argv)) {
        handleLaunchArgs(additionalData.argv);
      }
    },
  );
});

app.on('window-all-closed', function () {
  app.quit();
});

ipcMain.on('bringToFront', (event, title) => {
  const webContents = event.sender;
  const win = BrowserWindow.fromWebContents(webContents);
  if (win) {
    win.focus();
  }
  if (process.platform === 'darwin') {
    app.focus({
      steal: true,
    });
  }
});
