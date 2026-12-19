// Konumlar uygulama içinde { lat, lon, label } biçiminde taşınır.
export const GAZI = { lat: 39.9375, lon: 32.822, label: "Gazi Üniversitesi" };
export const LOW = 25; // düşük batarya eşiği (%)

async function request(url, options) {
  let res;
  try {
    res = await fetch(url, options);
  } catch (e) {
    if (e.name === "AbortError") throw e;
    throw new Error("Sunucuya ulaşılamıyor. node server/server.js çalışıyor mu?");
  }
  const data = await res.json().catch(() => ({ error: "Sunucudan okunamayan yanıt geldi." }));
  if (!res.ok) throw new Error(data.error || `Hata ${res.status}`);
  return data;
}
export const get = (url, signal) => request(url, { signal });
export const post = (url, body, signal) =>
  request(url, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body), signal });
export const COLLECT = 5; // bunun altındaki ya da arızalı scooter toplanır (%)
export const toCollect = (s) => !!s[5] || s[1] < COLLECT; // s: /api/fleet satırı
export const at = (p) => [p.lat, p.lon];

export const ms = (x) => `${nf(x, x < 0.1 ? 3 : x < 10 ? 2 : 0)} ms`;
export const nf = (x, d = 1) => Number(x).toLocaleString("tr-TR", { minimumFractionDigits: 0, maximumFractionDigits: d });
export const dist = (m) => (m < 995 ? `${Math.max(10, Math.round(m / 10) * 10)} m` : `${nf(m / 1000)} km`);
export const mins = (m) => {
  if (m < 1) return "1 dk";
  const r = Math.round(m);
  return r < 60 ? `${r} dk` : `${Math.floor(r / 60)} sa${r % 60 ? ` ${r % 60} dk` : ""}`;
};
export const bytes = (b) => (b < 1024 ? `${b} B` : b < 1048576 ? `${nf(b / 1024)} KB` : `${nf(b / 1048576)} MB`);

const TURN = {
  straight: "Düz devam edin",
  slight_right: "Hafif sağa yönelin",
  slight_left: "Hafif sola yönelin",
  right: "Sağa dönün",
  left: "Sola dönün",
  sharp_right: "Keskin sağa dönün",
  sharp_left: "Keskin sola dönün",
  uturn: "U dönüşü yapın",
};
export const stepText = (s) =>
  s.type === "depart" ? "Yola çıkın" : s.type === "roundabout" ? `Dönel kavşakta ${s.exit}. çıkıştan çıkın` : TURN[s.type];

// Aramada büyük/küçük harf ve Türkçe karakter farkı gözetilmez
export const fold = (s) =>
  s.toLocaleLowerCase("tr-TR").replace(/ı/g, "i").normalize("NFD").replace(/[\u0300-\u036f]/g, "");
