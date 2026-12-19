// Node köprüsü: arayüzden gelen istekleri C çekirdeğine (scooter.exe) iletir.
// Bağımlılık yoktur; yalnızca bu bilgisayardan erişilir (127.0.0.1:3001).
//
//   POST /api/route  { from:[enlem,boylam], to:[enlem,boylam] }
//   POST /api/fleet  { from }
//   POST /api/plan   { from, batteries, shift, swap, threshold, n, seed }
//   GET  /api/test             doğruluk testlerini canlı çalıştırır
//   GET  /api/results/:name    kayıtlı deneyler (results/*.json)

const http = require("http");
const fs = require("fs");
const path = require("path");
const { execFile } = require("child_process");

const ROOT = path.join(__dirname, "..");
const EXE = path.join(ROOT, "core", "build", process.platform === "win32" ? "scooter.exe" : "scooter");
const RESULTS = path.join(ROOT, "results");
const DIST = path.join(ROOT, "web", "dist");
const PORT = Number(process.env.PORT || 3001);

function runCore(args) {
  return new Promise((resolve, reject) => {
    if (!fs.existsSync(EXE)) return reject(new Error("C çekirdeği derlenmemiş. Önce core/build.ps1 çalıştırın."));
    execFile(EXE, args, { maxBuffer: 1 << 28, timeout: 60000, encoding: "utf8" }, (err, stdout, stderr) => {
      // test komutu başarısız testte 1 döner ama JSON yine de geçerlidir
      if (stdout && stdout.startsWith("{")) return resolve(stdout);
      reject(new Error((stderr || (err && err.message) || "bilinmeyen hata").trim()));
    });
  });
}

function send(res, code, body, type = "application/json; charset=utf-8") {
  res.writeHead(code, { "Content-Type": type, "Cache-Control": "no-store" });
  res.end(body);
}
const sendErr = (res, code, msg) => send(res, code, JSON.stringify({ error: msg }));

function readBody(req) {
  return new Promise((resolve) => {
    let data = "";
    req.on("data", (c) => {
      data += c;
      if (data.length > 1e5) req.destroy();
    });
    req.on("end", () => {
      try {
        resolve(JSON.parse(data || "{}") || {});
      } catch {
        resolve({});
      }
    });
  });
}

const num = (v, lo, hi, def) => {
  const x = Number(v);
  return v != null && Number.isFinite(x) ? Math.min(hi, Math.max(lo, x)) : def;
};
// Geçerli bir konum değilse null döner; varsayılan olarak Gazi Üniversitesi kullanılmaz ki hata gizlenmesin
const point = (p) =>
  Array.isArray(p) && p.length === 2 && p.every((x) => Number.isFinite(x)) && Math.abs(p[0]) <= 90 && Math.abs(p[1]) <= 180
    ? `${p[0].toFixed(6)},${p[1].toFixed(6)}`
    : null;

const ids = (v) => (Array.isArray(v) ? v.filter((x) => Number.isInteger(x) && x >= 0 && x < 50000).slice(0, 60) : []);

const API = {
  "/api/route": (b) => [["route", "--from", point(b.from), "--to", point(b.to), "--algo", b.algo === "dijkstra" ? "dijkstra" : "astar"], [b.from, b.to]],
  "/api/fleet": (b) => [["fleet", "--from", point(b.from)], [b.from]],
  "/api/plan": (b) => [
    [
      "plan", "--from", point(b.from),
      "--n", String(Math.round(num(b.n, 1, 50000, 400))),
      "--seed", String(Math.round(num(b.seed, 0, 1e9, 42))),
      "--batteries", String(Math.round(num(b.batteries, 1, 60, 20))),
      "--shift", String(num(b.shift, 10, 720, 180)),
      "--swap", String(num(b.swap, 0, 60, 4)),
      "--capacity", String(Math.round(num(b.capacity, 0, 20, 8))),
      "--threshold", String(Math.round(num(b.threshold, 1, 101, 25))),
      ...(ids(b.ids).length ? ["--ids", ids(b.ids).join(",")] : []),
    ],
    [b.from],
  ],
};

const MIME = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".svg": "image/svg+xml", ".json": "application/json", ".woff2": "font/woff2" };

const server = http.createServer(async (req, res) => {
  const p = new URL(req.url, "http://localhost").pathname;
  try {
    if (API[p] && req.method === "POST") {
      const [args, points] = API[p](await readBody(req));
      if (!points.every(point)) return sendErr(res, 400, "Konum geçersiz.");
      const out = await runCore(args);
      return send(res, out.startsWith('{"error"') ? 422 : 200, out);
    }
    if (p === "/api/test") return send(res, 200, await runCore(["test"]));
    const m = p.match(/^\/api\/results\/([\w-]+)$/);
    if (m) {
      const f = path.join(RESULTS, `${m[1]}.json`);
      if (!fs.existsSync(f)) return sendErr(res, 404, "Sonuç dosyası yok. node core/run_benchmarks.js çalıştırın.");
      return send(res, 200, fs.readFileSync(f));
    }
    if (p.startsWith("/api/")) return sendErr(res, 404, "Bilinmeyen adres.");
    if (!fs.existsSync(DIST)) return send(res, 200, "Arayüz derlenmemiş. Geliştirme için: cd web && npm run dev", "text/plain; charset=utf-8");
    let f = path.normalize(path.join(DIST, p));
    if (f !== DIST && !f.startsWith(DIST + path.sep)) return sendErr(res, 403, "Yasak.");
    if (!fs.existsSync(f) || fs.statSync(f).isDirectory()) f = path.join(DIST, "index.html");
    send(res, 200, fs.readFileSync(f), MIME[path.extname(f)] || "application/octet-stream");
  } catch (e) {
    sendErr(res, 500, e.message);
  }
});

server.listen(PORT, "127.0.0.1", () => console.log(`Voltur köprüsü: http://localhost:${PORT}`));
