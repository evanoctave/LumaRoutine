/**
 * Standalone production server: serves the built dist/ plus the /api routes.
 * Run `npm run build` first, then `npm start`.
 *
 * Deliberately dependency-free — Node's own http and fs are enough, and this
 * project has no reason to pull in a framework for two endpoints.
 */
import { createServer } from "node:http";
import { readFile, stat } from "node:fs/promises";
import { extname, join, normalize, resolve } from "node:path";
import { handleApi } from "./api.mjs";

const PORT = Number(process.env.PORT ?? 4173);
const HOST = process.env.HOST ?? "127.0.0.1";
const ROOT = resolve(process.cwd(), "dist");

const MIME = {
  ".html": "text/html; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".svg": "image/svg+xml",
  ".png": "image/png",
  ".jpg": "image/jpeg",
  ".webp": "image/webp",
  ".ico": "image/x-icon",
  ".woff2": "font/woff2",
  ".map": "application/json; charset=utf-8",
};

async function sendFile(res, path, status = 200) {
  const body = await readFile(path);
  res.writeHead(status, {
    "Content-Type": MIME[extname(path)] ?? "application/octet-stream",
    "Content-Length": body.length,
  });
  res.end(body);
}

const server = createServer(async (req, res) => {
  try {
    if (await handleApi(req, res)) return;

    const url = new URL(req.url, `http://${req.headers.host ?? "localhost"}`);
    // normalize() collapses ".." so a request can't escape dist/.
    const rel = normalize(decodeURIComponent(url.pathname)).replace(/^(\.\.[/\\])+/, "");
    const candidate = join(ROOT, rel);

    if (candidate.startsWith(ROOT)) {
      try {
        const info = await stat(candidate);
        if (info.isFile()) return await sendFile(res, candidate);
      } catch {
        // fall through to the SPA entry point
      }
    }

    // Client-side routing: unknown paths render index.html and let the router
    // decide, including its own not-found page.
    await sendFile(res, join(ROOT, "index.html"));
  } catch (err) {
    res.writeHead(500, { "Content-Type": "text/plain; charset=utf-8" });
    res.end(`Server error: ${err.message}\n`);
  }
});

server.listen(PORT, HOST, () => {
  const keyed = Boolean(process.env.HIBP_API_KEY);
  const mock = process.env.HIBP_MOCK === "1";
  console.log(`Veritrace serving dist/ on http://${HOST}:${PORT}`);
  console.log(
    `Breach lookups: ${
      mock ? "MOCK fixtures (HIBP_MOCK=1)" : keyed ? "live (HIBP_API_KEY set)" : "disabled (no HIBP_API_KEY)"
    }`,
  );
});
