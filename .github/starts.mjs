// Opens the app in Chrome, waits until the synth is on the screen, and optionally saves a 1200x630 PNG preview:
// node starts.mjs chrome drip.html [preview.png]
import { spawn } from 'node:child_process';
import { mkdtempSync, mkdirSync, readFileSync, writeFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const [chrome, file, preview] = process.argv.slice(2);
if (!chrome || !file) {
  console.error('Usage: node starts.mjs <chrome> <drip.html> [preview.png]');
  process.exit(1);
}
const WIDTH = 1200, HEIGHT = 630, SCALE = 2;
const PNG_SIG = Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]);

const home = mkdtempSync(join(tmpdir(), 'drip-')), began = Date.now();
const browser = spawn(chrome, ['--headless', '--no-sandbox', '--remote-debugging-port=0', `--user-data-dir=${home}`,
  `--window-size=${preview ? `${WIDTH},${HEIGHT}` : '1280,860'}`, 'about:blank'], { stdio: 'ignore' });
const done = (code, text) => { console.log(text); browser.kill(); process.exit(code); };
browser.on('error', e => done(1, `Chrome did not start: ${e.message}`));
const sleep = ms => new Promise(go => setTimeout(go, ms));
setTimeout(() => done(1, `The synth was not on the screen after a minute. Last seen: ${seen}`), 60000);

let seen = 'no page';
const portFile = join(home, 'DevToolsActivePort');
while (!existsSync(portFile) || !readFileSync(portFile, 'utf8').includes('\n')) await sleep(100);
const port = readFileSync(portFile, 'utf8').split('\n')[0];
let page;
while (!(page = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(p => p.type === 'page'))) await sleep(100);

const socket = new WebSocket(page.webSocketDebuggerUrl), waiting = new Map();
await new Promise(go => { socket.onopen = go; });
let count = 0;
const ask = (method, params = {}) => new Promise(go => {
  waiting.set(++count, go);
  socket.send(JSON.stringify({ id: count, method, params }));
});
socket.onmessage = ({ data }) => {
  const m = JSON.parse(data);
  if (m.id) {
    if (m.error) done(1, `Chrome failed: ${m.error.message}`);
    waiting.get(m.id)(m.result);
    waiting.delete(m.id);
  }
  if (m.method === 'Runtime.exceptionThrown') {
    const e = m.params.exceptionDetails;
    done(1, `The page failed: ${e.exception?.description ?? e.text}`);
  }
};
await ask('Runtime.enable');
await ask('Page.enable');
if (preview) {
  await ask('Emulation.setDeviceMetricsOverride', {
    width: WIDTH, height: HEIGHT, deviceScaleFactor: SCALE, mobile: false,
  });
}
await ask('Page.navigate', { url: pathToFileURL(resolve(file)).href });

// The canvas is one flat color until the sound code has run and drawn the panel.
const look = `(() => {
  const c = document.querySelector('canvas');
  if (!c) return 'no canvas';
  const d = new Uint32Array(c.getContext('2d').getImageData(0, 0, c.width, c.height).data.buffer);
  const text = document.body.innerText.trim();
  return new Set(d).size > 100 ? 'drawn' : 'nothing drawn, canvas ' + c.width + 'x' + c.height + ', the page says: ' + text;
})()`;
for (;;) {
  seen = (await ask('Runtime.evaluate', { expression: look })).result.value;
  if (seen === 'drawn') {
    const took = ((Date.now() - began) / 1000).toFixed(1);
    if (!preview) done(0, `The synth was on the screen after ${took} s.`);
    await ask('Runtime.evaluate', {
      expression: `new Promise(go => { document.getElementById('say')?.remove(); requestAnimationFrame(() => requestAnimationFrame(go)); })`,
      awaitPromise: true,
    });
    const { data } = await ask('Page.captureScreenshot', {
      format: 'png',
      clip: { x: 0, y: 0, width: WIDTH, height: HEIGHT, scale: 1 / SCALE },
    });
    const png = Buffer.from(data, 'base64');
    if (png.length < 24 || !png.subarray(0, 8).equals(PNG_SIG)) done(1, 'Preview is not a valid PNG.');
    const w = png.readUInt32BE(16), h = png.readUInt32BE(20);
    if (w !== WIDTH || h !== HEIGHT) done(1, `Preview was ${w}x${h}, expected ${WIDTH}x${HEIGHT}.`);
    mkdirSync(dirname(resolve(preview)), { recursive: true });
    writeFileSync(preview, png);
    done(0, `The synth was on the screen after ${took} s; wrote ${w}x${h} preview to ${preview}.`);
  }
  if (seen?.includes('needs a browser')) done(1, seen);
  await sleep(200);
}
