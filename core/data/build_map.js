// OSM ham verisini (raw/*.json) çekirdeğin okuduğu sıkıştırılmış yol ağına çevirir.
//   ankara.bin            kavşaklar + yönlü yaylar + sokak geometrisi + adlar
//   web/public/places.json arama kutusu için yer ve cadde adları
// Kullanım: node core/data/build_map.js
const fs = require("fs"), path = require("path");
const RAW = path.join(__dirname, "raw");
// Ortalama hızlar (km/sa). Kamyonet bütün yolları kullanır; e-scooter en çok 20 km/sa gider ve
// tabloda olmayan yollara (otoyol, çevre yolu) giremez.
const VAN = { motorway: 80, trunk: 50, primary: 30, secondary: 27, tertiary: 24, unclassified: 20, residential: 18, living_street: 10, service: 12, motorway_link: 40, trunk_link: 32, primary_link: 25, secondary_link: 23, tertiary_link: 21 };
const SPEED = { primary: 20, secondary: 20, tertiary: 20, unclassified: 18, residential: 17, living_street: 10, service: 12, primary_link: 18, secondary_link: 18, tertiary_link: 18 };
const CLOSED = 8, NO_WAY = 1e9; // scootera kapalı yay bayrağı ve maliyeti

const pos = new Map(), ways = new Map();
for (const f of fs.readdirSync(RAW).filter((x) => /^roads_.*\.json$/.test(x)))
  for (const e of JSON.parse(fs.readFileSync(path.join(RAW, f), "utf8")).elements)
    e.type === "node" ? pos.set(e.id, [e.lat, e.lon]) : e.type === "way" && VAN[e.tags?.highway] && ways.set(e.id, e);

const R = 6371000, rad = Math.PI / 180;
const hav = (a, b) => {
  const s = Math.sin(((b[0] - a[0]) * rad) / 2) ** 2 + Math.cos(a[0] * rad) * Math.cos(b[0] * rad) * Math.sin(((b[1] - a[1]) * rad) / 2) ** 2;
  return 2 * R * Math.asin(Math.sqrt(s));
};
// kavşak = birden çok yolda geçen ya da yol ucu olan düğüm
const use = new Map();
for (const w of ways.values()) {
  w.nodes = w.nodes.filter((n) => pos.has(n));
  w.nodes.forEach((n, i) => use.set(n, (use.get(n) || 0) + (i === 0 || i === w.nodes.length - 1 ? 2 : 1)));
}
const names = [""], nameId = new Map([["", 0]]);
const idOf = (s) => (nameId.has(s) ? nameId.get(s) : (nameId.set(s, names.length), names.push(s), names.length - 1));
let arcs = [];
for (const w of ways.values()) {
  const t = w.tags || {}, hw = t.highway, round = t.junction === "roundabout" || t.junction === "circular";
  const ow = t.oneway === "-1" ? -1 : t.oneway === "yes" || t.oneway === "1" || round ? 1 : 0;
  const name = idOf((t.name || t.ref || "").trim());
  const flags = (round ? 1 : 0) | (/_link$/.test(hw) ? 2 : 0) | (hw === "service" ? 4 : 0);
  let seg = [w.nodes[0]];
  for (let i = 1; i < w.nodes.length; i++) {
    seg.push(w.nodes[i]);
    if (use.get(w.nodes[i]) < 2 && i < w.nodes.length - 1) continue;
    let len = 0;
    for (let k = 1; k < seg.length; k++) len += hav(pos.get(seg[k - 1]), pos.get(seg[k]));
    if (len > 0.01) {
      const base = { len, sec: SPEED[hw] ? (len / SPEED[hw]) * 3.6 : NO_WAY, van: (len / VAN[hw]) * 3.6, name, flags };
      const a = ow >= 0 ? { ...base, pts: seg } : null, b = ow <= 0 ? { ...base, pts: [...seg].reverse() } : null;
      if (a && b) (a.rev = b), (b.rev = a);
      if (a) arcs.push(a);
      if (b) arcs.push(b);
    }
    seg = [w.nodes[i]];
  }
}
// En büyük güçlü bağlı bileşen (Kosaraju): her noktadan her noktaya yol olması garanti
const idx = new Map();
const nid = (o) => (idx.has(o) ? idx.get(o) : (idx.set(o, idx.size), idx.size - 1));
for (const a of arcs) (a.u = nid(a.pts[0])), (a.v = nid(a.pts[a.pts.length - 1]));
const N = idx.size;
function largestScc(list) {
  const out = Array.from({ length: N }, () => []), inn = Array.from({ length: N }, () => []);
  for (const a of list) out[a.u].push(a.v), inn[a.v].push(a.u);
  const seen = new Uint8Array(N), order = [];
  for (let s = 0; s < N; s++) {
    if (seen[s]) continue;
    const st = [[s, 0]];
    seen[s] = 1;
    while (st.length) {
      const top = st[st.length - 1];
      if (top[1] < out[top[0]].length) {
        const v = out[top[0]][top[1]++];
        if (!seen[v]) (seen[v] = 1), st.push([v, 0]);
      } else order.push(top[0]), st.pop();
    }
  }
  const comp = new Int32Array(N).fill(-1);
  let best = -1, bestN = 0, c = 0;
  for (let i = N - 1; i >= 0; i--) {
    if (comp[order[i]] >= 0) continue;
    let n = 0;
    const st = [order[i]];
    comp[order[i]] = c;
    while (st.length) {
      const u = st.pop();
      n++;
      for (const v of inn[u]) if (comp[v] < 0) (comp[v] = c), st.push(v);
    }
    if (n > bestN) (bestN = n), (best = c);
    c++;
  }
  return (u) => comp[u] === best;
}
const vanOk = largestScc(arcs);
arcs = arcs.filter((a) => vanOk(a.u) && vanOk(a.v));
// Scooter ağı kendi içinde güçlü bağlı olmalı; dışında kalan yaylar scootera kapalı işaretlenir
const scooterOk = largestScc(arcs.filter((a) => a.sec < NO_WAY));
for (const a of arcs) if (a.sec >= NO_WAY || !scooterOk(a.u) || !scooterOk(a.v)) (a.sec = NO_WAY), (a.flags |= CLOSED);
const osm = [...idx.keys()], re = new Map();
const rid = (u) => (re.has(u) ? re.get(u) : (re.set(u, re.size), re.size - 1));
// Düğümler Morton (Z) sırasında numaralanır: haritada yakın kavşaklar bellekte de yakın olur
const morton = (u) => {
  const [la, lo] = pos.get(osm[u]);
  let x = Math.floor((lo - 32) * 2000), y = Math.floor((la - 39) * 2000), z = 0;
  for (let b = 0; b < 12; b++) z += ((x >> b) & 1) * 4 ** b + ((y >> b) & 1) * 2 * 4 ** b;
  return z;
};
const keep = [...new Set(arcs.flatMap((a) => [a.u, a.v]))].map((u) => [morton(u), u]).sort((p, q) => p[0] - q[0]);
for (const [, u] of keep) rid(u);
for (const a of arcs) (a.u = rid(a.u)), (a.v = rid(a.v));
arcs.sort((a, b) => a.u - b.u);
arcs.forEach((a, i) => (a.i = i));
const n = re.size, m = arcs.length, off = new Int32Array(n + 1);
for (const a of arcs) off[a.u + 1]++;
for (let i = 0; i < n; i++) off[i + 1] += off[i];
const lat = new Float64Array(n), lon = new Float64Array(n);
for (const [u, i] of re) [lat[i], lon[i]] = pos.get(osm[u]);
const goff = new Int32Array(m + 1), pts = [];
arcs.forEach((a, i) => {
  for (const p of a.pts) pts.push(Math.round(pos.get(p)[0] * 1e6), Math.round(pos.get(p)[1] * 1e6));
  goff[i + 1] = pts.length / 2;
});
const i32 = (f) => Int32Array.from(arcs, f), f32 = (f) => Float32Array.from(arcs, f);
const nb = names.map((s) => Buffer.from(s, "utf8")), noff = new Int32Array(names.length + 1);
nb.forEach((b, i) => (noff[i + 1] = noff[i] + b.length + 1)); // sonda \0
const blob = Buffer.concat(nb.flatMap((b) => [b, Buffer.from([0])]));
const buf = (t) => Buffer.from(t.buffer, t.byteOffset, t.byteLength);
fs.writeFileSync(path.join(__dirname, "ankara.bin"), Buffer.concat([
  Int32Array.of(0x504d4354, n, m, pts.length / 2, names.length, blob.length), lat, lon, off,
  i32((a) => a.v), f32((a) => a.len), f32((a) => a.sec), f32((a) => a.van), i32((a) => a.name), i32((a) => a.flags),
  i32((a) => (a.rev ? a.rev.i ?? -1 : -1)), goff, Int32Array.from(pts), noff].map(buf).concat(blob)));

// arama dizini: yerler + adlı caddeler (caddenin ortasındaki bir nokta)
const KIND = { university: "Üniversite", college: "Okul", hospital: "Hastane", library: "Kütüphane", bus_station: "Otogar", theatre: "Tiyatro", cinema: "Sinema", townhall: "Belediye", school: "Okul", marketplace: "Pazar", station: "İstasyon", halt: "İstasyon", mall: "AVM", museum: "Müze", attraction: "Gezi noktası", hotel: "Otel", park: "Park", stadium: "Stadyum", suburb: "Semt", neighbourhood: "Mahalle", quarter: "Mahalle", square: "Meydan", town: "İlçe" };
const RANK = ["town", "suburb", "square", "university", "station", "bus_station", "mall", "hospital", "museum", "stadium", "attraction"];
const list = [], dup = new Set();
const add = (name, kind, la, lo, rank) => {
  const k = `${name}|${la.toFixed(2)}|${lo.toFixed(2)}`;
  if (!dup.has(k)) dup.add(k), list.push([name, kind, +la.toFixed(6), +lo.toFixed(6), rank]);
};
for (const e of JSON.parse(fs.readFileSync(path.join(RAW, "places.json"), "utf8")).elements) {
  const t = e.tags || {}, p = e.center || e;
  if (!t.name || p.lat == null) continue;
  const k = [t.place, t.railway, t.amenity, t.shop, t.tourism, t.leisure].find((x) => KIND[x]);
  if (k) add(t["name:tr"] || t.name, KIND[k], p.lat, p.lon, RANK.includes(k) ? RANK.indexOf(k) : 20);
}
const st = new Map();
for (const a of arcs) if (names[a.name]) st.has(a.name) ? st.get(a.name).push(a) : st.set(a.name, [a]);
for (const [k, v] of st) {
  const p = pos.get(v[v.length >> 1].pts[0]);
  add(names[k], "Cadde / sokak", p[0], p[1], 30);
}
const pub = path.join(__dirname, "..", "..", "web", "public");
fs.mkdirSync(pub, { recursive: true });
fs.writeFileSync(path.join(pub, "places.json"), JSON.stringify(list));
console.log({ kavsak: n, yay: m, nokta: pts.length / 2, ad: names.length, yer: list.length, scootera_kapali_yay: arcs.filter((a) => a.flags & CLOSED).length, atilan_kavsak: N - n });
