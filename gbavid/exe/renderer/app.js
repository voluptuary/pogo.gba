'use strict';

const VIDEO_EXTS = new Set(['.mp4', '.mkv', '.webm', '.avi', '.mov', '.qt', '.m4v', '.mpg', '.mpeg', '.mpe', '.mpv', '.m2v', '.m1v', '.mp2v', '.ts', '.mts', '.m2ts', '.vob', '.evo', '.wmv', '.asf', '.flv', '.f4v', '.3gp', '.3g2', '.ogv', '.ogm', '.divx', '.rm', '.rmvb', '.dv', '.amv', '.mxf']);
const SUB_EXTS = new Set(['.ass', '.ssa', '.srt', '.vtt']);

const $ = (id) => document.getElementById(id);
const queueEl = $('queueList');
const queueEmptyEl = $('queueEmpty');
const queueTitleEl = $('queueTitle');
const logEl = $('log');
const encodeBtn = $('encodeBtn');
const cancelBtn = $('cancelBtn');
const statusLine = $('statusLine');
const outDirLabel = $('outDirLabel');
const openFolderBtn = $('openFolderBtn');

let queue = []; // {video, sub, status}
let encoding = false;
let outDir = null;

function extOf(p) {
  const m = p.toLowerCase().match(/\.[^.\\/:]+$/);
  return m ? m[0] : '';
}
function baseOf(p) {
  return p.replace(/\\/g, '/').split('/').pop();
}
function stemOf(p) {
  return baseOf(p).replace(/\.[^.]*$/, '').toLowerCase();
}
function dirOf(p) {
  const i = Math.max(p.lastIndexOf('/'), p.lastIndexOf('\\'));
  return i > 0 ? p.slice(0, i) : '.';
}
function fmtSize(p) {
  return new Promise((resolve) => {
    if (!window.api || !window.api.fileSize) { resolve(''); return; }
    window.api.fileSize(p).then(resolve).catch(() => resolve(''));
  });
}

function log(line) {
  logEl.textContent += line;
  logEl.scrollTop = logEl.scrollHeight;
}

function renderQueue() {
  queueEl.innerHTML = '';
  queueTitleEl.textContent = `📚 Queue (${queue.length} video${queue.length === 1 ? '' : 's'})`;
  queueEmptyEl.style.display = queue.length ? 'none' : 'block';
  for (const item of queue) {
    const row = document.createElement('div');
    row.className = 'queue-item';
    const name = document.createElement('span');
    name.className = 'name';
    name.textContent = baseOf(item.video);
    name.title = item.video;
    row.appendChild(name);
    if (item.sub) {
      const s = document.createElement('span');
      s.className = 'sub';
      s.textContent = '+ ' + baseOf(item.sub);
      s.title = item.sub;
      row.appendChild(s);
    }
    const badge = document.createElement('span');
    badge.className = 'badge ' + item.status;
    badge.textContent = item.status === 'queued' ? 'queued' :
      item.status === 'encoding' ? 'encoding…' :
      item.status === 'done' ? 'done ✓' :
      item.status === 'cancelled' ? 'cancelled' : 'failed';
    row.appendChild(badge);
    if (!encoding) {
      const rm = document.createElement('button');
      rm.type = 'button';
      rm.className = 'rm';
      rm.textContent = '✕';
      rm.title = 'Remove from queue';
      rm.onclick = () => {
        queue = queue.filter((q) => q !== item);
        renderQueue();
        updateControls();
      };
      row.appendChild(rm);
    }
    queueEl.appendChild(row);
  }
}

function updateControls() {
  encodeBtn.disabled = encoding || queue.length === 0;
  cancelBtn.style.display = encoding ? '' : 'none';
  outDirLabel.textContent = outDir || '(same folder as each video)';
  openFolderBtn.disabled = !outDir;
}

function pairSubtitles(paths) {
  const subsByStem = new Map();
  const videos = [];
  for (const p of paths) {
    const ext = extOf(p);
    if (SUB_EXTS.has(ext)) subsByStem.set(stemOf(p), p);
    else if (VIDEO_EXTS.has(ext)) videos.push(p);
  }
  const added = [];
  for (const v of videos) {
    const existing = queue.find((q) => q.video === v);
    if (existing) continue;
    const sub = subsByStem.get(stemOf(v)) || null;
    const item = { video: v, sub, status: 'queued' };
    queue.push(item);
    added.push(item);
  }
  return added;
}

async function addPaths(paths) {
  const added = pairSubtitles(paths);
  if (!added.length) {
    if (paths.length) log('No new videos added (unsupported type or already queued).\n');
    return;
  }
  renderQueue();
  updateControls();
  for (const item of added) {
    const size = await fmtSizeLocal(item.video);
    if (size) log(`Queued: ${baseOf(item.video)} (${size})${item.sub ? ' + ' + baseOf(item.sub) : ''}\n`);
  }
}

// Size lookup via fetch of file metadata is not available in renderer;
// main process is not involved — show name only. (Kept local stub.)
function fmtSizeLocal(_p) { return Promise.resolve(''); }

function collectSettings() {
  return {
    fps: $('cfgFps').value,
    vertical: $('cfgVertical').checked,
    aspect: $('cfgAspect').value,
    kbps: $('cfgBitrate').value,
    bitrateAuto: $('cfgBitrateAuto').checked,
    contrast: $('cfgContrast').value,
    saturation: $('cfgSaturation').value,
    subHeight: $('cfgSubHeight').value,
    subOutline: $('cfgSubOutline').value,
    includeSubs: $('cfgIncludeSubs').checked,
    subTrack: $('cfgSubTrack').value,
    plainWhite: $('cfgPlainWhite').checked,
    audioRate: $('cfgAudioRate').value,
    voice: $('cfgVoice').checked,
    format: $('cfgFormat').value,
    overwrite: $('cfgOverwrite').checked,
    outDir: outDir || undefined,
  };
}

async function startEncode() {
  if (encoding || !queue.length) return;
  encoding = true;
  for (const q of queue) if (q.status === 'error' || q.status === 'cancelled') q.status = 'queued';
  renderQueue();
  updateControls();
  statusLine.textContent = 'Encoding…';
  log(`\n=== Encoding ${queue.length} file(s) ===\n`);
  const payload = {
    settings: collectSettings(),
    queue: queue.map((q) => ({ video: q.video, sub: q.sub })),
  };
  try {
    const res = await window.api.encode(payload);
    if (res && res.error === 'missing-resources') {
      statusLine.textContent = 'Bundled encoder resources missing — see log.';
    } else if (res && res.cancelled) {
      statusLine.textContent = 'Cancelled.';
    } else {
      const done = queue.filter((q) => q.status === 'done').length;
      statusLine.textContent = `Done: ${done}/${queue.length} encoded.`;
      log(`\n=== Batch complete: ${done}/${queue.length} succeeded ===\n`);
    }
  } catch (err) {
    log(`ERROR: ${err && err.message}\n`);
    statusLine.textContent = 'Encode failed — see log.';
  } finally {
    encoding = false;
    renderQueue();
    updateControls();
  }
}

$('dropzone').addEventListener('click', async () => {
  if (encoding) return;
  const paths = await window.api.pickFiles();
  if (paths && paths.length) addPaths(paths);
});

const dz = $('dropzone');
['dragenter', 'dragover'].forEach((ev) => dz.addEventListener(ev, (e) => {
  e.preventDefault();
  dz.classList.add('dragover');
}));
['dragleave', 'drop'].forEach((ev) => dz.addEventListener(ev, (e) => {
  e.preventDefault();
  dz.classList.remove('dragover');
}));
dz.addEventListener('drop', (e) => {
  if (encoding) return;
  const paths = [...e.dataTransfer.files].map((f) => window.api.pathForFile(f)).filter(Boolean);
  if (paths.length) addPaths(paths);
});

$('clearQueueBtn').addEventListener('click', () => {
  if (encoding) return;
  queue = [];
  renderQueue();
  updateControls();
  statusLine.textContent = '';
});

$('pickFolderBtn').addEventListener('click', async () => {
  const dir = await window.api.pickFolder();
  if (dir) {
    outDir = dir;
    updateControls();
  }
});

openFolderBtn.addEventListener('click', () => {
  if (outDir) window.api.openFolder(outDir);
});

encodeBtn.addEventListener('click', startEncode);
cancelBtn.addEventListener('click', () => window.api.cancelEncode());

window.api.onLog((line) => log(line));
window.api.onFileStatus((s) => {
  const item = queue.find((q) => q.video === s.path);
  if (item) {
    item.status = s.status;
    renderQueue();
  }
  if (s.status === 'encoding') statusLine.textContent = `Encoding ${baseOf(s.path)}…`;
});

log('AGV Encoder ready. Add videos above, adjust settings, then Encode All.\n');
renderQueue();
updateControls();
