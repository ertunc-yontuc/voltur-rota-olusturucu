/*
 * tests.c - Doğruluk testleri: her algoritma bağımsız bir referansla (kaba kuvvet ya da
 * farklı bir yöntem) rastgele girdilerde karşılaştırılır. `scooter test`
 */
#include <math.h>
#include <string.h>

#include "algos.h"
#include "app.h"
#include "graph.h"
#include "planner.h"
#include "sorting.h"

static int g_pass = 0, g_fail = 0;
static Json *g_j;

static void check(const char *name, int ok, const char *detail) {
    j_obj(g_j, NULL);
    j_str(g_j, "name", name);
    j_bool(g_j, "ok", ok);
    if (detail) j_str(g_j, "detail", detail);
    j_end_obj(g_j);
    if (ok) g_pass++; else g_fail++;
}

/* küçük orienteering için kaba kuvvet: tüm alt küme + permütasyonlar */
static void brute_or(const Problem *p, int *cur, int depth, char *used, double t, double d, double v, double *bv, double *bd) {
    double tot = d + pdist(p, depth ? cur[depth - 1] : 0, 0);
    if (v > *bv + 1e-9 || (fabs(v - *bv) <= 1e-9 && tot < *bd - 1e-6)) { *bv = v; *bd = tot; }
    if (depth == p->B) return;
    int last = depth ? cur[depth - 1] : 0;
    for (int i = 1; i <= p->K; i++) {
        if (used[i]) continue;
        double dd = pdist(p, last, i);
        double nt = t + dd / p->speed + p->swap;
        if (nt + pdist(p, i, 0) / p->speed > p->shift + 1e-9) continue;
        used[i] = 1;
        cur[depth] = i;
        brute_or(p, cur, depth + 1, used, nt, d + dd, v + p->val[i], bv, bd);
        used[i] = 0;
    }
}

int cmd_test(void) {
    Json J;
    j_init(&J, stdout);
    g_j = &J;
    j_obj(&J, NULL);
    j_arr(&J, "tests");
    Rng R;
    rng_seed(&R, 12345);
    char msg[256];

    /* ---------- sıralama: 3 dağılım x 11 algoritma x çeşitli n ---------- */
    {
        int sizes[] = {0, 1, 2, 7, 100, 1000, 3001};
        for (int k = 0; k < SORT_ALGO_COUNT; k++) {
            int ok = 1;
            for (int si = 0; si < 7 && ok; si++)
                for (int d = 0; d < 3 && ok; d++) {
                    int n = sizes[si];
                    SortRec *a = (SortRec *)tmalloc((size_t)(n + 1) * sizeof(SortRec)), *b = (SortRec *)tmalloc((size_t)(n + 1) * sizeof(SortRec));
                    for (int i = 0; i < n; i++) a[i] = (SortRec){d == 0 ? rng_int(&R, 0, 100) : (d == 1 ? rng_int(&R, 0, 1 << 30) : n - i), i};
                    memcpy(b, a, (size_t)n * sizeof(SortRec));
                    SortStats st = {0, 0};
                    SORT_ALGOS[k].fn(a, n, &st);
                    ok &= sort_is_sorted(a, n);
                    if (SORT_ALGOS[k].stable)
                        for (int i = 1; i < n; i++) ok &= !(a[i].key == a[i - 1].key && a[i].id < a[i - 1].id);
                    /* permütasyon mu? (counting ile anahtar çoklukları) */
                    long long s1 = 0, s2 = 0;
                    for (int i = 0; i < n; i++) { s1 += a[i].key * 31LL + a[i].id; s2 += b[i].key * 31LL + b[i].id; }
                    ok &= s1 == s2;
                    tfree(a);
                    tfree(b);
                }
            snprintf(msg, sizeof msg, "sort/%s", SORT_ALGOS[k].id);
            check(msg, ok, SORT_ALGOS[k].stable ? "sıralı + kararlı + permütasyon" : "sıralı + permütasyon");
        }
    }
    /* ---------- arama ---------- */
    {
        int ok[5] = {1, 1, 1, 1, 1};
        for (int t = 0; t < 300; t++) {
            int n = rng_int(&R, 0, 500);
            int *a = (int *)tmalloc((size_t)(n + 1) * sizeof(int));
            int cur = 0;
            for (int i = 0; i < n; i++) { cur += rng_int(&R, 0, 5); a[i] = cur; }
            for (int q = 0; q < 20; q++) {
                int x = rng_int(&R, -2, cur + 3);
                long long pr = 0;
                int truth = search_linear(a, n, x, &pr);
                for (int s = 0; s < 5; s++) ok[s] &= SEARCH_ALGOS[s].fn(a, n, x, &pr) == truth;
            }
            tfree(a);
        }
        for (int s = 0; s < 5; s++) {
            snprintf(msg, sizeof msg, "search/%s", SEARCH_ALGOS[s].id);
            check(msg, ok[s], "6000 rastgele lower-bound sorgusu, linear ile aynı");
        }
    }
    /* ---------- graf ---------- */
    {
        int ok_sp = 1, ok_astar = 1, ok_bf = 1, ok_fw = 1, ok_mst = 1, ok_bfs = 1;
        for (int t = 0; t < 5; t++) {
            GridSpec gs = {8 + t, 9 + t, 40.98, 29.04, 90, 0.1, 0.1, (unsigned long long)(t + 3)};
            Graph g;
            graph_build_grid(&g, &gs);
            int n = g.n;
            float *W = (float *)tmalloc((size_t)n * n * sizeof(float));
            for (int i = 0; i < n * n; i++) W[i] = INF_F;
            for (int i = 0; i < n; i++) W[i * n + i] = 0;
            for (int u = 0; u < n; u++)
                for (int k = g.off[u]; k < g.off[u + 1]; k++) W[u * n + g.arc[k].to] = g.arc[k].w;
            floyd_warshall(n, W, NULL);
            float *d = (float *)tmalloc((size_t)n * sizeof(float));
            double *bd = (double *)tmalloc((size_t)n * sizeof(double));
            int *hops = (int *)tmalloc((size_t)n * sizeof(int));
            for (int s = 0; s < n; s += 7) {
                dijkstra(&g, s, -1, d, NULL, NULL);
                bellman_ford(&g, s, 0, bd, NULL, NULL);
                for (int v = 0; v < n; v++) {
                    ok_sp &= fabs(d[v] - W[s * n + v]) < 0.5;
                    ok_bf &= fabs(bd[v] - d[v]) < 0.5;
                }
                int tg = (s * 13 + 5) % n;
                ok_astar &= fabs(astar(&g, s, tg, NULL, NULL) - d[tg]) < 0.5;
            }
            ok_fw &= ok_sp;
            int cnt;
            ok_mst &= fabs(kruskal(&g, NULL, &cnt) - prim(&g, NULL)) < 0.5 && cnt == n - 1;
            ok_bfs &= bfs(&g, 0, hops) == n && dfs_components(&g, hops) == 1;
            tfree(W); tfree(d); tfree(bd); tfree(hops);
            graph_free(&g);
        }
        check("graph/dijkstra", ok_sp, "Floyd–Warshall ile aynı mesafeler");
        check("graph/floyd_warshall", ok_fw, "Dijkstra ile aynı");
        check("graph/bellman_ford", ok_bf, "Dijkstra ile aynı (negatifsiz)");
        check("graph/astar", ok_astar, "Dijkstra ile aynı en kısa mesafe");
        check("graph/kruskal_prim", ok_mst, "aynı MST ağırlığı, V−1 kenar");
        check("graph/bfs_dfs", ok_bfs, "bağlı ağ: tüm düğümler erişilebilir, 1 bileşen");
    }
    {
        /* topolojik sıralama ve akış */
        int eu[] = {0, 0, 1, 2, 3, 4}, ev[] = {1, 2, 3, 3, 4, 5}, o1[6], o2[6];
        int ok = topo_kahn(6, 6, eu, ev, o1) && topo_dfs(6, 6, eu, ev, o2);
        int p1[6], p2[6];
        for (int i = 0; i < 6; i++) { p1[o1[i]] = i; p2[o2[i]] = i; }
        for (int k = 0; k < 6; k++) ok &= p1[eu[k]] < p1[ev[k]] && p2[eu[k]] < p2[ev[k]];
        int ceu[] = {0, 1, 2}, cev[] = {1, 2, 0};
        ok &= !topo_kahn(3, 3, ceu, cev, o1) && !topo_dfs(3, 3, ceu, cev, o2);
        check("graph/topological_sort", ok, "DAG sırası geçerli, çevrim tespit ediliyor");
        int okf = 1;
        for (int t = 0; t < 50; t++) {
            int n = 8;
            int cap[64], fl[64], a1, a2;
            for (int i = 0; i < 64; i++) cap[i] = (i / 8 != i % 8 && rng_double(&R) < 0.4) ? rng_int(&R, 1, 20) : 0;
            okf &= ford_fulkerson(n, cap, 0, 7, fl, &a1) == edmonds_karp(n, cap, 0, 7, fl, &a2);
        }
        check("graph/max_flow", okf, "Ford–Fulkerson = Edmonds–Karp (50 rastgele ağ)");
    }
    /* ---------- ana problem: kesin yöntemler kaba kuvvetle ---------- */
    {
        int ok_hk = 1, ok_bb = 1, ok_bt = 1, ok_feas = 1, ok_bsa = 1;
        for (int t = 0; t < 25; t++) {
            int K = rng_int(&R, 3, 8);
            float *M = (float *)tmalloc((size_t)(K + 1) * (K + 1) * sizeof(float));
            double x[10], y[10], val[10];
            for (int i = 0; i <= K; i++) { x[i] = rng_double(&R) * 3000; y[i] = rng_double(&R) * 2000; val[i] = i ? 1 + rng_int(&R, 0, 2) * 0.5 : 0; }
            for (int i = 0; i <= K; i++)
                for (int k = 0; k <= K; k++) M[i * (K + 1) + k] = (float)(1.3 * sqrt((x[i] - x[k]) * (x[i] - x[k]) + (y[i] - y[k]) * (y[i] - y[k])));
            Problem p;
            memset(&p, 0, sizeof p);
            p.K = K; p.M = M; p.val = val; p.speed = 333; p.swap = 4; p.shift = 25 + rng_int(&R, 0, 30); p.B = rng_int(&R, 2, K);
            double bv = 0, bd = 0;
            int cur[10];
            char used[10] = {0};
            brute_or(&p, cur, 0, used, 0, 0, 0, &bv, &bd);
            Route r;
            route_init(&r, 12);
            plan_held_karp(&p, &r);
            ok_hk &= fabs(r.value - bv) < 1e-9 && fabs(r.dist - bd) < 1.0 && r.feasible;
            plan_branch_bound(&p, &r, 100000000LL);
            ok_bb &= fabs(r.value - bv) < 1e-9 && fabs(r.dist - bd) < 1.0 && r.feasible;
            plan_backtracking(&p, &r, 100000000LL);
            ok_bt &= fabs(r.value - bv) < 1e-9 && fabs(r.dist - bd) < 1.0;
            plan_greedy_nn(&p, &r);       ok_feas &= r.feasible && r.value <= bv + 1e-9;
            plan_greedy_insertion(&p, &r); ok_feas &= r.feasible && r.value <= bv + 1e-9;
            plan_knapsack_dp(&p, &r);      ok_feas &= r.feasible && r.value <= bv + 1e-9;
            /* Binary Search on Answer: bulunan T yeterli, T-1 yetersiz olmalı */
            int pr, tgt = MIN(2, K);
            int T = min_shift_for_target(&p, tgt, 1, &pr);
            if (T > 1) {
                Problem q = p;
                q.shift = T;     plan_held_karp(&q, &r); ok_bsa &= r.len >= tgt;
                q.shift = T - 1; plan_held_karp(&q, &r); ok_bsa &= r.len < tgt;
            }
            route_free(&r);
            tfree(M);
        }
        check("plan/held_karp", ok_hk, "25 rastgele örnekte kaba kuvvet optimumu ile aynı (değer + mesafe)");
        check("plan/branch_bound", ok_bb, "kaba kuvvet optimumu ile aynı");
        check("plan/backtracking", ok_bt, "kaba kuvvet optimumu ile aynı");
        check("plan/heuristics_feasible", ok_feas, "açgözlü ve DP çözümleri kısıtları sağlıyor ve optimumu aşmıyor");
        check("plan/binary_search_on_answer", ok_bsa, "en kısa vardiya T için T yeterli, T−1 yetersiz");
    }
    {
        /* TSP: Held-Karp = B&B, MST ≤ 2·OPT */
        int ok = 1, ok2 = 1;
        for (int t = 0; t < 15; t++) {
            int K = rng_int(&R, 2, 10);
            float *M = (float *)tmalloc((size_t)(K + 1) * (K + 1) * sizeof(float));
            double x[12], y[12];
            for (int i = 0; i <= K; i++) { x[i] = rng_double(&R) * 1000; y[i] = rng_double(&R) * 1000; }
            for (int i = 0; i <= K; i++)
                for (int k = 0; k <= K; k++) M[i * (K + 1) + k] = (float)sqrt((x[i] - x[k]) * (x[i] - x[k]) + (y[i] - y[k]) * (y[i] - y[k]));
            Problem p;
            memset(&p, 0, sizeof p);
            p.K = K; p.M = M;
            int set[12], o[12];
            for (int i = 0; i < K; i++) set[i] = i + 1;
            long long nodes;
            double hk = tsp_held_karp(&p, set, K, o), bb = tsp_branch_bound(&p, set, K, o, &nodes);
            double mst = tsp_mst_prim(&p, set, K, o), mk = tsp_mst_kruskal(&p, set, K, o);
            ok &= fabs(hk - bb) < 0.5;
            ok2 &= mst <= 2 * hk + 0.5 && mk <= 2 * hk + 0.5;
            tfree(M);
        }
        check("tsp/held_karp_vs_bnb", ok, "aynı optimal tur");
        check("tsp/mst_2_approx", ok2, "MST ön-sıra turu ≤ 2·OPT");
    }
    /* ---------- böl ve yönet ---------- */
    {
        int ok = 1;
        for (int t = 0; t < 20; t++) {
            int n = rng_int(&R, 2, 400);
            Pt *p = (Pt *)tmalloc((size_t)n * sizeof(Pt));
            for (int i = 0; i < n; i++) p[i] = (Pt){rng_int(&R, 0, 300), rng_int(&R, 0, 300), i};
            int a, b;
            ok &= fabs(closest_pair_dnc(p, n, &a, &b) - closest_pair_brute(p, n, &a, &b)) < 1e-9;
            int *h1 = (int *)tmalloc((size_t)n * sizeof(int)), *h2 = (int *)tmalloc((size_t)n * sizeof(int));
            int k1 = convex_hull_quickhull(p, n, h1), k2 = convex_hull_monotone(p, n, h2);
            if (n >= 3) ok &= k1 == k2;
            tfree(p); tfree(h1); tfree(h2);
        }
        check("dnc/closest_pair_convex_hull", ok, "D&C = kaba kuvvet; QuickHull = Monotone Chain köşe sayısı");
    }
    {
        int ok = 1;
        for (int t = 0; t < 20; t++) {
            int na = rng_int(&R, 1, 300), nb = rng_int(&R, 1, 300);
            int *a = (int *)tmalloc((size_t)na * sizeof(int)), *b = (int *)tmalloc((size_t)nb * sizeof(int));
            int *o1 = (int *)tmalloc((size_t)(2 * (na > nb ? na : nb) + 4) * sizeof(int)), *o2 = (int *)tmalloc((size_t)(na + nb + 4) * sizeof(int));
            for (int i = 0; i < na; i++) a[i] = rng_int(&R, 0, 9);
            for (int i = 0; i < nb; i++) b[i] = rng_int(&R, 0, 9);
            a[na - 1] = 1 + rng_int(&R, 0, 8);
            b[nb - 1] = 1 + rng_int(&R, 0, 8);
            int l1 = big_mul_karatsuba(a, na, b, nb, o1), l2 = big_mul_school(a, na, b, nb, o2);
            ok &= l1 == l2 && memcmp(o1, o2, (size_t)l1 * sizeof(int)) == 0;
            tfree(a); tfree(b); tfree(o1); tfree(o2);
        }
        check("dnc/karatsuba", ok, "okul yöntemiyle aynı çarpım");
        int n = 128;
        double *A = (double *)tmalloc((size_t)n * n * sizeof(double)), *B = (double *)tmalloc((size_t)n * n * sizeof(double));
        double *C1 = (double *)tmalloc((size_t)n * n * sizeof(double)), *C2 = (double *)tmalloc((size_t)n * n * sizeof(double));
        for (int i = 0; i < n * n; i++) { A[i] = rng_double(&R); B[i] = rng_double(&R); }
        mat_mul_strassen(A, B, C1, n);
        mat_mul_naive(A, B, C2, n);
        double e = 0;
        for (int i = 0; i < n * n; i++) e = MAX(e, fabs(C1[i] - C2[i]));
        check("dnc/strassen", e < 1e-8, "klasik çarpımla aynı (128×128)");
        mat_pow(A, C1, 8, 5, 0);
        tfree(A); tfree(B); tfree(C1); tfree(C2);
        check("dnc/binary_exponentiation", mod_pow(2, 30, 1000000007) == 73741817 && mod_pow(7, 0, 13) == 1, "modüler üs bilinen değerler");
        double a[300], b[200], o1[500], o2[500];
        for (int i = 0; i < 300; i++) a[i] = rng_normal(&R);
        for (int i = 0; i < 200; i++) b[i] = rng_normal(&R);
        convolve_fft(a, 300, b, 200, o1);
        convolve_naive(a, 300, b, 200, o2);
        double ef = 0;
        for (int i = 0; i < 499; i++) ef = MAX(ef, fabs(o1[i] - o2[i]));
        check("dnc/fft", ef < 1e-8, "FFT konvolüsyonu = naif konvolüsyon");
        int okm = 1, okk = 1, oki = 1, okj = 1, okmm = 1, okp = 1, okq = 1;
        for (int t = 0; t < 30; t++) {
            int m = rng_int(&R, 1, 300);
            double arr[300];
            int iv[300], ic[300];
            for (int i = 0; i < m; i++) { arr[i] = rng_normal(&R); iv[i] = rng_int(&R, 0, 50); }
            int l, r;
            double s1 = max_subarray_dnc(arr, m, &l, &r), s2 = max_subarray_kadane(arr, m, &l, &r), s3 = max_subarray_brute(arr, m, &l, &r);
            okm &= fabs(s1 - s2) < 1e-9 && fabs(s1 - s3) < 1e-9;
            oki &= inversions_merge(iv, m) == inversions_brute(iv, m);
            for (int i = 0; i < m; i++) ic[i] = rng_double(&R) < 0.6 ? 7 : rng_int(&R, 0, 9);
            okj &= majority_dnc(ic, m) == majority_boyer_moore(ic, m);
            int mn, mx, mn2, mx2;
            long long c1, c2;
            minmax_dnc(iv, m, &mn, &mx, &c1);
            minmax_naive(iv, m, &mn2, &mx2, &c2);
            okmm &= mn == mn2 && mx == mx2;
            int pk = peak_find_dnc(arr, m, NULL);
            okp &= (pk == 0 || arr[pk] >= arr[pk - 1]) && (pk == m - 1 || arr[pk] >= arr[pk + 1]);
            int cp[300];
            memcpy(cp, iv, (size_t)m * sizeof(int));
            int k = rng_int(&R, 0, m - 1), qs = quickselect(cp, m, k);
            int less = 0, leq = 0;
            for (int i = 0; i < m; i++) { less += iv[i] < qs; leq += iv[i] <= qs; }
            okq &= less <= k && k < leq;
        }
        (void)okk;
        check("dnc/max_subarray", okm, "D&C = Kadane = kaba kuvvet");
        check("dnc/counting_inversions", oki, "merge = kaba kuvvet");
        check("dnc/majority", okj, "D&C = Boyer–Moore");
        check("dnc/minmax", okmm, "D&C = naif");
        check("dnc/peak_finding", okp, "bulunan indeks yerel tepe");
        check("dnc/quickselect", okq, "k. sıra istatistiği doğru");
        int okw = 1;
        for (int t = 0; t < 10; t++) {
            int k = rng_int(&R, 1, 9), lens[9], tot = 0;
            int *L[9];
            for (int i = 0; i < k; i++) {
                lens[i] = rng_int(&R, 0, 50);
                L[i] = (int *)tmalloc((size_t)(lens[i] + 1) * sizeof(int));
                int c = 0;
                for (int q = 0; q < lens[i]; q++) { c += rng_int(&R, 0, 4); L[i][q] = c; }
                tot += lens[i];
            }
            int *o1m = (int *)tmalloc((size_t)(tot + 1) * sizeof(int)), *o2m = (int *)tmalloc((size_t)(tot + 1) * sizeof(int));
            kway_merge_heap(L, lens, k, o1m);
            kway_merge_sequential(L, lens, k, o2m);
            okw &= memcmp(o1m, o2m, (size_t)tot * sizeof(int)) == 0;
            for (int i = 1; i < tot; i++) okw &= o1m[i - 1] <= o1m[i];
            for (int i = 0; i < k; i++) tfree(L[i]);
            tfree(o1m); tfree(o2m);
        }
        check("dnc/kway_merge", okw, "yığınlı = ardışık birleştirme, sonuç sıralı");
    }
    /* ---------- DP ---------- */
    {
        int ok = 1, oku = 1;
        for (int t = 0; t < 30; t++) {
            int n = rng_int(&R, 1, 14), cap = rng_int(&R, 0, 60);
            double v[14];
            int w[14], take[14];
            for (int i = 0; i < n; i++) { v[i] = rng_int(&R, 1, 20); w[i] = rng_int(&R, 1, 15); }
            double best = 0;
            for (int m = 0; m < (1 << n); m++) {
                int ww = 0;
                double vv = 0;
                for (int i = 0; i < n; i++) if (m >> i & 1) { ww += w[i]; vv += v[i]; }
                if (ww <= cap && vv > best) best = vv;
            }
            long long nodes;
            ok &= fabs(knapsack01(v, w, n, cap, take) - best) < 1e-9 && fabs(knapsack01_bnb(v, w, n, cap, &nodes) - best) < 1e-9;
            int cnt[14];
            double ub = knapsack_unbounded(v, w, n, cap, cnt);
            int used = 0;
            double vv = 0;
            for (int i = 0; i < n; i++) { used += cnt[i] * w[i]; vv += cnt[i] * v[i]; }
            oku &= used <= cap && fabs(vv - ub) < 1e-9 && ub >= best - 1e-9;
        }
        check("dp/knapsack01", ok, "DP = B&B = kaba kuvvet (2^n)");
        check("dp/unbounded_knapsack", oku, "seçim değeri = DP değeri, kapasite aşılmıyor");
        long long c1 = 0, c2 = 0;
        check("dp/fibonacci", fib_naive(25, &c1) == 75025 && fib_memo(25, &c2) == 75025 && fib_tab(90) == 2880067194370816120LL, "F(25), F(90)");
        int coins[] = {1, 5, 6, 9}, used[4];
        check("dp/coin_change", coin_change_min(coins, 4, 11, used) == 2 && coin_change_ways(coins, 4, 11) == 6, "11 = 5+6 (2 para), 6 farklı kombinasyon");
        char out[64], out2[64];
        int la = lcs_table("ABCBDAB", "BDCABA", out), lb = lcs_hirschberg("ABCBDAB", "BDCABA", out2);
        check("dp/lcs_hirschberg", la == 4 && lb == 4, "CLRS örneği: LCS=4");
        check("dp/edit_distance", edit_distance("kitten", "sitting") == 3 && edit_distance("", "abc") == 3, "kitten→sitting = 3");
        int seq[16], arr[] = {10, 9, 2, 5, 3, 7, 101, 18};
        check("dp/lis", lis_nlogn(arr, 8, seq) == 4 && lis_quadratic(arr, 8) == 4, "LIS=4");
        int dims[] = {10, 30, 5, 60};
        char par[64];
        check("dp/matrix_chain", matrix_chain(dims, 3, par, 64) == 4500, "10×30×5×60 → 4500");
        double price[] = {0, 1, 5, 8, 9, 10, 17, 17, 20};
        int cuts[8], nc;
        check("dp/rod_cutting", fabs(rod_cutting(price, 8, cuts, &nc) - 22) < 1e-9, "CLRS: n=8 → 22");
        int ss[] = {3, 34, 4, 12, 5, 2}, take[6];
        check("dp/subset_sum", subset_sum(ss, 6, 9, take) && !subset_sum(ss, 6, 30, take), "9 var, 30 yok");
        int pe[] = {1, 5, 11, 5}, side[4];
        check("dp/partition_equal", partition_equal(pe, 4, side) && !partition_equal(ss, 3, side), "{1,5,11,5} bölünür");
        Interval iv[4] = {{1, 2, 50, 0}, {3, 5, 20, 1}, {6, 19, 100, 2}, {2, 100, 200, 3}};
        int ch[4], nch;
        check("dp/weighted_interval", fabs(weighted_interval(iv, 4, ch, &nch) - 250) < 1e-9, "klasik örnek: 250");
        check("dp/lps", lps("BBABCBCAB", out) == 7, "BBABCBCAB → 7");
        double grid[9] = {1, 3, 1, 1, 5, 1, 4, 2, 1};
        int pl;
        check("dp/min_path_sum", fabs(min_path_sum(grid, 3, 3, &pl) - 7) < 1e-9, "3×3 örnek: 7");
        char bl[9] = {0, 0, 0, 0, 1, 0, 0, 0, 0};
        check("dp/grid_paths", grid_paths(bl, 3, 3) == 2, "ortası kapalı 3×3: 2 yol");
        double fq[3] = {34, 8, 50};
        int root;
        check("dp/optimal_bst", fabs(optimal_bst(fq, 3, &root) - 142) < 1e-9, "{34,8,50} → 142");
        const char *dict[] = {"apple", "pen", "applepen", "pine", "pineapple"};
        check("dp/word_break", word_break("pineapplepenapple", dict, 5, out) && !word_break("catsandog", dict, 5, out), "klasik örnekler");
    }
    /* ---------- açgözlü ---------- */
    {
        Interval iv[11] = {{1, 4, 1, 0}, {3, 5, 1, 1}, {0, 6, 1, 2}, {5, 7, 1, 3}, {3, 9, 1, 4}, {5, 9, 1, 5}, {6, 10, 1, 6}, {8, 11, 1, 7}, {8, 12, 1, 8}, {2, 14, 1, 9}, {12, 16, 1, 10}};
        check("greedy/activity_selection", activity_selection(iv, 11, NULL) == 4, "CLRS örneği: 4 etkinlik");
        double v[3] = {60, 100, 120}, w[3] = {10, 20, 30};
        check("greedy/fractional_knapsack", fabs(fractional_knapsack(v, w, 3, 50, NULL) - 240) < 1e-9, "klasik: 240");
        int dl[5] = {2, 1, 2, 1, 3}, slot[4];
        double pf[5] = {100, 19, 27, 25, 15}, tot;
        check("greedy/job_sequencing", job_sequencing(dl, pf, 5, slot, &tot) == 3 && fabs(tot - 142) < 1e-9, "klasik: 142");
        long long fr[6] = {45, 13, 12, 16, 9, 5};
        int len[6];
        long long bits;
        huffman_code_lengths(fr, 6, len, &bits);
        check("greedy/huffman", bits == 224, "CLRS: 224 bit");
        long long sz[4] = {20, 30, 10, 5};
        check("greedy/optimal_merge", optimal_merge_pattern(sz, 4) == 115, "{20,30,10,5} → 115");
        double ar[6] = {900, 940, 950, 1100, 1500, 1800}, dp2[6] = {910, 1200, 1120, 1130, 1900, 2000};
        check("greedy/min_platforms", min_platforms(ar, dp2, 6) == 3, "klasik: 3");
        Interval lec[4] = {{0, 3, 1, 0}, {1, 4, 1, 1}, {2, 5, 1, 2}, {4, 6, 1, 3}};
        check("greedy/interval_partitioning", interval_partitioning(lec, 4, NULL) == 3, "3 oda");
        double g1[5] = {1, 2, 3, 4, 5}, c1[5] = {3, 4, 5, 1, 2};
        check("greedy/gas_station", gas_station(g1, c1, 5) == 3, "başlangıç 3");
        double bw[6] = {0.5, 0.7, 0.5, 0.2, 0.4, 0.2};
        check("greedy/bin_packing", bin_pack_first_fit_decreasing(bw, 6, 1.0) == 3 && bin_pack_next_fit(bw, 6, 1.0) >= 3, "FFD 3 kutu");
        int off[4] = {0, 3, 5, 7}, items[7] = {0, 1, 2, 2, 3, 3, 4}, ch[3];
        check("greedy/set_cover", set_cover_greedy(5, 3, off, items, ch) == 2, "{0,1,2} + {3,4} => 2 küme");
        int coins[3] = {25, 10, 1};
        check("greedy/coin_change", coin_change_greedy(coins, 3, 30, NULL) == 6, "25+1×5 = 6 (DP: 3) — açgözlü optimal değil");
    }
    /* ---------- geri izleme ve diğer ---------- */
    {
        int first[8];
        check("backtrack/n_queens", n_queens(8, first) == 92 && n_queens(6, first) == 4, "8→92, 6→4");
        int g[81] = {0};
        long long nodes;
        int ok = sudoku_solve(g, &nodes);
        for (int r = 0; r < 9 && ok; r++) {
            int s1 = 0, s2 = 0, s3 = 0;
            for (int c = 0; c < 9; c++) {
                s1 |= 1 << g[r * 9 + c];
                s2 |= 1 << g[c * 9 + r];
                s3 |= 1 << g[(r / 3 * 3 + c / 3) * 9 + r % 3 * 3 + c % 3];
            }
            ok &= s1 == 0x3FE && s2 == 0x3FE && s3 == 0x3FE;
        }
        check("backtrack/sudoku", ok, "boş tablodan geçerli çözüm");
        /* Petersen grafı: kromatik sayı 3 */
        int pe[15][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}, {0, 5}, {1, 6}, {2, 7}, {3, 8}, {4, 9}, {5, 7}, {7, 9}, {9, 6}, {6, 8}, {8, 5}};
        char adj[100] = {0};
        for (int k = 0; k < 15; k++) { adj[pe[k][0] * 10 + pe[k][1]] = adj[pe[k][1] * 10 + pe[k][0]] = 1; }
        int col[10], path[10];
        check("backtrack/graph_coloring", graph_color_backtrack(10, adj, col, &nodes) == 3 && graph_color_greedy(10, adj, col) >= 3, "Petersen grafı χ=3");
        check("backtrack/hamiltonian_path", hamiltonian_path(10, adj, path, &nodes) == 1, "Petersen grafında Hamilton yolu var");
        double ts[8] = {0, 1, 2, 10, 11, 12, 13, 30};
        int st;
        check("other/sliding_window", sliding_window_max(ts, 8, 3, &st) == 4 && st == 3, "pencere 3: 4 olay");
        int sa[6] = {1, 2, 3, 4, 5, 6};
        check("other/two_pointers", two_pointer_pairs(sa, 6, 7) == 9, "toplam ≤ 7 çift = 9");
        HashMap h;
        hm_init(&h, 100);
        char key[16];
        for (int i = 0; i < 1000; i++) { snprintf(key, sizeof key, "S%d", i); hm_put(&h, key, i * 2); }
        int okh = h.size == 1000;
        for (int i = 0; i < 1000; i++) { snprintf(key, sizeof key, "S%d", i); okh &= hm_get(&h, key) == i * 2; }
        okh &= hm_get(&h, "YOK") == -1;
        hm_free(&h);
        check("other/hashing", okh, "1000 ekleme/sorgu (kapasite 256'dan başlayıp yeniden boyutlanarak)");
    }
    /* ---------- uçtan uca hat ---------- */
    {
        PlanArgs a;
        plan_args_default(&a);
        a.n = 300;
        a.paths = 0;
        PlanCtx c;
        planctx_build(&c, &a);
        int ok = c.search_check;
        for (int s = 1; s <= c.K; s++) ok &= c.city.sc[c.cand[s]].battery < a.threshold;
        int below = 0;
        for (int i = 0; i < c.city.ns; i++) below += c.city.sc[i].battery < a.threshold;
        ok &= below == c.K;
        Route r;
        route_init(&r, a.B + 2);
        static const char *ids[] = {"greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp"};
        for (int k = 0; k < 4; k++) { run_method(&c, ids[k], &r); ok &= r.feasible; }
        route_free(&r);
        planctx_free(&c);
        check("pipeline/end_to_end", ok, "aday kümesi = eşik altı scooterlar; tüm yöntemler uygun plan üretiyor");
    }
    check("memory/no_leak", mem_current() == 0, mem_current() == 0 ? "tüm izlenen bellek serbest bırakıldı" : "SIZINTI VAR");

    j_end_arr(&J);
    j_int(&J, "passed", g_pass);
    j_int(&J, "failed", g_fail);
    j_end_obj(&J);
    j_done(&J);
    return g_fail ? 1 : 0;
}
