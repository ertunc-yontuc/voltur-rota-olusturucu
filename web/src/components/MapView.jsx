import { useEffect, useRef, useState } from "react";
import { GAZI, LOW } from "../api.js";

// Paketlenmeden, hazır dosyasından yüklenir (bkz. copy-maplibre.mjs)
let maplibregl;
const loadLib = async () => (maplibregl ??= await import(/* @vite-ignore */ new URL("/maplibre/maplibre-gl.mjs", location.href).href));

const STYLE = "https://tiles.openfreemap.org/styles/positron";
const still = () => matchMedia("(prefers-reduced-motion: reduce)").matches || document.hidden;
const FC = (features = []) => ({ type: "FeatureCollection", features });
const line = (coordinates, properties = {}) => ({ type: "Feature", properties, geometry: { type: "LineString", coordinates } });
const point = (coordinates, properties) => ({ type: "Feature", properties, geometry: { type: "Point", coordinates } });

async function loadStyle() {
  try {
    const res = await fetch(STYLE);
    if (!res.ok) throw new Error(res.status);
    const s = await res.json();
    for (const l of s.layers) // yer adları yalnızca Türkçe
      if (l.type === "symbol" && JSON.stringify(l.layout["text-field"] || "").includes("name")) l.layout["text-field"] = ["get", "name"];
    return [s, true];
  } catch {
    return [{ version: 8, sources: {}, layers: [{ id: "bg", type: "background", paint: { "background-color": "#f2f3f0" } }] }, false];
  }
}

const RIDE = `<svg viewBox="0 0 24 24"><path d="M14 4h3l2.200 11M19 15a3 3 0 1 1-.1 0M5 15a3 3 0 1 1-.1 0M8 18h5.500c0-3 1.500-5 4.500-6"/></svg>`;
const VAN = `<svg viewBox="0 0 24 24"><path d="M2 6h12v10H2zM14 9h4l4 4v3h-8M7 18.500a2 2 0 1 1-.1 0M18 18.500a2 2 0 1 1-.1 0"/></svg>`;

function pin(kind) {
  const el = document.createElement("div");
  el.className = `pin pin-${kind}`;
  return el;
}

// Çizgi üzerinde, baştan itibaren uzaklığa göre konum veren yardımcı
function along(coords) {
  const k = Math.cos((coords[0][1] * Math.PI) / 180), acc = [0];
  for (let i = 1; i < coords.length; i++)
    acc.push(acc[i - 1] + Math.hypot((coords[i][0] - coords[i - 1][0]) * k, coords[i][1] - coords[i - 1][1]));
  return (f) => {
    const t = Math.min(1, Math.max(0, f)) * acc[acc.length - 1];
    let lo = 1, hi = acc.length - 1;
    while (lo < hi) {
      const mid = (lo + hi) >> 1;
      acc[mid] < t ? (lo = mid + 1) : (hi = mid);
    }
    const d = acc[lo] - acc[lo - 1], u = d ? (t - acc[lo - 1]) / d : 0, a = coords[lo - 1], b = coords[lo];
    return [[a[0] + u * (b[0] - a[0]), a[1] + u * (b[1] - a[1])], lo];
  };
}

/**
 * routes: [{ id, line }], active: seçili rotanın id'si, stops: gece rotasındaki duraklar
 * drive: değeri değiştikçe taşıt (van: kamyonet, yoksa scooter) seçili rotayı baştan sona gezer, focus: { at } konumuna uçar
 * picked: elle seçim açıkken seçili scooter kimlikleri (kapalıyken null); dokunulan scooter onToggle ile bildirilir
 */
export default function MapView({ origin, dest, scooters, routes, active, stops, picked, van, drive, focus, onToggle, onSelect, onFrom, onTo, onDriveEnd }) {
  const box = useRef(null), map = useRef(null), cb = useRef({});
  const marks = useRef({}), tapped = useRef(false);
  const [ready, setReady] = useState(false), [base, setBase] = useState(true);
  cb.current = { picking: !!picked, onToggle, onSelect, onFrom, onTo, onDriveEnd };

  useEffect(() => {
    let dead = false;
    Promise.all([loadStyle(), loadLib()]).then(([[style, ok]]) => {
      if (dead) return;
      setBase(ok);
      const m = new maplibregl.Map({
        container: box.current, style, center: [GAZI.lon, GAZI.lat], zoom: 14, minZoom: 9, maxZoom: 19,
        attributionControl: { compact: true, customAttribution: "© OpenStreetMap katkıcıları" },
      });
      map.current = m;
      if (import.meta.env.DEV) window.__map = m;
      m.addControl(new maplibregl.NavigationControl({ visualizePitch: true }), "bottom-right");
      m.addControl(new maplibregl.ScaleControl({ maxWidth: 110 }), "bottom-left");
      m.on("load", () => {
        for (const id of ["alt", "main", "fleet", "stops"]) m.addSource(id, { type: "geojson", data: FC() });
        const round = { "line-join": "round", "line-cap": "round" };
        const w = (a, b) => ["interpolate", ["linear"], ["zoom"], 11, a, 17, b];
        m.addLayer({ id: "alt-case", type: "line", source: "alt", layout: round, paint: { "line-color": "#fff", "line-width": w(6, 13) } });
        m.addLayer({ id: "alt", type: "line", source: "alt", layout: round, paint: { "line-color": "#8f9aa8", "line-width": w(3.5, 9) } });
        m.addLayer({ id: "main-case", type: "line", source: "main", layout: round, paint: { "line-color": "#fff", "line-width": w(7, 16) } });
        m.addLayer({ id: "main", type: "line", source: "main", layout: round, paint: { "line-color": "#000", "line-width": w(4, 11) } });
        m.addLayer({
          id: "fleet", type: "circle", source: "fleet",
          paint: {
            "circle-radius": ["interpolate", ["linear"], ["zoom"], 11, ["case", ["get", "picked"], 6, ["get", "low"], 3, 2], 16, ["case", ["get", "picked"], 11, ["get", "low"], 8, 6]],
            "circle-color": ["case", ["get", "picked"], "#276ef1", ["get", "broken"], "#8f1d16", ["get", "low"], "#e8590c", ["interpolate", ["linear"], ["get", "battery"], 25, "#6cc785", 100, "#12703a"]],
            "circle-stroke-color": "#fff", "circle-stroke-width": ["interpolate", ["linear"], ["zoom"], 11, 0.5, 15, 2],
          },
        });
        m.addLayer({ id: "stops", type: "circle", source: "stops", paint: { "circle-radius": 11, "circle-color": ["case", ["get", "collect"], "#fff", "#000"], "circle-stroke-color": ["case", ["get", "collect"], "#000", "#fff"], "circle-stroke-width": ["case", ["get", "collect"], 3, 2] } });
        if (ok)
          m.addLayer({ id: "stops-no", type: "symbol", source: "stops", layout: { "text-field": ["get", "no"], "text-font": ["Noto Sans Bold"], "text-size": 11, "text-allow-overlap": true, "text-ignore-placement": true }, paint: { "text-color": ["case", ["get", "collect"], "#000", "#fff"] } });

        const popup = new maplibregl.Popup({ closeButton: false, maxWidth: "240px", offset: 10 });
        m.on("click", (e) => {
          const r = 5, hit = m.queryRenderedFeatures([[e.point.x - r, e.point.y - r], [e.point.x + r, e.point.y + r]], { layers: ["stops", "fleet", "alt"] });
          const s = hit.find((h) => h.layer.id !== "alt");
          if (!s && hit.length) return cb.current.onSelect(hit[0].properties.id);
          if (s && cb.current.picking) {
            popup.remove();
            tapped.current = true; // haritadan seçerken kadraj oynamasın
            return cb.current.onToggle(s.properties.id);
          }
          const [lon, lat] = s ? s.geometry.coordinates : e.lngLat.toArray();
          const p = { lat, lon, label: s ? `Scooter ${s.properties.id}` : "Haritada seçilen nokta" };
          const el = document.createElement("div"), h = document.createElement("strong");
          h.textContent = s ? `${p.label} · %${s.properties.battery}` : p.label;
          el.append(h);
          for (const [text, fn] of [["Buraya git", "onTo"], ["Buradan başla", "onFrom"]]) {
            const b = document.createElement("button");
            b.textContent = text;
            b.onclick = () => { popup.remove(); cb.current[fn](p); };
            el.append(b);
          }
          popup.setLngLat([lon, lat]).setDOMContent(el).addTo(m);
        });
        for (const id of ["fleet", "stops", "alt"]) {
          m.on("mouseenter", id, () => (m.getCanvas().style.cursor = "pointer"));
          m.on("mouseleave", id, () => (m.getCanvas().style.cursor = ""));
        }
        setReady(true);
      });
    });
    return () => { dead = true; map.current?.remove(); map.current = null; };
  }, []);

  // başlangıç ve varış iğneleri
  useEffect(() => {
    if (!ready) return;
    for (const [k, p] of [["from", origin], ["to", dest]]) {
      const old = marks.current[k];
      if (!p) { old?.remove(); delete marks.current[k]; continue; }
      if (old) old.setLngLat([p.lon, p.lat]);
      else marks.current[k] = new maplibregl.Marker({ element: pin(k), anchor: k === "to" ? "bottom" : "center" }).setLngLat([p.lon, p.lat]).addTo(map.current);
    }
  }, [ready, origin, dest]);

  useEffect(() => {
    if (ready && !routes.length) map.current.easeTo({ center: [origin.lon, origin.lat], zoom: Math.max(13.5, map.current.getZoom()), duration: still() ? 0 : 900 });
  }, [ready, origin]); // eslint-disable-line

  useEffect(() => {
    if (ready) map.current.getSource("fleet").setData(FC(scooters.map((s) => point(s[3], { id: s[0], battery: s[1], low: s[1] < LOW || !!s[5], broken: !!s[5], picked: !!picked?.includes(s[0]) }))));
  }, [ready, scooters, picked]);

  useEffect(() => {
    if (ready) map.current.getSource("stops").setData(FC(stops.map((s) => point(s.at, { id: s.id, battery: s.battery, collect: s.collect, no: String(s.no) }))));
  }, [ready, stops]);

  // rota açıkken öteki scooterlar geri planda kalır
  useEffect(() => {
    if (!ready) return;
    const o = routes.length && !picked ? 0.3 : 1;
    map.current.setPaintProperty("fleet", "circle-opacity", o);
    map.current.setPaintProperty("fleet", "circle-stroke-opacity", o);
  }, [ready, routes, !picked]);

  // rota değişince bütün seçenekleri kadraja al
  useEffect(() => {
    if (!ready || !routes.length) return;
    if (tapped.current) return void (tapped.current = false);
    const b = new maplibregl.LngLatBounds();
    for (const r of routes) for (const c of r.line) b.extend(c);
    map.current.fitBounds(b, { padding: 70, maxZoom: 16.5, duration: still() ? 0 : 900 });
  }, [ready, routes]);

  // seçili rota baştan sona çizilerek belirir
  useEffect(() => {
    if (!ready) return;
    const m = map.current, r = routes.find((x) => x.id === active);
    m.getSource("alt").setData(FC(routes.filter((x) => x !== r).map((x) => line(x.line, { id: x.id }))));
    const src = m.getSource("main");
    if (!r) return void src.setData(FC());
    const full = () => src.setData(FC([line(r.line)]));
    if (still()) return full();
    const pos = along(r.line), t0 = performance.now();
    let raf = requestAnimationFrame(function step(now) {
      const u = Math.min(1, Math.max(0, (now - t0) / 900)), [p, i] = pos(1 - (1 - u) ** 3);
      if (u >= 1) return full();
      src.setData(FC([line([...r.line.slice(0, i), p])]));
      raf = requestAnimationFrame(step);
    });
    const safety = setTimeout(full, 1500);
    return () => { cancelAnimationFrame(raf); clearTimeout(safety); };
  }, [ready, routes, active]);

  // rotayı canlandırma: taşıt gider, kamera izler; kullanıcı haritaya dokunursa kamera bırakılır
  useEffect(() => {
    const r = routes.find((x) => x.id === active);
    if (!ready || !drive || !r) return;
    const m = map.current, pos = along(r.line), el = pin("ride");
    el.innerHTML = van ? VAN : RIDE;
    const ride = new maplibregl.Marker({ element: el }).setLngLat(r.line[0]).addTo(m);
    const total = Math.min(40000, Math.max(9000, r.line.length * 45));
    let follow = !matchMedia("(prefers-reduced-motion: reduce)").matches, raf, t0;
    const free = () => (follow = false);
    const evs = ["dragstart", "wheel", "touchstart"];
    evs.forEach((e) => m.on(e, free));
    if (follow) m.easeTo({ center: r.line[0], zoom: 15.5, duration: 700 });
    const start = setTimeout(() => {
      raf = requestAnimationFrame(function step(now) {
        t0 ??= now;
        const u = (now - t0) / total, [p] = pos(u);
        ride.setLngLat(p);
        if (follow) m.jumpTo({ center: p });
        if (u < 1) raf = requestAnimationFrame(step);
        else cb.current.onDriveEnd();
      });
    }, 750);
    return () => { clearTimeout(start); cancelAnimationFrame(raf); ride.remove(); evs.forEach((e) => m.off(e, free)); };
  }, [ready, drive, routes, active]);

  useEffect(() => {
    if (ready && focus) map.current.flyTo({ center: focus.at, zoom: 17, duration: still() ? 0 : 900 });
  }, [ready, focus]);

  return (
    <div className="map">
      <div ref={box} className="map-box" />
      {!base && <div className="map-note">Harita zemini yüklenemedi (internet yok). Rotalar yine çizilir.</div>}
    </div>
  );
}
