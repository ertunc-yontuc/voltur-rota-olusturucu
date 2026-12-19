import React from "react";
import { ResponsiveContainer, LineChart, Line, XAxis, YAxis, Tooltip, Legend, CartesianGrid, BarChart, Bar } from "recharts";
import { PALETTE, fmt } from "../api.js";

/* rows: [{x, series, y}] -> recharts verisi: [{x, s1: y, s2: y}] */
export function pivot(rows, xKey, seriesKey, yKey) {
  const xs = [...new Set(rows.map((r) => r[xKey]))].sort((a, b) => a - b);
  const series = [...new Set(rows.map((r) => r[seriesKey]))];
  const data = xs.map((x) => {
    const o = { x };
    rows.filter((r) => r[xKey] === x).forEach((r) => {
      const v = r[yKey];
      if (v !== undefined && v !== null) o[r[seriesKey]] = v;
    });
    return o;
  });
  return { data, series };
}

export function SeriesChart({ rows, xKey = "n", seriesKey = "algo", yKey, log = true, yLabel, names = {}, colors = {}, height = 320, xLabel = "n (kayıt)" }) {
  const { data, series } = pivot(rows, xKey, seriesKey, yKey);
  const clean = data.map((d) => {
    const o = { ...d };
    if (log) for (const s of series) if (o[s] !== undefined && o[s] <= 0) o[s] = 1e-4;
    return o;
  });
  return (
    <ResponsiveContainer width="100%" height={height}>
      <LineChart data={clean} margin={{ top: 10, right: 20, bottom: 20, left: 10 }}>
        <CartesianGrid strokeDasharray="3 3" stroke="#eeeeee" />
        <XAxis dataKey="x" scale={log ? "log" : "auto"} domain={["auto", "auto"]} type="number" tickFormatter={(v) => fmt(v, 0)}
          label={{ value: xLabel, position: "insideBottom", offset: -10, fontSize: 12 }} ticks={data.map((d) => d.x)} />
        <YAxis scale={log ? "log" : "auto"} domain={["auto", "auto"]} allowDataOverflow tickFormatter={(v) => fmt(v, 3)}
          label={{ value: yLabel, angle: -90, position: "insideLeft", fontSize: 12 }} width={80} />
        <Tooltip formatter={(v, n) => [fmt(v, 4), names[n] || n]} labelFormatter={(l) => `n = ${fmt(l, 0)}`} />
        <Legend verticalAlign="top" formatter={(v) => names[v] || v} wrapperStyle={{ fontSize: 12, paddingBottom: 6 }} />
        {series.map((s, i) => (
          <Line key={s} dataKey={s} stroke={colors[s] || PALETTE[i % PALETTE.length]} strokeWidth={2.5} dot={{ r: 3.5, strokeWidth: 0, fill: colors[s] || PALETTE[i % PALETTE.length] }} activeDot={{ r: 6, stroke: "#fff", strokeWidth: 2 }} connectNulls isAnimationActive animationDuration={1400} animationEasing="ease-out" />
        ))}
      </LineChart>
    </ResponsiveContainer>
  );
}

export function Bars({ data, xKey, bars, height = 280, names = {}, colors = {}, yLabel }) {
  return (
    <ResponsiveContainer width="100%" height={height}>
      <BarChart data={data} margin={{ top: 10, right: 20, bottom: 30, left: 10 }}>
        <CartesianGrid strokeDasharray="3 3" stroke="#eeeeee" />
        <XAxis dataKey={xKey} tick={{ fontSize: 11 }} interval={0} />
        <YAxis tickFormatter={(v) => fmt(v, 2)} label={{ value: yLabel, angle: -90, position: "insideLeft", fontSize: 12 }} width={70} />
        <Tooltip formatter={(v, n) => [fmt(v, 3), names[n] || n]} />
        <Legend formatter={(v) => names[v] || v} wrapperStyle={{ fontSize: 12 }} />
        {bars.map((b, i) => (
          <Bar key={b} dataKey={b} fill={colors[b] || PALETTE[i % PALETTE.length]} radius={[4, 4, 0, 0]} isAnimationActive animationDuration={1200} />
        ))}
      </BarChart>
    </ResponsiveContainer>
  );
}
