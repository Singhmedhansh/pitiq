// Serves the static build in out/ for local and offline demonstrations.
// Sends the same headers as vercel.json (cross-origin isolation for precise
// benchmark timers, correct WebAssembly MIME type).  Usage: node scripts/serve.mjs [port]
import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';

// OUT_DIR lets tests serve a copy of the build (e.g. to simulate a redeploy).
const root = process.env.OUT_DIR ? (process.env.OUT_DIR.endsWith('/') ? process.env.OUT_DIR : process.env.OUT_DIR + '/') : fileURLToPath(new URL('../out/', import.meta.url));
const port = Number(process.argv[2] || process.env.PORT || 4173);
const types = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css',
  '.wasm': 'application/wasm', '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png',
  '.woff2': 'font/woff2', '.woff': 'font/woff', '.txt': 'text/plain', '.ico': 'image/x-icon', '.md': 'text/markdown',
};

createServer(async (request, response) => {
  try {
    let path = decodeURIComponent(new URL(request.url, 'http://localhost').pathname);
    let file = normalize(join(root, path));
    if (!file.startsWith(root)) throw new Error('outside root');
    const info = await stat(file).catch(() => null);
    if (info?.isDirectory()) file = join(file, 'index.html');
    else if (!info) file = join(root, '404.html');
    const body = await readFile(file);
    response.writeHead(info || file.endsWith('index.html') ? 200 : 404, {
      'Content-Type': types[extname(file)] ?? 'application/octet-stream',
      'Cross-Origin-Opener-Policy': 'same-origin',
      'Cross-Origin-Embedder-Policy': 'require-corp',
      'Cache-Control': file.endsWith('sw.js') ? 'no-cache' : 'public, max-age=0',
    });
    response.end(body);
  } catch {
    response.writeHead(404, { 'Content-Type': 'text/plain' });
    response.end('Not found');
  }
}).listen(port, () => console.log(`PitIQ is running at http://localhost:${port}/`));
