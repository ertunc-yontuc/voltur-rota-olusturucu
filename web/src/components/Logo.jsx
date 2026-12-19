// Voltur logosu: sağ kolu şimşek olan V, aynı zamanda iki durak arasında çizilen bir rota.
const V = "M10 12 L20 37 L30.500 23 L24 20.500 L38 9.500";

export default function Logo({ size = 44 }) {
  return (
    <span className="logo">
      <svg viewBox="0 0 48 48" width={size} height={size} aria-hidden="true">
        <rect className="logo-bg" width="48" height="48" rx="14" />
        <path className="logo-track" d={V} pathLength="100" />
        <path className="logo-line" d={V} pathLength="100" />
        <circle className="logo-end" cx="38" cy="9.500" r="3" />
        <circle className="logo-spark" r="3.200">
          <animateMotion dur="4s" repeatCount="indefinite" calcMode="spline" keyTimes="0;0.4;1" keyPoints="0;1;1" keySplines="0.65 0 0.35 1;0 0 1 1" path={V} />
        </circle>
      </svg>
      <h1 aria-label="Voltur">{[..."Voltur"].map((c, i) => <span key={i} aria-hidden="true" style={{ animationDelay: `${0.15 + i * 0.06}s` }}>{c}</span>)}</h1>
    </span>
  );
}
