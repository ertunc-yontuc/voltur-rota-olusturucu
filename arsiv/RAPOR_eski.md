# Paylaşımlı E-Scooter Gece Batarya Değişim Planlaması

**BMT317 Algoritmalar — Dönem Projesi Raporu**
Ders sorumlusu: Doç. Dr. Adem Tekerek
Uygulama: C11 algoritma çekirdeği (GCC 15.2, MinGW / CLion) + Node köprüsü + React harita arayüzü

---

## 1. Problem tanımı

Paylaşımlı e-scooter işletmeleri her gece, bataryası azalmış scooterların bataryalarını değiştirmek için bir saha aracı çıkarır.
Kaynaklar sınırlıdır:

- Araçta **B adet** dolu yedek batarya vardır.
- Vardiya süresi **T dakikadır**. Yol süresi ve her değişimin süresi bu sürenin içine sığmak zorundadır.
- Bataryası eşiğin (varsayılan %25) altındaki scooter sayısı genellikle B'den çok daha fazladır.

Bu yüzden sistem iki karar verir:

1. **Hangi** scooterlar ziyaret edilecek (seçim)?
2. Bunlar **hangi sırayla** ziyaret edilecek (rota)?

Amaçlar sözlük sırasıyla şöyledir:

1. Gece sonunda **kullanılabilir hale gelen scooter sayısını en büyüklemek**. Talep modunda bu, talep ağırlıklı değerin en büyüklenmesidir.
2. Aynı sayıda scooter kurtaran çözümler arasında **toplam yolu en küçüklemek**.

### 1.1 Matematiksel model

- Depo 0, aday scooterlar 1..K'dir. d(i,j) yol ağı üzerindeki en kısa mesafedir.
- v hız, s tek değişim süresidir. Her adayın bir değeri vardır: val_i = 1 (sayı modu) veya 1 + talep_i/10 (talep modu).

Rota R = (0, r₁, …, r_m, 0) için:

- **Kısıtlar:** m ≤ B ve  Σ d(rₖ, rₖ₊₁) / v + m·s ≤ T
- **Amaç:** max Σ val(rₖ), eşitlikte min Σ d(rₖ, rₖ₊₁)

Bu, literatürdeki **Orienteering Problem / Prize-Collecting TSP** problemidir. Seçim kısmı 0/1 Knapsack'i, sıralama kısmı TSP'yi içerir. Her ikisi de NP-zordur. Bu nedenle:

- küçük K için **kesin** yöntemler (Held–Karp, Branch & Bound, Backtracking),
- büyük K için **yaklaşık** yöntemler (açgözlü, DP tabanlı ayrıştırma + yerel arama)

geliştirildi ve karşılaştırıldı.

### 1.2 Veri (test şehri)

Gerçek bir operatör verisi elimizde olmadığı için **tekrarlanabilir sentetik bir şehir** üretilir. Şehir, örnek olarak **Ankara'daki Gazi Üniversitesi (Beşevler) kampüsünü** (39,9395 K, 32,8205 D) ortalayacak şekilde yerleştirilmiştir. Aynı tohum (seed) her zaman aynı şehri verir.

| Bileşen | Üretim |
|---|---|
| Yol ağı | 28×42 kavşaklı ızgara (~100 m aralık, yaklaşık 2,7 × 4,1 km) + konum gürültüsü. Sokakların %7'si kapalıdır; bağlantı Union-Find ile korunur. %6 çapraz sokak vardır. Kenar kıvrım çarpanı 1–1,15'tir. |
| Yükseklik | Tepe fonksiyonları. Her yönlü kenara enerji ağırlığı verilir: 0,2 Wh/m düz yol, yokuş yukarı +5,45 Wh/m, iniş −3,27 Wh/m (rejeneratif fren). İnişteki kenarlar **negatif ağırlıklıdır**. |
| Talep | 5 yoğunluk merkezi (Gauss): Gazi Üniversitesi kampüsü, Beşevler/Ankaray, Ankara Üniversitesi Tandoğan, Emek/Bahçelievler, Akköprü/Emniyet |
| Batarya | 100·u^1,3 (u ~ U(0,1)). Düşük bataryalar daha sık görülür. |
| Bölgeler | 3×4 = 12 operasyon bölgesi |
| Depo | Haritanın batı kenarı (0,45; 0,10) |

Not: Yol ağı sentetiktir; haritadaki gerçek Ankara sokaklarıyla birebir örtüşmez. Konum, sonuçları tanıdık bir yerde göstermek için seçilmiştir.

---

## 2. Sistem mimarisi ve işlem hattı

```
React (Vite, Leaflet, Recharts)  ──HTTP/JSON──▶  Node köprüsü (server.js, :3001)  ──spawn──▶  scooter.exe (C)
```

Bir planlama isteğinde C çekirdeği şu adımları çalıştırır (`app.c → planctx_build`):

1. **Sıralama:** Filo bataryaya göre sıralanır. Kullanıcı 11 algoritmadan birini seçebilir. Varsayılan Merge Sort'tur.
2. **Arama:** Sıralı dizide "batarya < eşik" sınırı bulunur. Bu bir lower-bound aramasıdır ve 5 algoritmadan biri seçilebilir. Varsayılan Binary Search'tür. Sonuç her seferinde doğrusal aramayla doğrulanır.
3. **En kısa yollar:** Depodan ve her benzersiz aday kavşaktan Dijkstra çalıştırılır. İstenirse Bellman–Ford kullanılır. Böylece K×K mesafe matrisi açıkça kurulmaz; satırlar düğüm bazında paylaşılır. Bellek O(U·V) olur (U = benzersiz aday kavşak sayısı).
4. **Seçim + rota:** Seçilen yöntemler çalıştırılır (bkz. §3).
5. **Çizim:** Her rotanın ardışık durakları A* ile gerçek sokak yoluna açılır ve haritada gösterilir.
6. **Analizler:** Aynı veri üzerinde, problemin yan sorularını yanıtlayan algoritmalar çalışır (bkz. §4).

---

## 3. Ana problem için geliştirilen yöntemler (aynı alt problem, 7 yöntem, 4 tasarım yaklaşımı)

| # | Yöntem | Tasarım yaklaşımı | Zaman | Ek bellek | Kesin mi? |
|---|---|---|---|---|---|
| 1 | Açgözlü En Yakın Komşu | Greedy | O(B·K) | O(K) | Hayır |
| 2 | Açgözlü En Ucuz Ekleme | Greedy | O(B²·K) | O(K) | Hayır |
| 3 | 0/1 Knapsack DP + 2-opt | Dinamik Programlama | O(K·B·T′) + O(B²) | O(K·B·T′) bit | Hayır |
| 4 | Kaynak Tahsisi DP (bölgeler) | DP + ayrıştırma | O(Z·B²·T′ + B·K) | O(Z·B·T′) | Hayır |
| 5 | Held–Karp Orienteering | DP (bitmask) | O(2^K·K²) | O(2^K·K) | **Evet** (K ≤ 18) |
| 6 | Branch & Bound | Dal-sınır | O(K!) en kötü | O(K) | **Evet** |
| 7 | Geri İzleme | Backtracking | O(K!) | O(K) | **Evet** (K ≤ 11) |

T′ = süre ekseninin 0,5 dakikalık çözünürlükteki uzunluğu. Z = bölge sayısı (12).

**1. En Yakın Komşu (`plan_greedy_nn`).** Her adımda kalan adaylar arasından **değer / (yol süresi + değişim süresi)** oranı en yüksek olanı seçer. Seçilen adaydan sonra depoya dönmek hâlâ mümkün olmalıdır. Hızlıdır ama "miyop"tur: erken seçimler sonradan düzeltilemez.

**2. En Ucuz Ekleme (`plan_greedy_insertion`).** Rotaya her adımda, mevcut iki durak arasına eklenmesi en az ek süre getiren aday eklenir. Sonuç 2-opt ile iyileştirilir. Rota geometrisini NN'den daha iyi korur.

**3. 0/1 Knapsack DP (`plan_knapsack_dp`).** Her adaya bir "ağırlık" tahmini verir: değişim süresi + 2 en yakın komşuya ortalama mesafe + depo payı. Sonra (batarya, süre) iki boyutlu bir knapsack çözer. Seçilen küme NN + 2-opt ile sıralanır ve kısıt aşılırsa **onarım** yapılır: kazancı/değeri en iyi durak çıkarılır, kalan süre en ucuz eklemeyle doldurulur. Aday sayısı çok büyükse oran sırasına göre (Shell Sort) budanır, böylece tablo 4·10⁸ hücreyi aşmaz.

**4. Kaynak Tahsisi DP (`plan_resource_dp`).** Önce her bölge için depodan başlayan NN zinciri kurulur. Böylece "bu bölgeye b batarya ayırırsam ne kadar süre harcarım" bilinir. Ardından bataryalar ve süre bölgeler arasında **çoklu seçimli knapsack** (multiple-choice knapsack) ile paylaştırılır. Seçilen duraklar en ucuz ekleme + 2-opt ile birleştirilir.

**5. Held–Karp Orienteering (`plan_held_karp`).** dp[S][j] = "S kümesini ziyaret edip j'de bitiren en kısa yol" tablosudur. Her S için depoya dönüşte kısıt kontrol edilir ve en iyi (değer, yol) seçilir. |S| > B olan ya da süreyi aşan durumlar budanır. Kesin optimumu verir ama bellek 2^K ile büyüdüğü için K ≤ 18 ile sınırlandırıldı.

**6. Branch & Bound (`plan_branch_bound`).** Derinlik öncelikli arama yapar. Başlangıç alt sınırı (incumbent) açgözlü çözümdür. Üst sınır, kalan adaylar üzerinde **kesirli knapsack** ile hesaplanır: kalan batarya ve süreyle en fazla ne kadar değer toplanabilir? Bu üst sınır, eldeki en iyi çözümü geçemiyorsa dal kesilir.

**7. Geri İzleme (`plan_backtracking`).** Aynı aramayı sınır olmadan yapar; yalnızca kısıt ihlali olan dallar kesilir. B&B'nin budamasının ne kadar kazandırdığını göstermek için referans olarak eklendi.

---

## 4. Yönergedeki diğer algoritmalar ve problemdeki rolleri

Katalogda (`catalog.c`) **88 algoritma** bulunur. Hepsi elle kodlanmıştır. Her biri "Algoritma Laboratuvarı" sekmesinde scooter problemine bağlı bir senaryoyla çalıştırılır ve bağımsız bir referansla doğrulanır (89/89 girdi doğrulandı). Özet:

| Kategori | Algoritmalar | Problemdeki rolü |
|---|---|---|
| **A. Arama** | Linear, Binary, Jump, Exponential, Interpolation; Binary Search on Answer | Eşik altı scooterların sınırı; **en kısa vardiya** (cevap üzerinde ikili arama, oracle = Held–Karp) |
| **B. Sıralama** | Bubble, Selection, Insertion, Shell, Merge, Quick, Randomized Quick, Heap, Counting, Radix, Bucket | Filo bataryaya göre sıralama (hat adım 1); oran sıralaması; Kruskal için kenar sıralama |
| **C. Böl ve Yönet** | Merge/Quick Sort, Quickselect, En yakın nokta çifti, QuickHull (+ Monotone Chain), Maksimum alt dizi, Karatsuba, Strassen, FFT konvolüsyon, Ters çevrim sayımı, Çoğunluk elemanı, Tepe bulma, Min-Max, K-way merge, hızlı üs alma (mod & matris) | Hizmet alanının dışbükey örtüsü; birbirine en yakın iki scooter (yinelenen kayıt/çift park tespiti); medyan batarya; 12 bölgenin sıralı listelerinin birleştirilmesi; rota benzerliği |
| **D. Açgözlü** | Activity Selection, Fractional Knapsack, Job Sequencing, Huffman, Coin Change, Interval Partitioning, Min Platforms, Optimal Merge, Set Cover, Bin Packing (NF/FF/FFD/BF), Gas Station, Prim, Kruskal, Dijkstra | Rota sezgiselleri; B&B üst sınırı; **toplama noktaları** (250 m'lik set cover); şarj istasyonu yuvaları; ekip vardiyaları |
| **E. Dinamik Programlama** | Fibonacci (naif/memo/tablo), 0/1 & sınırsız knapsack, Coin change, LCS (+ Hirschberg), LIS, Edit distance, Matrix chain, Rod cutting, Subset sum, Partition, Weighted interval, LPS, Min path sum, Grid paths, Optimal BST, Word break, Held–Karp, Floyd–Warshall, Bellman–Ford | Knapsack ve Kaynak Tahsisi DP planlayıcıları; Held–Karp; rotaların **LCS / edit distance** ile karşılaştırılması |
| **F. Graf** | BFS, DFS, Dijkstra, A*, Bellman–Ford, Floyd–Warshall, Kruskal, Prim, Union-Find, Topolojik sıralama (Kahn & DFS), Ford–Fulkerson, Edmonds–Karp, Graf boyama (Welsh–Powell & backtracking) | Yol ağında mesafeler; **negatif enerji kenarları** (Bellman–Ford); erişilebilirlik; 3 mikro-depodan bölgelere **maksimum batarya akışı**; komşu bölgelerin aynı gece farklı ekiplere verilmesi (boyama) |
| **G. Geri izleme & diğer** | N-Queens, Sudoku (MRV), Hamilton yolu, Graf boyama, Orienteering backtracking, Sliding window, Two pointers, Hash tablosu (FNV-1a, doğrusal yoklama, yeniden boyutlandırma) | Kesin planlama; scooter kimliği → indeks eşlemesi; ardışık bölge yükü |

### 4.1 Hazır fonksiyon kullanımı ve gerekçesi

Çekirdek mantığın tamamı elle yazılmıştır: hiçbir yerde `qsort`, `bsearch` ya da bir graf/DP kütüphanesi kullanılmaz. Kullanılan standart kütüphane fonksiyonları şunlardır:

- `malloc/free`: izlenen ayırıcı (`tmalloc`) içine sarılır. Ek bellek bu sarmalayıcıyla ölçülür.
- `sqrt, sin, cos, atan2, exp, pow, log`: haversine mesafesi, FFT ve veri üretimi için kullanılır.
- `memcpy/memset`: diziler için.
- `QueryPerformanceCounter`: Windows yüksek çözünürlüklü saat.
- `printf`: JSON çıktısı.

Rastgele sayılar da (xorshift64*, splitmix tohumlama) elle yazılmıştır, böylece sonuçlar platformdan bağımsız olarak tekrarlanabilir.

---

## 5. Deney koşulları

| | |
|---|---|
| Donanım/OS | Windows 11 Pro, tek iş parçacığı |
| Derleyici | GCC 15.2.0 (CLion'un MinGW araç zinciri), `-O2`, statik bağlama, 64 MB yığın |
| Zaman ölçümü | `QueryPerformanceCounter`. n ≤ 1.000 için 5 tekrar, n ≤ 10.000 için 3 tekrar, 50.000 için 1 ölçüm; **en küçük süre** raporlanır |
| Bellek ölçümü | İzlenen ayırıcıda, algoritma süresince **tepe yığın − başlangıç yığını** (özyineleme yığını dahil değildir) |
| Veri boyutları | **100, 1.000, 5.000, 10.000, 50.000** (yönerge). Üstel yöntemler yalnızca K = 6…20 aralığında |
| Tekrarlanabilirlik | Tüm veri tohumla üretilir. Benchmarklar `node core/run_benchmarks.js` ile yeniden üretilir ve `results/*.json` dosyalarına yazılır |
| Kalite deneyi | Her K ∈ {8, 10, …, 18} için **20 rastgele gece**. 200 scooter, depoya en yakın K aday, B = 8, T = 45 dk. Süre kısıtı bağlayıcı olsun diye bu değerler seçildi |
| Ölçeklenebilirlik deneyi | n = 100 … 50.000 scooter, B = 40, T = 180 dk, tüm adaylar |

**Ölçüm gürültüsü.** Ölçümler, başka programların da çalıştığı bir masaüstü bilgisayarda alındı. Aynı deneyin iki ayrı çalıştırması arasında milisaniye altı ve birkaç milisaniyelik sürelerde **%30'a varan sapmalar** görüldü. Kurtarılan scooter, yol uzunluğu, karşılaştırma sayısı, yoklama sayısı ve bellek gibi sayımlar ise tohum sabit olduğu için her çalıştırmada aynıdır. Bu yüzden yorumlarda süre farkı küçük olan algoritmalar için sıralama iddiasında bulunulmamış; asıl olarak büyüme eğimlerine ve sayımlara bakılmıştır. Aşağıdaki tablolar tek bir çalıştırmadan (`results/` klasörü) alınmıştır.

---

## 6. Sonuçlar

### 6.1 Ana problem — çözüm kalitesi (kesin vs yaklaşık)

Ortalama kurtarılan scooter / ortalama toplam yol (km) / ortalama süre / optimum bulma oranı (20 örnek):

| K | Greedy NN | Greedy Ekleme | Knapsack DP | Kaynak DP | **Held–Karp** | **B&B** | Backtracking |
|---|---|---|---|---|---|---|---|
| 8 | 6,40 · 5,34 · 3 µs · %15 | 6,40 · 5,24 · 4 µs · %15 | 6,50 · 5,14 · 12 µs · %45 | 6,50 · 5,12 · 30 µs · %65 | **6,55 · 4,99** · 63 µs | **6,55 · 4,99** · 0,86 ms | 6,55 · 4,99 · 0,91 ms |
| 10 | 6,60 · 5,20 · %10 | 6,70 · 4,89 · %25 | 6,75 · 5,28 · %20 | 6,70 · 5,29 · %25 | **6,85 · 4,83** · 0,30 ms | 3,0 ms | 4,8 ms |
| 12 | 6,50 · 5,68 · %10 | 6,50 · 5,26 · %25 | 6,60 · 5,16 · %20 | 6,60 · 5,25 · %20 | **6,80 · 4,85** · 0,78 ms | 7,8 ms | — |
| 14 | 6,40 · 5,50 · %10 | 6,55 · 5,32 · %5 | 6,65 · 5,28 · %10 | 6,75 · 5,30 · %15 | **7,00 · 4,79** · 2,5 ms | 17,5 ms | — |
| 16 | 6,40 · 5,36 · %5 | 6,50 · 5,29 · %15 | 6,55 · 5,53 · %20 | 6,75 · 5,28 · %15 | **6,90 · 4,91** · 6,5 ms | 31 ms | — |
| 18 | 6,60 · 5,32 · %5 | 6,60 · 5,29 · %5 | 6,75 · 5,15 · %15 | 6,85 · 4,95 · %30 | **6,95 · 4,75** · 18,7 ms | 77 ms | — |

**Gözlemler**

- **Doğruluk.** Üç kesin yöntem her örnekte aynı optimumu buldu (%100). Testlerde bu optimum, tüm alt kümeleri ve sıraları deneyen kaba kuvvetle de doğrulandı.
- **Kalite farkı.** K = 18'de optimum 6,95 scooter / 4,75 km'dir. En iyi sezgisel (Kaynak DP) 6,85 / 4,95 km bulur: 0,1 scooter eksik ve %4 daha uzun. En Yakın Komşu 6,60 scooter ve %12 daha uzun yolla en zayıf sonucu verir. Sezgisellerin optimumu bulma oranı K büyüdükçe düşer (Kaynak DP K = 8'de %65, K = 14–16'da %15), çünkü seçim seçenekleri çoğalır ve miyop kararların bedeli büyür.
- **Çalışma süresi.** Held–Karp'ın süresi her +2 adayda yaklaşık 2,5–4 kat artar (O(2^K·K²)). Bu deneyde B&B her K'de Held–Karp'tan 4–14 kat yavaş kaldı. Avantajı belleğidir: Held–Karp O(2^K·K), B&B O(K) bellek kullanır. Backtracking budama olmadan K = 10'da B&B'den ~1,6 kat yavaştır.
- **Sonuç.** K ≤ ~18 için kesin çözüm milisaniyeler içinde bulunabilir ve gerçek operasyonda tercih edilmelidir. Daha büyük K'de sezgiseller gereklidir.

### 6.2 Ana problem — ölçeklenebilirlik (B = 40, T = 180 dk)

| Scooter (n) | Aday | Hat süresi | Greedy NN | Greedy Ekleme | Knapsack DP | Kaynak DP |
|---|---|---|---|---|---|---|
| 100 | 33 | 5,7 ms | 29 · 21,3 km · 18 µs | 28 · 22,0 km · 77 µs | 29 · 20,9 km · 1,0 ms | **29 · 20,7 km** · 1,0 ms |
| 1.000 | 344 | 25 ms | 34 · 14,1 km · 74 µs | 35 · 12,2 km · 1,1 ms | 32 · 16,5 km · 3,3 ms | **36 · 11,9 km** · 3,7 ms |
| 5.000 | 1.737 | 60 ms | **39 · 8,0 km** · 0,29 ms | 38 · 8,9 km · 7,0 ms | 35 · 12,4 km · 17 ms | 38 · 8,0 km · 4,8 ms |
| 10.000 | 3.392 | 90 ms | **39 · 6,8 km** · 0,60 ms | 39 · 7,2 km · 14 ms | 34 · 13,7 km · 75 ms | 39 · 7,2 km · 8,5 ms |
| 50.000 | 17.253 | 212 ms | **40 · 4,43 km** · 4,0 ms | 40 · 4,58 km · 73 ms | 33 · 13,7 km · 611 ms | **40 · 4,43 km** · 15 ms |

Hücreler: kurtarılan · toplam yol · çalışma süresi.

**Gözlemler**

- Filo büyüdükçe depo çevresinde aday yoğunluğu artar. Bu yüzden 40 bataryanın hepsi daha kısa yolla kullanılabilir hale gelir (100 → 50.000 scooter: 21 km → 4,4 km).
- **Tek bir sezgisel her ölçekte kazanmadı.** Kaynak Tahsisi DP küçük ve orta ölçekte (n = 100 ve 1.000) en iyisiydi. En Yakın Komşu ise n = 5.000 ve 10.000'de en iyisiydi; n = 50.000'de ikisi aynı sonucu verdi. Adaylar yoğunlaştıkça depoya yakın komşular zaten iyi bir rota oluşturur ve açgözlü seçim yeterli hale gelir. Seyrek adaylarda ise batarya ve sürenin bölgeler arasında paylaştırılması fark yaratır.
- Her iki yöntem de 17.253 adayda bile 15 ms'nin altında çalışır. Bu yüzden pratikte **ikisini birden çalıştırıp daha iyi sonucu seçmek** en güvenli yoldur.
- **0/1 Knapsack DP büyük ölçekte belirgin şekilde zayıf kaldı** (n = 50.000'de 33 scooter, 13,7 km, 611 ms). Neden: knapsack, durakların ağırlığını bağımsız varsayar. Oysa rotada iki durağın maliyeti birbirine bağlıdır. "Ucuz görünen" ama birbirinden uzak adaylar seçilir, sonra onarım adımı kısıta sığmak için durak atmak zorunda kalır. Bu, problemin **ayrıştırılamaz (non-separable)** yapısını gösteren önemli bir bulgudur: DP doğru alt probleme uygulanmadığında (Kaynak DP'deki gibi bölge düzeyinde değil, nokta düzeyinde) üstünlüğünü kaybeder.
- Hattın en pahalı adımı en kısa yol hesabıdır (n = 50.000'de 212 ms'nin büyük kısmı). Bunun nedeni, benzersiz aday kavşak başına bir Dijkstra çalıştırılmasıdır (O(U·(V+E) log V)). Sıralama + arama mikro saniyeler mertebesindedir.

### 6.3 Sıralama (n = 50.000, batarya dağılımı: değerler 0–100, çok tekrar)

| Algoritma | Teorik | Süre | Karşılaştırma | Ek bellek |
|---|---|---|---|---|
| Counting | O(n + k) | **0,18 ms** | 0 | 391 KB |
| Radix (LSD, taban 256) | O(d(n + b)) | 0,20 ms | 0 | 391 KB |
| Bucket | O(n + k) | 0,42 ms | 49.900 | 781 KB |
| Randomized Quick | O(n log n) ort. | 1,06 ms | 598.141 | 0* |
| Quick (3-yollu, median-of-3) | O(n log n) ort. | 1,14 ms | 541.679 | 0* |
| Shell (Ciura) | ~O(n^1,3) | 2,73 ms | 830.993 | 0 |
| Merge | O(n log n) | 3,33 ms | 746.309 | 391 KB |
| Heap | O(n log n) | 3,98 ms | 1.386.487 | 0 |
| Insertion | O(n²) | 344 ms | 6,2·10⁸ | 0 |
| Selection | O(n²) | 2.618 ms | 1,25·10⁹ | 0 |
| Bubble | O(n²) | 3.489 ms | 1,25·10⁹ | 0 |

\* Özyineleme yığını hariç: O(log n), çünkü küçük taraf önce özyinelenir.

- Batarya değeri yalnızca 0–100 aralığında olduğu için **counting sort** en uygun seçimdir: O(n + 101). Değer aralığı genişlediğinde (ikinci dağılım: 0–10⁶) counting sort'un belleği 4,4 MB'a, süresi 3,2 ms'ye çıkar ve radix öne geçer (0,31 ms).
- Neredeyse sıralı veride insertion sort 344 ms'den 18 ms'ye iner. Bu, O(n + ters çevrim) davranışını gösterir.
- Çok tekrarlı veride 3-yollu bölmeli quick sort, klasik quick sort'un O(n²) tuzağına düşmez.
- O(n²) algoritmalar 50.000 kayıtta Merge Sort'tan 100–1.000 kat yavaştır. Log-log grafikte eğimleri 2'dir, O(n log n) algoritmalarınki ~1'dir.
- Planlayıcı varsayılan olarak **Merge Sort** kullanır, çünkü kararlıdır. Eşit bataryalı scooterların kimlik sırası korunur ve sonuç tekrarlanabilir olur.

### 6.4 Arama (sorgu başına, 20.000 sorgu)

| n = 50.000 | Linear | Binary | Jump | Exponential | Interpolation |
|---|---|---|---|---|---|
| Düzgün dağılım | 8.732 ns · 25.679 yoklama | 90 ns · 15,7 | 87 ns · 225 | 76 ns · 29,7 | **51 ns · 9,4** |
| Çarpık dağılım | 6.682 ns · 24.712 | 86 ns · 15,7 | 91 ns · 224 | 83 ns · 29,7 | 94 ns · 12,9 |

- **Yoklama sayıları** teoriyle birebir uyumludur: Binary ⌈log₂ n⌉ ≈ 16, Exponential ~2 log₂ i, Jump ~√n, Interpolation düzgün dağılımda O(log log n) ≈ 9.
- **Süreler** ise logaritmik yöntemler arasında birbirine çok yakındır (76–94 ns) ve ölçüm gürültüsü içinde kalır. Jump Search 14 kat fazla yoklama yapmasına rağmen yavaş değildir, çünkü blok içinde ardışık bellek erişimi önbellek dostudur.
- Interpolation Search düzgün dağılımda en hızlısıdır, ama çarpık dağılımda yoklama sayısı artar ve avantajını kaybeder. Bu yüzden hattın varsayılanı, dağılımdan bağımsız güvence veren **Binary Search**'tür.

### 6.5 Graf algoritmaları (V kavşak, E ≈ 2V)

| V | Dijkstra | Bellman–Ford (enerji, negatif) | A* / Dijkstra (nokta-nokta, kesinleşen düğüm) | Floyd–Warshall vs V×Dijkstra | Kruskal / Prim | BFS / DFS |
|---|---|---|---|---|---|---|
| 1.008 | 0,13 ms | 0,06 ms | 98 / 355 düğüm | **290 ms / 63 ms** | 0,14 / 0,09 ms | 0,01 / 0,02 ms |
| 10.057 | 1,9 ms | 0,8 ms | 1.075 / 5.161 | — | 1,9 / 1,5 ms | 0,2 / 0,2 ms |
| 50.000 | 4,4 ms | 3,2 ms | 8.262 / 25.725 | — | 24,7 / 22,2 ms | 1,8 / 0,8 ms |

- **A\*** haversine sezgiseliyle, Dijkstra'nın kesinleştirdiği düğümlerin yalnızca %21–32'sini kesinleştirir. Ancak her kenarda sezgisel hesabı (trigonometri) yapıldığından duvar saati süresi Dijkstra'dan kısa değildir (V = 50.000'de 3,9 ms vs 2,8 ms). A*'ın kazancı, düğüm genişletmenin pahalı olduğu durumlarda ortaya çıkar.
- **Bellman–Ford** teoride O(V·E)'dir. Erken çıkış sayesinde ızgara benzeri ağlarda 3–9 turda yakınsar ve pratikte Dijkstra kadar hızlıdır. Asıl önemi: enerji ağırlıklarında **negatif kenarlar** vardır (iniş rejenerasyonu) ve bu durumda Dijkstra doğru sonuç garanti etmez. Bellman–Ford negatif çevrim olmadığını da doğrular.
- **Floyd–Warshall**, Θ(V³) zaman ve Θ(V²) bellek (V = 1.008'de 4 MB) gerektirir. Seyrek yol ağında V×Dijkstra'dan 4,6 kat yavaştır. Bu nedenle tüm çiftler gerekirken bile seyrek graflarda tekrarlı Dijkstra tercih edildi.
- **Prim** (ikili yığın) üç boyutta da Kruskal'dan biraz hızlıdır (1,1–1,6 kat). Kruskal'ın tüm kenarları sıralaması gerekir. İki algoritmanın MST ağırlığı her boyutta birebir aynıdır.

### 6.6 TSP — seçilen durakların sırası

| n | En yakın komşu | MST 2-yaklaşım (Prim) | NN + 2-opt | Held–Karp | B&B |
|---|---|---|---|---|---|
| 10 | +%10,9 · 1 µs | +%16,8 · 2 µs | +%0,0 · 1 µs | optimum · 0,24 ms | optimum · 1,4 ms |
| 16 | +%18,3 · 2 µs | +%24,8 · 4 µs | +%1,6 · 5 µs | optimum · 32 ms | — (n ≤ 12'de ölçüldü; n = 12: 6,0 ms) |
| 1.000 | +%15,7 · 0,9 ms | +%30,0 · 3,1 ms | referans · 10,8 ms | — | — |
| 3.000 | +%14,3 · 8,0 ms | +%30,8 · 25 ms | referans · 126 ms | — | — |

MST yöntemi teorik **2·OPT** garantisini sağlar (gözlenen en kötü +%31). En Yakın Komşu ortalamada daha iyidir ama garantisi yoktur. 2-opt yerel araması her iki başlangıcı da optimumun %2'si içine çeker.

### 6.7 Böl ve yönet / DP karşılaştırmaları (aynı problem, iki yöntem)

| Problem | Yöntem 1 | Yöntem 2 | n | Sonuç |
|---|---|---|---|---|
| En yakın nokta çifti | Kaba kuvvet O(n²): 76,4 ms | **D&C O(n log n): 1,7 ms** | 10.000 | 46 kat |
| Dışbükey örtü | Monotone chain O(n log n): 11,9 ms | **QuickHull: 0,88 ms** | 50.000 | Noktaların çoğu iç bölgede kaldığı için QuickHull hızla eler |
| Maksimum alt dizi | D&C O(n log n): 1,14 ms | **Kadane O(n): 0,033 ms** | 50.000 | DP, D&C'yi geçer |
| Ters çevrim | Kaba kuvvet: 16,9 ms | **Merge tabanlı: 0,90 ms** | 10.000 | |
| Büyük sayı çarpımı | Okul yöntemi O(n²): 862 ms | **Karatsuba O(n^1,585): 82 ms** | 50.000 basamak | Kesişme ~1.000 basamak |
| Matris çarpımı | Naif O(n³): 52,3 ms | Strassen O(n^2,81): 48,9 ms | 512 | Kazanç küçük. Strassen 14 MB ek bellek kullanır |
| Konvolüsyon | Naif O(n²): 1.205 ms | **FFT O(n log n): 184 ms** | 50.000 | Kesişme ~10.000. Küçük n'de FFT'nin sabit maliyeti baskın |
| LCS | Tablo O(nm) bellek: **400 MB** · 375 ms | Hirschberg O(n) bellek: **130 KB** · 421 ms | 10.000 | Hirschberg ~%12 daha yavaş ama 3.000 kat daha az bellek kullanır |
| Fibonacci | Naif O(φⁿ): 22,3 ms (n = 36) | Memo O(n): 6 µs | | Üstel → doğrusal |

---

## 7. Doğruluk analizi

`scooter test` komutu **80 rastgele testin hepsini geçer** (0 başarısız, ~8 sn). Her algoritma bağımsız bir referansla karşılaştırılır:

- **Sıralama:** sonuç sıralı mı, permütasyon mu, kararlı sıralamalar kararlılığı koruyor mu (4 dağılım × 11 algoritma).
- **Arama:** 6.000 rastgele lower-bound sorgusu, doğrusal arama referansı.
- **Graf:** Dijkstra = Floyd–Warshall; Bellman–Ford = Dijkstra (negatifsiz); A* = Dijkstra; Kruskal = Prim; Ford–Fulkerson = Edmonds–Karp (50 rastgele ağ); topolojik sıra geçerliliği ve çevrim tespiti.
- **Planlama:** Held–Karp, B&B ve Backtracking, tüm alt kümeleri ve permütasyonları deneyen **kaba kuvvet orienteering** ile aynı (değer, yol) sonucunu verir. Bunun yanında her sezgiselin rotası kısıtları sağlar ve hiçbir sezgisel optimumdan iyi değildir.
- **DP / D&C / açgözlü:** ders kitabı örnekleri ve kaba kuvvet karşılaştırmaları (knapsack, LCS, edit distance, matrix chain, closest pair, convex hull, Karatsuba = schoolbook, Strassen = naif, FFT = naif konvolüsyon, vb.).
- **Bellek:** Tüm testler bittiğinde izlenen yığın sıfıra döner (sızıntı yok).

Kesin yöntemlerin doğruluğunun gerekçesi: Held–Karp, optimal alt yapı özelliğini kullanır. Aynı küme ve aynı son durak için yalnızca en kısa yolu saklamak yeterlidir, çünkü kısıtlar yalnızca (küme, toplam yol) üzerinden tanımlıdır. B&B'nin kesirli knapsack sınırı geçerli bir üst sınırdır, çünkü yol maliyetini 0 kabul eder ve kesirli seçime izin verir (gevşetme). Bu yüzden budanan hiçbir dal optimumu içeremez.

---

## 8. Tartışma ve sınırlılıklar

1. **Sentetik veri.** Şehir ve filo, Gazi Üniversitesi çevresine yerleştirilmiş olsa da sentetiktir; yol ağı gerçek sokaklarla örtüşmez. Gerçek bir operatör verisiyle (GBFS akışı + OSM yol ağı) aynı hat çalıştırılabilir. Yalnızca `city_build` adımının değiştirilmesi yeterlidir.
2. **Tek araç.** Model tek araç / tek vardiya içindir. Çok araçlı sürüm (Team Orienteering) için Kaynak DP'deki bölge ayrıştırması ve graf boyama sonuçları (komşu bölgeler farklı ekiplere) bir başlangıç noktasıdır.
3. **Statik veri.** Gece boyunca batarya düzeyleri ve talep sabit kabul edilir.
4. **Ölçüm.** Süreler tek bir makinede ve tek iş parçacığıyla ölçülmüştür. Mutlak değerler donanıma göre değişir ve çalıştırmalar arasında %30'a kadar oynayabilir (bkz. §5). Oranlar, büyüme eğimleri ve sayımlar anlamlıdır. Bellek ölçümü özyineleme yığınını içermez.
5. **Kesin yöntem sınırları.** Held–Karp K ≤ 18, Backtracking K ≤ 11 ile sınırlandırıldı. Arayüzde bu sınırları aşan çalıştırmalar gerekçesiyle "atlandı" olarak gösterilir.

**Genel sonuç.** Gerçek gece operasyonunda önerilen yöntem şudur:

- Aday sayısı küçükse (örneğin depoya en yakın ~18 aday) **Held–Karp** ile kesin çözüm alınmalıdır.
- Aday sayısı büyükse **Kaynak Tahsisi DP** ve **Açgözlü En Yakın Komşu** birlikte çalıştırılıp daha iyi sonuç seçilmelidir. İkisi birlikte 17.000 adayda bile 20 ms'nin altında kalır. Seyrek adaylarda Kaynak DP, yoğun adaylarda En Yakın Komşu öne çıktı.
- Saf açgözlü yöntemler mikro saniyeler içinde çalışır ve hızlı bir ilk çözüm olarak değerlidir, ancak küçük örneklerde optimumdan %5–20 daha uzun yol bulur.
- Nokta düzeyinde 0/1 Knapsack, rota geometrisini göz ardı ettiği için bu probleme uygun değildir.

---

## 9. Çalıştırma

Ayrıntılar için kök dizindeki `README.md` dosyasına bakın. Kısaca:

```powershell
cd core; .\build.ps1                       # C çekirdeğini derler (CLion GCC)
node core\run_benchmarks.js                # tüm deneyleri yeniden üretir (~35 sn)
cd web; npm install; npm run build; cd ..  # arayüzü derler
node server\server.js                      # http://localhost:3001
```
