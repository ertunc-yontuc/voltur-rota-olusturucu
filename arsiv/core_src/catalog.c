#include "catalog.h"

#include <stdio.h>

#include "app.h"
#include "common.h"

/* A: Arama, B: Sıralama, C: Böl ve Yönet, D: Açgözlü, E: Dinamik Programlama, F: Graf, G: Geri İzleme ve Diğer */
const CatalogEntry CATALOG[] = {
    /* ---------------- A. Arama ---------------- */
    {"linear_search", "Linear Search", "A", "O(n)", "O(1)", "Sıralanmamış filoda eşik altı scooter taraması; diğer aramaların doğrulayıcısı", "sorting.c"},
    {"binary_search", "Binary Search", "A,C", "O(log n)", "O(1)", "Bataryaya göre sıralı listede %eşik sınırının bulunması (aday kümesi)", "sorting.c"},
    {"jump_search", "Jump Search", "A", "O(√n)", "O(1)", "Aynı eşik sorgusu; blok atlamalı alternatif", "sorting.c"},
    {"exponential_search", "Exponential Search", "A", "O(log i)", "O(1)", "Eşik listenin başına yakınken (az düşük bataryalı scooter) hızlı sınır bulma", "sorting.c"},
    {"interpolation_search", "Interpolation Search", "A", "O(log log n) ort., O(n) en kötü", "O(1)", "Düzgün dağılımlı batarya/ID değerlerinde konum tahminiyle arama", "sorting.c"},

    /* ---------------- B. Sıralama ---------------- */
    {"bubble_sort", "Bubble Sort", "B", "O(n²) (en iyi O(n))", "O(1)", "Filonun bataryaya göre sıralanması — referans (kaba kuvvet)", "sorting.c"},
    {"selection_sort", "Selection Sort", "B", "Θ(n²)", "O(1)", "Aynı sıralama; en az yazma/takas", "sorting.c"},
    {"insertion_sort", "Insertion Sort", "B", "O(n²) (neredeyse sıralıda O(n))", "O(1)", "Gece içinde gelen yeni telemetri ile neredeyse sıralı listeyi güncelleme; Bucket/Quick içinde küçük parçalar", "sorting.c"},
    {"shell_sort", "Shell Sort", "B", "~O(n^1.3) (Ciura)", "O(1)", "Bellek kısıtlı cihazda (araç tableti) yerinde sıralama", "sorting.c"},
    {"merge_sort", "Merge Sort", "B,C", "Θ(n log n)", "O(n)", "Varsayılan kararlı sıralama; Kruskal kenarları, argsort (greedy ön adımı)", "sorting.c, dnc.c, graph.c"},
    {"quick_sort", "Quick Sort (3 yollu)", "B,C", "O(n log n) ort., O(n²) en kötü", "O(log n)", "Çok tekrar eden batarya değerlerinde 3 yollu bölmeyle hızlı sıralama", "sorting.c"},
    {"randomized_quick_sort", "Randomized Quick Sort", "B,C", "O(n log n) beklenen", "O(log n)", "Kötü durumlu (sıralı) girdilere karşı rastgele pivot", "sorting.c"},
    {"heap_sort", "Heap Sort", "B", "Θ(n log n)", "O(1)", "En kötü durum garantili yerinde sıralama", "sorting.c"},
    {"counting_sort", "Counting Sort", "B", "O(n + k)", "O(n + k)", "Batarya yüzdesi 0–100 (k=101) => doğrusal zamanlı sıralama; bölge listeleri", "sorting.c"},
    {"radix_sort", "Radix Sort (LSD)", "B", "O(d(n + b))", "O(n + b)", "Geniş aralıklı anahtarlar (son sinyal zamanı, ID)", "sorting.c"},
    {"bucket_sort", "Bucket Sort", "B", "O(n + k) ort., O(n²) en kötü", "O(n + k)", "Düzgün dağılımlı anahtarlar", "sorting.c"},

    /* ---------------- C. Böl ve Yönet ---------------- */
    {"quickselect", "Quickselect", "C", "O(n) beklenen", "O(1)", "Medyan batarya / k. en düşük bataryalı scooter — tam sıralama olmadan", "dnc.c"},
    {"karatsuba", "Karatsuba Multiplication", "C", "O(n^1.585)", "O(n)", "Olası rota sayısı K!/(K−B)! (yüzlerce basamaklı) — arama uzayının büyüklüğü", "dnc.c"},
    {"strassen", "Strassen Matrix Multiplication", "C", "O(n^2.807)", "O(n²)", "Bölge geçiş matrisinin kuvveti (k adımlık yol sayısı / talep akışı)", "dnc.c"},
    {"max_subarray", "Maximum Subarray", "C", "D&C O(n log n), Kadane O(n)", "O(log n)", "Net talep serisinde en kârlı kesintisiz vardiya aralığı", "dnc.c"},
    {"closest_pair", "Closest Pair of Points", "C", "O(n log n)", "O(n)", "Tek durakta birlikte değiştirilebilecek en yakın iki scooter", "dnc.c, analysis.c"},
    {"convex_hull", "Convex Hull (QuickHull, D&C)", "C", "O(n log n) ort., O(n²) en kötü", "O(n)", "Gece müdahale gerektiren hizmet alanının sınırı (harita katmanı)", "dnc.c, analysis.c"},
    {"fft", "Fast Fourier Transform", "C", "O(n log n)", "O(n)", "Saatlik talep serisinin periyodu ve hızlı konvolüsyon (talep yumuşatma)", "dnc.c"},
    {"counting_inversions", "Counting Inversions", "C", "O(n log n)", "O(n)", "İki yöntemin rotalarının sıra farkı (rota benzerliği)", "dnc.c, analysis.c"},
    {"majority_element", "Majority Element", "C", "D&C O(n log n), Boyer–Moore O(n)", "O(log n)", "Düşük bataryalıların çoğunluğu tek bölgede mi?", "dnc.c, analysis.c"},
    {"peak_finding", "Peak Finding", "C", "O(log n)", "O(1)", "Talep eğrisinde tepe saat", "dnc.c"},
    {"minmax_dnc", "Divide and Conquer Min–Max", "C", "O(n), ~3n/2 karşılaştırma", "O(log n)", "Filodaki en düşük/en yüksek batarya", "dnc.c, analysis.c"},
    {"binary_exponentiation", "Binary Exponentiation", "C", "O(log e) çarpım", "O(1)", "Matris kuvveti (k adımlık geçiş) ve modüler üs", "dnc.c"},
    {"kway_merge", "K-way Merge", "C", "O(N log k)", "O(k)", "Bölge bazında sıralı listelerin tek listede birleştirilmesi", "dnc.c, analysis.c"},

    /* ---------------- D. Açgözlü ---------------- */
    {"greedy_nn_route", "Greedy Nearest Neighbor (seçim+rota)", "D", "O(B·K)", "O(K)", "ANA PROBLEM: en iyi değer/süre oranlı scooter'a git (yaklaşık)", "planner.c"},
    {"greedy_insertion", "Greedy Cheapest Insertion", "D", "O(B²·K)", "O(K)", "ANA PROBLEM: tura en ucuz eklenen scooter (yaklaşık)", "planner.c"},
    {"activity_selection", "Activity Selection", "D", "O(n log n)", "O(n)", "Tek teknisyenin çakışmayan bakım görevleri (en çok görev)", "greedy.c"},
    {"fractional_knapsack", "Fractional Knapsack", "D", "O(n log n)", "O(n)", "Kısmi şarj edilebilir bataryalarla enerji dağıtımı; B&B için üst sınır", "greedy.c, planner.c"},
    {"job_sequencing", "Job Sequencing with Deadlines", "D", "O(n log n + n α(n))", "O(n)", "Sabah zirvesinden önce bitmesi gereken kârlı müdahaleler", "greedy.c"},
    {"huffman", "Huffman Coding", "D", "O(n log n)", "O(n)", "Rota/telemetri günlüğünün sıkıştırılması", "greedy.c"},
    {"greedy_coin_change", "Greedy Coin Change", "D", "O(n)", "O(1)", "Farklı kapasiteli batarya paketleriyle enerji tamamlama (kanonik olmayan sistemde optimal değil)", "greedy.c"},
    {"interval_scheduling", "Interval Scheduling", "D", "O(n log n)", "O(n)", "Rezervasyonlu scooterların müdahale pencereleri (Activity Selection ile aynı çekirdek)", "greedy.c"},
    {"interval_partitioning", "Interval Partitioning", "D", "O(n log n)", "O(n)", "Tüm görevler için gereken en az araç/ekip sayısı", "greedy.c"},
    {"min_platforms", "Minimum Number of Platforms", "D", "O(n log n)", "O(n)", "Depoda aynı anda gereken şarj istasyonu sayısı", "greedy.c"},
    {"optimal_merge", "Optimal Merge Pattern", "D", "O(n log n)", "O(n)", "Bölge günlük dosyalarının en ucuz birleştirilmesi", "greedy.c"},
    {"set_cover", "Greedy Set Cover Approximation", "D", "O(|U|·|S|·k)", "O(|U|)", "250 m yarıçaplı en az toplama noktası (harita katmanı)", "greedy.c, analysis.c"},
    {"bin_packing", "Greedy Bin Packing (NF/FF/FFD/BF)", "D", "O(n log n)–O(n²)", "O(n)", "Bataryaların araç kasalarına yerleştirilmesi", "greedy.c"},
    {"gas_station", "Gas Station Problem", "D", "O(n)", "O(1)", "Elektrikli servis aracının dairesel turda başlangıç noktası", "greedy.c"},

    /* ---------------- E. Dinamik Programlama ---------------- */
    {"fibonacci", "Fibonacci (Memoization/Tabulation)", "E", "O(n)", "O(n) / O(1)", "Özyineleme vs DP farkının gösterimi (çağrı sayısı)", "dp.c"},
    {"knapsack01", "0/1 Knapsack", "E", "O(n·W)", "O(W) + O(n·W) bit", "ANA PROBLEM: batarya + süre kısıtıyla scooter seçimi (2 boyutlu)", "planner.c, dp.c"},
    {"unbounded_knapsack", "Unbounded Knapsack", "E", "O(n·W)", "O(W)", "Bütçe ile sınırsız sayıda batarya tipi satın alma", "dp.c"},
    {"coin_change_dp", "Coin Change (DP)", "E", "O(n·A)", "O(A)", "Batarya paketleriyle tam enerji — greedy'nin başarısız olduğu durumda optimal", "dp.c"},
    {"lcs", "Longest Common Subsequence", "E", "Θ(n·m)", "Θ(n·m)", "İki gecenin/yöntemin rota sırası benzerliği", "dp.c, analysis.c"},
    {"hirschberg", "Hirschberg LCS", "E,C", "Θ(n·m)", "O(n + m)", "Aynı LCS, doğrusal bellek", "dp.c"},
    {"lis", "Longest Increasing Subsequence", "E", "O(n log n)", "O(n)", "Batarya telemetrisinde en uzun artış (şarj anomalisi tespiti)", "dp.c"},
    {"edit_distance", "Edit Distance", "E", "Θ(n·m)", "O(m)", "Rota dizileri arası dönüşüm maliyeti", "dp.c, analysis.c"},
    {"matrix_chain", "Matrix Chain Multiplication", "E", "Θ(n³)", "Θ(n²)", "Farklı boyutlu geçiş matrisleri zincirinin en ucuz çarpım sırası", "dp.c"},
    {"rod_cutting", "Rod Cutting", "E", "Θ(n²)", "O(n)", "Vardiyanın en kârlı zaman bloklarına bölünmesi", "dp.c"},
    {"subset_sum", "Subset Sum", "E", "O(n·S)", "O(n·S)", "Tam istenen süreye denk gelen görev kümesi", "dp.c"},
    {"partition_equal", "Partition Equal Subset Sum", "E", "O(n·S)", "O(n·S)", "Görevlerin iki ekibe eşit iş yüküyle bölünmesi", "dp.c"},
    {"weighted_interval", "Weighted Interval Scheduling", "E", "O(n log n)", "O(n)", "Kârlı ama çakışan müdahale pencerelerinden en kârlı küme", "dp.c"},
    {"lps", "Longest Palindromic Subsequence", "E", "Θ(n²)", "Θ(n²)", "Gidiş-dönüş simetrik bölge dizisi tespiti", "dp.c"},
    {"min_path_sum", "Minimum Path Sum", "E", "Θ(R·C)", "Θ(R·C)", "Izgara şehirde (sağ/yukarı) en düşük maliyetli yol", "dp.c"},
    {"grid_paths", "Grid Path Counting", "E", "Θ(R·C)", "Θ(R·C)", "Kapalı sokaklar varken en kısa ızgara yollarının sayısı", "dp.c"},
    {"floyd_warshall", "Floyd–Warshall", "E,F", "Θ(V³)", "Θ(V²)", "Küçük alt ağda tüm çiftler en kısa yol", "graph.c"},
    {"bellman_ford", "Bellman–Ford", "E,F", "O(V·E)", "O(V)", "Rejeneratif frenleme => NEGATİF enerji kenarları; enerji-optimal yol", "graph.c"},
    {"held_karp", "Held–Karp (TSP / Orienteering)", "E", "O(2^n·n²)", "O(2^n·n)", "ANA PROBLEM: küçük örneklerde KESİN optimum (kalite referansı)", "tsp.c, planner.c"},
    {"optimal_bst", "Optimal Binary Search Tree", "E", "Θ(n³)", "Θ(n²)", "Sık sorgulanan scooter ID'leri için en hızlı arama ağacı", "dp.c"},
    {"word_break", "Word Break", "E", "O(n²·L)", "O(n)", "Ayraçsız saha komut kodunun (ör. SWAPLOCKCHECK) çözümlenmesi", "dp.c"},
    {"resource_allocation", "Resource Allocation DP", "E", "O(Z·B²·T)", "O(Z·B·T)", "ANA PROBLEM: yedek bataryaların bölgelere dağıtılması", "planner.c"},

    /* ---------------- F. Graf ---------------- */
    {"bfs", "BFS", "F", "O(V + E)", "O(V)", "Depodan erişilebilirlik ve sekme (hop) sayısı", "graph.c"},
    {"dfs", "DFS", "F", "O(V + E)", "O(V)", "Yol ağının bağlı bileşenleri (kapalı sokak kontrolü)", "graph.c"},
    {"dijkstra", "Dijkstra", "F,D", "O((V + E) log V)", "O(V)", "Aday düğümleri arası gerçek sokak mesafeleri", "graph.c, app.c"},
    {"kruskal", "Kruskal", "F,D", "O(E log E)", "O(V)", "En kısa bakım/kablo ağı (MST); TSP 2-yaklaşımı", "graph.c, tsp.c"},
    {"prim", "Prim", "F,D", "O(E log V) / O(V²)", "O(V)", "Aynı MST; yoğun graflarda O(V²) TSP 2-yaklaşımı", "graph.c, tsp.c"},
    {"topological_sort", "Topological Sorting (Kahn + DFS)", "F", "O(V + E)", "O(V)", "Vardiya görev bağımlılıkları (yükle → git → değiştir → dön → şarj)", "graph.c"},
    {"union_find", "Union-Find", "F", "O(α(n)) amortize", "O(n)", "Kruskal çevrim kontrolü, şehir ağının bağlantılı üretimi, job sequencing slotları", "graph.c"},
    {"ford_fulkerson", "Ford–Fulkerson", "F", "O(E·f*)", "O(V²)", "Mikro-depolardan bölgelere en çok batarya akışı", "graph.c, analysis.c"},
    {"edmonds_karp", "Edmonds–Karp", "F", "O(V·E²)", "O(V²)", "Aynı akış, BFS ile en kısa artırma yolu", "graph.c, analysis.c"},
    {"astar", "A* Search", "F", "O(E log V) (sezgisel ile daha az düğüm)", "O(V)", "Haritadaki gerçek sokak rotasının çizimi (kuş uçuşu sezgisel)", "graph.c, app.c"},

    /* ---------------- G. Geri İzleme ve Diğer ---------------- */
    {"backtracking", "Backtracking (orienteering)", "G", "O(K!/(K−B)!)", "O(K·B)", "ANA PROBLEM: küçük örnekte tüm sıraları deneyen kesin çözüm", "planner.c"},
    {"branch_and_bound", "Branch and Bound", "G", "O(K!) en kötü", "O(K·B)", "ANA PROBLEM: kesirli knapsack sınırıyla budanan kesin çözüm; TSP ve 0/1 knapsack B&B", "planner.c, tsp.c, dp.c"},
    {"n_queens", "N-Queens", "G", "O(n!)", "O(n)", "Izgara bölgelerde birbirini 'görmeyen' gözlem noktası yerleşimi", "backtrack.c"},
    {"sudoku", "Sudoku Solver", "G", "O(9^m) en kötü", "O(1)", "Kısıt yayılımlı geri izleme gösterimi (9 ekip × 9 bölge × 9 gece çizelgesi)", "backtrack.c"},
    {"graph_coloring", "Graph Coloring", "G", "Geri izleme O(m^n), Welsh–Powell O(n²)", "O(n)", "Komşu bölgelere farklı ekip/gece atanması (harita katmanı)", "backtrack.c, analysis.c"},
    {"hamiltonian_path", "Hamiltonian Path", "G", "O(n!)", "O(n)", "Kısa bağlantılı adaylardan her birini bir kez geçen yol var mı?", "backtrack.c"},
    {"tsp", "Travelling Salesman Problem", "G", "Kesin O(n!)/O(2^n n²); yaklaşık O(n²)", "—", "Seçilen scooterların ziyaret sırası (NN, MST, 2-opt, Held–Karp, B&B)", "tsp.c"},
    {"binary_search_answer", "Binary Search on Answer", "G,A", "O(log Tmax · planlayıcı)", "O(K)", "B bataryanın tamamını kullanmak için gereken en kısa vardiya süresi", "planner.c, analysis.c"},
    {"sliding_window", "Sliding Window", "G", "O(n)", "O(1)", "Herhangi 30 dk'lık pencerede en çok 'düşük batarya' uyarısı", "backtrack.c"},
    {"two_pointers", "Two Pointers", "G", "O(n)", "O(1)", "Toplam şarjı tek pakete sığan scooter çiftleri", "backtrack.c, greedy.c"},
    {"hashing", "Hashing (açık adresleme)", "G", "O(1) ort.", "O(n)", "Scooter kodu (ör. KDK-00421) → kayıt eşlemesi", "backtrack.c"},
    {"recursive", "Recursive Algorithms", "G", "—", "O(derinlik)", "Merge/Quick sort, Karatsuba, Strassen, FFT, Hirschberg, B&B özyinelemeli", "tümü"},
    {"two_opt", "2-opt Yerel Arama", "D,G", "O(n²) tur başına", "O(1)", "Seçilen rotanın çapraz kenarlarının çözülmesi (iyileştirme)", "tsp.c"},
};
const int CATALOG_COUNT = (int)(sizeof(CATALOG) / sizeof(CATALOG[0]));

int cmd_catalog(void) {
    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);
    j_arr(j, "algorithms");
    for (int i = 0; i < CATALOG_COUNT; i++) {
        const CatalogEntry *e = &CATALOG[i];
        j_obj(j, NULL);
        j_str(j, "id", e->id); j_str(j, "name", e->name); j_str(j, "cats", e->cats);
        j_str(j, "time", e->time); j_str(j, "space", e->space); j_str(j, "role", e->role); j_str(j, "where", e->where);
        j_end_obj(j);
    }
    j_end_arr(j);
    j_arr(j, "methods");
    for (int i = 0; i < METHOD_COUNT; i++) {
        j_obj(j, NULL);
        j_str(j, "id", METHODS[i].id); j_str(j, "name", METHODS[i].name); j_str(j, "approach", METHODS[i].approach);
        j_str(j, "time", METHODS[i].time); j_str(j, "space", METHODS[i].space); j_bool(j, "exact", METHODS[i].exact);
        j_int(j, "max_k", METHODS[i].max_k);
        j_end_obj(j);
    }
    j_end_arr(j);
    j_end_obj(j);
    j_done(j);
    return 0;
}
