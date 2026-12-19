import React, { useEffect, useState } from "react";
import { api, fmt, fmtMs, METHOD_COLORS, METHOD_NAMES } from "../api.js";
import { SeriesChart } from "../components/Charts.jsx";

export default function QualityPage({ active }) {
  const [d, setD] = useState(null);
  const [busy, setBusy] = useState(false);
  const [loaded, setLoaded] = useState(false);
  const [err, setErr] = useState("");
  useEffect(() => {
    if (!active || loaded) return;
    setLoaded(true);
    api.result("bench_quality").then(setD).catch((e) => setErr(e.message));
  }, [active, loaded]);
  const rerun = async () => {
    setBusy(true);
    setErr("");
    try {
      setD(await api.bench("quality"));
    } catch (e) {
      setErr(e.message);
    } finally {
      setBusy(false);
    }
  };
  if (!loaded) return null;
  const rows = d?.rows || [];
  const Ks = [...new Set(rows.map((r) => r.K))];
  const algos = [...new Set(rows.map((r) => r.algo))];
  const withGap = rows.map((r) => {
    const opt = rows.find((x) => x.K === r.K && x.algo === "held_karp");
    return { ...r, restored_gap: opt ? opt.avg_restored - r.avg_restored : 0, dist_gap: opt ? ((r.avg_distance_km - opt.avg_distance_km) / opt.avg_distance_km) * 100 : 0 };
  });

  return (
    <div className="stack">
      <div className="panel">
        <div className="sec-head">
          <h3>Kesin vs yaklaşık çözüm kalitesi — aynı alt problem, 7 farklı yöntem</h3>
          <button className="chip" onClick={rerun} disabled={busy}>{busy ? "Çalışıyor…" : "Yeniden ölç"}</button>
        </div>
        <p className="small">
          Her K (aday sayısı) için {rows[0]?.instances ?? 20} rastgele gece örneği: 200 scooterlık filo, depoya en yakın K aday, <b>B = 8 batarya</b>, <b>45 dk vardiya</b>
          (süre kısıtı bağlayıcı). Held–Karp ve Branch & Bound kesin optimumu verir; Backtracking budamasız olduğu için yalnızca K ≤ 10'da çalıştırılır.
          Optimal oran = hem kurtarılan sayı hem toplam yol optimuma eşit olan örneklerin yüzdesi.
        </p>
        {err && <div className="error">{err}</div>}
      </div>
      {d && (
        <>
          <div className="grid-charts">
            <div className="panel"><h4>Ortalama kurtarılan scooter</h4><SeriesChart rows={rows} xKey="K" yKey="avg_restored" log={false} names={METHOD_NAMES} colors={METHOD_COLORS} yLabel="scooter" xLabel="K (aday)" /></div>
            <div className="panel"><h4>Ortalama toplam yol (km)</h4><SeriesChart rows={rows} xKey="K" yKey="avg_distance_km" log={false} names={METHOD_NAMES} colors={METHOD_COLORS} yLabel="km" xLabel="K (aday)" /></div>
            <div className="panel"><h4>Çalışma süresi (log) — üstel büyüme</h4><SeriesChart rows={rows} xKey="K" yKey="avg_ms" names={METHOD_NAMES} colors={METHOD_COLORS} yLabel="ms" xLabel="K (aday)" /></div>
            <div className="panel"><h4>Optimal çözümü bulma oranı (%)</h4><SeriesChart rows={rows} xKey="K" yKey="optimal_rate" log={false} names={METHOD_NAMES} colors={METHOD_COLORS} yLabel="%" xLabel="K (aday)" /></div>
          </div>
          <div className="panel">
            <h3>Ayrıntılı tablo</h3>
            <table className="tbl compact">
              <thead>
                <tr><th>Yöntem</th>{Ks.map((k) => <th key={k}>K = {k}<br /><small>kurtarılan · km · süre · optimal %</small></th>)}</tr>
              </thead>
              <tbody>
                {algos.map((a) => (
                  <tr key={a}>
                    <td><i className="dot" style={{ background: METHOD_COLORS[a] }} /> {METHOD_NAMES[a]}</td>
                    {Ks.map((k) => {
                      const r = withGap.find((x) => x.K === k && x.algo === a);
                      return (
                        <td key={k} className={r && r.optimal_rate === 100 ? "best" : ""}>
                          {r ? <>{fmt(r.avg_restored)} · {fmt(r.avg_distance_km)} · {fmtMs(r.avg_ms)} · %{fmt(r.optimal_rate, 0)}{r.restored_gap > 0 && <div className="muted small">−{fmt(r.restored_gap)} scooter, yol +%{fmt(r.dist_gap, 1)}</div>}</> : "—"}
                        </td>
                      );
                    })}
                  </tr>
                ))}
              </tbody>
            </table>
            <p className="small muted">
              Yorum: Açgözlü yöntemler mikro saniyeler içinde çalışır ama optimumdan ortalama 0,1–0,6 scooter eksik ve %5–20 daha uzun yol bulur. Held–Karp'ın süresi
              2^K ile büyür (her +2 adayda 2,5–4 kat). Bu deneyde B&B, Held–Karp'tan yavaş kaldı ama yalnızca O(K) bellek kullanır; Held–Karp'ın tablosu O(2^K·K)'dır.
            </p>
          </div>
        </>
      )}
    </div>
  );
}
