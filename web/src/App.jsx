import { lazy, Suspense, useCallback, useEffect, useMemo, useState } from "react";
import { COLLECT, GAZI, LOW, at, bytes, dist, fold, get, mins, ms, nf, post, stepText, toCollect } from "./api.js";
import Logo from "./components/Logo.jsx";
import MapView from "./components/MapView.jsx";
import PlaceInput from "./components/PlaceInput.jsx";

const Analysis = lazy(() => import("./pages/Analysis.jsx"));
const TABS = [["plan", "Gece rotası"], ["route", "Scootera git"], ["analysis", "Analiz"]];
const NONE = [];

const ARROWS = {
  depart: "M12 20V5M6 11l6-6 6 6",
  straight: "M12 20V5M6 11l6-6 6 6",
  right: "M6 20v-7a3 3 0 0 1 3-3h10M14 5l5 5-5 5",
  slight_right: "M8 20v-6l8-8M9 6h7v7",
  sharp_right: "M7 20V6l9 9M16 8v7H9",
  uturn: "M17 20V9a5 5 0 0 0-10 0v8M3 13l4 4 4-4",
  roundabout: "M12 21v-5M12 16a5 5 0 1 1 5-5M14 9l3 2 2-3",
  arrive: "M12 21s7-6.5 7-11a7 7 0 1 0-14 0c0 4.500 7 11 7 11zM12 12a2 2 0 1 0 0-4 2 2 0 0 0 0 4z",
};
function Turn({ type }) {
  const left = type.endsWith("left");
  return (
    <svg className="turn" viewBox="0 0 24 24" aria-hidden="true" style={left ? { transform: "scaleX(-1)" } : undefined}>
      <path d={ARROWS[left ? type.replace("left", "right") : type]} />
    </svg>
  );
}

// İstek sürerken eski sonuç ekranda kalır; yeni istek eskisini iptal eder
function useFetch(url, body, delay = 0) {
  const key = body && JSON.stringify(body);
  const [s, set] = useState({ data: null, error: null, busy: false });
  useEffect(() => {
    if (!key) return set({ data: null, error: null, busy: false });
    const c = new AbortController();
    set((p) => ({ ...p, error: null, busy: true }));
    const t = setTimeout(() => {
      post(url, JSON.parse(key), c.signal)
        .then((data) => set({ data, error: null, busy: false }))
        .catch((e) => e.name !== "AbortError" && set({ data: null, error: e.message, busy: false }));
    }, delay);
    return () => { clearTimeout(t); c.abort(); };
  }, [url, key, delay]);
  return s;
}

const Play = ({ on }) => <svg className="play" viewBox="0 0 16 16" aria-hidden="true"><path d={on ? "M3 2h4v12H3zM9 2h4v12H9z" : "M4 1.500v13l10-6.500z"} /></svg>;

// Tek seçimli bölmeli düğme
const Seg = ({ label, value, onPick, items }) => (
  <div className="seg" role="radiogroup" aria-label={label}>
    {items.map(([k, t]) => <button key={k} role="radio" aria-checked={value === k} onClick={() => onPick(k)}>{t}</button>)}
  </div>
);
const ROUTE_ALGOS = [["astar", "A*"], ["dijkstra", "Dijkstra"]];

const task = (s) => (s[5] ? "Arızalı, toplanacak" : toCollect(s) ? "Toplanacak" : "Batarya değişecek");
const asDest = (s) => ({ lat: s[3][1], lon: s[3][0], label: `Scooter ${s[0]}` });

// Arama boşsa bakım bekleyenler; doluysa numarası ya da sokağı uyan bütün scooterlar, tam numara en başta
function findScooters(scooters, text) {
  const words = fold(text).split(/\s+/).filter(Boolean);
  const hit = (s) => words.every((w) => String(s[0]).startsWith(w) || "scooter".startsWith(w) || fold(s[4] || "").includes(w));
  const exact = (s) => words.includes(String(s[0]));
  return scooters
    .filter((s) => s[6] != null && (words.length ? hit(s) : s[1] < LOW || s[5]))
    .sort((a, b) => exact(b) - exact(a) || a[6] - b[6]);
}
const TITLES = { fastest: "En hızlı", shortest: "En kısa", alternative: "Alternatif" };

function RoutePanel({ algo, setAlgo, route, dest, setDest, found, searching, option, setOption, driving, setDrive, setFocus }) {
  const r = route.data, o = r?.options[option];
  return (
    <>
      {route.error && <p className="error" role="alert">{route.error}</p>}
      {!dest && (
        <section>
          <h2>{searching ? "Bulunan scooterlar" : "Bakım bekleyen scooterlar"}</h2>
          <p className="hint">Listeden ya da haritadan bir scooter seçin; kamyonetle oraya giden en hızlı yol çizilir. Liste yakından uzağa sıralıdır.</p>
          <ul className="list scroll-y">
            {found.map((s) => (
              <li key={s[0]}>
                <button onClick={() => setDest(asDest(s))}>
                  <span className={s[1] < LOW ? "badge low" : "badge"}>%{s[1]}</span>
                  <span className="grow"><b>Scooter {s[0]}</b><small>{s[1] < LOW || s[5] ? task(s) : "Şarjı yeterli"} · {s[4] || "Adsız sokak"}</small></span>
                  <span className="num">{mins(s[6])}</span>
                </button>
              </li>
            ))}
            {!found.length && (searching ? <li className="none">Uyan scooter yok. Numara ya da sokak adı yazın.</li> : <li className="skeleton" />)}
          </ul>
        </section>
      )}
      {dest && !r && route.busy && <div className="skeleton tall" />}
      {dest && r && (
        <section className={route.busy ? "dim" : ""}>
          <div className="pick">
            <h3>Algoritma</h3>
            <Seg label="Yol arama algoritması" value={algo} onPick={setAlgo} items={ROUTE_ALGOS} />
            <p className="hint">
              {ROUTE_ALGOS.find(([k]) => k === r.engine.used)[1]} en hızlı yolu {nf(r.engine[r.engine.used].settled)} kavşağa bakarak buldu.{" "}
              {r.engine.used === "astar" ? `Dijkstra ${nf(r.engine.dijkstra.settled)}` : `A* ${nf(r.engine.astar.settled)}`} kavşağa bakardı; süre aynı çıkar.
            </p>
          </div>
          <div className="options" role="radiogroup" aria-label="Güzergâh seçenekleri">
            {r.options.map((x, i) => (
              <button key={x.id} role="radio" aria-checked={i === option} className="option" onClick={() => setOption(i)}>
                <span className="grow">
                  <b>{TITLES[x.id]}{x.also_shortest ? " ve en kısa" : ""}</b>
                  <small>{x.via ? `${x.via} üzerinden` : "Ara sokaklardan"}</small>
                </span>
                <span className="num"><strong>{mins(x.min)}</strong><small>{nf(x.km)} km</small></span>
              </button>
            ))}
          </div>
          <button className="primary" onClick={() => setDrive((d) => (driving ? 0 : d + 1))}><Play on={driving} />{driving ? "Durdur" : "Güzergâhı canlandır"}</button>
          <ol className="steps">
            {o.steps.map((s, i) => (
              <li key={i}>
                <button onClick={() => setFocus({ at: s.at[0] })}>
                  <Turn type={s.type} />
                  <span className="grow"><b>{stepText(s)}</b><small>{s.name || "Adsız yol"}</small></span>
                  <span className="num">{dist(s.m)}</span>
                </button>
              </li>
            ))}
            <li>
              <button onClick={() => setFocus({ at: r.to.at[0] })}>
                <Turn type="arrive" /><span className="grow"><b>Vardınız</b><small>{dest.label}</small></span>
              </button>
            </li>
          </ol>
          <p className="hint">Süreler yol tipine göre tahmindir, canlı trafik içermez.</p>
        </section>
      )}
    </>
  );
}

const METHOD = {
  dp: ["Dynamic Programming", "2-opt ile kısaltılır"],
  greedy: ["Greedy Nearest Neighbor", "Hep en yakına gider"],
  held_karp: ["Held–Karp", "Kesin en iyi plan"],
};

// Daha çok scooter, eşitlikte daha az sürüş
const bestPlan = (p) => p?.methods.reduce((a, b) => (b.restored > a.restored || (b.restored === a.restored && b.drive_min < a.drive_min - 0.01) ? b : a));
const chosen = (p, id) => p?.methods.find((x) => x.id === id) || bestPlan(p);

const PICK_MAX = 40;

function Picker({ scooters, threshold, picked, setPicked }) {
  const rows = useMemo(
    () => scooters.filter((s) => s[6] != null && (s[1] < threshold || s[5] || picked.includes(s[0]))).sort((a, b) => a[6] - b[6]),
    [scooters, threshold, picked]
  );
  const full = picked.length >= PICK_MAX;
  return (
    <div className="pick">
      <p className="hint">Haritada scooterlara dokunun ya da listeden işaretleyin. {full ? `En çok ${PICK_MAX} scooter seçilebilir.` : ""}</p>
      <div className="row">
        <b className="count">{picked.length} seçili</b>
        <button className="ghost" onClick={() => setPicked(rows.slice(0, 10).map((s) => s[0]))}>En yakın 10</button>
        <button className="ghost" disabled={!picked.length} onClick={() => setPicked([])}>Temizle</button>
      </div>
      <ul className="list checks">
        {rows.map((s) => {
          const on = picked.includes(s[0]);
          return (
            <li key={s[0]}>
              <label>
                <input type="checkbox" checked={on} disabled={!on && full} onChange={() => setPicked(on ? picked.filter((x) => x !== s[0]) : [...picked, s[0]])} />
                <span className={s[1] < LOW ? "badge low" : "badge"}>%{s[1]}</span>
                <span className="grow"><b>Scooter {s[0]}</b><small>{task(s)} · {s[4] || "Adsız sokak"}</small></span>
                <span className="num">{mins(s[6])}</span>
              </label>
            </li>
          );
        })}
      </ul>
    </div>
  );
}

function PlanPanel({ scooters, manual, setManual, picked, setPicked, plan, params, setParams, method, setMethod, driving, setDrive, setFocus }) {
  const p = plan.data, m = chosen(p, method), best = bestPlan(p);
  const field = (k, label, min, max, step, show) => (
    <label className="tile">
      <span>{label}</span>
      <b>{show(params[k])}</b>
      <input
        type="range" aria-label={label} aria-valuetext={show(params[k])} min={min} max={max} step={step} value={params[k]}
        style={{ "--fill": `${((params[k] - min) / (max - min)) * 100}%` }}
        onChange={(e) => setParams((q) => ({ ...q, [k]: +e.target.value }))}
      />
    </label>
  );
  return (
    <>
      <p className="hint">Kamyonet başlangıçtan çıkar, düşük bataryaları yerinde değiştirir; arızalı ya da bataryası %{COLLECT}’in altındaki scooterları toplayıp geri döner.</p>
      <div className="tiles two">
        {field("batteries", "Yedek batarya", 2, 40, 1, (v) => String(v))}
        {field("capacity", "Kasaya sığan scooter", 0, 20, 1, (v) => String(v))}
        {field("shift", "Vardiya", 30, 300, 15, mins)}
        {field("threshold", "Batarya eşiği", 10, 50, 5, (v) => `%${v}`)}
      </div>
      <div className="pick">
        <h3>Scooterlar</h3>
        <Seg label="Scooter seçimi" value={manual} onPick={setManual} items={[[false, "Otomatik"], [true, "Kendim seçeyim"]]} />
        {manual && <Picker {...{ scooters, picked, setPicked }} threshold={params.threshold} />}
      </div>
      {plan.error && <p className="error" role="alert">{plan.error}</p>}
      {!p && plan.busy && <div className="skeleton tall" />}
      {p && m && (
        <section className={plan.busy ? "dim" : ""}>
          <h3>Algoritma</h3>
          <div className="plans" role="radiogroup" aria-label="Plan algoritması">
            {["dp", "greedy", "held_karp"].map((id) => p.methods.find((x) => x.id === id)).filter(Boolean).map((x) => (
              <button key={x.id} role="radio" aria-checked={x === m} className="plan-card" onClick={() => setMethod(x.id)}>
                <b>{METHOD[x.id][0]}</b>
                {x === best && <em>Önerilen</em>}
                <span className="big">{x.restored}<i>scooter</i></span>
                <span className="meta">{x.swapped} değişim · {x.collected} toplama</span>
                <span className="meta">{mins(x.time_min)} · {nf(x.km)} km</span>
                <small>{METHOD[x.id][1]}</small>
                <small className="cost">Hesap {ms(x.runtime_ms)} · Bellek {bytes(x.memory_bytes)}</small>
              </button>
            ))}
            {p.candidates > 18 && (
              <button role="radio" aria-checked={false} className="plan-card wide" disabled>
                <b>Held–Karp</b>
                <small>Kesin en iyi planı bulur ama en çok 18 scooterla çalışır; şu an {p.candidates} aday var. {p.picked ? "Seçimi azaltın." : "Scooterları kendiniz seçerek kullanabilirsiniz."}</small>
              </button>
            )}
          </div>
          {p.picked && m.restored > 0 && m.restored < p.low && <p className="error">Seçtiğiniz {p.low - m.restored} scooter bu plana sığmadı. Yedek bataryayı, kasa kapasitesini ya da vardiyayı artırın.</p>}
          {m.restored ? (
            <button className="primary" onClick={() => setDrive((d) => (driving ? 0 : d + 1))}><Play on={driving} />{driving ? "Durdur" : "Rotayı canlandır"}</button>
          ) : (
            <p className="error">Bu süreye hiçbir scooter sığmıyor. Vardiyayı uzatın.</p>
          )}
          <p className="hint">{p.picked ? `${p.low} scooter seçtiniz.` : `${p.low} scooterın bataryası düşük, ${p.broken} scooter da arızalı.`} {mins(m.drive_min)} sürüş, {mins(m.time_min - m.drive_min)} değişim ve yükleme.</p>
          <p className="legend"><span><i /> Batarya değişir</span><span><i className="collect" /> Toplanır</span><span><i className="broken" /> Arızalı</span><span><i className="ok" /> Şarjı yeterli</span></p>
          <ol className="list">
            {m.legs.map((l, i) => (
              <li key={i}>
                <button onClick={() => setFocus({ at: l.line[l.line.length - 1] })}>
                  <span className={l.action === "collect" ? "badge collect" : "badge"}>{l.scooter < 0 ? "⌂" : i + 1}</span>
                  <span className="grow"><b>{l.scooter < 0 ? "Başlangıca dönüş" : `Scooter ${l.scooter}`}</b><small>{l.scooter < 0 ? "" : l.action === "collect" ? "Topla · " : "Bataryayı değiştir · "}{l.street || "Adsız sokak"}</small></span>
                  <span className="num">{mins(l.eta_min)}<small>{dist(l.km * 1000)}</small></span>
                </button>
              </li>
            ))}
          </ol>
        </section>
      )}
    </>
  );
}

export default function App() {
  const [tab, setTab] = useState("plan");
  const [origin, setOrigin] = useState(GAZI), [dest, setDest] = useState(null), [find, setFind] = useState("");
  const [option, setOption] = useState(0), [method, setMethod] = useState(null);
  const [params, setParams] = useState({ batteries: 20, capacity: 8, shift: 180, threshold: LOW });
  const [algo, setAlgo] = useState("astar"), [manual, setManual] = useState(false), [picked, setPicked] = useState(NONE);
  const [drive, setDrive] = useState(0), [focus, setFocus] = useState(null);
  const [locating, setLocating] = useState(false), [notice, setNotice] = useState(null);

  const fleet = useFetch("/api/fleet", useMemo(() => ({ from: at(origin) }), [origin]));
  const route = useFetch("/api/route", useMemo(() => dest && { from: at(origin), to: at(dest), algo }, [origin, dest, algo]));
  const plan = useFetch("/api/plan", useMemo(() => {
    if (tab !== "plan" || (manual && !picked.length)) return null;
    return { from: at(origin), ...params, ...(manual && { ids: picked }) };
  }, [tab, origin, params, manual, picked]), 250);
  const scooters = fleet.data?.scooters || NONE;
  const found = useMemo(() => findScooters(scooters, find), [scooters, find]);

  useEffect(() => setOption(0), [route.data]);
  useEffect(() => setDrive(0), [tab, route.data, plan.data, option, method]);

  const toggle = useCallback((id) => setPicked((q) => (q.includes(id) ? q.filter((x) => x !== id) : q.length < PICK_MAX ? [...q, id] : q)), []);
  const pickFrom = useCallback((p) => { setNotice(null); setOrigin(p); }, []);
  const pickTo = useCallback((p) => { setNotice(null); setDest(p); setFind(""); setTab("route"); }, []);

  const locate = () => {
    if (!navigator.geolocation) return setNotice("Bu tarayıcı konum paylaşmayı desteklemiyor.");
    setLocating(true);
    setNotice(null);
    navigator.geolocation.getCurrentPosition(
      async ({ coords }) => {
        const p = { lat: coords.latitude, lon: coords.longitude, label: "Konumum" };
        try {
          const f = await post("/api/fleet", { from: at(p), n: 1 });
          if (f.inside) setOrigin(p);
          else setNotice("Konumunuz Ankara haritasının dışında. Başlangıç değiştirilmedi.");
        } catch (e) {
          setNotice(e.message);
        }
        setLocating(false);
      },
      (e) => {
        setLocating(false);
        setNotice(e.code === 1 ? "Konum izni verilmedi. Başlangıcı arayarak ya da haritaya tıklayarak seçebilirsiniz." : "Konumunuz alınamadı. Başlangıcı haritadan seçebilirsiniz.");
      },
      { enableHighAccuracy: true, timeout: 10000, maximumAge: 60000 }
    );
  };

  const m = chosen(plan.data, method);
  const routes = useMemo(() => {
    if (tab === "route") return (dest && route.data?.options.map((o, i) => ({ id: i, line: o.line }))) || NONE;
    if (tab === "plan" && m?.legs.length) return [{ id: 0, line: m.legs.flatMap((l) => l.line) }];
    return NONE;
  }, [tab, dest, route.data, m]);
  const stops = useMemo(() => {
    if (tab !== "plan" || !m) return NONE;
    const by = new Map(scooters.map((s) => [s[0], s]));
    return m.legs.filter((l) => l.scooter >= 0).map((l, i) => ({ id: l.scooter, no: i + 1, collect: l.action === "collect", at: l.line[l.line.length - 1], battery: by.get(l.scooter)?.[1] ?? 0 }));
  }, [tab, m, scooters]);

  const shared = { driving: drive > 0, setDrive, setFocus };
  return (
    <div className={`app ${tab}`}>
      <aside className="panel">
        <header>
          <Logo />
          <nav>{TABS.map(([k, t]) => <button key={k} aria-current={tab === k ? "page" : undefined} onClick={() => setTab(k)}>{t}</button>)}</nav>
        </header>
        <div className="body">
          {tab === "analysis" ? (
            <Suspense fallback={<div className="skeleton tall" />}><Analysis /></Suspense>
          ) : (
            <>
              <div className="places">
                <PlaceInput kind="from" label="Başlangıç" value={origin} placeholder="Nereden?" onPick={pickFrom} />
                {tab === "route" && (
                  <div className="place">
                    <i className="dot dot-to" />
                    <input
                      aria-label="Gidilecek scooter" placeholder="Scooter no ya da sokak yazın" autoComplete="off" value={dest?.label ?? find}
                      onFocus={(e) => e.target.select()}
                      onChange={(e) => { setDest(null); setFind(e.target.value); }}
                      onKeyDown={(e) => { if (e.key === "Enter" && !dest && find.trim() && found[0]) { pickTo(asDest(found[0])); e.target.blur(); } }}
                    />
                    {(dest || find) && <button className="clear" aria-label="Scooter aramasını temizle" onClick={() => { setDest(null); setFind(""); }}>×</button>}
                  </div>
                )}
              </div>
              <div className="row">
                <button className="ghost" onClick={locate} disabled={locating}>{locating ? "Konum alınıyor…" : "Konumumu kullan"}</button>
              </div>
              {notice && <p className="error" role="alert">{notice}</p>}
              {fleet.error && <p className="error" role="alert">{fleet.error}</p>}
              {tab === "route" ? (
                <RoutePanel {...{ algo, setAlgo, route, dest, setDest: pickTo, found, searching: !!find.trim(), setOption }} option={route.data?.options[option] ? option : 0} {...shared} />
              ) : (
                <PlanPanel {...{ scooters, manual, setManual, picked, setPicked, plan, params, setParams, method, setMethod }} {...shared} />
              )}
            </>
          )}
        </div>
      </aside>
      <MapView
        origin={origin} dest={tab === "route" ? dest : null} scooters={scooters} routes={routes} active={tab === "route" ? option : 0}
        picked={tab === "plan" && manual ? picked : null} onToggle={toggle}
        stops={stops} drive={drive} focus={focus} onSelect={setOption} onFrom={pickFrom} onTo={pickTo} onDriveEnd={() => setDrive(0)}
      />
    </div>
  );
}
