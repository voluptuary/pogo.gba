'use strict';
const { app, BrowserWindow, dialog, ipcMain, shell, webUtils } = require('electron');
const { spawn } = require('child_process');
const path = require('path');
const fs = require('fs');

const VIDEO_EXTS = ['.mp4', '.mkv', '.webm', '.avi', '.mov', '.qt', '.m4v', '.mpg', '.mpeg', '.mpe', '.mpv', '.m2v', '.m1v', '.mp2v', '.ts', '.mts', '.m2ts', '.vob', '.evo', '.wmv', '.asf', '.flv', '.f4v', '.3gp', '.3g2', '.ogv', '.ogm', '.divx', '.rm', '.rmvb', '.dv', '.amv', '.mxf'];
const SUB_EXTS = ['.ass', '.ssa', '.srt', '.vtt'];

function resourceDir() {
  return app.isPackaged ? process.resourcesPath : path.join(__dirname, 'resources');
}

function encoderPaths() {
  const base = resourceDir();
  return {
    python: path.join(base, 'python', 'python.exe'),
    script: path.join(base, 'encoder', 'agv_batch_encode.py'),
  };
}

let mainWindow = null;
let currentChild = null;
let cancelRequested = false;

function send(channel, payload) {
  if (mainWindow && !mainWindow.isDestroyed()) mainWindow.webContents.send(channel, payload);
}

function buildArgs(settings, videoPath, subPath) {
  const args = [];
  if (settings.fps && settings.fps !== 'original') args.push('--fps', String(settings.fps));
  if (settings.vertical) args.push('--vertical');
  if (settings.aspect) {
    const [ar, letterbox] = settings.aspect.split('|');
    if (ar) args.push('--ar', ar);
    if (letterbox === 'fit') args.push('--letterbox');
  }
  if (!settings.bitrateAuto && settings.kbps) args.push('--kbps', String(settings.kbps));
  if (settings.contrast) args.push('--contrast', String(settings.contrast));
  if (settings.saturation) args.push('--saturation', String(settings.saturation));
  if (settings.includeSubs) {
    if (subPath) args.push('--subs', subPath);
    if (settings.subTrack && settings.subTrack !== 'auto') args.push('--sub-lang', settings.subTrack);
    if (settings.subHeight) args.push('--sub-height', String(settings.subHeight));
    if (settings.subOutline) args.push('--sub-outline', String(settings.subOutline));
    if (!settings.plainWhite) args.push('--keep-sub-colors');
  } else {
    args.push('--no-subs');
  }
  if (settings.audioRate) args.push('--rate', String(settings.audioRate));
  if (settings.voice) args.push('--voice');
  if (settings.format === 'gba') args.push('--gba');
  else if (settings.format === 'both') args.push('--both');
  else args.push('--agv');
  if (settings.outDir) args.push('--out-dir', settings.outDir);
  if (settings.overwrite) args.push('--overwrite');
  args.push(videoPath);
  return args;
}

function runEncoder(settings, queue) {
  return new Promise((resolve) => {
    const { python, script } = encoderPaths();
    let index = 0;
    cancelRequested = false;

    const next = () => {
      if (cancelRequested || index >= queue.length) {
        resolve({ cancelled: cancelRequested });
        return;
      }
      const item = queue[index++];
      send('file-status', { path: item.video, status: 'encoding' });
      const args = buildArgs(settings, item.video, item.sub || null);
      send('log', `$ python agv_batch_encode.py ${args.join(' ')}\n`);
      const childEnv = {
        PATH: process.env.PATH || '',
        TEMP: process.env.TEMP || '',
        TMP: process.env.TMP || '',
        SYSTEMROOT: process.env.SYSTEMROOT || 'C:\\Windows',
        PYTHONIOENCODING: 'utf-8',
      };
      const child = spawn(python, [script, ...args], { env: childEnv, windowsHide: true });
      currentChild = child;
      let tail = '';
      const onData = (buf) => {
        tail += buf.toString('utf8');
        let nl;
        while ((nl = tail.indexOf('\n')) >= 0) {
          send('log', tail.slice(0, nl + 1).replace(/\r$/, '') + '\n');
          tail = tail.slice(nl + 1);
        }
        // Progress lines may use \r without \n: surface the tail live.
        if (tail.includes('\r')) {
          const parts = tail.split('\r');
          send('log', parts[parts.length - 1]);
          tail = parts[parts.length - 1];
        }
      };
      child.stdout.on('data', onData);
      child.stderr.on('data', onData);
      child.on('error', (err) => {
        send('log', `ERROR: failed to start encoder: ${err.message}\n`);
        send('file-status', { path: item.video, status: 'error' });
        currentChild = null;
        next();
      });
      child.on('close', (code) => {
        if (tail) send('log', tail + '\n');
        currentChild = null;
        if (cancelRequested) {
          send('file-status', { path: item.video, status: 'cancelled' });
          resolve({ cancelled: true });
          return;
        }
        send('file-status', { path: item.video, status: code === 0 ? 'done' : 'error' });
        next();
      });
    };
    next();
  });
}

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1020,
    height: 820,
    minWidth: 760,
    minHeight: 600,
    title: 'AGV Encoder — EZ-FLASH SD Video Studio (offline)',
    backgroundColor: '#161618',
    autoHideMenuBar: true,
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
    },
  });
  mainWindow.loadFile(path.join(__dirname, 'renderer', 'index.html'));
}

app.whenReady().then(() => {
  createWindow();
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (currentChild) currentChild.kill();
  if (process.platform !== 'darwin') app.quit();
});

ipcMain.handle('pick-files', async () => {
  const res = await dialog.showOpenDialog(mainWindow, {
    title: 'Select videos (and optional subtitle files)',
    properties: ['openFile', 'multiSelections'],
    filters: [
      { name: 'Video + subtitles', extensions: [...VIDEO_EXTS.map((e) => e.slice(1)), ...SUB_EXTS.map((e) => e.slice(1))] },
      { name: 'All files', extensions: ['*'] },
    ],
  });
  return res.canceled ? [] : res.filePaths;
});

ipcMain.handle('pick-folder', async () => {
  const res = await dialog.showOpenDialog(mainWindow, {
    title: 'Select output folder',
    properties: ['openDirectory', 'createDirectory'],
  });
  return res.canceled ? null : res.filePaths[0];
});

ipcMain.handle('path-for-file', (_event, file) => {
  try { return webUtils.getPathForFile(file) || ''; } catch { return ''; }
});

ipcMain.handle('encode', async (_event, payload) => {
  const settings = payload.settings || {};
  const queue = payload.queue || [];
  if (!fs.existsSync(encoderPaths().python) || !fs.existsSync(encoderPaths().script)) {
    send('log', `ERROR: bundled encoder resources not found (python=${encoderPaths().python}, script=${encoderPaths().script})\n`);
    return { cancelled: false, error: 'missing-resources' };
  }
  return runEncoder(settings, queue);
});

ipcMain.on('cancel-encode', () => {
  cancelRequested = true;
  if (currentChild) {
    if (process.platform === 'win32') {
      spawn('taskkill', ['/pid', String(currentChild.pid), '/T', '/F'], { windowsHide: true });
    } else {
      currentChild.kill();
    }
  }
});

ipcMain.handle('open-folder', async (_event, folder) => {
  if (folder) await shell.openPath(folder);
  return true;
});
