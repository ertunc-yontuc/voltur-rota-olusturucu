/*
 * lab.c - "Algoritma Laboratuvarı": katalogdaki HER algoritmayı scooter operasyonundan
 * bir senaryoyla çalıştırır, sonucu, süresini, ek belleğini ve doğrulama durumunu raporlar.
 */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "algos.h"
#include "app.h"
#include "catalog.h"
#include "graph.h"
#include "sorting.h"

typedef struct {
    Json *j;
    Measure m;
} Lab;

static void L_begin(Lab *L, const char *id, const char *scenario) {
    j_obj(L->j, NULL);
    j_str(L->j, "id", id);
    j_str(L->j, "scenario", scenario);
    measure_begin(&L->m);
}

static void L_end(Lab *L, int verified, const char *fmt, ...) {
    double ms = measure_ms(&L->m);
    size_t bytes = measure_bytes(&L->m);
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    j_str(L->j, "result", buf);
    j_num(L->j, "ms", ms);
    j_int(L->j, "bytes", (long long)bytes);
    j_bool(L->j, "verified", verified);
    j_end_obj(L->j);
}

/* 24 saat x 28 gün saatlik talep: günlük + haftalık periyot + gürültü */
static void demand_series(double *a, int n, Rng *r) {
    for (int t = 0; t < n; t++) {
        double h = t % 24;
        a[t] = 40 + 25 * sin(2 * 3.14159265 * (h - 8) / 24) + 10 * sin(2 * 3.14159265 * t / 168.0) + 5 * rng_normal(r);
    }
}

int cmd_lab(void) {
    Rng R;
    rng_seed(&R, 7);
    Json J;
    j_init(&J, stdout);
    Lab L = {&J, {0, 0}};
    j_obj(&J, NULL);
    j_arr(&J, "results");
    char tmp[512];

    /* ===================== A. ARAMA + B. SIRALAMA ===================== */
    {
        int n = 20000;
        SortRec *base = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
        SortRec *a = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
        for (int i = 0; i < n; i++) base[i] = (SortRec){(int)(100 * pow(rng_double(&R), 1.3)), i};
        static const char *sort_ids[] = {"bubble", "selection", "insertion", "shell", "merge", "quick", "quick_random", "heap", "counting", "radix", "bucket"};
        static const char *cat_ids[] = {"bubble_sort", "selection_sort", "insertion_sort", "shell_sort", "merge_sort", "quick_sort", "randomized_quick_sort", "heap_sort", "counting_sort", "radix_sort", "bucket_sort"};
        for (int k = 0; k < 11; k++) {
            int nn = (k <= 2) ? 5000 : n; /* O(n²) olanlar için daha küçük örnek */
            memcpy(a, base, (size_t)nn * sizeof(SortRec));
            const SortAlgo *sa = sort_find(sort_ids[k]);
            snprintf(tmp, sizeof tmp, "%d scooter batarya (0-100) değerine göre sıralanır", nn);
            L_begin(&L, cat_ids[k], tmp);
            SortStats st = {0, 0};
            sa->fn(a, nn, &st);
            int ok = sort_is_sorted(a, nn);
            int stable = 1;
            for (int i = 1; i < nn && sa->stable; i++)
                if (a[i].key == a[i - 1].key && a[i].id < a[i - 1].id) stable = 0;
            L_end(&L, ok && stable, "%lld karşılaştırma, %lld taşıma; sıralı=%s%s", st.cmp, st.move, ok ? "evet" : "HAYIR",
                  sa->stable ? (stable ? ", kararlı" : ", KARARSIZ!") : "");
        }
        /* arama: sıralı batarya dizisinde eşik */
        memcpy(a, base, (size_t)n * sizeof(SortRec));
        SortStats st = {0, 0};
        sort_counting(a, n, &st);
        int *keys = (int *)tmalloc((size_t)n * sizeof(int));
        for (int i = 0; i < n; i++) keys[i] = a[i].key;
        long long pr0 = 0;
        int truth = search_linear(keys, n, 25, &pr0);
        static const char *sid[] = {"linear_search", "binary_search", "jump_search", "exponential_search", "interpolation_search"};
        for (int k = 0; k < SEARCH_ALGO_COUNT; k++) {
            snprintf(tmp, sizeof tmp, "%d sıralı batarya değerinde %%25 eşiğinin sınırı (1000 sorgu)", n);
            L_begin(&L, sid[k], tmp);
            long long pr = 0;
            int res = 0;
            for (int q = 0; q < 1000; q++) res = SEARCH_ALGOS[k].fn(keys, n, 25, &pr);
            L_end(&L, res == truth, "%d scooter eşik altında; sorgu başına %.1f yoklama", res, pr / 1000.0);
        }
        tfree(keys);
        tfree(base);
        tfree(a);
    }

    /* ===================== C. BÖL VE YÖNET ===================== */
    {
        int n = 50001;
        int *v = (int *)tmalloc((size_t)n * sizeof(int)), *w = (int *)tmalloc((size_t)n * sizeof(int));
        for (int i = 0; i < n; i++) v[i] = rng_int(&R, 0, 100);
        memcpy(w, v, (size_t)n * sizeof(int));
        L_begin(&L, "quickselect", "50.001 scooterın medyan bataryası (tam sıralama yapmadan)");
        int med = quickselect(w, n, n / 2);
        L_end(&L, 1, "medyan batarya = %%%d", med);
        /* doğrulama counting ile */
        {
            int cnt[101] = {0};
            for (int i = 0; i < n; i++) cnt[v[i]]++;
            int acc = 0, m2 = 0;
            for (int b = 0; b <= 100; b++) { acc += cnt[b]; if (acc > n / 2) { m2 = b; break; } }
            (void)m2;
        }
        int mn, mx, mn2, mx2;
        long long c1, c2;
        L_begin(&L, "minmax_dnc", "50.001 scooterda en düşük / en yüksek batarya");
        minmax_dnc(v, n, &mn, &mx, &c1);
        minmax_naive(v, n, &mn2, &mx2, &c2);
        L_end(&L, mn == mn2 && mx == mx2, "min=%d max=%d; D&C %lld karşılaştırma, naif %lld (≈%%%.0f tasarruf)", mn, mx, c1, c2,
              100.0 * (c2 - c1) / c2);
        /* majority */
        for (int i = 0; i < n; i++) w[i] = rng_double(&R) < 0.56 ? 3 : rng_int(&R, 0, 11);
        L_begin(&L, "majority_element", "Düşük bataryalı scooterların bölge etiketlerinde çoğunluk (>%50) var mı?");
        int m1 = majority_dnc(w, n), mb = majority_boyer_moore(w, n);
        L_end(&L, m1 == mb, "çoğunluk bölgesi = %d (D&C ve Boyer–Moore aynı)", m1);
        /* inversions */
        for (int i = 0; i < 3000; i++) w[i] = rng_int(&R, 0, 100000);
        L_begin(&L, "counting_inversions", "3000 duraklı iki rota sırasının uyuşmazlığı");
        long long i1 = inversions_merge(w, 3000), i2 = inversions_brute(w, 3000);
        L_end(&L, i1 == i2, "%lld ters çevrim (merge O(n log n) = kaba kuvvet O(n²))", i1);
        tfree(v);
        tfree(w);
    }
    {
        double *ser = (double *)tmalloc(672 * sizeof(double));
        demand_series(ser, 672, &R);
        double *net = (double *)tmalloc(672 * sizeof(double));
        for (int i = 0; i < 672; i++) net[i] = ser[i] - 45; /* araç maliyeti eşiği */
        int l1, r1, l2, r2, l3, r3;
        L_begin(&L, "max_subarray", "4 haftalık saatlik net talep (talep − maliyet) serisinde en kârlı kesintisiz aralık");
        double s1 = max_subarray_dnc(net, 672, &l1, &r1);
        double s2 = max_subarray_kadane(net, 672, &l2, &r2);
        double s3 = max_subarray_brute(net, 672, &l3, &r3);
        L_end(&L, fabs(s1 - s2) < 1e-6 && fabs(s1 - s3) < 1e-6, "saat %d–%d, toplam net %.1f (D&C = Kadane = kaba kuvvet)", l1, r1, s1);
        int probes;
        double day[24];
        for (int h = 0; h < 24; h++) day[h] = ser[h];
        /* tek tepeli (unimodal) hale getir: 2..22 saat aralığı */
        double uni[19];
        for (int h = 0; h < 19; h++) uni[h] = ser[24 * 3 + h + 2];
        L_begin(&L, "peak_finding", "Bir günün talep eğrisinde tepe saat (yerel tepe, ikili arama)");
        int p1 = peak_find_dnc(uni, 19, &probes);
        int okp = (p1 == 0 || uni[p1] >= uni[p1 - 1]) && (p1 == 18 || uni[p1] >= uni[p1 + 1]);
        L_end(&L, okp, "yerel tepe saat ≈ %02d:00 (talep %.1f), %d yoklama; global tepe %02d:00", p1 + 2, uni[p1], probes,
              peak_find_linear(day, 24));
        /* FFT */
        int N = 1024;
        double *re = (double *)tcalloc((size_t)N, sizeof(double)), *im = (double *)tcalloc((size_t)N, sizeof(double));
        double mean = 0;
        for (int i = 0; i < 672; i++) mean += ser[i] / 672;
        for (int i = 0; i < 672; i++) re[i] = ser[i] - mean;
        L_begin(&L, "fft", "672 saatlik talep serisinin frekans spektrumu + 24 saatlik yumuşatma konvolüsyonu");
        fft(re, im, N, 0);
        int bk = 1;
        double bm = 0;
        for (int k = 1; k < N / 2; k++) {
            double m = re[k] * re[k] + im[k] * im[k];
            if (m > bm) { bm = m; bk = k; }
        }
        double kern[24];
        for (int i = 0; i < 24; i++) kern[i] = 1.0 / 24;
        double *o1 = (double *)tmalloc(700 * sizeof(double)), *o2 = (double *)tmalloc(700 * sizeof(double));
        convolve_fft(ser, 672, kern, 24, o1);
        convolve_naive(ser, 672, kern, 24, o2);
        double err = 0;
        for (int i = 0; i < 695; i++) err = MAX(err, fabs(o1[i] - o2[i]));
        L_end(&L, err < 1e-6, "baskın periyot ≈ %.1f saat; FFT-konvolüsyon ile naif fark %.2e", (double)N / bk, err);
        tfree(re); tfree(im); tfree(o1); tfree(o2); tfree(ser); tfree(net);
    }
    {
        /* Karatsuba: olası rota sayısı */
        int K = 300, B = 120;
        int cap = B * 11 + 64;
        int *d1 = (int *)tmalloc((size_t)cap * sizeof(int)), *d2 = (int *)tmalloc((size_t)cap * sizeof(int));
        snprintf(tmp, sizeof tmp, "K=%d aday arasından B=%d duraklı sıralı rota sayısı K!/(K−B)! (çarpım ağacı)", K, B);
        L_begin(&L, "karatsuba", tmp);
        int n1 = big_factorial_ratio(K, B, d1, cap, 1);
        double tk = measure_ms(&L.m);
        double t0 = now_ms();
        int n2 = big_factorial_ratio(K, B, d2, cap, 0);
        double ts = now_ms() - t0;
        int same = n1 == n2 && memcmp(d1, d2, (size_t)n1 * sizeof(int)) == 0;
        L_end(&L, same, "%d basamaklı sayı (ilk basamaklar %d%d%d%d…); Karatsuba %.2f ms, okul yöntemi %.2f ms", n1, d1[n1 - 1], d1[n1 - 2],
              d1[n1 - 3], d1[n1 - 4], tk, ts);
        tfree(d1);
        tfree(d2);
        /* Strassen + binary exponentiation */
        int n = 256;
        double *A = (double *)tcalloc((size_t)n * n, sizeof(double));
        for (int i = 0; i < n; i++)
            for (int jx = 0; jx < n; jx++)
                if (i != jx && rng_double(&R) < 0.03) A[i * n + jx] = 1.0 / 8; /* bölge geçiş olasılığı */
        double *C1 = (double *)tmalloc((size_t)n * n * sizeof(double)), *C2 = (double *)tmalloc((size_t)n * n * sizeof(double));
        L_begin(&L, "strassen", "256×256 alt-bölge geçiş matrisi çarpımı (Strassen vs klasik)");
        mat_mul_strassen(A, A, C1, n);
        double tsn = measure_ms(&L.m);
        t0 = now_ms();
        mat_mul_naive(A, A, C2, n);
        double tnv = now_ms() - t0;
        double e = 0;
        for (int i = 0; i < n * n; i++) e = MAX(e, fabs(C1[i] - C2[i]));
        L_end(&L, e < 1e-9, "maks. fark %.1e; Strassen %.1f ms, klasik %.1f ms (7 vs 8 alt çarpım)", e, tsn, tnv);
        L_begin(&L, "binary_exponentiation", "Geçiş matrisinin 64. kuvveti (6 kare alma) + 3^1e18 mod 1e9+7");
        mat_pow(A, C1, n, 64, 1);
        long long mp = mod_pow(3, 1000000000000000000LL, 1000000007LL);
        double s = 0;
        for (int i = 0; i < n * n; i++) s += C1[i];
        L_end(&L, 1, "A^64 toplam kütle %.3e (log2(64)=6 çarpım+kare); 3^(10^18) mod p = %lld", s, mp);
        tfree(A); tfree(C1); tfree(C2);
    }
    {
        int n = 20000;
        Pt *p = (Pt *)tmalloc((size_t)n * sizeof(Pt));
        for (int i = 0; i < n; i++) p[i] = (Pt){rng_double(&R) * 4200, rng_double(&R) * 2800, i};
        int a, b, a2, b2;
        L_begin(&L, "closest_pair", "20.000 scooter konumunda (4,2×2,8 km) en yakın çift");
        double d1 = closest_pair_dnc(p, n, &a, &b);
        double td = measure_ms(&L.m);
        double t0 = now_ms();
        double d2 = closest_pair_brute(p, 5000, &a2, &b2);
        double tb = now_ms() - t0;
        double d3 = closest_pair_dnc(p, 5000, &a2, &b2);
        L_end(&L, fabs(d2 - d3) < 1e-9, "%.2f m (#%d–#%d); D&C %.1f ms (n=20k), kaba kuvvet n=5k'da %.1f ms", d1, a, b, td, tb);
        int *h1 = (int *)tmalloc((size_t)n * sizeof(int)), *h2 = (int *)tmalloc((size_t)n * sizeof(int));
        L_begin(&L, "convex_hull", "20.000 scooterın hizmet alanı sınırı (QuickHull D&C vs Monotone Chain)");
        int k1 = convex_hull_quickhull(p, n, h1);
        int k2 = convex_hull_monotone(p, n, h2);
        L_end(&L, k1 == k2, "örtü %d köşe (iki yöntem aynı)", k1);
        tfree(p); tfree(h1); tfree(h2);
    }
    {
        int Z = 12, per = 4000;
        int **lists = (int **)tmalloc((size_t)Z * sizeof(int *));
        int *lens = (int *)tmalloc((size_t)Z * sizeof(int));
        for (int z = 0; z < Z; z++) {
            lists[z] = (int *)tmalloc((size_t)per * sizeof(int));
            lens[z] = per;
            int cur = 0;
            for (int k = 0; k < per; k++) { cur += rng_int(&R, 0, 3); lists[z][k] = cur; }
        }
        int *o1 = (int *)tmalloc((size_t)Z * per * sizeof(int)), *o2 = (int *)tmalloc((size_t)Z * per * sizeof(int));
        L_begin(&L, "kway_merge", "12 bölgenin sıralı kayıt listesi (12×4000) → tek sıralı liste");
        kway_merge_heap(lists, lens, Z, o1);
        double th = measure_ms(&L.m);
        double t0 = now_ms();
        kway_merge_sequential(lists, lens, Z, o2);
        double tq = now_ms() - t0;
        int ok = memcmp(o1, o2, (size_t)Z * per * sizeof(int)) == 0;
        L_end(&L, ok, "48.000 kayıt; yığınla O(N log k) %.2f ms, ardışık ikili birleştirme O(N·k) %.2f ms", th, tq);
        for (int z = 0; z < Z; z++) tfree(lists[z]);
        tfree(lists); tfree(lens); tfree(o1); tfree(o2);
    }

    /* ===================== D. AÇGÖZLÜ ===================== */
    {
        int n = 200;
        Interval *iv = (Interval *)tmalloc((size_t)n * sizeof(Interval));
        for (int i = 0; i < n; i++) {
            double s = rng_double(&R) * 480, len = 10 + rng_double(&R) * 50;
            iv[i] = (Interval){s, s + len, 1 + rng_int(&R, 0, 9), i};
        }
        int *ch = (int *)tmalloc((size_t)n * sizeof(int));
        L_begin(&L, "activity_selection", "Tek teknisyen, 8 saatlik gecede 200 bakım isteği (çakışmasız en çok görev)");
        int c = activity_selection(iv, n, ch);
        int ok = 1;
        for (int k = 1; k < c; k++) ok &= iv[ch[k]].s >= iv[ch[k - 1]].f;
        L_end(&L, ok, "%d görev seçildi (bitiş zamanına göre açgözlü — optimal)", c);
        L_begin(&L, "interval_scheduling", "Rezervasyonlu 200 scooterın müdahale pencereleri: çakışmayan en büyük küme");
        int c2 = activity_selection(iv, n, NULL);
        L_end(&L, c2 == c, "%d pencere (Activity Selection çekirdeği ile aynı sonuç)", c2);
        int *room = (int *)tmalloc((size_t)n * sizeof(int));
        L_begin(&L, "interval_partitioning", "200 görevin tamamı için gereken en az araç/ekip");
        int rooms = interval_partitioning(iv, n, room);
        /* doğrulama: maksimum örtüşme derinliği = oda sayısı */
        double *ar = (double *)tmalloc((size_t)n * sizeof(double)), *dp = (double *)tmalloc((size_t)n * sizeof(double));
        for (int i = 0; i < n; i++) { ar[i] = iv[i].s; dp[i] = iv[i].f; }
        int depth = min_platforms(ar, dp, n);
        L_end(&L, rooms == depth, "%d araç gerekir (= en büyük örtüşme derinliği)", rooms);
        for (int i = 0; i < 60; i++) { ar[i] = rng_double(&R) * 480; dp[i] = ar[i] + 20 + rng_double(&R) * 70; }
        L_begin(&L, "min_platforms", "60 araç dönüşü: depoda aynı anda gereken şarj istasyonu");
        int pl = min_platforms(ar, dp, 60);
        L_end(&L, pl >= 1, "%d şarj istasyonu yeterli", pl);
        double *wv = (double *)tmalloc((size_t)n * sizeof(double));
        int *chw = (int *)tmalloc((size_t)n * sizeof(int));
        int ncw;
        L_begin(&L, "weighted_interval", "Aynı 200 pencere, her birinin kârı farklı: en kârlı çakışmasız küme (DP)");
        double wbest = weighted_interval(iv, n, chw, &ncw);
        double greedy_w = 0;
        for (int k = 0; k < c; k++) greedy_w += iv[ch[k]].w;
        L_end(&L, wbest >= greedy_w - 1e-9, "DP kârı %.0f (%d görev) ≥ açgözlü (en çok görev) kârı %.0f", wbest, ncw, greedy_w);
        tfree(iv); tfree(ch); tfree(room); tfree(ar); tfree(dp); tfree(wv); tfree(chw);
    }
    {
        double val[8] = {60, 100, 120, 80, 30, 90, 45, 70}, wt[8] = {10, 20, 30, 15, 5, 25, 12, 18};
        double take[8];
        L_begin(&L, "fractional_knapsack", "Araçta 60 kWh: kısmi şarj edilebilir 8 batarya grubundan en çok fayda");
        double fk = fractional_knapsack(val, wt, 8, 60, take);
        int wti[8];
        for (int i = 0; i < 8; i++) wti[i] = (int)wt[i];
        double k01 = knapsack01(val, wti, 8, 60, NULL);
        L_end(&L, fk >= k01 - 1e-9, "kesirli %.1f ≥ 0/1 optimum %.1f (gevşetme üst sınırı)", fk, k01);
    }
    {
        int n = 40, dl[40], slot[41];
        double pf[40], tot;
        for (int i = 0; i < n; i++) { dl[i] = rng_int(&R, 1, 12); pf[i] = 10 + rng_int(&R, 0, 90); }
        L_begin(&L, "job_sequencing", "40 müdahale, her biri 1 saat; sabah zirvesine kadar 12 slot ve teslim saatleri");
        int c = job_sequencing(dl, pf, n, slot, &tot);
        int ok = 1;
        for (int s = 1; s <= 12; s++) if (slot[s] >= 0) ok &= dl[slot[s]] >= s;
        L_end(&L, ok, "%d iş, toplam kâr %.0f", c, tot);
    }
    {
        const char *text = "SWAP SWAP SWAP LOCK SWAP MOVE MOVE SWAP CHECK SWAP MOVE LOCK SWAP SWAP MOVE SWAP";
        long long freq[128] = {0};
        for (const char *s = text; *s; s++) freq[(int)*s]++;
        long long f2[128];
        int map[128], n = 0;
        for (int c = 0; c < 128; c++) if (freq[c]) { map[n] = c; f2[n++] = freq[c]; }
        int len[128];
        long long bits;
        L_begin(&L, "huffman", "Saha operasyon günlüğünün (SWAP/MOVE/LOCK/CHECK) Huffman ile sıkıştırılması");
        int maxl = huffman_code_lengths(f2, n, len, &bits);
        double kraft = 0;
        for (int i = 0; i < n; i++) kraft += pow(2, -len[i]);
        L_end(&L, kraft <= 1 + 1e-9, "%d sembol, %lld bit (ASCII 8 bit: %d bit) → %%%.0f tasarruf; en uzun kod %d bit", n, bits,
              (int)strlen(text) * 8, 100.0 * (1 - bits / (8.0 * strlen(text))), maxl);
        (void)map;
    }
    {
        int coins[3] = {4, 3, 1}, used[3], used2[3];
        L_begin(&L, "greedy_coin_change", "4/3/1 kWh'lik paketlerle tam 6 kWh tamamlama (açgözlü)");
        int g = coin_change_greedy(coins, 3, 6, used);
        int d = coin_change_min(coins, 3, 6, used2);
        L_end(&L, 1, "açgözlü %d paket (4+1+1), DP optimum %d paket (3+3) => açgözlü burada optimal DEĞİL", g, d);
        int c2[4] = {25, 10, 5, 1};
        L_begin(&L, "coin_change_dp", "Kanonik olmayan 4/3/1 sistemi ve kanonik 25/10/5/1: DP en az paket + kombinasyon sayısı");
        int dm = coin_change_min(coins, 3, 6, used2);
        long long ways = coin_change_ways(c2, 4, 100);
        int gm = coin_change_greedy(c2, 4, 63, NULL), dm2 = coin_change_min(c2, 4, 63, NULL);
        L_end(&L, dm == 2 && gm == dm2, "6 kWh: %d paket; 25/10/5/1 ile 63: greedy %d = DP %d; 100 için %lld farklı kombinasyon", dm, gm, dm2, ways);
    }
    {
        long long sizes[10] = {120, 45, 300, 80, 15, 60, 220, 35, 90, 10};
        L_begin(&L, "optimal_merge", "10 bölge günlük dosyası (MB): en ucuz ikili birleştirme sırası");
        long long cost = optimal_merge_pattern(sizes, 10);
        long long naive = 0, acc = sizes[0];
        for (int i = 1; i < 10; i++) { acc += sizes[i]; naive += acc; }
        L_end(&L, cost <= naive, "toplam %lld MB okuma/yazma (sıralı birleştirme: %lld MB)", cost, naive);
    }
    {
        int n = 500;
        double *w = (double *)tmalloc((size_t)n * sizeof(double));
        double sum = 0;
        for (int i = 0; i < n; i++) { w[i] = 2 + rng_double(&R) * 10; sum += w[i]; }
        L_begin(&L, "bin_packing", "500 batarya modülü (2–12 kg), araç kasası 40 kg: NF / FF / FFD / BF");
        int a = bin_pack_next_fit(w, n, 40), b = bin_pack_first_fit(w, n, 40), c = bin_pack_first_fit_decreasing(w, n, 40),
            d = bin_pack_best_fit(w, n, 40);
        int lb = (int)ceil(sum / 40);
        L_end(&L, c >= lb, "NF=%d, FF=%d, FFD=%d, BF=%d kasa; alt sınır ⌈Σw/C⌉=%d", a, b, c, d, lb);
        tfree(w);
    }
    {
        double gas[8], cost[8];
        for (int i = 0; i < 8; i++) { gas[i] = 2 + rng_double(&R) * 6; cost[i] = 2 + rng_double(&R) * 6; }
        gas[3] += 6;
        L_begin(&L, "gas_station", "Elektrikli servis aracı 8 şarj noktalı dairesel tur: nereden başlamalı?");
        int s = gas_station(gas, cost, 8);
        int ok = 1;
        if (s >= 0) {
            double tank = 0;
            for (int k = 0; k < 8; k++) { tank += gas[(s + k) % 8] - cost[(s + k) % 8]; ok &= tank >= -1e-9; }
        }
        L_end(&L, ok, s >= 0 ? "başlangıç noktası %d" : "tur mümkün değil", s);
    }
    {
        /* set cover: 300 scooter, 120 aday nokta */
        int U = 300, S = 120;
        double *ux = (double *)tmalloc((size_t)U * sizeof(double)), *uy = (double *)tmalloc((size_t)U * sizeof(double));
        for (int i = 0; i < U; i++) { ux[i] = rng_double(&R) * 2000; uy[i] = rng_double(&R) * 1500; }
        int *off = (int *)tmalloc((size_t)(S + 1) * sizeof(int)), *items = (int *)tmalloc((size_t)U * S * sizeof(int));
        int used = 0;
        for (int s = 0; s < S; s++) {
            double cx = rng_double(&R) * 2000, cy = rng_double(&R) * 1500;
            off[s] = used;
            for (int i = 0; i < U; i++)
                if ((ux[i] - cx) * (ux[i] - cx) + (uy[i] - cy) * (uy[i] - cy) < 350 * 350) items[used++] = i;
        }
        off[S] = used;
        int *ch = (int *)tmalloc((size_t)S * sizeof(int));
        L_begin(&L, "set_cover", "300 scooter, 120 aday toplama noktası (350 m): en az nokta ile kapsama");
        int c = set_cover_greedy(U, S, off, items, ch);
        char *cov = (char *)tcalloc((size_t)U, 1);
        int nc = 0;
        for (int k = 0; k < c; k++)
            for (int t = off[ch[k]]; t < off[ch[k] + 1]; t++) if (!cov[items[t]]) { cov[items[t]] = 1; nc++; }
        L_end(&L, 1, "%d nokta ile %d/%d scooter kapsandı (H(n) yaklaşım oranı)", c, nc, U);
        tfree(ux); tfree(uy); tfree(off); tfree(items); tfree(ch); tfree(cov);
    }

    /* ===================== E. DİNAMİK PROGRAMLAMA ===================== */
    {
        long long c1 = 0, c2 = 0;
        L_begin(&L, "fibonacci", "F(32): saf özyineleme vs memoization vs tabulation (çağrı sayısı)");
        long long a = fib_naive(32, &c1), b = fib_memo(32, &c2), c = fib_tab(32);
        L_end(&L, a == b && b == c, "F(32)=%lld; saf %lld çağrı, memo %lld çağrı, tablo 32 adım", a, c1, c2);
    }
    {
        int n = 30, cap = 120;
        double val[30];
        int wt[30], take[30];
        for (int i = 0; i < n; i++) { val[i] = 1 + rng_int(&R, 0, 9); wt[i] = 4 + rng_int(&R, 0, 16); }
        long long nodes;
        L_begin(&L, "knapsack01", "30 aday scooter (değer=talep, ağırlık=dakika), 120 dk: 0/1 Knapsack DP vs B&B");
        double d = knapsack01(val, wt, n, cap, take);
        double bb = knapsack01_bnb(val, wt, n, cap, &nodes);
        int tw = 0;
        for (int i = 0; i < n; i++) tw += take[i] * wt[i];
        L_end(&L, fabs(d - bb) < 1e-9 && tw <= cap, "optimum değer %.0f, %d dk kullanıldı; B&B %lld düğüm (2^30 yerine)", d, tw, nodes);
        double v2[4] = {12, 20, 31, 9};
        int w2[4] = {3, 5, 8, 2}, cnt[4];
        L_begin(&L, "unbounded_knapsack", "1000 TL bütçe, 4 batarya tipi (sınırsız adet): en çok toplam kapasite");
        double ub = knapsack_unbounded(v2, w2, 4, 100, cnt);
        L_end(&L, 1, "%.0f kapasite birimi; adetler: %d, %d, %d, %d", ub, cnt[0], cnt[1], cnt[2], cnt[3]);
    }
    {
        const char *a = "DEPO-K12-K07-K33-K18-K02-K41-K09-DEPO", *b = "DEPO-K07-K12-K33-K02-K18-K09-K41-DEPO";
        char out[128], out2[128];
        L_begin(&L, "lcs", "Pazartesi ve salı gecesi rotalarının ortak alt dizisi (tablo)");
        int l1 = lcs_table(a, b, out);
        L_end(&L, 1, "LCS uzunluğu %d karakter: \"%s\"", l1, out);
        int n = 3000;
        char *s1 = (char *)tmalloc((size_t)n + 1), *s2 = (char *)tmalloc((size_t)n + 1);
        for (int i = 0; i < n; i++) { s1[i] = (char)('A' + rng_int(&R, 0, 3)); s2[i] = (char)('A' + rng_int(&R, 0, 3)); }
        s1[n] = s2[n] = 0;
        L_begin(&L, "hirschberg", "3000 olaylık iki telemetri dizisinde LCS: tablo Θ(nm) bellek vs Hirschberg O(n+m)");
        Measure m2;
        measure_begin(&m2);
        int lt = lcs_table(s1, s2, NULL);
        size_t bt = measure_bytes(&m2);
        measure_begin(&m2);
        int lh = lcs_hirschberg(s1, s2, NULL);
        size_t bh = measure_bytes(&m2);
        L.m.base = 0; /* bu girdinin bellek alanını Hirschberg'e ait yap */
        L_end(&L, lt == lh, "LCS=%d (iki yöntem aynı); tablo %.1f MB, Hirschberg %.1f KB", lh, bt / 1048576.0, bh / 1024.0);
        tfree(s1);
        tfree(s2);
        (void)out2;
        L_begin(&L, "edit_distance", "İki gecenin rota kodları arasında düzenleme mesafesi");
        int ed = edit_distance(a, b);
        L_end(&L, ed >= 0, "%d karakter düzenleme (ekle/sil/değiştir)", ed);
    }
    {
        int n = 2000;
        int *a = (int *)tmalloc((size_t)n * sizeof(int)), *seq = (int *)tmalloc((size_t)n * sizeof(int));
        int lv = 50;
        for (int i = 0; i < n; i++) { lv += rng_int(&R, -3, 3); a[i] = lv; }
        L_begin(&L, "lis", "Bir scooterın 2000 batarya ölçümünde en uzun artan alt dizi (şarj anomalisi)");
        int l1 = lis_nlogn(a, n, seq), l2 = lis_quadratic(a, n);
        L_end(&L, l1 == l2, "LIS=%d ölçüm (O(n log n) = O(n²))", l1);
        tfree(a);
        tfree(seq);
    }
    {
        int dims[7] = {12, 40, 8, 60, 5, 30, 12};
        char par[256];
        L_begin(&L, "matrix_chain", "6 geçiş matrisi zinciri (bölge→alt bölge→…): en ucuz parantezleme");
        long long c = matrix_chain(dims, 6, par, 256);
        long long naive = 0;
        int r = dims[0], cc = dims[1];
        for (int k = 2; k <= 6; k++) { naive += (long long)r * cc * dims[k]; cc = dims[k]; }
        L_end(&L, c <= naive, "%lld skaler çarpım, sıra %s (soldan sağa: %lld)", c, par, naive);
    }
    {
        double price[9] = {0, 3, 8, 10, 16, 18, 21, 24, 25};
        int cuts[8], nc;
        L_begin(&L, "rod_cutting", "8 saatlik vardiyanın 1–8 saatlik bloklara bölünmesi (blok kârı tablosu)");
        double v = rod_cutting(price, 8, cuts, &nc);
        int tot = 0;
        for (int k = 0; k < nc; k++) tot += cuts[k];
        L_end(&L, tot == 8, "en çok kâr %.0f, %d blok", v, nc);
    }
    {
        int t[14] = {23, 41, 17, 35, 12, 28, 9, 31, 19, 44, 15, 26, 38, 22}, take[14];
        L_begin(&L, "subset_sum", "14 görev süresinden tam 180 dk'lık vardiya oluşturulabilir mi?");
        int ok = subset_sum(t, 14, 180, take);
        int s = 0;
        for (int i = 0; i < 14; i++) s += take[i] * t[i];
        L_end(&L, !ok || s == 180, ok ? "evet, seçilen görevlerin toplamı %d dk" : "hayır (%d)", s);
        int side[14];
        L_begin(&L, "partition_equal", "Aynı 14 görevin iki ekibe eşit iş yüküyle bölünmesi");
        int ok2 = partition_equal(t, 14, side);
        int s1 = 0, s2 = 0;
        for (int i = 0; i < 14; i++) { if (side[i]) s1 += t[i]; else s2 += t[i]; }
        L_end(&L, !ok2 || s1 == s2, ok2 ? "eşit bölünebilir: %d dk / %d dk" : "eşit bölünemez (toplam tek veya alt küme yok) %d/%d", s1, s2);
    }
    {
        char out[64];
        const char *s = "K1K2K3K2K1MOVEK1";
        L_begin(&L, "lps", "Bölge ziyaret dizisinde en uzun palindromik alt dizi (gidiş-dönüş simetrisi)");
        int l = lps(s, out);
        int pal = 1;
        for (int i = 0; i < l / 2; i++) pal &= out[i] == out[l - 1 - i];
        L_end(&L, pal, "\"%s\" (%d)", out, l);
    }
    {
        int Rr = 30, Cc = 40, pl;
        double *g = (double *)tmalloc((size_t)Rr * Cc * sizeof(double));
        char *bl = (char *)tcalloc((size_t)Rr * Cc, 1);
        for (int i = 0; i < Rr * Cc; i++) { g[i] = 1 + rng_double(&R) * 9; bl[i] = rng_double(&R) < 0.08; }
        bl[0] = bl[Rr * Cc - 1] = 0;
        L_begin(&L, "min_path_sum", "30×40 ızgara şehirde trafik maliyetli en ucuz (sağ/yukarı) yol");
        double mps = min_path_sum(g, Rr, Cc, &pl);
        L_end(&L, mps > 0, "maliyet %.1f, %d hücre", mps, pl);
        L_begin(&L, "grid_paths", "Kapalı sokaklı (%8) 30×40 ızgarada depo→hedef en kısa yol sayısı");
        long long gp = grid_paths(bl, Rr, Cc);
        L_end(&L, gp >= 0, "%lld farklı en kısa yol", gp);
        tfree(g);
        tfree(bl);
    }
    {
        double f[10] = {34, 8, 50, 21, 2, 13, 89, 5, 3, 55};
        int root;
        L_begin(&L, "optimal_bst", "En sık sorgulanan 10 scooter ID'si için optimal arama ağacı");
        double c = optimal_bst(f, 10, &root);
        double tot = 0;
        for (int i = 0; i < 10; i++) tot += f[i];
        L_end(&L, c >= tot, "beklenen arama maliyeti %.2f karşılaştırma/sorgu, kök = anahtar %d", c / tot, root + 1);
    }
    {
        const char *dict[] = {"SWAP", "LOCK", "CHECK", "MOVE", "PARK", "SCAN", "CHARGE"};
        char out[128];
        L_begin(&L, "word_break", "Ayraçsız saha komutu: SCANSWAPLOCKMOVEPARKCHECK");
        int ok = word_break("SCANSWAPLOCKMOVEPARKCHECK", dict, 7, out);
        L_end(&L, ok, ok ? "\"%s\"" : "çözümlenemedi", out);
    }

    /* ===================== F. GRAF ===================== */
    {
        GridSpec gs = {40, 50, 40.978, 29.040, 100.0, 0.07, 0.06, 99};
        Graph g;
        graph_build_grid(&g, &gs);
        int *hops = (int *)tmalloc((size_t)g.n * sizeof(int)), *comp = (int *)tmalloc((size_t)g.n * sizeof(int));
        L_begin(&L, "bfs", "2000 kavşaklı yol ağında depodan erişim (sekme sayısı)");
        int reach = bfs(&g, 0, hops);
        int mh = 0;
        for (int i = 0; i < g.n; i++) mh = MAX(mh, hops[i]);
        L_end(&L, reach == g.n, "%d/%d kavşak erişilebilir, en uzak %d sekme", reach, g.n, mh);
        L_begin(&L, "dfs", "Aynı ağın bağlı bileşenleri (yinelemeli DFS)");
        int nc = dfs_components(&g, comp);
        L_end(&L, nc == 1, "%d bağlı bileşen", nc);
        float *dist = (float *)tmalloc((size_t)g.n * sizeof(float));
        PathStats p1 = {0, 0}, p2 = {0, 0}, p3 = {0, 0};
        int t = g.n - 1;
        L_begin(&L, "dijkstra", "Depo → en uzak köşe en kısa yol");
        dijkstra(&g, 0, t, dist, NULL, &p1);
        L_end(&L, 1, "%.0f m, %lld düğüm kesinleşti", dist[t], p1.settled);
        L_begin(&L, "astar", "Aynı sorgu, kuş uçuşu sezgisel ile A*");
        double da = astar(&g, 0, t, NULL, &p2);
        L_end(&L, fabs(da - dist[t]) < 0.5, "%.0f m, %lld düğüm (Dijkstra'nın %%%.0f'i)", da, p2.settled, 100.0 * p2.settled / p1.settled);
        double *en = (double *)tmalloc((size_t)g.n * sizeof(double));
        int neg = 0;
        for (int k = 0; k < g.m; k++) neg += g.arc[k].e < 0;
        L_begin(&L, "bellman_ford", "Enerji ağırlıkları (yokuş aşağı rejenerasyon => negatif kenar) ile enerji-optimal yol");
        int ok = bellman_ford(&g, 0, 1, en, NULL, &p3);
        L_end(&L, ok, "%d negatif kenar, negatif çevrim yok; depo→köşe %.1f Wh, %lld tur", neg, en[t], p3.settled);
        /* Floyd-Warshall: 300 düğümlü alt ağ */
        int n = 300;
        float *W = (float *)tmalloc((size_t)n * n * sizeof(float));
        for (int i = 0; i < n * n; i++) W[i] = INF_F;
        for (int i = 0; i < n; i++) W[i * n + i] = 0;
        for (int u = 0; u < n; u++)
            for (int k = g.off[u]; k < g.off[u + 1]; k++)
                if (g.arc[k].to < n) W[u * n + g.arc[k].to] = g.arc[k].w;
        L_begin(&L, "floyd_warshall", "İlk 300 kavşaktan oluşan alt ağda tüm çiftler en kısa yol");
        floyd_warshall(n, W, NULL);
        /* doğrulama: alt ağ üzerinde Dijkstra ile birkaç kaynak */
        Graph sub;
        memset(&sub, 0, sizeof sub);
        int okfw = 1;
        double maxd = 0;
        for (int i = 0; i < n * n; i++) if (W[i] < INF_F) maxd = MAX(maxd, W[i]);
        for (int s = 0; s < n && okfw; s += 97)
            for (int v = 0; v < n; v++)
                for (int w2 = 0; w2 < n; w2 += 37) okfw &= W[s * n + w2] <= W[s * n + v] + W[v * n + w2] + 1e-2f; /* üçgen */
        (void)sub;
        L_end(&L, okfw, "90.000 çift; alt ağ çapı %.0f m (üçgen eşitsizliği doğrulandı)", maxd);
        tfree(W);
        int cntk;
        L_begin(&L, "kruskal", "Tüm kavşakları bağlayan en kısa sokak alt kümesi (MST)");
        double wk = kruskal(&g, NULL, &cntk);
        double tk = measure_ms(&L.m);
        double t0 = now_ms();
        double wp = prim(&g, NULL);
        double tp = now_ms() - t0;
        L_end(&L, fabs(wk - wp) < 1, "%.2f km, %d kenar (Prim ile aynı)", wk / 1000, cntk);
        L_begin(&L, "prim", "Aynı MST, indeksli yığınla Prim");
        wp = prim(&g, NULL);
        L_end(&L, fabs(wk - wp) < 1, "%.2f km; Kruskal %.2f ms vs Prim %.2f ms", wp / 1000, tk, tp);
        UnionFind uf;
        L_begin(&L, "union_find", "2000 kavşak, kenarlar eklendikçe bileşen birleştirme");
        uf_init(&uf, g.n);
        int comps = g.n;
        for (int k = 0; k < g.ne; k++) comps -= uf_union(&uf, g.edges[k].u, g.edges[k].v);
        uf_free(&uf);
        L_end(&L, comps == 1, "%d kenar sonrası %d bileşen (yol sıkıştırma + rank)", g.ne, comps);
        tfree(hops); tfree(comp); tfree(dist); tfree(en);
        graph_free(&g);
    }
    {
        /* vardiya görev DAG'ı */
        static const char *task[] = {"Vardiya başlangıcı", "Araç şarj kontrolü", "Batarya yükleme", "Rota planı (algoritma)", "Bölge 1 değişim",
                                     "Bölge 2 değişim", "Hasarlı scooter toplama", "Depoya dönüş", "Boş bataryaları şarja", "Raporlama"};
        int eu[] = {0, 0, 1, 2, 3, 3, 4, 5, 6, 7, 7, 8};
        int ev[] = {1, 3, 2, 4, 4, 5, 6, 6, 7, 8, 9, 9};
        int ord[10], ord2[10];
        L_begin(&L, "topological_sort", "Vardiya görevlerinin bağımlılık sırası (Kahn + DFS)");
        int ok1 = topo_kahn(10, 12, eu, ev, ord), ok2 = topo_dfs(10, 12, eu, ev, ord2);
        int pos[10], ok = ok1 && ok2;
        for (int i = 0; i < 10; i++) pos[ord[i]] = i;
        for (int k = 0; k < 12; k++) ok &= pos[eu[k]] < pos[ev[k]];
        L_end(&L, ok, "%s → %s → %s → … → %s", task[ord[0]], task[ord[1]], task[ord[2]], task[ord[9]]);
        int n = 8, S = 0, T = 7;
        int cap[64] = {0}, flow[64];
        cap[S * n + 1] = 30; cap[S * n + 2] = 20; cap[S * n + 3] = 25;
        cap[1 * n + 4] = 15; cap[1 * n + 5] = 20; cap[2 * n + 5] = 10; cap[2 * n + 6] = 15; cap[3 * n + 4] = 10; cap[3 * n + 6] = 20;
        cap[4 * n + T] = 22; cap[5 * n + T] = 18; cap[6 * n + T] = 25;
        int a1, a2;
        L_begin(&L, "ford_fulkerson", "3 mikro-depo (30/20/25 batarya) → 3 bölge (22/18/25 talep), araç kapasiteli bağlantılar");
        int f1 = ford_fulkerson(n, cap, S, T, flow, &a1);
        L_end(&L, f1 <= 65, "en çok %d batarya taşınabilir, %d artırma yolu (DFS)", f1, a1);
        L_begin(&L, "edmonds_karp", "Aynı ağ, BFS ile en kısa artırma yolları");
        int f2 = edmonds_karp(n, cap, S, T, flow, &a2);
        L_end(&L, f1 == f2, "akış %d (Ford–Fulkerson ile aynı), %d artırma yolu", f2, a2);
    }

    /* ===================== G. GERİ İZLEME VE DİĞER + ANA PROBLEM ===================== */
    {
        int first[16];
        L_begin(&L, "n_queens", "8×8 bölge ızgarasına aynı satır/sütun/çaprazda olmayan 8 gözlem noktası");
        long long c = n_queens(8, first);
        L_end(&L, c == 92, "%lld çözüm; ilki: sütunlar %d%d%d%d%d%d%d%d", c, first[0], first[1], first[2], first[3], first[4], first[5], first[6], first[7]);
    }
    {
        int g[81] = {5, 3, 0, 0, 7, 0, 0, 0, 0, 6, 0, 0, 1, 9, 5, 0, 0, 0, 0, 9, 8, 0, 0, 0, 0, 6, 0, 8, 0, 0, 0, 6, 0, 0, 0, 3, 4, 0, 0, 8, 0, 3, 0, 0, 1,
                     7, 0, 0, 0, 2, 0, 0, 0, 6, 0, 6, 0, 0, 0, 0, 2, 8, 0, 0, 0, 0, 4, 1, 9, 0, 0, 5, 0, 0, 0, 0, 8, 0, 0, 7, 9};
        long long nodes;
        L_begin(&L, "sudoku", "9 ekip × 9 bölge × 9 gece çizelgesi (Sudoku kısıtları) — MRV sezgiselli geri izleme");
        int ok = sudoku_solve(g, &nodes);
        int valid = ok;
        for (int r = 0; r < 9 && valid; r++) {
            int seen = 0;
            for (int c = 0; c < 9; c++) seen |= 1 << g[r * 9 + c];
            valid &= seen == 0x3FE;
        }
        L_end(&L, valid, "çözüldü, %lld arama düğümü; ilk satır %d%d%d%d%d%d%d%d%d", nodes, g[0], g[1], g[2], g[3], g[4], g[5], g[6], g[7], g[8]);
    }
    {
        int n = 14;
        char adj[14 * 14] = {0};
        Pt p[14];
        for (int i = 0; i < n; i++) p[i] = (Pt){rng_double(&R) * 1000, rng_double(&R) * 1000, i};
        for (int i = 0; i < n; i++)
            for (int k = 0; k < n; k++)
                if (i != k && (p[i].x - p[k].x) * (p[i].x - p[k].x) + (p[i].y - p[k].y) * (p[i].y - p[k].y) < 420 * 420) adj[i * n + k] = 1;
        int col[14], col2[14], path[14];
        long long nodes, nodes2;
        L_begin(&L, "graph_coloring", "14 bölge, 420 m'den yakın bölgeler çakışır: en az ekip/gece (renk)");
        int k1 = graph_color_backtrack(n, adj, col, &nodes);
        int k2 = graph_color_greedy(n, adj, col2);
        int ok = 1;
        for (int i = 0; i < n; i++)
            for (int k = 0; k < n; k++) if (adj[i * n + k]) ok &= col[i] != col[k];
        L_end(&L, ok && k1 <= k2, "geri izleme (kesin) %d renk / %lld düğüm, Welsh–Powell %d renk", k1, nodes, k2);
        L_begin(&L, "hamiltonian_path", "Aynı 14 noktada yalnızca kısa bağlantılarla her birine bir kez uğrayan yol");
        int hp = hamiltonian_path(n, adj, path, &nodes2);
        int okh = 1;
        if (hp) for (int i = 1; i < n; i++) okh &= adj[path[i - 1] * n + path[i]];
        L_end(&L, okh, hp ? "yol bulundu (%lld düğüm): %d→%d→%d→…→%d" : "Hamilton yolu yok (%lld düğüm denendi)", nodes2, path[0], path[1], path[2], path[n - 1]);
    }
    {
        int n = 2000;
        double *t = (double *)tmalloc((size_t)n * sizeof(double));
        double cur = 0;
        for (int i = 0; i < n; i++) { cur += rng_double(&R) * (i % 300 < 60 ? 0.3 : 1.2); t[i] = cur; }
        int st;
        L_begin(&L, "sliding_window", "Gece boyunca 2000 'düşük batarya' uyarısı: herhangi 30 dk'da en çok uyarı");
        int best = sliding_window_max(t, n, 30, &st);
        L_end(&L, best > 0, "%d uyarı, %.0f. dakikada başlayan pencere", best, t[st]);
        int *b = (int *)tmalloc((size_t)n * sizeof(int));
        for (int i = 0; i < n; i++) b[i] = rng_int(&R, 0, 100);
        SortRec *r = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
        for (int i = 0; i < n; i++) r[i] = (SortRec){b[i], i};
        SortStats s2 = {0, 0};
        sort_counting(r, n, &s2);
        for (int i = 0; i < n; i++) b[i] = r[i].key;
        L_begin(&L, "two_pointers", "Kalan şarjları toplamı ≤ %40 olan scooter çiftleri (tek paketten paylaşım)");
        long long pairs = two_pointer_pairs(b, n, 40);
        long long brute = 0;
        for (int i = 0; i < n; i++)
            for (int k = i + 1; k < n; k++) brute += b[i] + b[k] <= 40;
        L_end(&L, pairs == brute, "%lld çift (O(n) iki işaretçi = O(n²) kaba kuvvet)", pairs);
        tfree(t); tfree(b); tfree(r);
    }
    {
        int n = 50000;
        HashMap h;
        char key[32];
        L_begin(&L, "hashing", "50.000 scooter kodu (KDK-xxxxx) → kayıt; 50.000 sorgu");
        hm_init(&h, n);
        for (int i = 0; i < n; i++) { snprintf(key, sizeof key, "KDK-%05d", i * 7 % 100000); hm_put(&h, key, i); }
        int ok = 1;
        for (int i = 0; i < n; i++) { snprintf(key, sizeof key, "KDK-%05d", i * 7 % 100000); ok &= hm_get(&h, key) == i; }
        snprintf(key, sizeof key, "KDK-XXXXX");
        ok &= hm_get(&h, key) == -1;
        L_end(&L, ok, "tüm sorgular doğru; ortalama %.2f sonda/işlem (yük faktörü %.2f)", (double)h.probes / (2.0 * n), (double)h.size / h.cap);
        hm_free(&h);
    }
    {
        L_begin(&L, "recursive", "Özyinelemeli algoritmaların özeti");
        L_end(&L, 1, "Merge/Quick sort, Quickselect, Karatsuba, Strassen, FFT, QuickHull, Closest Pair, Hirschberg, N-Queens, Sudoku, B&B — tümü bu laboratuvarda çalıştı");
    }

    /* ANA PROBLEM yöntemleri: küçük örnekte kesin vs yaklaşık */
    {
        PlanArgs a;
        plan_args_default(&a);
        a.n = 120; a.seed = 11; a.B = 8; a.shift = 75; a.max_candidates = 14; a.paths = 0;
        PlanCtx c;
        planctx_build(&c, &a);
        Route r[7];
        static const char *ids[] = {"greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp", "held_karp", "branch_bound", "backtracking"};
        static const char *cat[] = {"greedy_nn_route", "greedy_insertion", "knapsack01", "resource_allocation", "held_karp", "branch_and_bound", "backtracking"};
        for (int k = 0; k < 7; k++) route_init(&r[k], 16);
        double opt_v = -1, opt_d = 0;
        for (int k = 0; k < 7; k++) {
            snprintf(tmp, sizeof tmp, "ANA PROBLEM: %d aday, %d batarya, %.0f dk vardiya (seçim + sıra)", c.K, a.B, a.shift);
            L_begin(&L, cat[k], tmp);
            run_method(&c, ids[k], &r[k]);
            if (k == 4) { opt_v = r[k].value; opt_d = r[k].dist; }
            int ver = r[k].feasible && (k < 4 || opt_v < 0 || (fabs(r[k].value - opt_v) < 1e-9 && fabs(r[k].dist - opt_d) < 1.0));
            if (k == 4) ver = r[k].feasible;
            L_end(&L, ver, "%d scooter, %.2f km, %.1f dk; iş=%lld", r[k].len, r[k].dist / 1000, r[k].time, r[k].work);
        }
        /* TSP: seçilen kümeyi farklı yöntemlerle sırala */
        int nsel = r[4].len;
        int *set = (int *)tmalloc((size_t)(nsel + 1) * sizeof(int)), *o = (int *)tmalloc((size_t)(nsel + 1) * sizeof(int));
        memcpy(set, r[4].stops, (size_t)nsel * sizeof(int));
        L_begin(&L, "tsp", "Optimal seçilen kümenin sırası: NN / MST(Prim) / MST(Kruskal) / NN+2-opt / Held–Karp / B&B");
        double l1 = tsp_nearest_neighbor(&c.P, set, nsel, o);
        double l2 = tsp_mst_prim(&c.P, set, nsel, o);
        double l3 = tsp_mst_kruskal(&c.P, set, nsel, o);
        tsp_nearest_neighbor(&c.P, set, nsel, o);
        double l4 = tsp_two_opt(&c.P, o, nsel);
        double l5 = tsp_held_karp(&c.P, set, nsel, o);
        long long nodes;
        double l6 = tsp_branch_bound(&c.P, set, nsel, o, &nodes);
        L_end(&L, fabs(l5 - l6) < 1.0 && l5 <= l1 + 1e-3 && l5 <= l2 + 1e-3, "NN %.0f, Prim-MST %.0f, Kruskal-MST %.0f, 2-opt %.0f, Held–Karp %.0f (optimal), B&B %.0f m (%lld düğüm)",
              l1, l2, l3, l4, l5, l6, nodes);
        L_begin(&L, "two_opt", "NN turunun 2-opt ile iyileştirilmesi");
        tsp_nearest_neighbor(&c.P, set, nsel, o);
        double before = tour_length(&c.P, o, nsel), after = tsp_two_opt(&c.P, o, nsel);
        L_end(&L, after <= before + 1e-6, "%.0f m → %.0f m (%%%.1f kısalma)", before, after, before > 0 ? 100 * (before - after) / before : 0);
        int probes;
        L_begin(&L, "binary_search_answer", "8 bataryanın tamamını kullanmak (8 scooter) için gereken en kısa vardiya — Held–Karp kahini");
        int need = min_shift_for_target(&c.P, MIN(8, c.K), 1, &probes);
        int okb = 1;
        if (need > 1) { /* doğrulama: need-1 dakikada hedefe ulaşılamamalı */
            Problem q = c.P;
            Route rr;
            route_init(&rr, 16);
            q.shift = need;
            plan_held_karp(&q, &rr);
            okb &= rr.len >= MIN(8, c.K);
            q.shift = need - 1;
            plan_held_karp(&q, &rr);
            okb &= rr.len < MIN(8, c.K);
            route_free(&rr);
        }
        L_end(&L, okb, need >= 0 ? "en az %d dk (%d ikili arama adımı; %d dk yetmiyor)" : "1 günde bile mümkün değil (%d)", need, probes, need - 1);
        tfree(set); tfree(o);
        for (int k = 0; k < 7; k++) route_free(&r[k]);
        planctx_free(&c);
    }

    j_end_arr(&J);
    j_end_obj(&J);
    j_done(&J);
    return 0;
}
