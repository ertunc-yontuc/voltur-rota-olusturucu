import React, { useEffect, useRef, useState } from "react";
import MapView, { MAP_STYLES } from "../components/MapView.jsx";
import { CountUp, Reveal, useSpotlight } from "../components/Motion.jsx";
import { api, C, fmt, fmtBytes, fmtMs, HOME, METHOD_COLORS, METHOD_NAMES } from "../api.js";

const SORTS = [
  ["merge", "Merge Sort"], ["quick", "Quick Sort"], ["quick_random", "Randomized Quick Sort"], ["heap", "Heap Sort"],
  ["counting", "Counting Sort"], ["radix", "Radix Sort"], ["bucket", "Bucket Sort"], ["shell", "Shell Sort"],
  ["insertion", "Insertion Sort"], ["selection", "Selection Sort"], ["bubble", "Bubble Sort"],
];
const SEARCHES = [["binary", "Binary Search"], ["linear", "Linear Search"], ["jump", "Jump Search"], ["exponential", "Exponential Search"], ["interpolation", "Interpolation Search"]];
const ALL_METHODS = ["greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp", "held_karp", "branch_bound", "backtracking"];

const PRESETS = {
  normal: { label: "Gerçekçi gece", p: { n: 400, batteries: 30, shift: 150, maxCandidates: 0, methods: ["greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp"] } },
  exact: { label: "Kesin karşılaştırma · 16 aday", p: { n: 400, batteries: 8, shift: 50, maxCandidates: 16, methods: ALL_METHODS.filter((m) => m !== "backtracking") } },
  tiny: { label: "Geri izleme · 10 aday", p: { n: 200, batteries: 6, shift: 40, maxCandidates: 10, methods: ALL_METHODS } },
  big: { label: "Büyük filo · 5.000", p: { n: 5000, batteries: 40, shift: 180, maxCandidates: 0, methods: ["greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp"] } },
};

const DEFAULTS = {
  n: 400, seed: 42, batteries: 30, shift: 150, speed: 20, swap: 4, threshold: 25, objective: "count",
  sort: "merge", search: "binary", sp: "dijkstra", maxCandidates: 0, methods: PRESETS.normal.p.methods,
};

const LAYERS = [
  ["streets", "Yol ağı"], ["scooters", "Scooterlar"], ["onlyCandidates", "Yalnız adaylar"], ["hull", "Dışbükey örtü"],
  ["closest", "En yakın çift"], ["zones", "Bölge boyama"], ["setcover", "Toplama noktaları"], ["hubs", "Mikro-depolar"], ["tiles", "Altlık harita"],
];

const Ico = {
  scooter: (
    <svg viewBox="0 0 24 24" width="18" height="18"><circle cx="6" cy="18" r="2.6" fill="none" stroke="currentColor" strokeWidth="2" /><circle cx="18" cy="18" r="2.6" fill="none" stroke="currentColor" strokeWidth="2" /><path d="M6 18h9l3-11h3M15 7h-2" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" /></svg>
  ),
  battery: (
    <svg viewBox="0 0 24 24" width="18" height="18"><rect x="3" y="7" width="16" height="10" rx="2" fill="none" stroke="currentColor" strokeWidth="2" /><path d="M21 10v4" stroke="currentColor" strokeWidth="2" strokeLinecap="round" /><path d="M11 9l-2 3h3l-2 3" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round" /></svg>
  ),
  clock: (
    <svg viewBox="0 0 24 24" width="18" height="18"><circle cx="12" cy="12" r="8.5" fill="none" stroke="currentColor" strokeWidth="2" /><path d="M12 7.5V12l3 2" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" /></svg>
  ),
  pin: (
    <svg viewBox="0 0 24 24" width="16" height="16"><path fill="currentColor" d="M12 2a7 7 0 0 0-7 7c0 5 7 13 7 13s7-8 7-13a7 7 0 0 0-7-7zm0 9.5A2.5 2.5 0 1 1 12 6.5a2.5 2.5 0 0 1 0 5z" /></svg>
  ),
  layers: (
    <svg viewBox="0 0 24 24" width="17" height="17"><path d="M12 3 2 8l10 5 10-5-10-5zM2 13l10 5 10-5M2 17.5l10 5 10-5" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinejoin="round" /></svg>
  ),
  play: <svg viewBox="0 0 24 24" width="14" height="14"><path fill="currentColor" d="M7 4v16l13-8z" /></svg>,
  pause: <svg viewBox="0 0 24 24" width="14" height="14"><path fill="currentColor" d="M6 4h4v16H6zM14 4h4v16h-4z" /></svg>,
  arrow: <svg viewBox="0 0 24 24" width="14" height="14"><path d="M7 17 17 7M9 7h8v8" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" /></svg>,
  nav: <svg viewBox="0 0 24 24" width="18" height="18"><path fill="currentColor" d="M21 3 3 10.5l7.5 3L13.5 21z" /></svg>,
};

function TripField({ icon, label, k, p, set, min, max, step = 1, unit, square, last }) {
  return (
    <label className={`trip-field ${last ? "last" : ""}`}>
      <span className={`tf-ico ${square ? "sq" : ""}`}>{icon}</span>
      <span className="tf-body">
        <span className="tf-label">{label}</span>
        <span className="tf-row">
          <input type="number" value={p[k]} min={min} max={max} step={step} onChange={(e) => set({ ...p, [k]: e.target.value === "" ? "" : Number(e.target.value) })} />
          {unit && <em>{unit}</em>}
        </span>
      </span>
    </label>
  );
}

function Num({ label, k, p, set, min, max, step = 1, hint }) {
  return (
    <label className="fld" title={hint}>
      <span>{label}</span>
      <input type="number" value={p[k]} min={min} max={max} step={step} onChange={(e) => set({ ...p, [k]: e.target.value === "" ? "" : Number(e.target.value) })} />
    </label>
  );
}

function HeroBg() {
  /* Arka planda kendini çizen rota çizgileri ve kayan ızgara */
  const paths = [
    "M-20 420 C 120 380, 180 300, 300 310 S 520 420, 640 330 S 860 180, 1000 220",
    "M-20 160 C 140 200, 220 120, 360 150 S 560 260, 700 200 S 880 80, 1000 110",
    "M60 600 C 140 520, 260 540, 340 460 S 520 380, 600 420 S 820 520, 1000 470",
  ];
  return (
    <div className="hero-bg" aria-hidden>
      <div className="hero-grid-lines" />
      <div className="hero-glow g1" />
      <div className="hero-glow g2" />
      <svg viewBox="0 0 1000 600" preserveAspectRatio="none">
        {paths.map((d, i) => (
          <path key={i} d={d} className="hb-path" style={{ animationDelay: `${i * 1.3}s` }} />
        ))}
      </svg>
    </div>
  );
}

export default function PlanPage() {
  const [p, setP] = useState(DEFAULTS);
  const [data, setData] = useState(null);
  const [err, setErr] = useState("");
  const [busy, setBusy] = useState(false);
  const [adv, setAdv] = useState(false);
  const [selected, setSelected] = useState("greedy_nn");
  const [visible, setVisible] = useState(Object.fromEntries(ALL_METHODS.map((m) => [m, true])));
  const [layers, setLayers] = useState({ tiles: true, streets: false, scooters: true, onlyCandidates: false, hull: true, zones: false, setcover: false, hubs: false, closest: true });
  const [mapStyle, setMapStyle] = useState("dark");
  const [showLayers, setShowLayers] = useState(false);
  const [playing, setPlaying] = useState(true);
  const hudRef = useRef(null);
  const spot = useSpotlight();

  const run = async (params = p) => {
    setBusy(true);
    setErr("");
    try {
      const d = await api.plan(params);
      setData(d);
      const ok = d.methods.filter((m) => !m.skipped);
      if (ok.length) setSelected([...ok].sort((a, b) => b.value - a.value || a.distance_km - b.distance_km)[0].id);
    } catch (e) {
      setErr(e.message);
    } finally {
      setBusy(false);
    }
  };
  useEffect(() => {
    run();
  }, []);

  const applyPreset = (key) => {
    const np = { ...p, ...PRESETS[key].p };
    setP(np);
    run(np);
  };
  const toggleMethod = (m) => setP({ ...p, methods: p.methods.includes(m) ? p.methods.filter((x) => x !== m) : [...p.methods, m] });

  const ran = (data?.methods || []).filter((m) => !m.skipped);
  const bestV = Math.max(0, ...ran.map((m) => m.value));
  const bestD = Math.min(Infinity, ...ran.filter((m) => m.value === bestV).map((m) => m.distance_km));
  const exactRef = ran.find((m) => m.exact && m.complete);
  const sel = ran.find((m) => m.id === selected);
  const a = data?.analysis;
  const pl = data?.pipeline;
  const B = data?.params?.batteries ?? p.batteries;
  const city = data?.city;
  const appleUrl = city
    ? `https://maps.apple.com/frame?center=${((city.lat0 + city.lat1) / 2).toFixed(6)}%2C${((city.lon0 + city.lon1) / 2).toFixed(6)}&span=${(city.lat1 - city.lat0).toFixed(6)}%2C${(city.lon1 - city.lon0).toFixed(6)}`
    : `https://maps.apple.com/frame?center=${HOME.lat}%2C${HOME.lon}&span=0.03%2C0.05`;

  return (
    <>
      <section className="hero">
        <HeroBg />
        <div className="container hero-layout">
          <div className="hero-left">
            <div className="loc-chip fu" style={{ "--i": 0 }}>
              {Ico.pin}
              <b>{HOME.name}</b>
              <span>{HOME.place}</span>
            </div>
            <h1 className="fu" style={{ "--i": 1 }}>
              Bu gece hangi scooterlar <span className="hl">yeniden yola</span> çıkacak?
            </h1>
            <p className="lead fu" style={{ "--i": 2 }}>
              Sınırlı yedek batarya ve vardiya süresiyle en çok scooteru, en kısa rotayla kurtarın. Sıralama, arama, açgözlü, DP ve graf algoritmaları C çekirdeğinde yarışır.
            </p>

            <div className="trip fu" style={{ "--i": 3 }}>
              <span className="trip-line" />
              <TripField icon={Ico.scooter} label="Filodaki scooter" k="n" p={p} set={setP} min={10} max={50000} unit="adet" />
              <TripField icon={Ico.battery} label="Araçtaki yedek batarya" k="batteries" p={p} set={setP} min={1} max={200} unit="adet" square />
              <TripField icon={Ico.clock} label="Vardiya süresi" k="shift" p={p} set={setP} min={10} max={1440} unit="dk" last />
              <span className="trip-nav">{Ico.nav}</span>
            </div>

            <div className="cta-row fu" style={{ "--i": 4 }}>
              <button className="btn btn-white lg shine" onClick={() => run()} disabled={busy}>
                {busy ? (
                  <>
                    <span className="spinner" /> Hesaplanıyor
                  </>
                ) : (
                  "Rotayı planla"
                )}
              </button>
              <button className="link-u" onClick={() => setAdv(!adv)}>
                {adv ? "Gelişmiş ayarları gizle" : "Gelişmiş ayarlar ve algoritmalar"}
              </button>
            </div>

            <div className="preset-row fu" style={{ "--i": 5 }}>
              {Object.entries(PRESETS).map(([k, v]) => (
                <button key={k} className="pill ghost" onClick={() => applyPreset(k)} disabled={busy}>
                  {v.label}
                </button>
              ))}
            </div>
            {err && <div className="alert">{err}</div>}

            <div className={`adv ${adv ? "open" : ""}`}>
              <div className="adv-inner">
                <div className="adv-grid">
                  <Num label="Araç hızı (km/sa)" k="speed" p={p} set={setP} min={1} max={120} />
                  <Num label="Değişim süresi (dk)" k="swap" p={p} set={setP} min={0} max={60} step={0.5} />
                  <Num label="Batarya eşiği (%)" k="threshold" p={p} set={setP} min={1} max={100} hint="Bu yüzdenin altındakiler aday" />
                  <Num label="Kesin yöntem aday sınırı" k="maxCandidates" p={p} set={setP} min={0} max={5000} hint="0 = tüm adaylar; >0 ise depoya en yakın N aday" />
                  <Num label="Tohum (seed)" k="seed" p={p} set={setP} min={0} />
                  <label className="fld">
                    <span>Amaç</span>
                    <select value={p.objective} onChange={(e) => setP({ ...p, objective: e.target.value })}>
                      <option value="count">Scooter sayısı → yol</option>
                      <option value="demand">Talep ağırlıklı → yol</option>
                    </select>
                  </label>
                  <label className="fld">
                    <span>1 · Sıralama</span>
                    <select value={p.sort} onChange={(e) => setP({ ...p, sort: e.target.value })}>
                      {SORTS.map(([v, l]) => <option key={v} value={v}>{l}</option>)}
                    </select>
                  </label>
                  <label className="fld">
                    <span>2 · Arama</span>
                    <select value={p.search} onChange={(e) => setP({ ...p, search: e.target.value })}>
                      {SEARCHES.map(([v, l]) => <option key={v} value={v}>{l}</option>)}
                    </select>
                  </label>
                  <label className="fld">
                    <span>3 · En kısa yol</span>
                    <select value={p.sp} onChange={(e) => setP({ ...p, sp: e.target.value })}>
                      <option value="dijkstra">Dijkstra</option>
                      <option value="bellman_ford">Bellman–Ford</option>
                    </select>
                  </label>
                </div>
                <div className="adv-label">4 · Seçim + rota yöntemleri</div>
                <div className="method-toggles">
                  {ALL_METHODS.map((m) => (
                    <button key={m} className={`mt ${p.methods.includes(m) ? "on" : ""}`} style={{ "--c": METHOD_COLORS[m] }} onClick={() => toggleMethod(m)}>
                      <i /> {METHOD_NAMES[m]}
                    </button>
                  ))}
                </div>
              </div>
            </div>
          </div>

          <div className="hero-right fu" style={{ "--i": 2 }}>
            <div className={`map-card ${busy ? "is-busy" : ""}`}>
              <MapView data={data} layers={layers} selected={selected} visibleMethods={visible} mapStyle={mapStyle} playing={playing} hudRef={hudRef} onSelect={setSelected} />

              <div className="mc-top">
                <div className="seg">
                  {Object.entries(MAP_STYLES).map(([k, v]) => (
                    <button key={k} className={mapStyle === k ? "on" : ""} onClick={() => setMapStyle(k)}>
                      {v.label}
                    </button>
                  ))}
                </div>
                <a className="pill glass" href={appleUrl} target="_blank" rel="noreferrer">
                  Apple Haritalar'da aç {Ico.arrow}
                </a>
                <div className="spacer" />
                <button className={`icon-btn glass ${showLayers ? "on" : ""}`} onClick={() => setShowLayers(!showLayers)} title="Katmanlar">
                  {Ico.layers}
                </button>
              </div>
              <div className={`layer-pop glass ${showLayers ? "open" : ""}`}>
                {LAYERS.map(([k, l], i) => (
                  <button key={k} className={`chip-t ${layers[k] ? "on" : ""}`} style={{ "--i": i }} onClick={() => setLayers({ ...layers, [k]: !layers[k] })}>
                    {l}
                  </button>
                ))}
                <div className="legend">
                  <span><i style={{ background: C.red }} />&lt;%10</span>
                  <span><i style={{ background: C.orange }} />%10–25</span>
                  <span><i style={{ background: C.yellow }} />%25–50</span>
                  <span><i style={{ background: C.green }} />&gt;%50</span>
                </div>
              </div>

              {sel && (
                <div className="hud glass" ref={hudRef} key={sel.id + (data?.total_ms ?? "")}>
                  <button className="hud-play" onClick={() => setPlaying(!playing)} title={playing ? "Duraklat" : "Oynat"}>
                    {playing ? Ico.pause : Ico.play}
                  </button>
                  <div className="hud-main">
                    <div className="hud-title">
                      <i style={{ background: METHOD_COLORS[sel.id] }} /> {METHOD_NAMES[sel.id]}
                    </div>
                    <div className="hud-bar">
                      <i style={{ background: METHOD_COLORS[sel.id] }} />
                    </div>
                  </div>
                  <div className="hud-txt">0,0 km</div>
                </div>
              )}

              {busy && (
                <div className="radar">
                  <div className="radar-ring" />
                  <div className="radar-ring r2" />
                  <div className="radar-ring r3" />
                  <span>C çekirdeği rotaları hesaplıyor…</span>
                </div>
              )}
            </div>
          </div>
        </div>

        {data && (
          <div className="container"><div className="kpis">
            {[
              { l: "Kurtarılan scooter", v: sel?.restored, d: 0, s: ` / ${B}`, bar: sel ? sel.restored / B : 0 },
              { l: "Toplam rota", v: sel?.distance_km, d: 2, s: " km" },
              { l: "Vardiya kullanımı", v: sel?.time_min, d: 0, s: ` / ${data.params.shift_min} dk`, bar: sel ? sel.time_min / data.params.shift_min : 0 },
              { l: "Aday scooter", v: pl?.candidates, d: 0, s: ` / ${fmt(data.params.n, 0)}` },
              { l: "Toplam hesaplama", v: data.total_ms, d: 1, s: " ms" },
            ].map((k, i) => (
              <div className="kpi" key={k.l} style={{ "--i": i }}>
                <div className="kpi-l">{k.l}</div>
                <div className="kpi-v">
                  <CountUp value={k.v} decimals={k.d} />
                  <small>{k.s}</small>
                </div>
                {k.bar !== undefined && (
                  <div className="kpi-bar">
                    <i style={{ width: `${Math.min(100, k.bar * 100)}%`, background: METHOD_COLORS[selected] }} />
                  </div>
                )}
              </div>
            ))}
          </div></div>
        )}
      </section>

      {data && (
        <section className="sec">
          <div className="container">
            <Reveal className="sec-title">
              <h2>Yöntemleri karşılaştırın</h2>
              <p>
                Aynı gece, aynı {pl.candidates} aday, aynı {B} batarya. Bir karta dokunun: rotası haritada çizilir ve araç durakları sırayla dolaşır.
              </p>
            </Reveal>
            <div className="method-grid">
              {data.methods.map((m, i) => {
                const isBest = !m.skipped && m.value === bestV && m.distance_km === bestD;
                const lost = exactRef && !m.skipped ? exactRef.value - m.value : 0;
                const extra = exactRef && !m.skipped ? ((m.distance_km - exactRef.distance_km) / exactRef.distance_km) * 100 : 0;
                const gap = exactRef && !m.skipped ? (lost > 1e-9 ? `−${fmt(lost)} scooter` : extra > 0.05 ? `+%${fmt(extra, 1)} yol` : "optimum") : null;
                return (
                  <Reveal key={m.id} delay={i * 70}>
                    <div
                      className={`mcard ${m.id === selected ? "sel" : ""} ${m.skipped ? "skip" : ""}`}
                      style={{ "--c": METHOD_COLORS[m.id] }}
                      onClick={() => !m.skipped && (setSelected(m.id), window.scrollTo({ top: 0, behavior: "smooth" }))}
                      {...spot}
                    >
                      <div className="mc-head">
                        <span className="mc-dot" />
                        <span className="pill tiny">{m.approach}</span>
                        {isBest && <span className="pill tiny best">En iyi</span>}
                        {!m.skipped && (
                          <label className="mc-vis" onClick={(e) => e.stopPropagation()} title="Haritada göster">
                            <input type="checkbox" checked={!!visible[m.id]} onChange={() => setVisible({ ...visible, [m.id]: !visible[m.id] })} />
                            <span />
                          </label>
                        )}
                      </div>
                      <h3>{m.name}</h3>
                      <div className="mono muted">{m.time_complexity}</div>
                      {m.skipped ? (
                        <p className="muted small">{m.reason}</p>
                      ) : (
                        <>
                          <div className="mc-big">
                            <CountUp value={m.restored} />
                            <small> / {B} scooter</small>
                          </div>
                          <div className="mc-bar">
                            <i style={{ width: `${(m.restored / B) * 100}%` }} />
                          </div>
                          <dl className="mc-stats">
                            <div><dt>Rota</dt><dd>{fmt(m.distance_km)} km</dd></div>
                            <div><dt>Süre</dt><dd>{fmt(m.time_min, 0)} dk {m.feasible ? "" : "⚠"}</dd></div>
                            <div><dt>Çalışma</dt><dd>{fmtMs(m.runtime_ms)}</dd></div>
                            <div><dt>Bellek</dt><dd>{fmtBytes(m.memory_bytes)}</dd></div>
                          </dl>
                          {gap && <div className={`mc-gap ${gap === "optimum" ? "ok" : ""}`}>Optimuma göre: {gap}</div>}
                        </>
                      )}
                    </div>
                  </Reveal>
                );
              })}
            </div>
          </div>
        </section>
      )}

      {data && (
        <section className="sec gray">
          <div className="container">
            <Reveal className="sec-title">
              <h2>Planın arkasındaki algoritmalar</h2>
              <p>Her planlama isteğinde aynı veri üzerinde çalışan sıralama, arama, graf, böl-yönet ve akış algoritmaları.</p>
            </Reveal>
            <div className="info-grid">
              <Reveal delay={0}>
                <div className="icard" {...spot}>
                  <div className="ic-num">01</div>
                  <h4>İşlem hattı</h4>
                  <ul className="kv">
                    <li><span>{pl.sort.algo} sıralama</span><b>{fmtMs(pl.sort.ms)} · {fmt(pl.sort.comparisons, 0)} karş.</b></li>
                    <li><span>{pl.search.algo} arama</span><b>{pl.search.probes} yoklama {pl.search.verified ? "✓" : "✗"}</b></li>
                    <li><span>{pl.shortest_path.algo}</span><b>{fmtMs(pl.shortest_path.ms)} · {pl.shortest_path.sources} kaynak</b></li>
                    <li><span>Yol ağı</span><b>{fmt(city.nodes, 0)} kavşak · {fmt(city.edges, 0)} sokak</b></li>
                  </ul>
                </div>
              </Reveal>
              {a?.network && (
                <Reveal delay={80}>
                  <div className="icard" {...spot}>
                    <div className="ic-num">02</div>
                    <h4>Graf analizi</h4>
                    <ul className="kv">
                      <li><span>BFS erişim / DFS bileşen</span><b>{a.network.bfs_reachable} / {a.network.dfs_components}</b></li>
                      <li><span>A* vs Dijkstra düğüm</span><b>{a.network.astar_settled} vs {a.network.dijkstra_settled}</b></li>
                      <li><span>Negatif enerji kenarı</span><b>{a.network.negative_energy_arcs} · Bellman–Ford</b></li>
                      <li><span>MST Kruskal = Prim</span><b>{fmt(a.network.mst_km)} km {a.network.mst_agree ? "✓" : "✗"}</b></li>
                    </ul>
                  </div>
                </Reveal>
              )}
              {a && (
                <Reveal delay={160}>
                  <div className="icard" {...spot}>
                    <div className="ic-num">03</div>
                    <h4>Böl ve yönet · açgözlü</h4>
                    <ul className="kv">
                      {a.convex_hull && <li><span>Dışbükey örtü</span><b>{a.convex_hull.vertices} köşe · {fmt(a.convex_hull.area_km2)} km²</b></li>}
                      {a.closest_pair && <li><span>En yakın çift</span><b>{fmt(a.closest_pair.distance_m, 1)} m</b></li>}
                      <li><span>Medyan batarya</span><b>%{a.zones.battery_median}</b></li>
                      {a.set_cover && <li><span>Toplama noktası</span><b>{a.set_cover.points}</b></li>}
                    </ul>
                  </div>
                </Reveal>
              )}
              {a && (
                <Reveal delay={240}>
                  <div className="icard" {...spot}>
                    <div className="ic-num">04</div>
                    <h4>Operasyon kararları</h4>
                    <ul className="kv">
                      <li><span>Max-flow (FF = EK)</span><b>{a.max_flow.max_flow} / {a.max_flow.demand} {a.max_flow.agree ? "✓" : "✗"}</b></li>
                      <li><span>Bölge boyama</span><b>{a.zone_coloring.backtracking_colors} ekip / gece</b></li>
                      {a.min_shift && <li><span>{a.min_shift.target} batarya için min. vardiya</span><b>{a.min_shift.minutes < 0 ? "mümkün değil" : `${a.min_shift.minutes} dk`}</b></li>}
                      <li><span>K-way merge</span><b>{fmtMs(a.zones.kway_heap_ms)} {a.zones.kway_sorted ? "✓" : "✗"}</b></li>
                    </ul>
                  </div>
                </Reveal>
              )}
            </div>

            {data?.similarity?.length > 0 && (
              <Reveal className="card-white">
                <h3>Rota benzerliği</h3>
                <p className="muted small">{METHOD_NAMES[data.similarity[0].a]} referans alınarak · LCS · Edit Distance · Counting Inversions</p>
                <div className="sim-list">
                  {data.similarity.map((s, i) => {
                    const pct = s.max_inversions ? (100 * s.inversions) / s.max_inversions : 0;
                    return (
                      <div className="sim" key={s.b} style={{ "--c": METHOD_COLORS[s.b], "--i": i }}>
                        <div className="sim-name"><i /> {METHOD_NAMES[s.b]}</div>
                        <div className="sim-vals">
                          <span><b>{s.common}</b> ortak durak</span>
                          <span>LCS <b>{s.lcs ?? "—"}</b></span>
                          <span>Edit <b>{s.edit_distance ?? "—"}</b></span>
                          <span>Sıra farkı <b>%{fmt(pct, 0)}</b></span>
                        </div>
                        <div className="sim-bar"><i style={{ width: `${pct}%` }} /></div>
                      </div>
                    );
                  })}
                </div>
              </Reveal>
            )}
          </div>
        </section>
      )}
    </>
  );
}
