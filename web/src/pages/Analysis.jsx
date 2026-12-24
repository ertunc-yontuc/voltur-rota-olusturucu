import { useEffect, useState } from "react";
import { CartesianGrid, Legend, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from "recharts";
import { bytes, get, ms, nf } from "../api.js";

const ALGOS = [
  ["Dijkstra", "Scooterlar arası süre matrisi", "O((V+E) log V)", "O(V)"],
  ["A*", "Scootera giden yol ve çizilen rota", "O((V+E) log V)", "O(V)"],
  ["Merge Sort", "Scooterları bataryaya göre sıralama", "O(n log n)", "O(n)"],
  ["Binary Search", "Batarya eşiğini bulma", "O(log n)", "O(1)"],
  ["Greedy Nearest Neighbor", "Basit gece planı", "O(N·K)", "O(K)"],
  ["Dynamic Programming", "Akıllı gece planı", "O(Z·B²·C² + B·C·N·K)", "O(Z·B·C)"],
  ["2-opt Local Search", "Akıllı planın rotasını kısaltma", "O(tur·N²·K)", "O(K)"],
  ["Held–Karp", "Kesin en iyi (en çok 18 aday)", "O(2ᴷ·K²)", "O(2ᴷ·K)"],
];
const BLUE = "#276EF1", ORANGE = "#E8590C", GREEN = "#05944F";

function Chart({ title, note, rows, x, xName, series, unit, log, digits = 1, format }) {
  const fmt = format || ((v) => `${nf(v, digits)}${unit || ""}`);
  return (
    <figure className="chart">
      <figcaption><h3>{title}</h3><p>{note}</p></figcaption>
      <ResponsiveContainer width="100%" height={230}>
        <LineChart data={rows} margin={{ top: 8, right: 12, bottom: 16, left: 0 }}>
          <CartesianGrid stroke="#eee" vertical={false} />
          <XAxis dataKey={x} tickFormatter={(v) => nf(v)} tick={{ fontSize: 12, fill: "#6b6b6b" }} stroke="#cbcbcb" label={{ value: xName, position: "insideBottom", offset: -10, fontSize: 12, fill: "#6b6b6b" }} />
          <YAxis width={format ? 76 : 58} scale={log ? "log" : "auto"} domain={log ? ["auto", "auto"] : [0, "auto"]} tickFormatter={format || ((v) => nf(v, 3))} tick={{ fontSize: 12, fill: "#6b6b6b" }} axisLine={false} tickLine={false} />
          <Tooltip formatter={(v, n) => [fmt(v), n]} labelFormatter={(v) => `${xName}: ${nf(v)}`} />
          <Legend verticalAlign="top" align="left" iconType="plainline" wrapperStyle={{ paddingBottom: 12, fontSize: 13 }} formatter={(v) => <span style={{ color: "#333" }}>{v}</span>} />
          {series.map(([k, name, color]) => (
            <Line key={k} dataKey={k} name={name} stroke={color} strokeWidth={2} dot={{ r: 4, fill: color, stroke: "#fff", strokeWidth: 2 }} activeDot={{ r: 6 }} animationDuration={700} />
          ))}
        </LineChart>
      </ResponsiveContainer>
      <details>
        <summary>Tablo</summary>
        <div className="scroll">
          <table>
            <thead><tr><th>{xName}</th>{series.map((s) => <th key={s[0]}>{s[1]}</th>)}</tr></thead>
            <tbody>{rows.map((r) => <tr key={r[x]}><td>{nf(r[x])}</td>{series.map((s) => <td key={s[0]}>{fmt(s[0].split(".").reduce((o, k) => o[k], r))}</td>)}</tr>)}</tbody>
          </table>
        </div>
      </details>
    </figure>
  );
}

export default function Analysis() {
  const [d, setD] = useState(null), [err, setErr] = useState(null), [busy, setBusy] = useState(false);
  useEffect(() => {
    Promise.all(["bench_path", "bench_plan", "bench_quality", "bench_sort", "test"].map((n) => get(`/api/results/${n}`)))
      .then(([path, plan, quality, sort, test]) => setD({ path: path.rows, plan: plan.rows, quality: quality.rows, sort: sort.rows, test }))
      .catch((e) => setErr(e.message));
  }, []);
  const rerun = () => {
    setBusy(true);
    setErr(null);
    get("/api/test").then((test) => setD((x) => ({ ...x, test })), (e) => setErr(e.message)).finally(() => setBusy(false));
  };
  return (
    <div className="analysis">
      <section>
        <h2>Kullanılan algoritmalar</h2>
        <div className="scroll">
          <table>
            <thead><tr><th>Algoritma</th><th>Görevi</th><th>Zaman</th><th>Bellek</th></tr></thead>
            <tbody>{ALGOS.map((a) => <tr key={a[0]}><td><b>{a[0]}</b></td><td>{a[1]}</td><td>{a[2]}</td><td>{a[3]}</td></tr>)}</tbody>
          </table>
        </div>
        <p className="hint">V kavşak, E sokak, n scooter, K aday, B yedek batarya, C kasaya sığan scooter, N = B + C, Z bölge sayısıdır.</p>
      </section>
      {err && <p className="error" role="alert">{err}</p>}
      {!d && !err && <div className="skeleton tall" />}
      {d && (
        <>
          <div className="charts">
            <Chart title="Yol ararken incelenen kavşak" note={`${nf(d.path[0].nodes)} kavşaklı Ankara ağında ${d.path[0].queries} sorgu ortalaması. İkisi de aynı süreli yolu bulur.`} rows={d.path} x="km" xName="Kuş uçuşu mesafe (km)" digits={0} series={[["dijkstra_settled", "Dijkstra", ORANGE], ["astar_settled", "A*", BLUE]]} />
            <Chart title="Yol arama süresi" note="Aynı sorgular, milisaniye." rows={d.path} x="km" xName="Kuş uçuşu mesafe (km)" unit=" ms" digits={2} series={[["dijkstra_ms", "Dijkstra", ORANGE], ["astar_ms", "A*", BLUE]]} />
            <Chart title="Plan kalitesi: sürüş süresi" note={`Küçük örneklerde en iyi çözüme yakınlık (${d.quality[0].instances} örnek ortalaması).`} rows={d.quality} x="K" xName="Aday sayısı" unit=" dk" digits={2} series={[["greedy.drive_min", "Greedy", ORANGE], ["dp.drive_min", "Dynamic Programming", BLUE], ["held_karp.drive_min", "Held–Karp", GREEN]]} />
            <Chart title="Plan hesaplama süresi" note="Logaritmik eksen. Kesin yöntem her adayda yaklaşık iki katına çıkar." log rows={d.quality} x="K" xName="Aday sayısı" unit=" ms" digits={4} series={[["greedy.ms", "Greedy", ORANGE], ["dp.ms", "Dynamic Programming", BLUE], ["held_karp.ms", "Held–Karp", GREEN]]} />
            <Chart title="Plan belleği" note="Logaritmik eksen, ek yığın belleğinin tepe değeri. Held–Karp her iki adayda yaklaşık 4,5 kat büyür." log format={bytes} rows={d.quality} x="K" xName="Aday sayısı" series={[["greedy.bytes", "Greedy", ORANGE], ["dp.bytes", "Dynamic Programming", BLUE], ["held_karp.bytes", "Held–Karp", GREEN]]} />
            <Chart title="Yol arama belleği" note="İki yöntem de kavşak başına aynı dizileri tutar, çizgiler üst üste gelir." format={bytes} rows={d.path} x="km" xName="Kuş uçuşu mesafe (km)" series={[["dijkstra_bytes", "Dijkstra", ORANGE], ["astar_bytes", "A*", BLUE]]} />
          </div>
          <section>
            <h2>Süre, bellek ve kalite ({d.quality.at(-1).K} aday)</h2>
            <div className="scroll">
              <table>
                <thead><tr><th>Yöntem</th><th>Hesap süresi</th><th>Bellek</th><th>Hizmet verilen</th><th>En iyiyi bulma</th></tr></thead>
                <tbody>{[["greedy", "Greedy Nearest Neighbor"], ["dp", "Dynamic Programming"], ["held_karp", "Held–Karp"]].map(([k, t]) => {
                  const q = d.quality.at(-1)[k];
                  return <tr key={k}><td><b>{t}</b></td><td>{ms(q.ms)}</td><td>{bytes(q.bytes)}</td><td>{nf(q.restored, 2)} scooter</td><td>%{nf(q.optimal_pct, 0)}</td></tr>;
                })}</tbody>
              </table>
            </div>
          </section>
          <section>
            <h2>Filo büyüdükçe</h2>
            <div className="scroll">
              <table>
                <thead><tr><th>Scooter</th><th>Aday</th><th>Matris</th><th>Greedy</th><th>Süre / bellek</th><th>Dynamic Programming</th><th>Süre / bellek</th></tr></thead>
                <tbody>{d.plan.map((r) => (
                  <tr key={r.n}><td>{nf(r.n)}</td><td>{nf(r.K)}</td><td>{nf(r.matrix_ms, 0)} ms</td><td>{nf(r.greedy.restored)} scooter, {nf(r.greedy.drive_min)} dk</td><td>{ms(r.greedy.ms)} / {bytes(r.greedy.bytes)}</td><td>{nf(r.dp.restored)} scooter, {nf(r.dp.drive_min)} dk</td><td>{ms(r.dp.ms)} / {bytes(r.dp.bytes)}</td></tr>
                ))}</tbody>
              </table>
            </div>
          </section>
          <section>
            <h2>Sıralama ve arama</h2>
            <div className="scroll">
              <table>
                <thead><tr><th>n</th><th>Merge Sort</th><th>Ek bellek</th><th>Binary Search</th><th>Linear Search</th></tr></thead>
                <tbody>{d.sort.map((r) => (
                  <tr key={r.n}><td>{nf(r.n)}</td><td>{nf(r.merge_ms, 3)} ms</td><td>{bytes(r.merge_bytes)}</td><td>{nf(r.binary_us, 3)} µs</td><td>{nf(r.linear_us, 2)} µs</td></tr>
                ))}</tbody>
              </table>
            </div>
          </section>
          <section>
            <h2>Doğruluk testleri: {d.test.tests.length - d.test.failed}/{d.test.tests.length} geçti</h2>
            <button className="ghost" onClick={rerun} disabled={busy}>{busy ? "Çalışıyor, yaklaşık 10 sn…" : "Testleri şimdi çalıştır"}</button>
            <ul className="tests">
              {d.test.tests.map((t) => <li key={t.name}><b className={t.ok ? "ok" : "bad"}>{t.ok ? "✓ Geçti" : "✕ Kaldı"}</b><span>{t.name}<small>{nf(t.cases)} durum, referans: {t.reference}</small></span></li>)}
            </ul>
          </section>
        </>
      )}
    </div>
  );
}
