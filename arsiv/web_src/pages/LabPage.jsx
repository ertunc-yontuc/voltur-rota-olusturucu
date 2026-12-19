import React, { useEffect, useMemo, useState } from "react";
import { api, CATS, fmtBytes, fmtMs } from "../api.js";

export default function LabPage({ active }) {
  const [catalog, setCatalog] = useState(null);
  const [lab, setLab] = useState(null);
  const [busy, setBusy] = useState(false);
  const [loaded, setLoaded] = useState(false);
  const [q, setQ] = useState("");
  const [cat, setCat] = useState("all");
  const [err, setErr] = useState("");

  useEffect(() => {
    if (!active || loaded) return;
    setLoaded(true);
    api.catalog().then(setCatalog).catch((e) => setErr(e.message));
    api.result("lab").then(setLab).catch(() => {});
  }, [active, loaded]);

  const runLive = async () => {
    setBusy(true);
    setErr("");
    try {
      setLab(await api.lab());
    } catch (e) {
      setErr(e.message);
    } finally {
      setBusy(false);
    }
  };

  const byId = useMemo(() => {
    const m = {};
    (lab?.results || []).forEach((r) => (m[r.id] = m[r.id] || []).push(r));
    return m;
  }, [lab]);

  if (!loaded) return null;
  const algos = (catalog?.algorithms || []).filter(
    (a) => (cat === "all" || a.cats.split(",").includes(cat)) && (!q || (a.name + a.role).toLocaleLowerCase("tr").includes(q.toLocaleLowerCase("tr")))
  );
  const verified = (lab?.results || []).filter((r) => r.verified).length;

  return (
    <div className="stack">
      <div className="panel">
        <div className="sec-head">
          <h3>Algoritma Laboratuvarı — yönergedeki tüm algoritmalar, scooter senaryolarıyla</h3>
          <button className="chip" onClick={runLive} disabled={busy}>{busy ? "Çalışıyor…" : "Canlı çalıştır"}</button>
        </div>
        <p className="small">
          Katalogda <b>{catalog?.algorithms.length ?? "…"}</b> algoritma var. Laboratuvar her birini problemin bir alt sorusuna bağlayarak çalıştırır ve sonucu,
          bağımsız bir referansla (kaba kuvvet ya da ikinci bir yöntem) doğrular: <b>{verified}/{lab?.results.length ?? "…"}</b> girdi doğrulandı.
        </p>
        <div className="toolbar">
          <input placeholder="Ara (ör. knapsack, en yakın, bölge)…" value={q} onChange={(e) => setQ(e.target.value)} />
          <select value={cat} onChange={(e) => setCat(e.target.value)}>
            <option value="all">Tüm kategoriler</option>
            {Object.entries(CATS).map(([k, v]) => <option key={k} value={k}>{v}</option>)}
          </select>
        </div>
        {err && <div className="error">{err}</div>}
      </div>
      {Object.entries(CATS)
        .filter(([k]) => cat === "all" || cat === k)
        .map(([k, title]) => {
          const list = algos.filter((a) => a.cats.split(",")[0] === k || (cat === k && a.cats.includes(k)));
          if (!list.length) return null;
          return (
            <div className="panel" key={k}>
              <h3>{title} <small>({list.length})</small></h3>
              <table className="tbl lab">
                <thead>
                  <tr><th>Algoritma</th><th>Zaman</th><th>Bellek</th><th>Scooter problemindeki rolü</th><th>Laboratuvar sonucu</th><th>Süre</th><th>Ek bellek</th><th></th></tr>
                </thead>
                <tbody>
                  {list.map((a) => {
                    const rs = byId[a.id] || [];
                    return (
                      <tr key={a.id}>
                        <td><b>{a.name}</b><div className="muted small">{a.where}{a.cats.includes(",") ? ` · ${a.cats}` : ""}</div></td>
                        <td className="mono">{a.time}</td>
                        <td className="mono">{a.space}</td>
                        <td className="small">{a.role}</td>
                        <td className="small">
                          {rs.length ? rs.map((r, i) => <div key={i}><span className="muted">{r.scenario}</span><br />→ {r.result}</div>) : <span className="muted">—</span>}
                        </td>
                        <td>{rs.length ? fmtMs(rs[0].ms) : ""}</td>
                        <td>{rs.length ? fmtBytes(rs[0].bytes) : ""}</td>
                        <td>{rs.length ? (rs.every((r) => r.verified) ? <span className="ok">✓</span> : <span className="bad">✗</span>) : ""}</td>
                      </tr>
                    );
                  })}
                </tbody>
              </table>
            </div>
          );
        })}
    </div>
  );
}
