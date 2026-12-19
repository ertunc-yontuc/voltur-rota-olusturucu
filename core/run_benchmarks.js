// Deneyleri ve testleri çalıştırır, sonuçları ../results/*.json olarak kaydeder.
// Süre ölçümleri birbirini bozmasın diye deneyler art arda koşar.
// Kullanım: node core/run_benchmarks.js [sort path plan quality]
const { execFileSync } = require("child_process");
const fs = require("fs");
const path = require("path");

const exe = path.join(__dirname, "build", process.platform === "win32" ? "scooter.exe" : "scooter");
const out = path.join(__dirname, "..", "results");
fs.mkdirSync(out, { recursive: true });
const run = (name, args) => {
  const t0 = Date.now();
  const buf = execFileSync(exe, args, { maxBuffer: 1 << 28 });
  JSON.parse(buf.toString("utf8"));
  fs.writeFileSync(path.join(out, `${name}.json`), buf);
  console.log(`${name}: ${((Date.now() - t0) / 1000).toFixed(1)} s`);
};
const pick = process.argv.slice(2);
for (const s of pick.length ? pick : ["sort", "path", "plan", "quality"]) run(`bench_${s}`, ["bench", "--suite", s]);
if (!pick.length) run("test", ["test"]);
