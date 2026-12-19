// Yardımcı: scooter.exe'yi çalıştırıp JSON çıktısını UTF-8 olarak dosyaya yazar.
// Kullanım: node run.js <cikti.json> <scooter argümanları...>
const { execFileSync } = require("child_process");
const fs = require("fs");
const path = require("path");
const exe = path.join(__dirname, "build", process.platform === "win32" ? "scooter.exe" : "scooter");
const [out, ...args] = process.argv.slice(2);
const t0 = Date.now();
const buf = execFileSync(exe, args, { maxBuffer: 1 << 30 });
fs.writeFileSync(out, buf);
JSON.parse(buf.toString("utf8")); // geçerli JSON mu?
console.log(`${out}: ${(buf.length / 1024).toFixed(1)} KB, ${Date.now() - t0} ms`);
