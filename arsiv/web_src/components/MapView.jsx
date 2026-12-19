import React, { useEffect, useMemo, useRef } from "react";
import { MapContainer, TileLayer, Polyline, CircleMarker, Polygon, Tooltip, Rectangle, useMap, Marker } from "react-leaflet";
import L from "leaflet";
import { C, HOME, METHOD_COLORS, METHOD_NAMES, PALETTE, batteryColor } from "../api.js";

/* Apple Haritalar'a benzeyen sade açık / koyu altlıklar (Esri Canvas, anahtar gerektirmez) + etiket katmanı */
const ESRI = "https://server.arcgisonline.com/ArcGIS/rest/services/Canvas";
export const MAP_STYLES = {
  dark: { label: "Koyu", url: `${ESRI}/World_Dark_Gray_Base/MapServer/tile/{z}/{y}/{x}`, labels: `${ESRI}/World_Dark_Gray_Reference/MapServer/tile/{z}/{y}/{x}` },
  light: { label: "Açık", url: `${ESRI}/World_Light_Gray_Base/MapServer/tile/{z}/{y}/{x}`, labels: `${ESRI}/World_Light_Gray_Reference/MapServer/tile/{z}/{y}/{x}` },
};
const ATTR = 'Altlık &copy; <a href="https://www.esri.com">Esri</a>, HERE, Garmin, &copy; OpenStreetMap katkıcıları';

const svgR = L.svg({ padding: 0.4 });

const depotIcon = L.divIcon({
  className: "",
  html: `<div class="mk-depot"><span class="ring"></span><span class="ring r2"></span><span class="sq"></span></div>`,
  iconSize: [34, 34],
  iconAnchor: [17, 17],
});
const hubIcon = L.divIcon({
  className: "",
  html: `<div class="mk-hub"><svg viewBox="0 0 24 24" width="14" height="14"><path fill="currentColor" d="M13 2 4 14h7l-1 8 9-12h-7z"/></svg></div>`,
  iconSize: [26, 26],
  iconAnchor: [13, 13],
});
const vehicleIcon = L.divIcon({
  className: "",
  html: `<div class="mk-vehicle"><span class="halo"></span><span class="core"></span></div>`,
  iconSize: [30, 30],
  iconAnchor: [15, 15],
});

function stopIcon(k, color) {
  return L.divIcon({
    className: "",
    html: `<div class="mk-stop" style="--c:${color};animation-delay:${300 + k * 55}ms">${k + 1}</div>`,
    iconSize: [24, 24],
    iconAnchor: [12, 12],
  });
}

/* Veri değişince şehir sınırlarına uçarak yaklaş */
function FlyToCity({ city }) {
  const map = useMap();
  const first = useRef(true);
  useEffect(() => {
    if (!city) return;
    const b = [[city.lat0, city.lon0], [city.lat1, city.lon1]];
    if (first.current) {
      first.current = false;
      map.flyToBounds(b, { padding: [24, 24], duration: 1.6, easeLinearity: 0.2 });
    } else map.fitBounds(b, { padding: [24, 24], animate: true });
  }, [city?.lat0, city?.lon0, city?.lat1, city?.lon1, map]);
  return null;
}

/* Rotayı SVG olarak çizip "kalemle çiziliyor" animasyonu uygular; seçili rotaya parıltı ve akan çizgi ekler */
function AnimatedRoute({ m, isSel, onSelect, stamp }) {
  const map = useMap();
  useEffect(() => {
    const color = METHOD_COLORS[m.id];
    const layers = [];
    if (isSel) layers.push(L.polyline(m.path, { renderer: svgR, color, weight: 16, opacity: 0.16, className: "route-glow", interactive: false, lineCap: "round", lineJoin: "round" }));
    const line = L.polyline(m.path, { renderer: svgR, color, weight: isSel ? 5 : 2.5, opacity: isSel ? 1 : 0.55, className: isSel ? "route sel" : "route", lineCap: "round", lineJoin: "round" });
    line.bindTooltip(`${METHOD_NAMES[m.id]} · ${m.restored} scooter · ${m.distance_km.toFixed(2)} km`, { sticky: true, className: "tt" });
    line.on("click", () => onSelect?.(m.id));
    layers.push(line);
    if (isSel) layers.push(L.polyline(m.path, { renderer: svgR, color: "#fff", weight: 2, opacity: 0.9, dashArray: "1 13", className: "route-flow", interactive: false, lineCap: "round" }));
    layers.forEach((l) => l.addTo(map));

    let t;
    const el = line.getElement();
    if (el && el.getTotalLength) {
      const len = el.getTotalLength();
      const dur = isSel ? 1700 : 1000;
      el.style.strokeDasharray = `${len}`;
      el.style.strokeDashoffset = `${len}`;
      el.getBoundingClientRect();
      el.style.transition = `stroke-dashoffset ${dur}ms cubic-bezier(.65,0,.35,1)`;
      el.style.strokeDashoffset = "0";
      t = setTimeout(() => {
        el.style.transition = "";
        el.style.strokeDasharray = "";
        el.style.strokeDashoffset = "";
      }, dur + 60);
    }
    return () => {
      clearTimeout(t);
      layers.forEach((l) => map.removeLayer(l));
    };
  }, [map, m, isSel, stamp]);
  return null;
}

/* Seçili rotada dolaşan araç; HUD'a ilerlemeyi yazar */
function Vehicle({ path, playing, hudRef, color, stamp }) {
  const map = useMap();
  useEffect(() => {
    if (!path || path.length < 2) return;
    const cum = [0];
    const kx = Math.cos((path[0][0] * Math.PI) / 180);
    for (let i = 1; i < path.length; i++) {
      const dy = (path[i][0] - path[i - 1][0]) * 111.32, dx = (path[i][1] - path[i - 1][1]) * 111.32 * kx;
      cum.push(cum[i - 1] + Math.hypot(dx, dy));
    }
    const total = cum[cum.length - 1] || 1;
    const dur = Math.min(32000, Math.max(9000, total * 1800));
    const mk = L.marker(path[0], { icon: vehicleIcon, interactive: false, zIndexOffset: 1000 }).addTo(map);
    const el = mk.getElement();
    if (el) el.style.setProperty("--c", color);
    let raf, start = null, paused = 0, seg = 1;
    const tick = (now) => {
      if (start === null) start = now - paused;
      const tt = ((now - start) % dur) / dur;
      const d = tt * total;
      if (d < cum[seg - 1]) seg = 1;
      while (seg < cum.length - 1 && cum[seg] < d) seg++;
      const a = path[seg - 1], b = path[seg], f = (d - cum[seg - 1]) / Math.max(1e-9, cum[seg] - cum[seg - 1]);
      mk.setLatLng([a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f]);
      if (hudRef?.current) {
        hudRef.current.querySelector(".hud-bar i").style.width = `${tt * 100}%`;
        hudRef.current.querySelector(".hud-txt").textContent = `${d.toLocaleString("tr-TR", { maximumFractionDigits: 1, minimumFractionDigits: 1 })} / ${total.toLocaleString("tr-TR", { maximumFractionDigits: 1, minimumFractionDigits: 1 })} km`;
      }
      raf = requestAnimationFrame(tick);
    };
    let delay;
    if (playing) delay = setTimeout(() => (raf = requestAnimationFrame(tick)), 1500);
    return () => {
      clearTimeout(delay);
      cancelAnimationFrame(raf);
      map.removeLayer(mk);
    };
  }, [map, path, playing, color, stamp]);
  return null;
}

export default function MapView({ data, layers, selected, visibleMethods, mapStyle = "dark", playing = true, hudRef, onSelect }) {
  const city = data?.city;
  const dark = mapStyle === "dark";
  const stamp = data?.total_ms;
  const scooterById = useMemo(() => {
    const m = new Map();
    (data?.scooters || []).forEach((s) => m.set(s[0], s));
    return m;
  }, [data]);

  const zones = useMemo(() => {
    if (!city) return [];
    const out = [];
    const colors = data?.analysis?.zone_coloring?.colors || [];
    for (let r = 0; r < city.zr; r++)
      for (let c = 0; c < city.zc; c++) {
        const z = r * city.zc + c;
        const la0 = city.lat0 + ((city.lat1 - city.lat0) * r) / city.zr;
        const la1 = city.lat0 + ((city.lat1 - city.lat0) * (r + 1)) / city.zr;
        const lo0 = city.lon0 + ((city.lon1 - city.lon0) * c) / city.zc;
        const lo1 = city.lon0 + ((city.lon1 - city.lon0) * (c + 1)) / city.zc;
        out.push({ z, bounds: [[la0, lo0], [la1, lo1]], color: PALETTE[(colors[z] ?? 0) % PALETTE.length] });
      }
    return out;
  }, [city, data]);

  const cands = (data?.scooters || []).filter((s) => s[6]);
  const animateCands = cands.length <= 900;
  const methods = (data?.methods || []).filter((m) => !m.skipped && m.path && visibleMethods[m.id]);
  const others = methods.filter((m) => m.id !== selected);
  const sel = methods.find((m) => m.id === selected);
  const ink = dark ? "#fff" : C.ink;

  return (
    <MapContainer center={[HOME.lat, HOME.lon]} zoom={12} className={`map ${dark ? "map-dark" : "map-light"}`} preferCanvas scrollWheelZoom={false} zoomControl={false}>
      <TileLayer key={mapStyle} attribution={ATTR} url={MAP_STYLES[mapStyle].url} maxNativeZoom={16} maxZoom={19} opacity={layers.tiles ? 1 : 0} />
      <TileLayer key={mapStyle + "-lbl"} url={MAP_STYLES[mapStyle].labels} maxNativeZoom={16} maxZoom={19} opacity={layers.tiles ? 0.9 : 0} zIndex={350} />
      <ZoomButtons />
      <FlyToCity city={city} />
      {layers.zones &&
        zones.map((z) => (
          <Rectangle key={z.z} bounds={z.bounds} pathOptions={{ color: z.color, weight: 1, fillOpacity: dark ? 0.14 : 0.1, dashArray: "4" }}>
            <Tooltip className="tt">Bölge {z.z} · ekip rengi {data?.analysis?.zone_coloring?.colors?.[z.z]}</Tooltip>
          </Rectangle>
        ))}
      {layers.streets &&
        (city?.streets || []).map((s, i) => (
          <Polyline key={i} positions={[[s[0], s[1]], [s[2], s[3]]]} pathOptions={{ color: dark ? "#8a8a8a" : "#6b6b6b", weight: 1, opacity: dark ? 0.35 : 0.3 }} interactive={false} />
        ))}
      {layers.hull && data?.analysis?.convex_hull?.polygon && (
        <Polygon positions={data.analysis.convex_hull.polygon} pathOptions={{ color: ink, weight: 1.5, dashArray: "6 6", fillColor: ink, fillOpacity: 0.035 }}>
          <Tooltip className="tt">Dışbükey örtü (QuickHull) · {data.analysis.convex_hull.area_km2.toFixed(2)} km²</Tooltip>
        </Polygon>
      )}
      {layers.scooters &&
        !layers.onlyCandidates &&
        (data?.scooters || []).map((s) =>
          !s[6] ? <CircleMarker key={s[0]} center={[s[1], s[2]]} radius={2.2} interactive={false} pathOptions={{ color: batteryColor(s[3]), weight: 0, fillOpacity: dark ? 0.5 : 0.45 }} /> : null
        )}
      {layers.scooters &&
        cands.map((s) => (
          <CircleMarker
            key={"c" + s[0] + "-" + stamp}
            center={[s[1], s[2]]}
            radius={4.5}
            renderer={animateCands ? svgR : undefined}
            pathOptions={{
              color: dark ? "#000" : "#fff",
              weight: 1.2,
              fillColor: batteryColor(s[3]),
              fillOpacity: 1,
              className: animateCands ? (s[3] < 10 ? "cand crit" : "cand") : undefined,
            }}
          >
            <Tooltip className="tt">
              Scooter #{s[0]} · batarya %{s[3]} · talep {s[4]}/10 · bölge {s[5]}
            </Tooltip>
          </CircleMarker>
        ))}
      {layers.setcover &&
        (data?.analysis?.set_cover?.centers || []).map((c, i) => (
          <CircleMarker key={"sc" + i} center={c} radius={10} renderer={svgR} pathOptions={{ color: C.teal, weight: 1.5, fillOpacity: 0.08, dashArray: "2 3", className: "spin-dash" }}>
            <Tooltip className="tt">Toplama noktası (Greedy Set Cover, {data.analysis.set_cover.radius_m} m)</Tooltip>
          </CircleMarker>
        ))}
      {others.map((m) => (
        <AnimatedRoute key={m.id} m={m} isSel={false} onSelect={onSelect} stamp={stamp} />
      ))}
      {sel && <AnimatedRoute key={"sel-" + sel.id} m={sel} isSel onSelect={onSelect} stamp={stamp} />}
      {sel &&
        sel.stops.map((id, k) => {
          const s = scooterById.get(id);
          return s ? <Marker key={"st" + id + "-" + sel.id + "-" + stamp} position={[s[1], s[2]]} icon={stopIcon(k, METHOD_COLORS[sel.id])} zIndexOffset={500} /> : null;
        })}
      {sel && <Vehicle path={sel.path} playing={playing} hudRef={hudRef} color={METHOD_COLORS[sel.id]} stamp={stamp} />}
      {data?.analysis?.closest_pair &&
        layers.closest &&
        (() => {
          const a = scooterById.get(data.analysis.closest_pair.a), b = scooterById.get(data.analysis.closest_pair.b);
          return a && b ? (
            <Polyline key={`cp-${a[0]}-${b[0]}-${stamp}`} positions={[[a[1], a[2]], [b[1], b[2]]]} pathOptions={{ color: C.red, weight: 6, opacity: 0.9 }}>
              <Tooltip permanent direction="top" className="tt">
                En yakın çift · {data.analysis.closest_pair.distance_m.toFixed(1)} m
              </Tooltip>
            </Polyline>
          ) : null;
        })()}
      {layers.hubs &&
        (data?.analysis?.max_flow?.hubs || []).map((h, i) => (
          <Marker key={"h" + i} position={[h.lat, h.lon]} icon={hubIcon}>
            <Tooltip className="tt">
              Mikro-depo {i + 1} · stok {h.stock} · max-flow ile gönderilen {h.sent}
            </Tooltip>
          </Marker>
        ))}
      {city?.depot && (
        <Marker position={[city.depot.lat, city.depot.lon]} icon={depotIcon} zIndexOffset={900}>
          <Tooltip className="tt">Ana depo · aracın çıkış ve dönüş noktası</Tooltip>
        </Marker>
      )}
    </MapContainer>
  );
}

function ZoomButtons() {
  const map = useMap();
  const ref = useRef(null);
  useEffect(() => {
    if (ref.current) {
      L.DomEvent.disableClickPropagation(ref.current);
      L.DomEvent.disableScrollPropagation(ref.current);
    }
  }, []);
  return (
    <div className="map-zoom" ref={ref}>
      <button onClick={() => map.zoomIn()} aria-label="Yakınlaştır">+</button>
      <button onClick={() => map.zoomOut()} aria-label="Uzaklaştır">−</button>
    </div>
  );
}
