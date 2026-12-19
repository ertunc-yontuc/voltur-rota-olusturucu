import React, { useEffect, useState } from "react";
import { api } from "../api.js";

export default function TestsPage({ active }) {
  const [d, setD] = useState(null);
  const [busy, setBusy] = useState(false);
  const [loaded, setLoaded] = useState(false);
  const [err, setErr] = useState("");
  useEffect(() => {
    if (!active || loaded) return;
    setLoaded(true);
    api.result("test").then(setD).catch(() => {});
  }, [active, loaded]);
  const run = async () => {
    setBusy(true);
    setErr("");
    try {
      setD(await api.test());
    } catch (e) {
      setErr(e.message);
    } finally {
      setBusy(false);
    }
  };
  if (!loaded) return null;
  const groups = {};
  (d?.tests || []).forEach((t) => (groups[t.name.split("/")[0]] = groups[t.name.split("/")[0]] || []).push(t));
  return (
    <div className="stack">
      <div className="panel">
        <div className="sec-head">
          <h3>Doğruluk testleri {d && <span className={d.failed ? "bad" : "ok"}>— {d.passed} geçti, {d.failed} başarısız</span>}</h3>
          <button className="chip" onClick={run} disabled={busy}>{busy ? "Çalışıyor… (~8 sn)" : "Testleri çalıştır"}</button>
        </div>
        <p className="small">
          Her algoritma bağımsız bir referansla karşılaştırılır: sıralamalar için sıralılık + kararlılık + permütasyon; aramalar için doğrusal arama;
          Dijkstra / A* / Bellman–Ford için Floyd–Warshall; kesin planlayıcılar için tüm alt kümeleri ve sıraları deneyen kaba kuvvet; DP'ler için ders kitabı
          örnekleri. Son test, izlenen yığın belleğinin tamamen serbest bırakıldığını (sızıntı yok) kontrol eder.
        </p>
        {err && <div className="error">{err}</div>}
      </div>
      <div className="test-grid">
        {Object.entries(groups).map(([g, list]) => (
          <div className="panel" key={g}>
            <h4>{g}</h4>
            <ul className="tests">
              {list.map((t) => (
                <li key={t.name}>
                  <span className={t.ok ? "ok" : "bad"}>{t.ok ? "✓" : "✗"}</span> <b>{t.name.split("/")[1]}</b>
                  <div className="muted small">{t.detail}</div>
                </li>
              ))}
            </ul>
          </div>
        ))}
      </div>
    </div>
  );
}
