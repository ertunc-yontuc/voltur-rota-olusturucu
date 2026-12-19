async function handle(r) {
  const data = await r.json().catch(() => ({ error: `Sunucu yanıtı okunamadı (HTTP ${r.status})` }));
  if (!r.ok || data.error) throw new Error(data.error || `HTTP ${r.status}`);
  return data;
}

export const api = {
  plan: (params) =>
    fetch("/api/plan", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(params) }).then(handle),
  catalog: () => fetch("/api/catalog").then(handle),
  lab: () => fetch("/api/lab").then(handle),
  test: () => fetch("/api/test").then(handle),
  result: (name) => fetch(`/api/results/${name}`).then(handle),
  bench: (suite) => fetch(`/api/bench/${suite}`, { method: "POST" }).then(handle),
};

/* Renk kataloğu: uber.com'dan ölçülen nötrler (#000, #111, #272727, #F6F6F6, #EEE, #757575, #AFAFAF)
 * + aynı tasarım dilindeki vurgu renkleri (mavi, yeşil, sarı, turuncu, mor, kırmızı #E11900). */
export const C = {
  black: "#000000",
  ink: "#111111",
  gray900: "#1F1F1F",
  gray800: "#272727",
  gray600: "#4A4A4A",
  gray500: "#6B6B6B",
  gray400: "#757575",
  gray300: "#AFAFAF",
  gray200: "#E2E2E2",
  gray100: "#EEEEEE",
  gray50: "#F6F6F6",
  white: "#FFFFFF",
  blue: "#276EF1",
  green: "#05944F",
  yellow: "#FFC043",
  orange: "#FF6937",
  purple: "#7356BF",
  red: "#E11900",
  brown: "#99644C",
  teal: "#00A6A6",
};

export const METHOD_COLORS = {
  greedy_nn: C.orange,
  greedy_insertion: C.yellow,
  knapsack_dp: C.blue,
  resource_dp: C.purple,
  held_karp: C.green,
  branch_bound: C.teal,
  backtracking: C.red,
};

export const METHOD_NAMES = {
  greedy_nn: "Açgözlü En Yakın Komşu",
  greedy_insertion: "Açgözlü En Ucuz Ekleme",
  knapsack_dp: "0/1 Knapsack DP",
  resource_dp: "Kaynak Tahsisi DP",
  held_karp: "Held–Karp (kesin)",
  branch_bound: "Branch & Bound (kesin)",
  backtracking: "Geri İzleme (kesin)",
};

export const PALETTE = [C.blue, C.orange, C.green, C.purple, C.red, C.yellow, C.teal, C.gray600, C.brown, "#3AA76D", "#5B91F5", "#9B6BD9"];

export const CATS = {
  A: "A. Arama",
  B: "B. Sıralama",
  C: "C. Böl ve Yönet",
  D: "D. Açgözlü",
  E: "E. Dinamik Programlama",
  F: "F. Graf",
  G: "G. Geri İzleme ve Diğer",
};

/* Örnek açılış konumu: Gazi Üniversitesi, Beşevler / Ankara */
export const HOME = { name: "Gazi Üniversitesi", place: "Beşevler, Ankara", lat: 39.9395, lon: 32.8205 };

export const fmt = (v, d = 2) => (v === undefined || v === null || Number.isNaN(v) ? "—" : Number(v).toLocaleString("tr-TR", { maximumFractionDigits: d, minimumFractionDigits: 0 }));
export const fmtMs = (v) => (v == null ? "—" : v < 1 ? `${fmt(v * 1000, 1)} µs` : v < 1000 ? `${fmt(v, 2)} ms` : `${fmt(v / 1000, 2)} s`);
export const fmtBytes = (b) => (b == null ? "—" : b < 1024 ? `${b} B` : b < 1048576 ? `${fmt(b / 1024, 1)} KB` : `${fmt(b / 1048576, 2)} MB`);

export function batteryColor(b) {
  if (b < 10) return C.red;
  if (b < 25) return C.orange;
  if (b < 50) return C.yellow;
  return C.green;
}
