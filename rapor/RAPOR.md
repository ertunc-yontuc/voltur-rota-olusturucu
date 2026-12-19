# Paylaşımlı Elektrikli Scooterlar için Kapasite Kısıtlı Toplama, Batarya Değişimi ve Rota Optimizasyonu

**BMT317 Algoritmalar, Dönem Projesi Raporu**
Ders sorumlusu: Doç. Dr. Adem Tekerek
Uygulama adı: Voltur. C11 çekirdek (GCC 15.2, CLion MinGW), Node köprüsü, React ve MapLibre harita arayüzü

## 1. Problem

Paylaşımlı e-scooter işletmeleri her gece sokaktaki scooterlara bakım ekibi gönderir. Ekip bir kamyonetle çıkar ve uğradığı scooterda iki işten birini yapar:

- **Batarya değişimi:** Bataryası düşük scooterın bataryası yerinde değiştirilir. Bir yedek batarya harcar.
- **Toplama:** Arızalı ya da bataryası %5'in altında olan scooter kasaya yüklenip başlangıç noktasına getirilir. Kasada bir scooterlık yer kaplar.

Kamyonette en çok **B** yedek batarya ve **C** scooterlık yer, ekibin **T** dakikalık vardiyası vardır. Bakım bekleyen scooter sayısı çoğunlukla B + C'den fazladır. Sistem iki karar verir:

1. **Hangi** scooterlara gidilecek?
2. **Hangi sırayla** gidilecek?

Aynı yol ağı üzerinde, kullanıcının bulunduğu konumdan istenen scootera ya da adrese e-scooter için **seçenekli yol tarifi** de verilir: en hızlı, en kısa ve alternatif.

### 1.1 Model

Durak 0 başlangıç konumu, 1..K aday scooterlardır. Adaylar iki kümeye ayrılır: D (bataryası değişecekler) ve P (toplanacaklar). t(i,j), i'den j'ye kamyonetle en kısa sürüş süresidir. Hizmet süresi sᵢ, batarya değişiminde 4, yüklemede 5 dakikadır. Rota R = (0, r₁, …, r_m, 0) için:

- Yedek batarya kısıtı: |R ∩ D| ≤ B
- Kasa kısıtı: |R ∩ P| ≤ C
- Vardiya kısıtı: Σ t(rₖ, rₖ₊₁) + Σ s(rₖ) ≤ T
- Amaç: önce m en büyük, eşitlikte Σ t(rₖ, rₖ₊₁) en küçük

İki iş amaçta eşit sayılır. Toplanan scooterlar yalnızca başlangıçta indirilir; boşalan bataryalar yedeklerin yerine konduğu için ayrıca yer kaplamaz.

**Proje formundan fark:** Formda "toplam yolu en aza indirme" yazılmıştı; uygulama toplam **sürüş süresini** en aza indirir. Vardiya kısıtı dakikayla ölçülür ve sokakların hızları farklıdır, bu yüzden en kısa yol her zaman en çok scootera yetişen yol değildir. Kilometre her planda ayrıca raporlanır. Tek yönlü sokaklar yüzünden t(i,j) ≠ t(j,i) olabilir.

Bu, iki kapasite kısıtlı bir **Orienteering Problem**'dir ve NP-zordur. Bu yüzden küçük K için kesin, büyük K için yaklaşık yöntemler kullanılır.

### 1.2 Veri

| Veri | Kaynak |
|---|---|
| Yol ağı | OpenStreetMap (ODbL), Overpass API, 19 Aralık 2026. Enlem 39,82–40,03, boylam 32,64–32,95. 54.396 kavşak, 137.353 yönlü yay, 7.990 ad. En büyük güçlü bağlı bileşen alınmıştır; böylece her noktadan her noktaya yol vardır. Otoyol ve çevre yolu gibi 3.416 yay scootera kapalıdır; kalan scooter ağı da kendi içinde güçlü bağlıdır. |
| Yay süresi | Uzunluk / yol tipine göre varsayılan ortalama hız. Kamyonet: otoyol 80, çevre yolu 50, ana cadde 30, konut sokağı 18 km/sa. E-scooter: cadde 20, konut sokağı 17 km/sa. Tahmindir, trafik içermez. |
| Filo | **Sentetik.** Gazi Üniversitesi çevresindeki 6 yoğunluk merkezi ve 3,5 km'lik daire; batarya = 100·u^1,3; her scooter %6 olasılıkla arızalı. Tohum sabitse filo aynıdır. |

### 1.3 Programlama dili

Proje formunda dil olarak Python yazılmıştı. Çekirdek C11 ile, köprü Node.js ile, arayüz React ile geliştirildi. Teknik gerekçeler:

- **Hız:** Bir gece planı 150'ye kadar Dijkstra çalıştırır; her biri 54 bin kavşaklı ağda on binlerce kavşak inceleyebilir. Held–Karp 18 adayda 2¹⁸ küme dolaşır. Derlenen C kodu bunları harita üzerinde beklemeden kullanılabilecek sürede bitirir.
- **Bellek ölçümü:** Proje formu yöntemlerin bellek kullanımının da karşılaştırılmasını ister. C'de bütün ayırmalar tek bir izleyiciden geçirildiği için her yöntemin tepe belleği bayt düzeyinde ölçülür.
- **Elle kodlama:** C'nin standart kütüphanesinde yığın, öncelik kuyruğu ya da graf yapısı yoktur; hepsi projede yazıldı.
- **Arayüz:** Etkileşimli harita tarayıcıda çalışır. React arayüzü kurar, Node.js yalnızca tarayıcıyla C programı arasında köprüdür; hiçbir algoritma JavaScript'te değildir.

Algoritmalar ve karmaşıklıkları dilden bağımsızdır; Python ile bir hız karşılaştırması yapılmamıştır.

## 2. Sistem akışı

1. Filo bataryaya göre **Merge Sort** ile sıralanır.
2. Eşik konumu **Binary Search** ile bulunur; soldakiler düşük bataryalıdır. Arızalı scooterlar bataryası dolu olsa da adaylara eklenir. Arızalı ya da bataryası %5'in altında olan aday **toplanacak**, ötekiler **bataryası değişecek** diye ayrılır.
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
| Greedy Nearest Neighbor | Açgözlü | Basit plan | O(N·K) | O(K) |
| Dynamic Programming (Resource Allocation) | Dinamik programlama | Akıllı plan | O(Z·B²·C² + B·C·N·K) | O(Z·B·C) |
| 2-opt Local Search | Yerel iyileştirme | Dynamic Programming rotasını kısaltma | O(tur·N²·K) | O(K) |
| Held–Karp | Dinamik programlama, kesin | En iyi çözüm, referans | O(2ᴷ·K²) | O(2ᴷ·K) |

N = B + C, bir turda en çok hizmet verilebilecek scooter sayısıdır. 2-opt ve yerel arama, akıllı planın en çok 2(C+1) başlangıcının her birinde çalışır.

**Aynı alt problemi çözen yöntemler:** en kısa yol için Dijkstra ve A\*; gece planı için Greedy Nearest Neighbor, Dynamic Programming ve Held–Karp; eşik araması için Binary Search ve (karşılaştırma amacıyla) Linear Search.

### 3.1 Dynamic Programming (Resource Allocation)

Adayların alanı Z = 12 bölgeye ayrılır. cost[z][i][j], z bölgesinde en yakın komşu zinciriyle i batarya değiştirip j scooter toplamanın tahmini süresidir.

F[z][b][c] = min₀≤i≤b, 0≤j≤c ( F[z−1][b−i][c−j] + cost[z][i][j] )

b ≤ B ve c ≤ C olduğundan iki kapasite de durum uzayının içindedir. Tablonun son satırı, yedek batarya ile kasa yerinin nasıl paylaşılacağını gösterir: her c için T'ye sığan en büyük b bir başlangıç planıdır. Maliyetler tahmin olduğundan T %15 esnetilerek bir kez daha denenir, fazla duraklar atılır. Her başlangıçta duraklar 2-opt ile sıralanır, yerel arama ile rotadaki bir scooter daha ucuz biriyle değiştirilir, artan süre yeni scooterlarla doldurulur; her adımda iki kapasite ve vardiya yeniden denetlenir. Planların en iyisi alınır. Bölge maliyeti tahmin olduğundan sonuç kesin en iyi değildir.

### 3.2 Held–Karp

dp[S][j], başlangıçtan çıkıp S kümesini gezen ve j'de biten en kısa sürüştür. Değişim sayısı B'yi ya da toplama sayısı C'yi aşan kümeler genişletilmez. Kalan bütün S ve j'ler denendiği için sonuç kesindir. Bir kümenin hizmet süresi gezme sırasından bağımsız olduğu için dp'de yalnızca sürüş tutulur. 18 adayda 23,8 MB bellek kullanır; her yeni aday süreyi ve belleği yaklaşık iki katına çıkarır.

### 3.3 A\* ve sezgiseli

h(v) = 0,995 · düzlemsel kuş uçuşu(v, hedef) / en yüksek hız. Hiçbir yol kuş uçuşundan kısa, taşıt da kendi en yüksek hızından (scooter 20, kamyonet 80 km/sa) hızlı olmadığından h gerçek süreyi aşmaz ve A\* en iyi yolu bulur. İlk sürümde haversine formülü kullanılıyordu: A\* daha az kavşak incelediği halde trigonometri yüzünden Dijkstra'dan yavaştı (ilk sürümün yol ağında, 14 km'de 39,3 ms'ye karşı 19,6 ms). Tek karekök gerektiren alt sınıra geçince öne geçti.

### 3.4 Yol seçenekleri

En hızlı yol süre, en kısa yol metre maliyetiyle bulunur. Alternatif için bulunan yolların sokakları 1,4 katı pahalı sayılıp arama yinelenir. Sonuç öteki yollarla %70'ten az örtüşüyorsa ve en hızlının 1,6 katı + 1 dakikadan uzun değilse gösterilir.

## 4. Deney koşulları

- Windows 11, GCC 15.2 -O2, tek iş parçacığı. Deneyler art arda çalıştırılmıştır.
- Bellek, izlenen yığın ayırmalarının tepe değeridir; özyineleme yığını dahil değildir. 1 KB = 1.024 bayt, 1 MB = 1.048.576 bayttır (Held–Karp'ın 24.903.680 baytı 23,8 MB eder).
- Bilgisayar başka işlerle de meşgul olabildiğinden aynı deneyin süreleri koşular arasında birkaç kat oynayabilir: 14 km'lik Dijkstra sorgusu önceki bir koşuda (biraz daha küçük ağda) 22,9 ms, bu koşuda 3,14 ms sürmüştür. Süreler büyüklük mertebesi olarak okunmalıdır; düğüm, karşılaştırma ve kalite sayıları ise her koşuda aynıdır.
- Yol araması e-scooter süreleriyle, gece planı kamyonet süreleriyle ölçülmüştür.
- Yeniden üretmek için: `node core/run_benchmarks.js`. Ham sonuçlar `results/` klasöründedir.

## 5. Sonuçlar

### 5.1 En kısa yol: Dijkstra ve A\* (54.396 kavşak, satır başına 150 sorgu)

| Kuş uçuşu | Dijkstra kavşak | A\* kavşak | Dijkstra süre | A\* süre | Dijkstra bellek | A\* bellek |
|---:|---:|---:|---:|---:|---:|---:|
| 1 km | 1.078 | 305 | 0,524 ms | 0,452 ms | 1,45 MB | 1,45 MB |
| 2 km | 2.617 | 647 | 0,601 ms | 0,401 ms | 1,45 MB | 1,45 MB |
| 4 km | 6.690 | 1.511 | 0,842 ms | 0,436 ms | 1,45 MB | 1,45 MB |
| 8 km | 16.904 | 3.544 | 1,76 ms | 0,636 ms | 1,45 MB | 1,45 MB |
| 14 km | 33.302 | 7.646 | 3,14 ms | 1,03 ms | 1,45 MB | 1,45 MB |

İki yöntemin yol süreleri bütün sorgularda aynıdır. A\* kavşakların yaklaşık %72–79 kadarını atlar; scooter hızları birbirine yakın olduğu için sezgisel gerçek süreye yakındır. Bellekleri eşittir: ikisi de her kavşak için uzaklık, önceki yay ve yığın dizilerini baştan ayırır. A\* daha az kavşağa bakar ama daha az bellek kullanmaz.

### 5.2 Plan kalitesi (20 örnek, B = 8, C = 3, T = 60 dk)

"Scooter" ortalama hizmet verilen (değişim + toplama) sayıdır. "Fazla sürüş", en iyiyle aynı sayıda scootera hizmet verilen örneklerdeki ortalama farktır. "En iyi", kesin çözümün aynen bulunduğu örneklerin oranıdır.

| K | Greedy scooter | DP scooter | Held–Karp scooter | Greedy fazla sürüş | DP fazla sürüş | Greedy en iyi | DP en iyi |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 8 | 7,45 | 7,55 | 7,55 | %16,7 | %1,8 | %5 | %90 |
| 10 | 8,35 | 8,50 | 8,55 | %20,3 | %1,0 | %0 | %75 |
| 12 | 8,45 | 9,00 | 9,00 | %25,5 | %1,8 | %0 | %75 |
| 14 | 8,75 | 9,25 | 9,30 | %31,6 | %3,7 | %0 | %60 |
| 16 | 8,95 | 9,40 | 9,40 | %24,4 | %4,2 | %0 | %50 |
| 18 | 8,95 | 9,60 | 9,70 | %22,8 | %4,7 | %0 | %45 |

Tablolarda DP, 2-opt ve yerel arama ile iyileştirilmiş Dynamic Programming planıdır. 18 adayda en iyiden ortalama 0,10 scooter geridedir; Greedy Nearest Neighbor ise 0,75 scooter kaybeder.

### 5.3 Plan yöntemlerinin süresi ve belleği (aynı örnekler)

| K | Greedy süre | DP süre | Held–Karp süre | Greedy bellek | DP bellek | Held–Karp bellek |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 0,0007 ms | 0,016 ms | 0,058 ms | 9 B | 1,9 KB | 11,3 KB |
| 10 | 0,0008 ms | 0,020 ms | 0,293 ms | 11 B | 1,9 KB | 55,0 KB |
| 12 | 0,0010 ms | 0,025 ms | 1,39 ms | 13 B | 2,0 KB | 260,0 KB |
| 14 | 0,0010 ms | 0,034 ms | 5,97 ms | 15 B | 2,0 KB | 1,17 MB |
| 16 | 0,0012 ms | 0,039 ms | 19,2 ms | 17 B | 2,0 KB | 5,31 MB |
| 18 | 0,0012 ms | 0,045 ms | 61,3 ms | 19 B | 2,0 KB | 23,8 MB |

18 adayda Greedy 19 B, DP 2,0 KB, Held–Karp 23,8 MB bellek kullanır. Kesin çözümün bedeli DP'nin yaklaşık 12.200 katı bellektir. Sayılar Big-O ile uyumludur:

- **Greedy, O(K):** yalnızca "gidildi" dizisi tutar, aday başına bir bayt.
- **DP, O(Z·B·C):** tablo kapasitelere bağlıdır, aday sayısı artınca neredeyse büyümez.
- **Held–Karp, O(2ᴷ·K):** her iki yeni adayda yaklaşık 4,5 kat büyür. 18 aday sınırının nedeni budur.

Ölçülen bellek, yöntemin çalışırken ayırdığı ek bellektir; üçünün de okuduğu süre matrisi (K+1)²·4 bayt olup dahil değildir.

### 5.4 Ölçeklenebilirlik (5 tohum, B = 30, C = 10, T = 180 dk)

| Filo | Bakım bekleyen | Aday K | Greedy scooter, sürüş | DP scooter, sürüş |
|---:|---:|---:|---:|---:|
| 100 | 41 | 41 | 22,4 (8,4 toplama), 78,6 dk | 25,2 (8,2 toplama), 68,7 dk |
| 1.000 | 372 | 150 | 34,8 (10,0 toplama), 27,8 dk | 35,4 (9,8 toplama), 26,3 dk |
| 5.000 | 1.909 | 150 | 39,4 (10,0 toplama), 11,2 dk | 38,8 (9,2 toplama), 12,5 dk |
| 10.000 | 3.815 | 150 | 39,2 (10,0 toplama), 9,9 dk | 39,8 (9,8 toplama), 7,8 dk |
| 50.000 | 19.119 | 150 | 40,0 (10,0 toplama), 2,0 dk | 40,0 (10,0 toplama), 0,4 dk |

| Filo | Sıralama ve arama | Süre matrisi | Greedy süre | DP süre | Greedy bellek | DP bellek |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 0,0075 ms | 107,8 ms | 0,0023 ms | 1,39 ms | 49 B | 16,7 KB |
| 1.000 | 0,049 ms | 72,3 ms | 0,010 ms | 10,7 ms | 151 B | 17,4 KB |
| 5.000 | 0,305 ms | 43,7 ms | 0,011 ms | 6,00 ms | 151 B | 17,4 KB |
| 10.000 | 0,528 ms | 40,6 ms | 0,0100 ms | 5,22 ms | 151 B | 17,4 KB |
| 50.000 | 2,50 ms | 24,1 ms | 0,014 ms | 4,36 ms | 151 B | 17,4 KB |

- Darboğaz plan değil, süre matrisidir. Filo büyüyünce adaylar yakınlaşır, Dijkstra daha erken durur.
- Plan belleği filoyla birlikte büyümez, çünkü aday sayısı 150 ile sınırlıdır.
- DP her zaman kazanmaz: 5.000 scooterda Greedy ortalama 39,4, DP 38,8 scootera hizmet vermiştir. Adayların çok sık olduğu bu durumda bölge maliyeti tahmini yanıltabilir ve yerel arama bunu her örnekte düzeltemez. Uygulama bu yüzden ikisini de çalıştırıp iyi olanı "Önerilen" diye işaretler.
- En yakın 150 adayla sınırlama büyük filolarda en iyiliği garanti etmez; matrisin O(K²) belleğini ve süresini sınırlar.

### 5.5 Sıralama ve arama

| n | Merge Sort | Karşılaştırma | Ek bellek | Binary Search | Linear Search |
|---:|---:|---:|---:|---:|---:|
| 100 | 0,0046 ms | 601 | 0,8 KB | 6,7 adım | 49 adım |
| 1.000 | 0,056 ms | 9.360 | 7,8 KB | 10,0 adım | 503 adım |
| 5.000 | 0,381 ms | 58.272 | 39 KB | 12,4 adım | 2.474 adım |
| 10.000 | 0,699 ms | 126.553 | 78 KB | 13,4 adım | 4.975 adım |
| 50.000 | 4,25 ms | 747.726 | 391 KB | 15,7 adım | 24.772 adım |

Karşılaştırma sayısı n·log₂n ile, arama adımı log₂n ile uyumludur. Merge Sort öğe başına 8 bayt ek bellek ister; iki arama da sabit bellekle çalışır.

## 6. Doğruluk

`scooter test` 17 sınama yapar, hepsi geçmiştir:

| Sınanan | Referans | Durum sayısı |
|---|---|---:|
| Merge Sort (sıralılık, kararlılık) | Anahtar sayımı, kimlik sırası | 78 |
| Binary Search | Linear Search | 8.112 |
| Binary Heap | Çıkış sırası | 200 |
| En yakın sokak dizini | Bütün sokakları tarama | 60 |
| Dijkstra | Bellman–Ford gevşetmesi | 15 |
| A\*, çok hedefli Dijkstra | Dijkstra | 150 + 150 |
| Yolların bağlılığı ve maliyeti | Yay yay toplama | 300 |
| E-scooter otoyola girmiyor | Yay bayrakları | 50 |
| Held–Karp | Kapasitelere uyan bütün sıraları deneme (K ≤ 7) | 500 |
| Planların kısıtları, üst sınır, 2-opt | Held–Karp; batarya, kasa ve vardiyanın ayrıca sayılması | 500 örnek |
| Gerçek ağda uçtan uca plan | Eşik sayımı, kısıtlar | 4 |
| Toplanacakların ayrılması | Arıza ve batarya durumu | 4 |
| Elle seçilen scooterların planı | Seçilen küme, kısıtlar | 12 |

## 7. Sınırlılıklar

- Filo sentetiktir; gerçek operatör verisi yoktur.
- Sürüş süreleri yol tipine dayalı tahmindir. Trafik, trafik ışığı ve dönüş yasakları modellenmemiştir. Uygulama gerçek sürüşte navigasyon yerine kullanılmamalıdır.
- Ağda yalnızca taşıt trafiğine açık sokaklar vardır; yaya ve bisiklet yolları alınmamıştır.
- Tek kamyonet ve tek vardiya planlanır; kamyonet gün içinde başlangıca dönüp boşaltma yapmaz.
- Arıza oranı, %5 toplama eşiği, 4 ve 5 dakikalık hizmet süreleri varsayımdır; kapasiteler arayüzden değiştirilebilir.

## 8. Çalıştırma

`README.md` dosyasına bakınız.
