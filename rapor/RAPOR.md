# Voltur: Paylaşımlı E-Scooter Gece Batarya Değişim Planlaması

**BMT317 Algoritmalar, Dönem Projesi Raporu**
Ders sorumlusu: Doç. Dr. Adem Tekerek
Uygulama: C11 çekirdek (GCC 15.2, CLion MinGW), Node köprüsü, React ve MapLibre harita arayüzü

## 1. Problem

Paylaşımlı e-scooter işletmeleri her gece bataryası azalan scooterların bataryalarını değiştirmek için bir görevli çıkarır. Görevli de e-scooter ile dolaşır; yanında **B** yedek batarya, **T** dakikalık vardiyası vardır. Düşük bataryalı scooter sayısı çoğunlukla B'den fazladır. Sistem iki karar verir:

1. **Hangi** scooterlara gidilecek?
2. **Hangi sırayla** gidilecek?

Aynı yol ağı üzerinde, görevlinin bulunduğu konumdan istenen scootera ya da adrese **seçenekli yol tarifi** de verilir: en hızlı, en kısa ve alternatif.

### 1.1 Model

Durak 0 başlangıç konumu, 1..K aday scooterlardır. t(i,j), i'den j'ye yol ağındaki en kısa sürüş süresi; s bir batarya değişiminin süresidir. Rota R = (0, r₁, …, r_m, 0) için:

- Kısıtlar: m ≤ B ve Σ t(rₖ, rₖ₊₁) + m·s ≤ T
- Amaç: önce m en büyük, eşitlikte Σ t(rₖ, rₖ₊₁) en küçük

İkincil amaçta kilometre yerine sürüş süresi kullanılır. Vardiya kısıtı zamanla ölçüldüğü ve gerçek sokakların hızları farklı olduğu için bu seçim yapılmıştır; rotanın kilometresi ayrıca raporlanır. Tek yönlü sokaklar yüzünden t(i,j) ≠ t(j,i) olabilir.

Bu, NP-zor olan **Orienteering Problem**'dir. Bu yüzden küçük K için kesin, büyük K için yaklaşık yöntemler kullanılır.

### 1.2 Veri

| Veri | Kaynak |
|---|---|
| Yol ağı | OpenStreetMap (ODbL), Overpass API, 19 Aralık 2026. Enlem 39,82–40,03, boylam 32,64–32,95. Scootera kapalı olan otoyol ve çevre yolları ağa alınmaz. 52.464 kavşak, 133.880 yönlü yay, 7.965 ad. En büyük güçlü bağlı bileşen alınmıştır; böylece her noktadan her noktaya yol vardır. |
| Yay süresi | Uzunluk / yol tipine göre varsayılan ortalama hız (cadde 20, konut sokağı 17, servis yolu 12, yaya öncelikli sokak 10 km/sa). Tahmindir, trafik içermez. |
| Filo | **Sentetik.** Gazi Üniversitesi çevresindeki 6 yoğunluk merkezi ve 3,5 km'lik daire; batarya = 100·u^1,3. Tohum sabitse filo aynıdır. |

## 2. Sistem akışı

1. Filo bataryaya göre **Merge Sort** ile sıralanır.
2. Eşik konumu **Binary Search** ile bulunur; soldakiler düşük bataryalıdır.
3. Adaylar başlangıca sürüş süresine göre sıralanır. Vardiyaya sığmayanlar elenir, çok aday varsa en yakın 150'si alınır.
4. Her duraktan bir **Dijkstra** ile K×K süre matrisi çıkarılır.
5. Seçim ve sıralama **Greedy Nearest Neighbor**, **Dynamic Programming** ve K ≤ 18 ise **Held–Karp** ile yapılır.
6. Haritadaki yol **A\*** ile bulunur. Yol tarifinde kullanıcı A\* ya da Dijkstra seçer; ikisinin incelediği kavşak sayısı ekranda karşılaştırılır.

**Scooter seçimi:** Otomatik kipte adayları batarya eşiği belirler. Elle seçimde eşik yerine kullanıcının haritadan ya da listeden işaretlediği scooterlar (en çok 40) aday olur; sonraki adımlar aynıdır.

**Algoritma seçimi:** Gece planı için bütün yöntemler çalıştırılır, kullanıcı istediğinin rotasını seçer. Held–Karp yalnızca en çok 18 adayla kullanılabilir; bu sınıra elle seçimle inilebilir.

## 3. Algoritmalar

Yalnızca işe yarayan sekiz algoritma tutulmuştur. Hepsi ve kullandıkları Binary Heap elle kodlanmıştır; hazır sıralama, yığın veya graf kütüphanesi yoktur.

| Algoritma | Yaklaşım | Görevi | Zaman | Ek bellek |
|---|---|---|---|---|
| Merge Sort | Böl ve yönet | Filoyu sıralama | O(n log n) | O(n) |
| Binary Search | Böl ve yönet | Eşiği bulma | O(log n) | O(1) |
| Dijkstra | Açgözlü, graf | Süre matrisi | O((V+E) log V) | O(V) |
| A\* | Sezgisel arama, graf | Yol tarifi | O((V+E) log V) | O(V) |
| Greedy Nearest Neighbor | Açgözlü | Basit plan | O(B·K) | O(K) |
| Dynamic Programming (Resource Allocation) | Dinamik programlama | Akıllı plan | O(Z·B² + K·B) | O(Z·B) |
| 2-opt Local Search | Yerel iyileştirme | Dynamic Programming rotasını kısaltma | O(tur·B²·K) | O(K) |
| Held–Karp | Dinamik programlama, kesin | En iyi çözüm, referans | O(2ᴷ·K²) | O(2ᴷ·K) |

**Aynı alt problemi çözen yöntemler:** en kısa yol için Dijkstra ve A\*; gece planı için Greedy Nearest Neighbor, Dynamic Programming ve Held–Karp; eşik araması için Binary Search ve (karşılaştırma amacıyla) Linear Search.

### 3.1 Dynamic Programming (Resource Allocation)

Adayların alanı Z = 12 bölgeye ayrılır. cost[z][k], z bölgesinde en yakın komşu zinciriyle k batarya değiştirmenin tahmini süresidir.

F[z][b] = min₀≤k≤b ( F[z−1][b−k] + cost[z][k] )

T'ye sığan en büyük b seçilir. Duraklar 2-opt ile sıralanır, yerel arama ile rotadaki bir scooter daha ucuz biriyle değiştirilir, artan süre yeni scooterlarla doldurulur. Bölge maliyeti tahmin olduğundan sonuç kesin en iyi değildir.

### 3.2 Held–Karp

dp[S][j], başlangıçtan çıkıp S kümesini gezen ve j'de biten en kısa sürüştür. Bütün S ve j'ler denendiği için sonuç kesindir. 18 adayda 24,9 MB bellek kullanır; her yeni aday süreyi ve belleği yaklaşık iki katına çıkarır.

### 3.3 A\* ve sezgiseli

h(v) = 0,995 · düzlemsel kuş uçuşu(v, hedef) / en yüksek hız. Hiçbir yol kuş uçuşundan kısa, scooter da en yüksek hızdan (20 km/sa) hızlı olmadığından h gerçek süreyi aşmaz ve A\* en iyi yolu bulur. İlk sürümde haversine formülü kullanılıyordu: A\* daha az kavşak incelediği halde trigonometri yüzünden Dijkstra'dan yavaştı (ilk sürümün yol ağında, 14 km'de 39,3 ms'ye karşı 19,6 ms). Tek karekök gerektiren alt sınıra geçince öne geçti.

### 3.4 Yol seçenekleri

En hızlı yol süre, en kısa yol metre maliyetiyle bulunur. Alternatif için bulunan yolların sokakları 1,4 katı pahalı sayılıp arama yinelenir. Sonuç öteki yollarla %70'ten az örtüşüyorsa ve en hızlının 1,6 katı + 1 dakikadan uzun değilse gösterilir.

## 4. Deney koşulları

- Windows 11, GCC 15.2 -O2, tek iş parçacığı. Deneyler art arda çalıştırılmıştır.
- Bellek, izlenen yığın ayırmalarının tepe değeridir; özyineleme yığını dahil değildir.
- Bilgisayar başka işlerle de meşgul olabildiğinden aynı deneyin süreleri koşular arasında yaklaşık 2 kata kadar oynamıştır. Süreler büyüklük mertebesi olarak okunmalıdır; düğüm, karşılaştırma ve kalite sayıları ise her koşuda aynıdır.
- Yeniden üretmek için: `node core/run_benchmarks.js`. Ham sonuçlar `results/` klasöründedir.

## 5. Sonuçlar

### 5.1 En kısa yol: Dijkstra ve A\* (52.464 kavşak, satır başına 150 sorgu)

| Kuş uçuşu | Dijkstra kavşak | A\* kavşak | Dijkstra | A\* |
|---:|---:|---:|---:|---:|
| 1 km | 896 | 259 | 2,3 ms | 1,9 ms |
| 2 km | 2.594 | 591 | 2,7 ms | 1,8 ms |
| 4 km | 5.978 | 1.300 | 5,3 ms | 2,8 ms |
| 8 km | 16.262 | 3.394 | 10,8 ms | 3,6 ms |
| 14 km | 32.166 | 7.658 | 22,9 ms | 7,0 ms |

İki yöntemin yol süreleri bütün sorgularda aynıdır. A\* kavşakların yaklaşık %71–79'unu atlar; scooter hızları birbirine yakın olduğu için sezgisel gerçek süreye yakındır. Bellekleri eşittir (yaklaşık 1,5 MB).

### 5.2 Plan kalitesi (20 örnek, B = 10, T = 60 dk)

"Scooter" ortalama kurtarılan sayıdır. "Fazla sürüş", en iyiyle aynı sayıda scooter kurtarılan örneklerdeki ortalama farktır.

| K | Greedy scooter | DP scooter | En iyi scooter | Greedy fazla sürüş | DP fazla sürüş | Held–Karp süresi |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 7,60 | 7,75 | 7,75 | %21,4 | %4,2 | 0,36 ms |
| 10 | 8,40 | 8,75 | 8,90 | %16,0 | %1,5 | 1,7 ms |
| 12 | 8,55 | 9,25 | 9,25 | %17,2 | %4,2 | 8,3 ms |
| 14 | 8,65 | 9,10 | 9,40 | %15,0 | %5,0 | 32,6 ms |
| 16 | 8,65 | 9,10 | 9,60 | %18,6 | %7,3 | 103 ms |
| 18 | 8,60 | 9,25 | 9,65 | %19,7 | %8,7 | 315 ms |

Tablolarda DP, 2-opt ile iyileştirilmiş Dynamic Programming planıdır. Bu deneyde 0,15 ms'nin altında kalıp en iyiye yakın sonuç verir; 18 adayda en iyiden ortalama 0,4 scooter geridedir. Greedy Nearest Neighbor en hızlısıdır ama aynı durumda ortalama 1,05 scooter kaybeder.

### 5.3 Ölçeklenebilirlik (5 tohum, B = 30, T = 180 dk)

| Filo | Düşük batarya | Aday K | Sıralama ve arama | Matris | Greedy | DP |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 37 | 37 | 0,05 ms | 470 ms | 19,8 scooter, 94,6 dk | 22,4 scooter, 84,9 dk |
| 1.000 | 333 | 150 | 0,34 ms | 399 ms | 30,0 scooter, 31,4 dk | 30,0 scooter, 28,0 dk |
| 5.000 | 1.711 | 150 | 2,1 ms | 144 ms | 30,0 scooter, 15,0 dk | 30,0 scooter, 11,4 dk |
| 10.000 | 3.412 | 150 | 3,1 ms | 190 ms | 30,0 scooter, 5,0 dk | 30,0 scooter, 5,0 dk |
| 50.000 | 17.174 | 150 | 15,5 ms | 242 ms | 30,0 scooter, 1,5 dk | 30,0 scooter, 0,4 dk |

- Darboğaz plan değil, süre matrisidir. Filo büyüyünce adaylar yakınlaşır, Dijkstra daha erken durur.
- DP ortalamada bütün boyutlarda daha iyidir; 10.000 scooterda fark yok denecek kadar azdır (4,97 ve 5,00 dk). Yaklaşık bir yöntem olduğundan her örnekte kazanması garanti değildir. Uygulama bu yüzden ikisini de çalıştırıp iyi olanı "Önerilen" diye işaretler.
- En yakın 150 adayla sınırlama büyük filolarda en iyiliği garanti etmez; matrisin O(K²) belleğini ve süresini sınırlar.

### 5.4 Sıralama ve arama

| n | Merge Sort | Karşılaştırma | Ek bellek | Binary Search | Linear Search |
|---:|---:|---:|---:|---:|---:|
| 100 | 0,012 ms | 601 | 0,8 KB | 6,7 adım | 49 adım |
| 1.000 | 0,211 ms | 9.360 | 7,8 KB | 10,0 adım | 503 adım |
| 5.000 | 1,1 ms | 58.272 | 39 KB | 12,4 adım | 2.474 adım |
| 10.000 | 3,6 ms | 126.553 | 78 KB | 13,4 adım | 4.975 adım |
| 50.000 | 22,3 ms | 747.726 | 391 KB | 15,7 adım | 24.772 adım |

Karşılaştırma sayısı n·log₂n ile, arama adımı log₂n ile uyumludur.

## 6. Doğruluk

`scooter test` 15 sınama yapar, hepsi geçmiştir:

| Sınanan | Referans | Durum sayısı |
|---|---|---:|
| Merge Sort (sıralılık, kararlılık) | Anahtar sayımı, kimlik sırası | 78 |
| Binary Search | Linear Search | 8.112 |
| Binary Heap | Çıkış sırası | 200 |
| En yakın sokak dizini | Bütün sokakları tarama | 60 |
| Dijkstra | Bellman–Ford gevşetmesi | 15 |
| A\*, çok hedefli Dijkstra | Dijkstra | 150 + 150 |
| Yolların bağlılığı ve maliyeti | Yay yay toplama | 300 |
| Held–Karp | Bütün sıraları deneme (K ≤ 7) | 300 |
| Planların kısıtları, üst sınır, 2-opt | Held–Karp ve kısıt denetimi | 300 örnek |
| Gerçek ağda uçtan uca plan | Eşik sayımı, kısıtlar | 4 |
| Elle seçilen scooterların planı | Seçilen küme, kısıtlar | 12 |

## 7. Sınırlılıklar

- Filo sentetiktir; gerçek operatör verisi yoktur.
- Sürüş süreleri yol tipine dayalı tahmindir. Trafik, trafik ışığı ve dönüş yasakları modellenmemiştir. Uygulama gerçek sürüşte navigasyon yerine kullanılmamalıdır.
- Ağda yalnızca taşıt trafiğine açık sokaklar vardır; yaya ve bisiklet yolları alınmamıştır.
- Tek görevli ve tek vardiya planlanır. Yedek bataryaların ağırlığı ve görevlinin kendi scooterının menzili modellenmemiştir; bir scooter ile 20 batarya taşımak iyimser bir varsayımdır.

## 8. Çalıştırma

`README.md` dosyasına bakınız.
