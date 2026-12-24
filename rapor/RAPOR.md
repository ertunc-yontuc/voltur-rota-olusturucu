# Paylaşımlı Elektrikli Scooterlar için Kapasite Kısıtlı Toplama, Batarya Değişimi ve Rota Optimizasyonu

**BMT317 Algoritmalar, Dönem Projesi Raporu**
Ders sorumlusu: Doç. Dr. Adem Tekerek

## 1. Problem Tanımı ve Özgünlük

### 1.1 Problemin tanımı

Paylaşımlı e-scooter işletmeleri her gece sokaktaki scooterlara bakım ekibi göndermektedir. Ekip bir kamyonetle çıkar ve uğradığı scooterda iki işten birini yapar:

- **Batarya değişimi:** Bataryası düşük scooterın bataryası yerinde değiştirilir ve bir yedek batarya harcanır.
- **Toplama:** Arızalı ya da bataryası %5'in altında olan scooter kasaya yüklenip başlangıç noktasına getirilir.

Kamyonette en çok **B** yedek batarya ve **C** scooterlık yer, ekibin ise **T** dakikalık vardiyası vardır. Bakım bekleyen scooter sayısı çoğunlukla bu sınırlardan fazla olduğu için iki karar verilmelidir: **hangi** scooterlara gidilecek ve **hangi sırayla** gidilecek? Bu projede bu iki kararı veren **Voltur** adlı uygulama geliştirilmiştir.

![Şekil 1.1 – Voltur uygulamasında 20 batarya değişimi ve 8 toplamadan oluşan gece rotası](img/gece-rotasi.jpg)

Şekil 1.1'de siyah duraklarda batarya değiştirilmekte, beyaz duraklarda scooter kasaya alınmaktadır. Başlangıç noktası Gazi Üniversitesi'dir.

### 1.2 Matematiksel model

Durak 0 başlangıç konumu, 1..K aday scooterlardır. D bataryası değişecek, P toplanacak scooterların kümesidir. t(i,j), i'den j'ye kamyonetle en kısa sürüş süresidir. Hizmet süresi s, batarya değişiminde 4, yüklemede 5 dakikadır. m duraklı bir R rotası için:

- Yedek batarya kısıtı: |R ∩ D| ≤ B
- Kasa kısıtı: |R ∩ P| ≤ C
- Vardiya kısıtı: toplam sürüş süresi + toplam hizmet süresi ≤ T
- Amaç: önce m en büyük, eşitlikte toplam sürüş süresi en küçük

Bu model, iki kapasite kısıtlı bir **Orienteering Problem**'dir ve NP-zordur. Gezgin satıcı probleminden farkı, bütün noktalara gitme zorunluluğunun olmamasıdır.

### 1.3 Projenin özgün yönleri

- Seçim ve sıralama birlikte çözülmektedir. Klasik kargo dağıtım örneğinde ise bütün duraklara gidilir ve yalnızca sıra aranır.
- Yedek batarya ve kasa olmak üzere iki ayrı kapasite aynı anda gözetilmektedir.
- Hesaplar uydurma bir ızgarada değil, Ankara'nın 54.396 kavşaklı gerçek yol ağında yapılmaktadır. Tek yönlü sokaklar korunduğu için gidiş ve dönüş süreleri farklı olabilmektedir.
- Yaklaşık yöntemlerin kalitesi, küçük örneklerde kesin çözümle karşılaştırılarak ölçülmektedir.

### 1.4 Kullanılan veri

| Veri | Kaynak ve özellikler |
|---|---|
| Yol ağı | OpenStreetMap (ODbL), 19 Aralık 2026 tarihli. 54.396 kavşak ve 137.353 yönlü yol parçası. Yalnızca birbirine her iki yönde de ulaşılabilen kısım alınmıştır. |
| Yol süresi | Uzunluk / yol tipine göre varsayılan hız: otoyol 80, çevre yolu 50, ana cadde 30, konut sokağı 18 km/sa. Trafik bilgisi içermez. |
| Scooter filosu | **Sentetiktir.** Gazi Üniversitesi çevresinde 6 yoğunluk merkezi, %6 arıza olasılığı. Tohum sabit olduğu için her çalıştırmada aynı filo üretilir. |

### 1.5 Proje formuna göre değişiklikler

Formda dil olarak Python yazılmıştı; çekirdek **C** ile geliştirilmiştir. Bunun nedeni, 150'ye varan Dijkstra çalıştırmasının harita üzerinde beklemeden bitmesi ve bellek kullanımının bayt düzeyinde ölçülebilmesidir. Python ile bir hız karşılaştırması yapılmamıştır. Ayrıca formdaki "toplam yol" yerine toplam **sürüş süresi** en aza indirilmektedir, çünkü vardiya kısıtı dakikayla ölçülmektedir. Kilometre yine de her planda gösterilmektedir.

## 2. Algoritma Seçimi ve Tasarımı

### 2.1 Çözümün akışı

1. Filo bataryaya göre **Merge Sort** ile sıralanır.
2. Batarya eşiğinin yeri **Binary Search** ile bulunur. Eşiğin altındakiler ve arızalı scooterlar aday olur.
3. Vardiyaya sığmayan adaylar elenir, çok aday varsa başlangıca en yakın 150'si alınır.
4. Her duraktan bir **Dijkstra** çalıştırılarak duraklar arası süre matrisi çıkarılır.
5. Plan **Greedy Nearest Neighbor**, **Dynamic Programming** ve en çok 18 aday varsa **Held–Karp** ile kurulur. Dynamic Programming'in rotası **2-opt** ile kısaltılır.
6. Bulunan rota **A\*** ile haritadaki sokaklara çizilir.

### 2.2 Seçilen algoritmalar ve gerekçeleri

| Algoritma | Görevi | Neden seçildi? |
|---|---|---|
| Merge Sort | Filoyu sıralama | En kötü durumda da O(n log n)'dir ve kararlıdır. Quick Sort'un en kötü durumu O(n²)'dir, Heap Sort kararlı değildir. |
| Binary Search | Eşiği bulma | Filo sıralı olduğu için O(log n) adım yeter. Linear Search O(n) adım ister. |
| Dijkstra | Süre matrisi | Tek çalıştırmada bir duraktan bütün duraklara süreyi verir. Süreler negatif olmadığı için Bellman–Ford'a gerek yoktur. Floyd–Warshall'ın matrisi bu ağda yaklaşık 12 GB tutar. |
| A\* | Tek hedefe yol bulma | Aramayı hedefe yönelttiği için Dijkstra'dan daha az kavşak inceler. |
| Greedy Nearest Neighbor | Hızlı plan | Basit ve çok hızlıdır, öteki yöntemler için kıyas noktasıdır. |
| Dynamic Programming | Kapasiteyi paylaştırma | İki kapasiteyi ve tahmini süreyi aynı tabloda tutar. Klasik 0/1 Knapsack yol süresini hesaba katmaz. |
| 2-opt | Rotayı kısaltma | 3-opt'a göre daha basittir ve bir turu daha hızlıdır. |
| Held–Karp | Kesin çözüm | 18 adayda 18! ≈ 6,4·10¹⁵ sırayı denemek yerine 2¹⁸·18² ≈ 8,5·10⁷ mertebesinde işlem yapar. |

### 2.3 Dynamic Programming tasarımı

Adayların bulunduğu alan Z = 12 bölgeye ayrılmaktadır. cost[z][i][j], z bölgesinde i batarya değiştirip j scooter toplamanın tahmini süresidir. F[z][b][c] ise ilk z bölgede toplam b değişim ve c toplama yapmanın en az tahmini süresidir:

F[z][b][c] = min { F[z−1][b−i][c−j] + cost[z][i][j] : 0 ≤ i ≤ b, 0 ≤ j ≤ c }

b ve c kapasite sınırlarını aşamadığı için iki kısıt da tablonun içindedir. Tablodan vardiyaya sığan paylaşımlar seçilir, duraklar 2-opt ile sıralanır, pahalı duraklar ucuz olanlarla değiştirilir ve artan süre yeni scooterlarla doldurulur. Bölge maliyetleri tahmin olduğu için sonuç kesin en iyi değildir.

### 2.4 Held–Karp tasarımı

dp[S][j], başlangıçtan çıkıp S kümesindeki scooterları gezen ve j'de biten en kısa sürüştür. Kapasiteyi aşan kümeler genişletilmez, kalanların tamamı denenir. Bu yüzden sonuç kesindir. Belleği her yeni adayda yaklaşık iki katına çıktığı için aday sayısı 18 ile sınırlandırılmıştır.

## 3. Farklı Yaklaşımların Uygulanması

### 3.1 Kullanılan tasarım yaklaşımları

Yönerge en az üç algoritma ve en az iki tasarım yaklaşımı istemektedir. Projede sekiz algoritma ve beş yaklaşım kullanılmıştır.

| Yaklaşım | Algoritmalar | Projedeki uygulaması |
|---|---|---|
| Böl ve yönet | Merge Sort, Binary Search | Filo ikiye bölünerek sıralanır, eşik aralık yarılanarak aranır. |
| Açgözlü | Greedy Nearest Neighbor, Dijkstra | Her adımda en yakın uygun scooter ya da en küçük süreli kavşak seçilir. |
| Dinamik programlama | Resource Allocation DP, Held–Karp | Alt problemlerin sonuçları tabloda saklanıp yeniden kullanılır. |
| Sezgisel arama | A\* | Kalan süre tahmini, aramayı hedefe yöneltir. |
| Yerel iyileştirme | 2-opt | Rotanın bir parçası ters çevrilir, rota kısalıyorsa yeni hali tutulur. |

### 3.2 Aynı alt problemin farklı yöntemlerle çözülmesi

| Alt problem | Yöntemler | Karşılaştırılan ölçü |
|---|---|---|
| Gece planı | Greedy, Dynamic Programming, Held–Karp | Hizmet verilen scooter, sürüş süresi, bellek |
| En kısa yol | Dijkstra, A\* | İncelenen kavşak, süre, bellek |
| Eşik arama | Binary Search, Linear Search | Adım sayısı |

![Şekil 3.1 – Elle seçilen 10 scooter ve 1 saatlik vardiyada üç plan yönteminin karşılaştırılması](img/held-karp.jpg)

Şekil 3.1'de üç yöntem aynı adaylar üzerinde çalıştırılmıştır. Greedy 8, Dynamic Programming ve Held–Karp 9 scootera yetişmektedir. Held–Karp kesin çözüm verdiği için bu örnekte Dynamic Programming'in en iyi planı bulduğu görülmektedir.

![Şekil 3.2 – "Scootera git" ekranında A* ve Dijkstra seçimi](img/scootera-git.jpg)

Şekil 3.2'de başlangıçtan Scooter 304'e giden yol aranmıştır. A\* 7.717, Dijkstra 15.100 kavşak incelemiş, ikisi de aynı süreli yolu bulmuştur. En hızlı yol 15 dakika ve 9,1 km, en kısa yol 17 dakika ve 8,1 km'dir. Yani en kısa yol her zaman en hızlı yol değildir.

### 3.3 A* sezgiseli

h(v) = 0,995 · kuş uçuşu(v, hedef) / en yüksek hız. Hiçbir yol kuş uçuşundan kısa, kamyonet de 80 km/sa'ten hızlı olmadığı için h gerçek süreyi aşmaz. Bu koşul, A\*'ın Dijkstra ile aynı en iyi süreyi bulmasını sağlar.

## 4. Yazılımın İşlevselliği ve Doğruluğu

### 4.1 Uygulamanın işlevleri

- **Gece rotası:** Yedek batarya, kasa kapasitesi, vardiya ve batarya eşiği ayarlanır. Plan bütün yöntemlerle hesaplanır, en iyisi "Önerilen" olarak işaretlenir.
- **Scooter seçimi:** Adaylar otomatik belirlenir ya da kullanıcı haritadan veya listeden en çok 40 scooter seçer.
- **Scootera git:** Seçilen tek bir scootera giden en hızlı, en kısa ve alternatif yollar, adım adım tarifle gösterilir.
- **Analiz:** Deney sonuçları grafiklerle gösterilir, doğruluk testleri uygulama içinden yeniden çalıştırılabilir.

Çekirdek C ile, arayüz React ile yazılmıştır. Node.js yalnızca tarayıcı ile C programı arasında köprüdür, hiçbir algoritma arayüz tarafında değildir.

### 4.2 Doğruluk testleri

Algoritmaların sonuçları, bağımsız yöntemlerle elde edilen referanslarla karşılaştırılmıştır. 17 testin tamamı geçmiştir.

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

Held–Karp'ın kesinliği, küçük örneklerde kapasitelere uyan bütün sıralar tek tek denenerek doğrulanmıştır. Planların batarya, kasa ve vardiya kısıtlarına uyduğu, planlayıcıdan ayrı bir sayımla denetlenmiştir.

![Şekil 4.1 – Analiz ekranındaki doğruluk testleri](img/testler.png)

### 4.3 Sınırlılıklar

- Filo sentetiktir, gerçek bir işletmenin verisi kullanılmamıştır.
- Trafik, trafik ışıkları ve dönüş yasakları modellenmemiştir.
- Tek kamyonet ve tek vardiya planlanmaktadır. Kamyonet gece içinde başlangıca dönüp boşaltma yapmaz.
- Arıza oranı, %5 toplama eşiği ve hizmet süreleri varsayımdır.
- Büyük filoda en yakın 150 adayın alınması, en iyi sonucu garanti etmez.

## 5. Karmaşıklık Analizi

### 5.1 Zaman ve bellek karmaşıklığı

| Algoritma | Zaman | Ek bellek | Açıklama |
|---|---|---|---|
| Merge Sort | O(n log n) | O(n) | log n düzeyin her birinde n öğe birleştirilir. |
| Binary Search | O(log n) | O(1) | Her adımda aralık yarıya iner. |
| Dijkstra | O((V+E) log V) | O(V) | Binary Heap'te her ekleme ve çıkarma O(log V)'dir. |
| A\* | O((V+E) log V) | O(V) | En kötü durum Dijkstra ile aynıdır, pratikte daha az kavşak incelenir. |
| Greedy Nearest Neighbor | O(N·K) | O(K) | En çok N durağın her biri için K aday taranır. |
| Dynamic Programming | O(Z·B²·C² + B·C·N·K) | O(Z·B·C) | Tabloda her durum için i ve j denenir, bölge maliyetleri ayrıca hesaplanır. |
| 2-opt ve yerel arama | O(tur·N²·K) | O(K) | 2-opt bir turda O(N²) parça dener; rotadaki durağı başka bir adayla değiştirme adımı K aday daha tarar. |
| Held–Karp | O(2ᴷ·K²) | O(2ᴷ·K) | Her küme ve bitiş için K geçiş denenir. |

n scooter, K aday, V kavşak, E yol parçası, Z bölge sayısı, N = B + C ise en çok durak sayısıdır.

### 5.2 Teorinin ölçümlerle karşılaştırılması

- **Merge Sort:** 50.000 kayıtta n·log₂n ≈ 780.482'dir, ölçülen karşılaştırma sayısı 747.726'dır.
- **Binary Search:** log₂(50.000) ≈ 15,6'dır, ölçülen ortalama 15,7 adımdır.
- **Held–Karp:** 18 adayda 2¹⁸·19 durumun her biri 5 bayt tutar. Bu 24.903.680 bayt, yani 23,8 MB eder ve ölçülen değerle aynıdır.
- **Dynamic Programming:** Bellek kapasitelere bağlı olduğu için aday sayısı 8'den 18'e çıkarken 1,9 KB'tan yalnızca 2,0 KB'a yükselmiştir.

![Şekil 5.1 – Plan yöntemlerinin ek belleği, logaritmik eksen](img/grafik-bellek.png)

Şekil 5.1'de Held–Karp'ın belleği üstel büyürken Dynamic Programming'in neredeyse sabit kaldığı görülmektedir.

## 6. Performans Karşılaştırmaları

### 6.1 Deney koşulları

Deneyler Windows 11 üzerinde, GCC 15.2 -O2 ile derlenen tek iş parçacıklı programla yapılmıştır. Bellek, programın ayırdığı yığın belleğinin tepe değeridir. Aynı deneyin süresi bilgisayarın yüküne göre birkaç kat değişebildiğinden süreler büyüklük mertebesi olarak okunmalıdır. İncelenen kavşak, karşılaştırma ve kalite sayıları ise her çalıştırmada aynıdır. DP, 2-opt ve yerel arama ile iyileştirilmiş Dynamic Programming planını göstermektedir.

### 6.2 Dijkstra ve A*

| Kuş uçuşu | Dijkstra kavşak | A\* kavşak | Dijkstra süre | A\* süre | Dijkstra bellek | A\* bellek |
|---:|---:|---:|---:|---:|---:|---:|
| 1 km | 632 | 369 | 0,549 ms | 0,515 ms | 1,45 MB | 1,45 MB |
| 2 km | 1.940 | 1.116 | 0,666 ms | 0,561 ms | 1,45 MB | 1,45 MB |
| 4 km | 5.857 | 3.178 | 1,28 ms | 0,911 ms | 1,45 MB | 1,45 MB |
| 8 km | 19.090 | 10.269 | 5,91 ms | 3,82 ms | 1,45 MB | 1,45 MB |
| 14 km | 34.500 | 20.656 | 6,06 ms | 4,17 ms | 1,45 MB | 1,45 MB |

Her satır 150 sorgunun ortalamasıdır ve iki yöntem bütün sorgularda aynı süreli yolu bulmuştur. A\*, kavşakların %40–46'sını atlamıştır. Bellekleri eşittir, çünkü ikisi de her kavşak için aynı dizileri ayırmaktadır.

![Şekil 6.1 – Dijkstra ve A* aramasında incelenen kavşak sayısı](img/grafik-kavsak.png)

### 6.3 Çözüm kalitesi ve en iyiye uzaklık

20 örneğin ortalaması alınmıştır (B = 8, C = 3, T = 60 dk). "Fazla sürüş", en iyi planla aynı sayıda scootera gidilen örneklerdeki farktır. "En iyi", kesin çözümün bulunduğu örneklerin oranıdır.

| K | Greedy scooter | DP scooter | Held–Karp scooter | Greedy fazla sürüş | DP fazla sürüş | Greedy en iyi | DP en iyi |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 8 | 7,45 | 7,55 | 7,55 | %16,7 | %1,8 | %5 | %90 |
| 10 | 8,35 | 8,50 | 8,55 | %20,3 | %1,0 | %0 | %75 |
| 12 | 8,45 | 9,00 | 9,00 | %25,5 | %1,8 | %0 | %75 |
| 14 | 8,75 | 9,25 | 9,30 | %31,6 | %3,7 | %0 | %60 |
| 16 | 8,95 | 9,40 | 9,40 | %24,4 | %4,2 | %0 | %50 |
| 18 | 8,95 | 9,60 | 9,70 | %22,8 | %4,7 | %0 | %45 |

18 adayda Dynamic Programming kesin çözümden ortalama 0,10, Greedy ise 0,75 scooter geridedir.

### 6.4 Plan yöntemlerinin süresi ve belleği

| K | Greedy süre | DP süre | Held–Karp süre | Greedy bellek | DP bellek | Held–Karp bellek |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 0,0007 ms | 0,016 ms | 0,058 ms | 9 B | 1,9 KB | 11,3 KB |
| 10 | 0,0008 ms | 0,020 ms | 0,293 ms | 11 B | 1,9 KB | 55,0 KB |
| 12 | 0,0010 ms | 0,025 ms | 1,39 ms | 13 B | 2,0 KB | 260,0 KB |
| 14 | 0,0010 ms | 0,034 ms | 5,97 ms | 15 B | 2,0 KB | 1,17 MB |
| 16 | 0,0012 ms | 0,039 ms | 19,2 ms | 17 B | 2,0 KB | 5,31 MB |
| 18 | 0,0012 ms | 0,045 ms | 61,3 ms | 19 B | 2,0 KB | 23,8 MB |

18 adayda kesin çözüm, Dynamic Programming'in yaklaşık 12.200 katı bellek kullanmaktadır.

![Şekil 6.2 – Plan yöntemlerinin hesaplama süresi, logaritmik eksen](img/grafik-sure.png)

### 6.5 Ölçeklenebilirlik

Yönergede önerilen 100, 1.000, 5.000, 10.000 ve 50.000 kayıt kullanılmıştır (5 farklı filo ortalaması, B = 30, C = 10, T = 180 dk).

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

Asıl zamanı plan değil, süre matrisi almaktadır. Aday sayısı 150 ile sınırlı olduğu için plan süresi filo ile birlikte sürekli büyümemektedir. Dynamic Programming her zaman kazanmamaktadır: 5.000 scooterda Greedy 39,4, Dynamic Programming 38,8 scootera yetişmiştir. Bölge maliyeti bir tahmin olduğu için bu durumda yanıltabilmektedir. Bu yüzden uygulama iki yöntemi de çalıştırıp iyi olanı önermektedir.

### 6.6 Sıralama ve arama

| n | Merge Sort | Karşılaştırma | Ek bellek | Binary Search | Linear Search |
|---:|---:|---:|---:|---:|---:|
| 100 | 0,0046 ms | 601 | 0,8 KB | 6,7 adım | 49 adım |
| 1.000 | 0,056 ms | 9.360 | 7,8 KB | 10,0 adım | 503 adım |
| 5.000 | 0,381 ms | 58.272 | 39 KB | 12,4 adım | 2.474 adım |
| 10.000 | 0,699 ms | 126.553 | 78 KB | 13,4 adım | 4.975 adım |
| 50.000 | 4,25 ms | 747.726 | 391 KB | 15,7 adım | 24.772 adım |

### 6.7 Değerlendirme

Tek bir en iyi algoritma yoktur. Küçük örneklerde Held–Karp kesin sonucu verir. Aday sayısı büyüdüğünde Dynamic Programming ve Greedy kısa sürede iyi planlar üretir. Tek bir hedefe yol aranırken A\*, Dijkstra ile aynı sonucu daha az arama yaparak bulur.

## 7. Proje Raporu ve Dokümantasyon

### 7.1 Proje dosyaları

| Dosya ya da klasör | İçeriği |
|---|---|
| core/src/sorting.c | Merge Sort, Binary Search, Linear Search |
| core/src/net.c | Yol ağı, Binary Heap, Dijkstra ve A\* |
| core/src/planner.c | Greedy, Dynamic Programming, 2-opt ve Held–Karp |
| core/src/plan.c, route.c | Gece planı ve scootera giden yol komutları |
| core/src/tests.c, bench.c | Doğruluk testleri ve performans deneyleri |
| web/src, server/server.js | React arayüzü ve C programına köprü |
| results | Deneylerin ham sonuçları |
| README.md | Kurulum ve çalıştırma adımları |

### 7.2 Çalıştırma

Derlenmiş projede sunucu, testler ve deneyler sırasıyla aşağıdaki komutlarla çalıştırılır. Uygulama http://localhost:3001 adresinde açılır.

```
node server\server.js
core\build\scooter.exe test
node core\run_benchmarks.js
```

### 7.3 Hazır kütüphanelerin gerekçesi

Bütün algoritmalar ve kullandıkları Binary Heap projede kodlanmıştır. Hazır sıralama, yığın ya da graf kütüphanesi kullanılmamıştır. C standart kütüphanesinden bellek, dosya ve matematik fonksiyonlarından yararlanılmıştır. React arayüz, MapLibre harita çizimi, Recharts ise grafikler içindir. Bunların hiçbiri algoritmaların görevini yapmamaktadır.

### 7.4 Kaynak kod ve kaynaklar

Kaynak kod: https://github.com/ertunc-yontuc/voltur-rota-olusturucu

1. Cormen, T. H., Leiserson, C. E., Rivest, R. L., Stein, C. (2022). *Introduction to Algorithms* (4. baskı). MIT Press.
2. Croes, G. A. (1958). A method for solving traveling-salesman problems. *Operations Research*, 6(6), 791–812.
3. Dijkstra, E. W. (1959). A note on two problems in connexion with graphs. *Numerische Mathematik*, 1, 269–271.
4. Golden, B. L., Levy, L., Vohra, R. (1987). The orienteering problem. *Naval Research Logistics*, 34(3), 307–318.
5. Hart, P. E., Nilsson, N. J., Raphael, B. (1968). A formal basis for the heuristic determination of minimum cost paths. *IEEE Transactions on Systems Science and Cybernetics*, 4(2), 100–107.
6. Held, M., Karp, R. M. (1962). A dynamic programming approach to sequencing problems. *Journal of the Society for Industrial and Applied Mathematics*, 10(1), 196–210.
7. OpenStreetMap katkıcıları. Yol ağı verisi, ODbL lisansı. https://www.openstreetmap.org/copyright

## 8. Sunum ve Kodun Açıklanması

### 8.1 Sunum akışı

1. Problem ve üç kısıt (yedek batarya, kasa, vardiya) anlatılır.
2. "Gece rotası" ekranında Greedy ve Dynamic Programming planları karşılaştırılır.
3. Vardiya 1 saate indirilir. Greedy 8, Dynamic Programming 11 scootera yetişir.
4. 10 scooter elle seçilerek sonuçlar Held–Karp'ın kesin çözümüyle karşılaştırılır.
5. "Scootera git" ekranında A\* ve Dijkstra aynı yolda çalıştırılır.
6. "Analiz" ekranında ölçümler gösterilir ve doğruluk testleri çalıştırılır.

### 8.2 Merge Sort

```c
int i = lo, j = mid + 1, k = lo;
while (i <= mid && j <= hi) {
    cmp++;
    if (a[j].key < a[i].key) buf[k++] = a[j++];
    else buf[k++] = a[i++]; /* eşitlikte soldaki önce: kararlılık */
}
while (i <= mid) buf[k++] = a[i++];
while (j <= hi) buf[k++] = a[j++];
```

*Şekil 8.1 – sorting.c dosyasında iki sıralı yarının birleştirilmesi*

i sol yarıyı, j sağ yarıyı göstermektedir. Küçük olan öğe yardımcı diziye yazılır. Eşitlikte soldaki öğe önce alındığı için sıralama kararlıdır.

### 8.3 Binary Search

```c
int binary_search(const SortRec *a, int n, int x, int *probes) {
    int lo = 0, hi = n; /* değişmez: a[0..lo) < x <= a[hi..n) */
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (probes) (*probes)++;
        if (a[mid].key < x) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}
```

*Şekil 8.2 – sorting.c dosyasında eşik konumunun bulunması*

Fonksiyon, bataryası x değerinden küçük olmayan ilk scooterın yerini döndürür. lo ile hi arası her adımda yarıya iner. Dönen konumun solundaki scooterların hepsi eşiğin altındadır.

### 8.4 Dijkstra ve A*

```c
while (h.size) {
    if (h.key[h.heap[0]] >= best) break; /* kalan hiçbir yol daha iyi olamaz */
    int u = heap_pop(&h);
    out->settled++;
    for (int i = 0; i < nt; i++)
        if (T[i].node == u && d[u] + T[i].c < best) { best = d[u] + T[i].c; goal = i; }
    for (int a = g->off[u]; a < g->off[u + 1]; a++) {
        int v = g->to[a];
        double nd = d[u] + w[a];
        if (nd < d[v] && h.pos[v] != -2) {
            d[v] = nd;
            prev[v] = a;
            heap_push(&h, v, nd + HEUR(v));
        }
    }
}
```

*Şekil 8.3 – net.c dosyasında Dijkstra ve A\* için ortak arama döngüsü*

Yığından en küçük anahtarlı kavşak alınır ve komşularının süreleri güncellenir. İki algoritma aynı döngüyü kullanmaktadır. Tek fark HEUR(v) değeridir: Dijkstra'da sıfır, A\*'ta hedefe kalan sürenin tahminidir. Yığındaki en küçük anahtar bulunan en iyi süreye ulaştığında döngü durur, çünkü kalan hiçbir yol daha iyi olamaz.

### 8.5 Greedy Nearest Neighbor

```c
int best = -1;
for (int i = 1; i <= p->K; i++)
    if (!used[i] && room(p, sw, co, i) && t + td(p, cur, i) + service(p, i) + td(p, i, 0) <= p->shift &&
        (best < 0 || td(p, cur, i) < td(p, cur, best)))
        best = i;
if (best < 0) break;
used[best] = 1;
t += td(p, cur, best) + service(p, best);
p->kind[best] ? co++ : sw++;
r->stops[r->len++] = cur = best;
```

*Şekil 8.4 – planner.c dosyasında en yakın uygun scooterın seçilmesi*

Her turda gidilmemiş, kapasitesi kalan ve sonrasında başlangıca dönmeye vakit bırakan scooterlar taranır, en yakını seçilir. Uygun scooter kalmayınca döngü biter. Seçimler geri alınmadığı için sonuç en iyi olmayabilir.

### 8.6 Dynamic Programming

```c
for (int b = 0; b <= B; b++)
    for (int c = 0; c <= C; c++) {
        double bv = INF_D;
        for (int i = 0; i <= MIN(b, mb); i++)
            for (int j = 0; j <= MIN(c, mc); j++) {
                double v = F[AT(b - i, c - j)] + cost[AT(i, j)];
                if (v < bv) { bv = v; ch[z * W + AT(b, c)] = (short)AT(i, j); }
            }
        G[AT(b, c)] = bv;
    }
```

*Şekil 8.5 – planner.c dosyasında kapasite paylaştırma tablosunun doldurulması*

Bu bölüm, 2.3'teki formülün koddaki karşılığıdır. F önceki bölgelerin, G yeni bölge eklendikten sonraki tablodur. b değişim ve c toplama için bu bölgeye verilebilecek bütün i ve j değerleri denenir. En iyi seçim ch dizisinde saklanır ve plan bu diziden geriye doğru okunur.

### 8.7 2-opt

```c
double delta = td(p, a, s[j]) + back + td(p, s[i], d) - td(p, a, s[i]) - fwd - td(p, s[j], d);
if (delta < -EPS) {
    for (int x = i, y = j; x < y; x++, y--) { int q = s[x]; s[x] = s[y]; s[y] = q; }
    double q = fwd; fwd = back; back = q;
    improved = 1;
}
```

*Şekil 8.6 – planner.c dosyasında rota parçasının ters çevrilmesi*

delta, i ile j arasındaki parça ters çevrilirse sürüş süresinin ne kadar değişeceğidir. Değer negatifse rota kısalıyor demektir ve parça ters çevrilir. Tek yönlü sokaklar yüzünden gidiş ve dönüş süreleri farklı olduğundan parçanın ileri (fwd) ve geri (back) süreleri ayrı tutulmaktadır.

### 8.8 Held–Karp

```c
for (int k = 0; k < K; k++) {
    if (m >> k & 1 || !room(p, sw, co, k + 1)) continue;
    size_t q = (m | (size_t)1 << k) * K + k;
    float nd = cur + (float)td(p, j + 1, k + 1);
    if (nd < dp[q]) { dp[q] = nd; par[q] = (signed char)j; }
}
```

*Şekil 8.7 – planner.c dosyasında kümenin yeni bir scooterla genişletilmesi*

m, gidilen scooterları bitlerle gösteren kümedir. Kümede olmayan ve kapasiteye uyan her k scooterı eklenir. Yeni küme ve bitiş için daha kısa bir sürüş bulunursa dp güncellenir. par dizisi önceki durağı tuttuğu için en iyi rota sonunda geriye doğru kurulur.
