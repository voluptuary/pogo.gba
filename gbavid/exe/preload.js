'use strict';
const { contextBridge, ipcRenderer, webUtils } = require('electron');

contextBridge.exposeInMainWorld('api', {
  pickFiles: () => ipcRenderer.invoke('pick-files'),
  pickFolder: () => ipcRenderer.invoke('pick-folder'),
  encode: (payload) => ipcRenderer.invoke('encode', payload),
  cancelEncode: () => ipcRenderer.send('cancel-encode'),
  openFolder: (folder) => ipcRenderer.invoke('open-folder', folder),
  pathForFile: (file) => {
    try { return webUtils.getPathForFile(file) || ''; } catch { return ''; }
  },
  onLog: (cb) => ipcRenderer.on('log', (_e, line) => cb(line)),
  onFileStatus: (cb) => ipcRenderer.on('file-status', (_e, s) => cb(s)),
});
