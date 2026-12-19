import { useEffect, useMemo, useRef, useState } from "react";
import { fold, get } from "../api.js";

// Yer dizini bir kez indirilir; arama tarayıcıda yapılır, yazılanlar dışarı gönderilmez.
let index;
const loadIndex = () =>
  (index ??= get("/places.json")
    .then((list) => list.map(([name, kind, lat, lon, rank]) => ({ name, kind, lat, lon, rank, key: fold(name) })))
    .catch((e) => { index = undefined; throw e; }));

function search(list, q) {
  const words = fold(q).split(/\s+/).filter(Boolean);
  if (!words.length) return [];
  const out = [];
  for (const p of list) {
    if (!words.every((w) => p.key.includes(w))) continue;
    const starts = p.key.startsWith(words[0]) ? 0 : p.key.includes(" " + words[0]) ? 15 : 40;
    out.push([starts + p.rank + p.key.length / 10, p]);
  }
  return out.sort((a, b) => a[0] - b[0]).slice(0, 7).map((x) => x[1]);
}

export default function PlaceInput({ kind, label, value, placeholder, onPick, onClear }) {
  const [text, setText] = useState(null), [list, setList] = useState([]), [sel, setSel] = useState(0);
  const input = useRef(null), open = text !== null;
  useEffect(() => { if (open) loadIndex().then(setList, () => setList([])); }, [open]);
  const hits = useMemo(() => (open ? search(list, text) : []), [list, text, open]);
  useEffect(() => setSel(0), [text]);
  const pick = (p) => {
    onPick({ lat: p.lat, lon: p.lon, label: p.name });
    setText(null);
    input.current.blur();
  };
  const key = (e) => {
    if (e.key === "ArrowDown") setSel((s) => Math.min(s + 1, hits.length - 1));
    else if (e.key === "ArrowUp") setSel((s) => Math.max(s - 1, 0));
    else if (e.key === "Enter" && hits[sel]) pick(hits[sel]);
    else if (e.key === "Escape") input.current.blur();
    else return;
    e.preventDefault();
  };
  return (
    <div className="place">
      <i className={`dot dot-${kind}`} />
      <input
        ref={input} aria-label={label} placeholder={placeholder} value={open ? text : value?.label || ""}
        role="combobox" aria-expanded={hits.length > 0} aria-controls={`hits-${kind}`} autoComplete="off"
        onFocus={() => setText("")} onBlur={() => setText(null)} onChange={(e) => setText(e.target.value)} onKeyDown={key}
      />
      {onClear && value && !open && <button className="clear" aria-label={`${label} alanını temizle`} onClick={onClear}>×</button>}
      {open && text.trim() && (
        <ul className="hits" id={`hits-${kind}`} role="listbox">
          {hits.map((p, i) => (
            <li key={i} role="option" aria-selected={i === sel} onMouseDown={(e) => { e.preventDefault(); pick(p); }} onMouseEnter={() => setSel(i)}>
              <b>{p.name}</b><span>{p.kind}</span>
            </li>
          ))}
          {!hits.length && <li className="none">Sonuç yok. Haritaya tıklayarak da seçebilirsiniz.</li>}
        </ul>
      )}
    </div>
  );
}
