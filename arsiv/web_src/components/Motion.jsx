import React, { useEffect, useRef, useState } from "react";

/* Kaydırınca görünür olan blok: IntersectionObserver ile .in sınıfı eklenir (CSS geçişleri styles.css'te). */
export function Reveal({ as: Tag = "div", className = "", delay = 0, children, ...rest }) {
  const ref = useRef(null);
  const [shown, setShown] = useState(false);
  useEffect(() => {
    const el = ref.current;
    if (!el) return;
    const io = new IntersectionObserver(
      (es) => es.forEach((e) => e.isIntersecting && (setShown(true), io.disconnect())),
      { threshold: 0.08, rootMargin: "0px 0px -40px 0px" }
    );
    io.observe(el);
    return () => io.disconnect();
  }, []);
  return (
    <Tag ref={ref} className={`reveal ${shown ? "in" : ""} ${className}`} style={{ transitionDelay: `${delay}ms` }} {...rest}>
      {children}
    </Tag>
  );
}

/* Sayı sayacı: değer değiştikçe eski değerden yenisine yumuşak geçiş (easeOutCubic). */
export function CountUp({ value, decimals = 0, duration = 900, suffix = "", prefix = "" }) {
  const [v, setV] = useState(0);
  const from = useRef(0);
  useEffect(() => {
    if (value == null || Number.isNaN(value)) return;
    const start = performance.now(), a = from.current, b = value;
    let raf;
    const tick = (t) => {
      const k = Math.min(1, (t - start) / duration);
      const e = 1 - Math.pow(1 - k, 3);
      setV(a + (b - a) * e);
      if (k < 1) raf = requestAnimationFrame(tick);
      else from.current = b;
    };
    raf = requestAnimationFrame(tick);
    return () => {
      cancelAnimationFrame(raf);
      from.current = b;
    };
  }, [value, duration]);
  if (value == null || Number.isNaN(value)) return <span>—</span>;
  return (
    <span className="tabnum">
      {prefix}
      {v.toLocaleString("tr-TR", { minimumFractionDigits: decimals, maximumFractionDigits: decimals })}
      {suffix}
    </span>
  );
}

/* Yüklenirken parlayan iskelet blok */
export function Skeleton({ h = 120, r = 12 }) {
  return <div className="skeleton" style={{ height: h, borderRadius: r }} />;
}

/* Kartta fareyi izleyen ışık efekti */
export function useSpotlight() {
  return {
    onMouseMove: (e) => {
      const r = e.currentTarget.getBoundingClientRect();
      e.currentTarget.style.setProperty("--mx", `${e.clientX - r.left}px`);
      e.currentTarget.style.setProperty("--my", `${e.clientY - r.top}px`);
    },
  };
}
