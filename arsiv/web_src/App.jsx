import React, { useEffect, useLayoutEffect, useRef, useState } from "react";
import PlanPage from "./pages/PlanPage.jsx";
import BenchPage from "./pages/BenchPage.jsx";
import QualityPage from "./pages/QualityPage.jsx";
import LabPage from "./pages/LabPage.jsx";
import TestsPage from "./pages/TestsPage.jsx";

const TABS = [
  { id: "plan", label: "Planlama", el: PlanPage },
  { id: "quality", label: "Kesin vs Yaklaşık", el: QualityPage, eyebrow: "Çözüm kalitesi", title: "Kesin optimum mu, hızlı tahmin mi?", text: "Aynı alt problem yedi yöntemle, 120 rastgele gecede çözüldü. Held–Karp ve Branch & Bound kesin optimumu verir; açgözlü ve DP sezgiselleri mikro saniyelerde yaklaşır." },
  { id: "bench", label: "Performans", el: BenchPage, eyebrow: "Deneysel analiz", title: "100'den 50.000 kayda: algoritmalar nasıl ölçekleniyor?", text: "Çalışma süresi, karşılaştırma sayısı ve ek bellek log-log grafiklerde. Eğim, karmaşıklığın üssünü gösterir." },
  { id: "lab", label: "Laboratuvar", el: LabPage, eyebrow: "88 algoritma", title: "Her algoritma, scooter probleminin bir sorusunu yanıtlıyor", text: "Arama, sıralama, böl-yönet, açgözlü, dinamik programlama, graf ve geri izleme: her biri bağımsız bir referansla doğrulandı." },
  { id: "tests", label: "Testler", el: TestsPage, eyebrow: "Doğruluk", title: "Her sonuç, bağımsız bir yöntemle kontrol ediliyor", text: "Kaba kuvvet, ikinci bir algoritma ya da ders kitabı örnekleriyle 80 rastgele test. Son test bellek sızıntısı olmadığını doğrular." },
];

export default function App() {
  const [tab, setTab] = useState("plan");
  const [scrolled, setScrolled] = useState(false);
  const [ind, setInd] = useState({ left: 0, width: 0 });
  const refs = useRef({});

  useLayoutEffect(() => {
    const place = () => {
      const el = refs.current[tab];
      if (el) setInd({ left: el.offsetLeft, width: el.offsetWidth });
    };
    place();
    window.addEventListener("resize", place);
    document.fonts?.ready.then(place);
    return () => window.removeEventListener("resize", place);
  }, [tab]);

  useEffect(() => {
    const on = () => setScrolled(window.scrollY > 8);
    window.addEventListener("scroll", on, { passive: true });
    return () => window.removeEventListener("scroll", on);
  }, []);

  const go = (id) => {
    setTab(id);
    window.scrollTo({ top: 0, behavior: "smooth" });
  };

  return (
    <div className="app">
      <header className={`nav ${scrolled ? "scrolled" : ""}`}>
        <div className="nav-inner">
          <a className="wordmark" onClick={() => go("plan")}>
            <span className="wm-dot" />
            Gece<span className="wm-thin">Batarya</span>
          </a>
          <nav className="nav-tabs">
            <span className="nav-ind" style={{ transform: `translateX(${ind.left}px)`, width: ind.width }} />
            {TABS.map((t) => (
              <button key={t.id} ref={(el) => (refs.current[t.id] = el)} className={tab === t.id ? "nt active" : "nt"} onClick={() => go(t.id)}>
                {t.label}
              </button>
            ))}
          </nav>
          <div className="nav-right">
            <span className="pill ghost sm">BMT317</span>
            <span className="pill light sm">C + React</span>
          </div>
        </div>
      </header>
      <main>
        {TABS.map((t) => (
          <div key={t.id} style={{ display: tab === t.id ? "block" : "none" }} className={`page ${tab === t.id ? "page-in" : ""}`}>
            {t.title ? (
              <>
                <section className="page-hero">
                  <div className="hero-bg" aria-hidden>
                    <div className="hero-grid-lines" />
                    <div className="hero-glow g1" />
                    <div className="hero-glow g2" />
                  </div>
                  <div className="container">
                    <div className="eyebrow fu" style={{ "--i": 0 }}><i /> {t.eyebrow}</div>
                    <h1 className="fu" style={{ "--i": 1 }}>{t.title}</h1>
                    <p className="fu" style={{ "--i": 2 }}>{t.text}</p>
                  </div>
                </section>
                <div className="page-body">
                  <div className="container">
                    <t.el active={tab === t.id} />
                  </div>
                </div>
              </>
            ) : (
              <t.el active={tab === t.id} />
            )}
          </div>
        ))}
      </main>
      <footer className="footer">
        <div className="footer-inner">
          <div className="wordmark sm">
            <span className="wm-dot" />
            Gece<span className="wm-thin">Batarya</span>
          </div>
          <p>BMT317 Algoritmalar Dönem Projesi · Paylaşımlı e-scooter gece batarya değişim planlaması</p>
          <p className="muted">Harita altlığı © Esri, © OpenStreetMap katkıcıları · Örnek konum: Gazi Üniversitesi, Ankara</p>
        </div>
      </footer>
    </div>
  );
}
