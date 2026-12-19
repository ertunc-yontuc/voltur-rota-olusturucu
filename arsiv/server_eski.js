// Node köprüsü: React arayüzünden gelen istekleri C çekirdeğine (scooter.exe) iletir.
// Bağımlılık yoktur (yalnızca Node'un yerleşik modülleri). Port: 3001
//
//   POST /api/plan           { n, seed, batteries, shift, speed, swap, threshold, objective,
//                              sort, search, sp, methods:[...], maxCandidates }
//   GET  /api/catalog        algoritma kataloğu
//   GET  /api/lab            laboratuvar (canlı çalıştırır)
//   GET  /api/test           doğruluk testleri (canlı çalıştırır)
//   POST /api/bench/:suite   tek bir deneyi canlı çalıştırır (plan, quality, tsp, search, graph, dnc, sort)
//   GET  /api/results/:name  kayıtlı deney sonuçları (results/*.json)
//   /*                       web/dist (derlenmiş arayüz) varsa statik dosyalar

const http = require("http");
const fs = require("fs");
const path = require("path");
const { execFile } = require("child_process");

const ROOT = path.join(__dirname, "..");
const EXE = path.join(ROOT, "core", "build", process.platform === "win32" ? "scooter.exe" : "scooter");
const RESULTS = path.join(ROOT, "results");
const DIST = path.join(ROOT, "web", "dist");
const PORT = Number(process.env.PORT || 3001);

const SORTS = ["bubble", "selection", "insertion", "shell", "merge", "quick", "quick_random", "heap", "counting", "radix", "bucket"];
const SEARCHES = ["linear", "binary", "jump", "exponential", "interpolation"];
const SPS = ["dijkstra", "bellman_ford"];
const METHODS = ["greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp", "held_karp", "branch_bound", "backtracking"];
const SUITES = ["sort", "search", "graph", "plan", "quality", "tsp", "dnc"];

function runCore(args, timeoutMs = 120000) {
  return new Promise((resolve, reject) => {
    if (!fs.existsSync(EXE)) return reject(new Error(`C çekirdeği bulunamadı: ${EXE}. Önce core/build.ps1 ile derleyin.`));
    execFile(EXE, args, { maxBuffer: 1 << 30, timeout: timeoutMs, encoding: "utf8" }, (err, stdout, stderr) => {
      // test komutu başarısız testte 1 döner ama JSON yine de geçerlidir
      if (stdout && stdout.trim().startsWith("{")) return resolve(stdout);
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
        resolve(data ? JSON.parse(data) : {});
      } catch {
        resolve({});
      }
    });
  });
}

const num = (v, lo, hi, def) => {
  const x = Number(v);
  return Number.isFinite(x) ? Math.min(hi, Math.max(lo, x)) : def;
};
const pick = (v, list, def) => (list.includes(v) ? v : def);

function planArgs(b) {
  const methods = (Array.isArray(b.methods) ? b.methods : []).filter((m) => METHODS.includes(m));
  return [
    "plan",
    "--n", String(Math.round(num(b.n, 1, 50000, 400))),
    "--seed", String(Math.round(num(b.seed, 0, 1e9, 42))),
    "--batteries", String(Math.round(num(b.batteries, 1, 200, 20))),
    "--shift", String(num(b.shift, 10, 1440, 240)),
    "--speed", String(num(b.speed, 1, 120, 20)),
    "--swap", String(num(b.swap, 0, 60, 4)),
    "--threshold", String(Math.round(num(b.threshold, 1, 101, 25))),
    "--objective", b.objective === "demand" ? "demand" : "count",
    "--sort", pick(b.sort, SORTS, "merge"),
    "--search", pick(b.search, SEARCHES, "binary"),
    "--sp", pick(b.sp, SPS, "dijkstra"),
    "--methods", (methods.length ? methods : ["greedy_nn"]).join(","),
    "--max-candidates", String(Math.round(num(b.maxCandidates, 0, 100000, 0))),
  ];
}

const MIME = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".css": "text/css", ".svg": "image/svg+xml", ".png": "image/png", ".json": "application/json" };

const server = http.createServer(async (req, res) => {
  const url = new URL(req.url, "http://localhost");
  const p = url.pathname;
  try {
    if (p === "/api/plan" && req.method === "POST") {
      const body = await readBody(req);
      return send(res, 200, await runCore(planArgs(body)));
    }
    if (p === "/api/catalog") return send(res, 200, await runCore(["catalog"]));
    if (p === "/api/lab") return send(res, 200, await runCore(["lab"]));
    if (p === "/api/test") return send(res, 200, await runCore(["test"]));
    let m;
    if ((m = p.match(/^\/api\/bench\/(\w+)$/)) && req.method === "POST") {
      const suite = pick(m[1], SUITES, null);
      if (!suite) return sendErr(res, 400, "bilinmeyen deney");
      const out = await runCore(["bench", "--suite", suite], 15 * 60 * 1000);
      fs.mkdirSync(RESULTS, { recursive: true });
      fs.writeFileSync(path.join(RESULTS, `bench_${suite}.json`), out);
      return send(res, 200, out);
    }
    if ((m = p.match(/^\/api\/results\/([\w-]+)$/))) {
      const f = path.join(RESULTS, `${m[1]}.json`);
      if (!fs.existsSync(f)) return sendErr(res, 404, "sonuç dosyası yok — core/run_benchmarks.js çalıştırın");
      return send(res, 200, fs.readFileSync(f));
    }
    if (p.startsWith("/api/")) return sendErr(res, 404, "bilinmeyen uç nokta");
    // statik arayüz
    if (fs.existsSync(DIST)) {
      let f = path.normalize(path.join(DIST, p === "/" ? "index.html" : p));
      if (!f.startsWith(DIST)) return sendErr(res, 403, "yasak");
      if (!fs.existsSync(f) || fs.statSync(f).isDirectory()) f = path.join(DIST, "index.html");
      return send(res, 200, fs.readFileSync(f), MIME[path.extname(f)] || "application/octet-stream");
    }
    send(res, 200, "Arayüz derlenmemiş. Geliştirme için: cd web && npm run dev", "text/plain; charset=utf-8");
  } catch (e) {
    sendErr(res, 500, e.message);
  }
});

server.listen(PORT, "127.0.0.1", () => console.log(`Scooter planlama köprüsü: http://localhost:${PORT}  (çekirdek: ${EXE})`));
