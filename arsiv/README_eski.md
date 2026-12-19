# Scooter Batarya Değişim Planlayıcı — BMT317 Dönem Projesi

Paylaşımlı e-scooterlar için gece batarya değişim rotası planlayan sistemdir. Sınırlı yedek batarya ve vardiya süresiyle en çok scooteru, en kısa yoldan kurtarmayı hedefler.

- **core/** — C11 algoritma çekirdeği. 88 algoritma, CLI'dan JSON çıktı verir.
- **server/** — Node köprüsü. Ek paket gerektirmez; çekirdeği çalıştırır ve arayüzü sunar.
- **web/** — React + Leaflet harita + Recharts grafikler.
- **results/** — Ölçüm sonuçları (JSON).
- **rapor/RAPOR.md** — Proje raporu.

## Gereksinimler

- CLion (paketlenmiş MinGW GCC, CMake ve Ninja kullanılır). Başka bir yerde kurulu GCC + CMake de olur.
- Node.js 18+

## Derleme ve çalıştırma

```powershell
cd core
.\build.ps1          # -> core\build\scooter.exe
cd ..
```

```powershell
cd web
npm install
npm run build
cd ..
```

```powershell
node server\server.js
```

Ardından tarayıcıda http://localhost:3001 adresini açın.

Geliştirme modu için iki terminal kullanın: birinde `node server\server.js`, diğerinde `cd web; npm run dev` (http://localhost:5173).

## Deneyleri yeniden üretme

```powershell
node core\run_benchmarks.js
```

Bu komut sort, search, graph, plan, quality, tsp ve dnc deneylerini, ayrıca lab, test ve katalog çıktılarını `results/` klasörüne yazar.

## Çekirdeği doğrudan kullanma

```powershell
core\build\scooter.exe plan --n 400 --batteries 30 --shift 150 --methods greedy_nn,resource_dp,held_karp --max-candidates 16
core\build\scooter.exe test        # 80 doğruluk testi
core\build\scooter.exe lab         # her algoritma için senaryo + doğrulama
core\build\scooter.exe bench sort  # tek bir deney takımı
core\build\scooter.exe catalog     # algoritma kataloğu
```

Not: PowerShell'de `>` yönlendirmesi UTF-8 çıktıyı bozar. Çıktıyı dosyaya kaydetmek için `node core\run.js cikti.json plan ...` kullanın.
