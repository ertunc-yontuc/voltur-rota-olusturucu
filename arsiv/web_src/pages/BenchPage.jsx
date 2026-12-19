import React, { useEffect, useState } from "react";
import { api, fmt, fmtBytes, fmtMs, METHOD_COLORS, METHOD_NAMES } from "../api.js";
import { SeriesChart } from "../components/Charts.jsx";

const SORT_NAMES = {
  bubble: "Bubble", selection: "Selection", insertion: "Insertion", shell: "Shell", merge: "Merge", quick: "Quick",
  quick_random: "Rand. Quick", heap: "Heap", counting: "Counting", radix: "Radix", bucket: "Bucket",
};
const SORT_BIGO = {
  bubble: "O(n²)", selection: "O(n²)", insertion: "O(n²)", shell: "~O(n^1.3)", merge: "O(n log n)", quick: "O(n log n)",
  quick_random: "O(n log n)", heap: "O(n log n)", counting: "O(n+k)", radix: "O(d(n+b))", bucket: "O(n+k)",
};
const SEARCH_NAMES = { linear: "Linear", binary: "Binary", jump: "Jump", exponential: "Exponential", interpolation: "Interpolation" };
const GRAPH_NAMES = {
  dijkstra_sssp: "Dijkstra (tek kaynak)", bellman_ford_sssp: "Bellman–Ford (mesafe)", bellman_ford_energy: "Bellman–Ford (negatif enerji)",
  dijkstra_p2p: "Dijkstra (nokta-nokta)", astar_p2p: "A* (nokta-nokta)", floyd_warshall_apsp: "Floyd–Warshall (tüm çiftler)",
  dijkstra_x_V_apsp: "V × Dijkstra (tüm çiftler)", kruskal: "Kruskal", prim: "Prim", bfs: "BFS", dfs: "DFS",
};
const TSP_NAMES = { nearest_neighbor: "En yakın komşu", mst_prim: "MST (Prim) 2-yaklaşım", mst_kruskal: "MST (Kruskal) 2-yaklaşım", nn_2opt: "NN + 2-opt", held_karp: "Held–Karp (kesin)", branch_bound: "Branch & Bound (kesin)" };
const DNC_PROBLEMS = {
  closest_pair: "En yakın nokta çifti", convex_hull: "Dışbükey örtü", max_subarray: "Maksimum alt dizi", inversions: "Ters çevrim sayımı",
  kth_smallest: "k. en küçük", big_multiplication: "Büyük sayı çarpımı (basamak)", matrix_multiplication: "Matris çarpımı (n×n)",
  convolution: "Konvolüsyon", lcs: "LCS (dizi uzunluğu)", edit_distance: "Edit distance", fibonacci: "Fibonacci (n)", knapsack01: "0/1 Knapsack (eşya)",
};

function Section({ title, suite, children, data, onRerun, busy, note }) {
  return (
    <div className="panel">
      <div className="sec-head">
        <h3>{title}</h3>
        <div>
          {data && <small className="muted">ölçüm süresi {fmtMs(data.total_ms)} · </small>}
          <button className="chip" disabled={busy} onClick={() => onRerun(suite)}>{busy ? "Çalışıyor…" : "Yeniden ölç"}</button>
        </div>
      </div>
      {note && <p className="muted small">{note}</p>}
      {data ? children : <p className="muted">Sonuç yok. "Yeniden ölç" ile çalıştırın ya da <code>node core/run_benchmarks.js</code>.</p>}
    </div>
  );
}

export default function BenchPage({ active }) {
  const [res, setRes] = useState({});
  const [busy, setBusy] = useState({});
  const [loaded, setLoaded] = useState(false);
  const [sortDist, setSortDist] = useState("battery");
  const [sortMetric, setSortMetric] = useState("ms");
  const [searchDist, setSearchDist] = useState("uniform");
  const [dncProb, setDncProb] = useState("closest_pair");
  const [err, setErr] = useState("");

  useEffect(() => {
    if (!active || loaded) return;
    setLoaded(true);
    for (const s of ["sort", "search", "graph", "plan", "tsp", "dnc"])
      api.result(`bench_${s}`).then((d) => setRes((r) => ({ ...r, [s]: d }))).catch(() => {});
  }, [active, loaded]);

  const rerun = async (s) => {
    setBusy((b) => ({ ...b, [s]: true }));
    setErr("");
    try {
      const d = await api.bench(s);
      setRes((r) => ({ ...r, [s]: d }));
    } catch (e) {
      setErr(e.message);
    } finally {
      setBusy((b) => ({ ...b, [s]: false }));
    }
  };
  if (!loaded) return null;

  const sortRows = res.sort?.rows.filter((r) => r.dist === sortDist) || [];
  const big = sortRows.filter((r) => r.n === Math.max(...sortRows.map((x) => x.n)));
  const env = res.sort?.environment || res.plan?.environment;

  return (
    <div className="stack">
      <div className="panel">
        <h3>Deney koşulları</h3>
        <p className="small">
          Veri büyüklükleri <b>100, 1.000, 5.000, 10.000, 50.000</b> (yönerge). Derleyici: <b>{env?.compiler || "GCC"}</b> · {env?.flags}. Her ölçümde en iyi
          (min) süre alınır (n ≤ 1.000: 5 tekrar, n ≤ 10.000: 3 tekrar, 50.000: 1). Bellek, yalnızca algoritmanın yaptığı ek yığın ayırımlarının tepe değeridir
          (özyineleme yığını hariç). Üstel algoritmalar (Held–Karp, B&B, Backtracking) küçük n'lerde ölçülür. Grafikler log-log ölçektedir: eğim ≈ karmaşıklığın üssü.
        </p>
        {err && <div className="error">{err}</div>}
      </div>

      <Section title="B. Sıralama algoritmaları (11)" suite="sort" data={res.sort} onRerun={rerun} busy={busy.sort}>
        <div className="toolbar">
          <select value={sortDist} onChange={(e) => setSortDist(e.target.value)}>
            {(res.sort?.distributions || []).map((d) => <option key={d.id} value={d.id}>{d.name}</option>)}
          </select>
          <select value={sortMetric} onChange={(e) => setSortMetric(e.target.value)}>
            <option value="ms">Çalışma süresi (ms)</option>
            <option value="comparisons">Karşılaştırma sayısı</option>
            <option value="moves">Taşıma/yazma sayısı</option>
            <option value="bytes">Ek bellek (bayt)</option>
          </select>
        </div>
        <SeriesChart rows={sortRows} yKey={sortMetric} names={SORT_NAMES} yLabel={sortMetric} />
        <table className="tbl compact">
          <thead><tr><th>Algoritma</th><th>Teorik</th><th>n = {fmt(big[0]?.n, 0)} süre</th><th>Karşılaştırma</th><th>Ek bellek</th></tr></thead>
          <tbody>
            {[...big].sort((a, b) => a.ms - b.ms).map((r) => (
              <tr key={r.algo}><td>{SORT_NAMES[r.algo]}</td><td className="mono">{SORT_BIGO[r.algo]}</td><td>{fmtMs(r.ms)}</td><td>{fmt(r.comparisons, 0)}</td><td>{fmtBytes(r.bytes)}</td></tr>
            ))}
          </tbody>
        </table>
      </Section>

      <Section title="A. Arama algoritmaları (5)" suite="search" data={res.search} onRerun={rerun} busy={busy.search}
        note="20.000 rastgele eşik sorgusu (lower bound). Düzgün dağılımda Interpolation Search O(log log n) davranır; çarpık dağılımda avantajını kaybeder.">
        <div className="toolbar">
          <select value={searchDist} onChange={(e) => setSearchDist(e.target.value)}>
            <option value="uniform">Düzgün dağılımlı anahtarlar</option>
            <option value="skewed">Çarpık dağılımlı anahtarlar</option>
          </select>
        </div>
        <div className="grid-charts">
          <div><h4>Sorgu başına süre (ns)</h4><SeriesChart rows={(res.search?.rows || []).filter((r) => r.dist === searchDist)} yKey="ns_per_query" names={SEARCH_NAMES} yLabel="ns" /></div>
          <div><h4>Sorgu başına yoklama</h4><SeriesChart rows={(res.search?.rows || []).filter((r) => r.dist === searchDist)} yKey="probes_per_query" names={SEARCH_NAMES} yLabel="yoklama" /></div>
        </div>
      </Section>

      <Section title="F. Graf algoritmaları — yol ağı büyüdükçe" suite="graph" data={res.graph} onRerun={rerun} busy={busy.graph}
        note="Izgara benzeri şehir ağları (V ≈ n kavşak, E ≈ 2V). Floyd–Warshall Θ(V³) olduğu için yalnızca V ≤ 1.500'de çalıştırılır.">
        <SeriesChart rows={res.graph?.rows || []} yKey="ms" names={GRAPH_NAMES} yLabel="ms" xLabel="V (kavşak)" height={380} />
        <table className="tbl compact">
          <thead><tr><th>V</th><th>A* kesinleşen düğüm</th><th>Dijkstra (hedefli) düğüm</th><th>A* tasarrufu</th></tr></thead>
          <tbody>
            {[...new Set((res.graph?.rows || []).map((r) => r.n))].map((n) => {
              const a = res.graph.rows.find((r) => r.n === n && r.algo === "astar_p2p");
              const d = res.graph.rows.find((r) => r.n === n && r.algo === "dijkstra_p2p");
              return a && d ? <tr key={n}><td>{fmt(n, 0)}</td><td>{fmt(a.settled, 0)}</td><td>{fmt(d.settled, 0)}</td><td>%{fmt(100 - (100 * a.settled) / d.settled, 0)}</td></tr> : null;
            })}
          </tbody>
        </table>
      </Section>

      <Section title="Ana problem — ölçeklenebilirlik (B = 40 batarya, 180 dk vardiya)" suite="plan" data={res.plan} onRerun={rerun} busy={busy.plan}
        note="Scooter sayısı arttıkça aday sayısı (~%34) da artar. Kesin yöntemler bu ölçekte üstel olduğundan çalıştırılmaz (bkz. Kesin vs Yaklaşık sekmesi).">
        <div className="grid-charts">
          <div><h4>Çalışma süresi</h4><SeriesChart rows={(res.plan?.rows || []).filter((r) => r.algo !== "pipeline")} yKey="ms" names={METHOD_NAMES} colors={METHOD_COLORS} yLabel="ms" xLabel="scooter sayısı" /></div>
          <div><h4>Toplam yol (km) — düşük daha iyi</h4><SeriesChart rows={(res.plan?.rows || []).filter((r) => r.algo !== "pipeline")} yKey="distance_km" log={false} names={METHOD_NAMES} colors={METHOD_COLORS} yLabel="km" xLabel="scooter sayısı" /></div>
        </div>
        <table className="tbl compact">
          <thead><tr><th>Scooter</th><th>Aday</th><th>Hat (sıralama+arama+Dijkstra)</th>{["greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp"].map((m) => <th key={m}>{METHOD_NAMES[m]}<br /><small>kurtarılan · km · süre</small></th>)}</tr></thead>
          <tbody>
            {[...new Set((res.plan?.rows || []).map((r) => r.n))].map((n) => {
              const rows = res.plan.rows.filter((r) => r.n === n);
              const pipe = rows.find((r) => r.algo === "pipeline");
              const best = Math.max(...rows.filter((r) => r.restored !== undefined).map((r) => r.restored));
              return (
                <tr key={n}>
                  <td>{fmt(n, 0)}</td><td>{fmt(pipe?.candidates, 0)}</td><td>{fmtMs(pipe?.ms)}</td>
                  {["greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp"].map((m) => {
                    const r = rows.find((x) => x.algo === m);
                    return <td key={m} className={r?.restored === best ? "best" : ""}>{r ? `${r.restored} · ${fmt(r.distance_km)} · ${fmtMs(r.ms)}` : "—"}</td>;
                  })}
                </tr>
              );
            })}
          </tbody>
        </table>
      </Section>

      <Section title="TSP — seçilen scooterların ziyaret sırası" suite="tsp" data={res.tsp} onRerun={rerun} busy={busy.tsp}
        note="n ≤ 16'da referans Held–Karp (kesin optimum); büyük n'de referans NN + 2-opt. MST yöntemi metrik TSP için en fazla 2·OPT garantisi verir.">
        <div className="grid-charts">
          <div><h4>Süre</h4><SeriesChart rows={res.tsp?.rows || []} yKey="avg_ms" names={TSP_NAMES} yLabel="ms" xLabel="durak sayısı" /></div>
          <div><h4>Optimuma / referansa göre fazla yol (%)</h4><SeriesChart rows={res.tsp?.rows || []} yKey="gap_pct" log={false} names={TSP_NAMES} yLabel="%" xLabel="durak sayısı" /></div>
        </div>
      </Section>

      <Section title="C/E. Böl ve yönet ve DP — iki yöntemli karşılaştırmalar" suite="dnc" data={res.dnc} onRerun={rerun} busy={busy.dnc}>
        <div className="toolbar">
          <select value={dncProb} onChange={(e) => setDncProb(e.target.value)}>
            {[...new Set((res.dnc?.rows || []).map((r) => r.problem))].map((p) => <option key={p} value={p}>{DNC_PROBLEMS[p] || p}</option>)}
          </select>
        </div>
        <div className="grid-charts">
          <div><h4>Süre (ms)</h4><SeriesChart rows={(res.dnc?.rows || []).filter((r) => r.problem === dncProb)} yKey="ms" yLabel="ms" /></div>
          <div><h4>Ek bellek (bayt)</h4><SeriesChart rows={(res.dnc?.rows || []).filter((r) => r.problem === dncProb && r.bytes > 0)} yKey="bytes" yLabel="bayt" /></div>
        </div>
      </Section>
    </div>
  );
}
