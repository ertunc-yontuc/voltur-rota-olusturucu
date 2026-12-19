// Tüm performans deneylerini çalıştırır ve sonuçları ../results/*.json olarak kaydeder.
// Kullanım: node run_benchmarks.js [suite1 suite2 ...]
const { execFileSync } = require("child_process");
const fs = require("fs");
const path = require("path");

const exe = path.join(__dirname, "build", process.platform === "win32" ? "scooter.exe" : "scooter");
const outDir = path.join(__dirname, "..", "results");
fs.mkdirSync(outDir, { recursive: true });

const all = ["search", "graph", "plan", "quality", "tsp", "dnc", "sort"];
const suites = process.argv.slice(2).length ? process.argv.slice(2) : all;

const extra = { quality: ["--seeds", "20"] };
for (const s of suites) {
  const t0 = Date.now();
  process.stdout.write(`[${new Date().toLocaleTimeString()}] ${s} ... `);
  const buf = execFileSync(exe, ["bench", "--suite", s, ...(extra[s] || [])], { maxBuffer: 1 << 30 });
  JSON.parse(buf.toString("utf8"));
  fs.writeFileSync(path.join(outDir, `bench_${s}.json`), buf);
  console.log(`${((Date.now() - t0) / 1000).toFixed(1)} s`);
}
for (const [name, args] of [
  ["lab", ["lab"]],
  ["test", ["test"]],
  ["catalog", ["catalog"]],
]) {
  const buf = execFileSync(exe, args, { maxBuffer: 1 << 30 });
  fs.writeFileSync(path.join(outDir, `${name}.json`), buf);
}
console.log("Bitti:", outDir);
