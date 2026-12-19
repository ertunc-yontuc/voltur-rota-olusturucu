# Voltur (BMT317 dönem projesi)

Bulunduğunuz konumdan seçenekli yol tarifi veren ve paylaşımlı e-scooterlar için gece bakım rotası planlayan harita uygulaması. Kamyonet düşük bataryaları yerinde değiştirir, arızalı ya da bataryası bitmek üzere olan scooterları toplar; yedek batarya, kasa kapasitesi ve vardiya sınırlıdır. Ankara'nın gerçek sokak ağını kullanır; yol tarifi e-scooter içindir ve otoyola girmez, gece rotasındaki kamyonet otoyolu kullanabilir.

- **core/**: C11 çekirdeği (sekiz algoritma) ve `data/ankara.bin` yol ağı
- **server/**: Node köprüsü, ek paket gerektirmez
- **web/**: React ve MapLibre arayüzü
- **results/**: ölçüm ve test sonuçları
- **rapor/RAPOR.md**: proje raporu
- **arsiv/**: önceki 88 algoritmalı sürümün kaynakları; derlemeye girmez

## Çalıştırma

Gerekenler: CLion (paketli GCC, CMake ve Ninja kullanılır) ve Node.js 18+.

```powershell
.\core\build.ps1
```

```powershell
npm --prefix web install
```

```powershell
npm --prefix web run build
```

```powershell
node server\server.js
```

Sonra http://localhost:3001 adresini açın. Harita zemini internetten gelir (OpenFreeMap, anahtar gerekmez); rota hesabı bilgisayarınızda yapılır.

## Seçimler

- **Yol tarifi:** A* ya da Dijkstra.
- **Gece rotası, scooterlar:** Otomatik (batarya eşiğine göre) ya da haritadan veya listeden kendi seçiminiz (en çok 40).
- **Gece rotası, algoritma:** Dynamic Programming, Greedy Nearest Neighbor ya da Held–Karp (en çok 18 aday).

## Ölçüm ve test

```powershell
node core\run_benchmarks.js
```

Sonuçları `results/` klasörüne yazar, yaklaşık 1,5 dakika sürer. Yalnızca testler:

```powershell
core\build\scooter.exe test
```

## Yol verisini yenileme

Git Bash'te `sh core/data/fetch.sh && node core/data/build_map.js`. Veri © OpenStreetMap katkıcıları, ODbL.
