/*
 * bench.c - Deneysel performans karşılaştırmaları (JSON çıktı).
 * Varsayılan veri büyüklükleri: 100, 1.000, 5.000, 10.000, 50.000 (yönerge).
 * Üstel algoritmalar (Held–Karp, B&B, Backtracking) küçük örneklerde ölçülür.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "algos.h"
#include "app.h"
#include "graph.h"
#include "sorting.h"

static const int DEFAULT_SIZES[] = {100, 1000, 5000, 10000, 50000};

static int parse_sizes(const char *s, int *out) {
    if (!s) { memcpy(out, DEFAULT_SIZES, sizeof DEFAULT_SIZES); return 5; }
    int n = 0;
    while (*s && n < 32) {
        out[n++] = atoi(s);
        while (*s && *s != ',') s++;
        if (*s == ',') s++;
    }
    return n;
}

static void env_info(Json *j) {
    j_obj(j, "environment");
#ifdef __VERSION__
    j_str(j, "compiler", "GCC " __VERSION__);
#endif
#ifdef _WIN32
    j_str(j, "os", "Windows");
#else
    j_str(j, "os", "POSIX");
#endif
    j_str(j, "flags", "-O2, tek çekirdek, zaman: QueryPerformanceCounter, bellek: izlenen yığın tepe artışı");
    j_end_obj(j);
}

/* ======================= SIRALAMA ======================= */
static void bench_sort(Json *j, const int *sizes, int ns) {
    static const char *dists[] = {"battery", "wide", "nearly_sorted"};
    static const char *dist_desc[] = {"Batarya %0-100 (çok tekrar)", "Geniş aralık 0..10^6 (son sinyal zamanı)", "Neredeyse sıralı (%2 karışık)"};
    j_arr(j, "distributions");
    for (int d = 0; d < 3; d++) { j_obj(j, NULL); j_str(j, "id", dists[d]); j_str(j, "name", dist_desc[d]); j_end_obj(j); }
    j_end_arr(j);
    j_arr(j, "rows");
    Rng R;
    for (int d = 0; d < 3; d++)
        for (int si = 0; si < ns; si++) {
            int n = sizes[si];
            rng_seed(&R, 1000 + d * 7 + n);
            SortRec *base = (SortRec *)tmalloc((size_t)n * sizeof(SortRec)), *a = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
            for (int i = 0; i < n; i++) {
                int k;
                if (d == 0) k = (int)(100 * pow(rng_double(&R), 1.3));
                else if (d == 1) k = rng_int(&R, 0, 1000000);
                else k = i * 20;
                base[i] = (SortRec){k, i};
            }
            if (d == 2)
                for (int t = 0; t < n / 50; t++) {
                    int x = rng_int(&R, 0, n - 1), y = rng_int(&R, 0, n - 1);
                    SortRec tt = base[x]; base[x] = base[y]; base[y] = tt;
                }
            for (int k = 0; k < SORT_ALGO_COUNT; k++) {
                const SortAlgo *sa = &SORT_ALGOS[k];
                int reps = n <= 1000 ? 5 : (n <= 10000 ? 3 : 1);
                double best = INF_D;
                size_t bytes = 0;
                SortStats st = {0, 0};
                int ok = 1;
                for (int r = 0; r < reps; r++) {
                    memcpy(a, base, (size_t)n * sizeof(SortRec));
                    SortStats s2 = {0, 0};
                    Measure m;
                    measure_begin(&m);
                    sa->fn(a, n, &s2);
                    double ms = measure_ms(&m);
                    bytes = measure_bytes(&m);
                    if (ms < best) best = ms;
                    st = s2;
                    ok &= sort_is_sorted(a, n);
                }
                j_obj(j, NULL);
                j_str(j, "algo", sa->id); j_str(j, "name", sa->name); j_str(j, "dist", dists[d]); j_int(j, "n", n);
                j_num(j, "ms", best); j_int(j, "comparisons", st.cmp); j_int(j, "moves", st.move); j_int(j, "bytes", (long long)bytes);
                j_bool(j, "sorted", ok);
                j_end_obj(j);
                fflush(stdout);
            }
            tfree(base);
            tfree(a);
        }
    j_end_arr(j);
}

/* ======================= ARAMA ======================= */
static void bench_search(Json *j, const int *sizes, int ns) {
    static const char *dists[] = {"uniform", "skewed"};
    j_arr(j, "rows");
    Rng R;
    for (int d = 0; d < 2; d++)
        for (int si = 0; si < ns; si++) {
            int n = sizes[si], Q = 20000;
            rng_seed(&R, 77 + n + d);
            int *a = (int *)tmalloc((size_t)n * sizeof(int)), *q = (int *)tmalloc((size_t)Q * sizeof(int));
            /* sıralı anahtarlar: düzgün (ID) veya çarpık (üstel artış) */
            long long cur = 0;
            for (int i = 0; i < n; i++) {
                if (d == 0) cur += 1 + rng_int(&R, 0, 20);
                else cur += 1 + (long long)(rng_double(&R) * rng_double(&R) * rng_double(&R) * 400);
                a[i] = (int)MIN(cur, 2000000000LL);
            }
            for (int k = 0; k < Q; k++) q[k] = rng_int(&R, a[0], a[n - 1]);
            long long dummy = 0;
            int *truth = (int *)tmalloc((size_t)Q * sizeof(int));
            for (int k = 0; k < Q; k++) truth[k] = search_binary(a, n, q[k], &dummy);
            for (int s = 0; s < SEARCH_ALGO_COUNT; s++) {
                const SearchAlgo *sa = &SEARCH_ALGOS[s];
                int qn = (s == 0 && n >= 10000) ? 2000 : Q;
                long long probes = 0;
                int ok = 1;
                double t0 = now_ms();
                for (int k = 0; k < qn; k++) ok &= sa->fn(a, n, q[k], &probes) == truth[k];
                double ms = now_ms() - t0;
                j_obj(j, NULL);
                j_str(j, "algo", sa->id); j_str(j, "name", sa->name); j_str(j, "dist", dists[d]); j_int(j, "n", n);
                j_num(j, "ns_per_query", ms * 1e6 / qn); j_num(j, "probes_per_query", (double)probes / qn); j_bool(j, "correct", ok);
                j_end_obj(j);
            }
            tfree(a); tfree(q); tfree(truth);
        }
    j_end_arr(j);
}

/* ======================= EN KISA YOL + MST ======================= */
static void grid_dims(int n, int *r, int *c) {
    int rr = (int)sqrt((double)n * 0.8);
    if (rr < 2) rr = 2;
    *r = rr;
    *c = (n + rr - 1) / rr;
}

static void bench_graph(Json *j, const int *sizes, int ns) {
    j_arr(j, "rows");
    for (int si = 0; si < ns; si++) {
        int r, c;
        grid_dims(sizes[si], &r, &c);
        GridSpec gs = {r, c, 40.978, 29.040, 100.0, 0.07, 0.06, 5};
        Graph g;
        graph_build_grid(&g, &gs);
        Rng R;
        rng_seed(&R, 31);
        int P = 20;
        int src[20], dst[20];
        for (int k = 0; k < P; k++) { src[k] = rng_int(&R, 0, g.n - 1); dst[k] = rng_int(&R, 0, g.n - 1); }
        float *dist = (float *)tmalloc((size_t)g.n * sizeof(float));
        double *dd = (double *)tmalloc((size_t)g.n * sizeof(double));
#define ROW(name, ms, bytes, extra_key, extra) do { j_obj(j, NULL); j_str(j, "algo", name); j_int(j, "n", g.n); j_int(j, "edges", g.ne); \
        j_num(j, "ms", ms); j_int(j, "bytes", (long long)(bytes)); j_num(j, extra_key, extra); j_end_obj(j); } while (0)
        /* tek kaynak, tüm düğümler */
        Measure m;
        PathStats ps = {0, 0};
        measure_begin(&m);
        dijkstra(&g, 0, -1, dist, NULL, &ps);
        ROW("dijkstra_sssp", measure_ms(&m), measure_bytes(&m), "settled", (double)ps.settled);
        PathStats pb = {0, 0};
        measure_begin(&m);
        bellman_ford(&g, 0, 0, dd, NULL, &pb);
        double bfms = measure_ms(&m);
        int agree = 1;
        for (int i = 0; i < g.n; i++) agree &= fabs(dd[i] - dist[i]) < 0.5;
        ROW("bellman_ford_sssp", bfms, measure_bytes(&m), "rounds", (double)pb.settled);
        measure_begin(&m);
        bellman_ford(&g, 0, 1, dd, NULL, &pb);
        ROW("bellman_ford_energy", measure_ms(&m), measure_bytes(&m), "agree_with_dijkstra", agree);
        /* nokta-nokta: Dijkstra (hedefte dur) vs A* */
        PathStats p1 = {0, 0}, p2 = {0, 0};
        double t1 = 0, t2 = 0;
        int ok = 1;
        for (int k = 0; k < P; k++) {
            double t0 = now_ms();
            dijkstra(&g, src[k], dst[k], dist, NULL, &p1);
            t1 += now_ms() - t0;
            t0 = now_ms();
            double a = astar(&g, src[k], dst[k], NULL, &p2);
            t2 += now_ms() - t0;
            ok &= fabs(a - dist[dst[k]]) < 0.5;
        }
        ROW("dijkstra_p2p", t1 / P, 0, "settled", (double)p1.settled / P);
        ROW("astar_p2p", t2 / P, 0, "settled", (double)p2.settled / P);
        (void)ok;
        /* Floyd-Warshall: yalnızca V <= 1500 */
        if (g.n <= 1500) {
            float *W = (float *)tmalloc((size_t)g.n * g.n * sizeof(float));
            for (size_t i = 0; i < (size_t)g.n * g.n; i++) W[i] = INF_F;
            for (int i = 0; i < g.n; i++) W[(size_t)i * g.n + i] = 0;
            for (int u = 0; u < g.n; u++)
                for (int k = g.off[u]; k < g.off[u + 1]; k++) W[(size_t)u * g.n + g.arc[k].to] = g.arc[k].w;
            measure_begin(&m);
            floyd_warshall(g.n, W, NULL);
            double fms = measure_ms(&m);
            /* karşılaştırma: V kez Dijkstra */
            double t0 = now_ms();
            int okfw = 1;
            for (int s = 0; s < g.n; s++) {
                dijkstra(&g, s, -1, dist, NULL, NULL);
                if (s % 50 == 0)
                    for (int v = 0; v < g.n; v++) okfw &= fabs(dist[v] - W[(size_t)s * g.n + v]) < 0.5;
            }
            double apsp = now_ms() - t0;
            ROW("floyd_warshall_apsp", fms, (size_t)g.n * g.n * sizeof(float), "agree_with_dijkstra", okfw);
            ROW("dijkstra_x_V_apsp", apsp, 0, "sources", g.n);
            tfree(W);
        }
        /* MST */
        int cnt;
        measure_begin(&m);
        double wk = kruskal(&g, NULL, &cnt);
        ROW("kruskal", measure_ms(&m), measure_bytes(&m), "weight_km", wk / 1000);
        measure_begin(&m);
        double wp = prim(&g, NULL);
        ROW("prim", measure_ms(&m), measure_bytes(&m), "weight_km", wp / 1000);
        /* BFS / DFS */
        int *tmp = (int *)tmalloc((size_t)g.n * sizeof(int));
        measure_begin(&m);
        bfs(&g, 0, tmp);
        ROW("bfs", measure_ms(&m), measure_bytes(&m), "nodes", g.n);
        measure_begin(&m);
        int comps = dfs_components(&g, tmp);
        ROW("dfs", measure_ms(&m), measure_bytes(&m), "components", comps);
#undef ROW
        tfree(tmp); tfree(dist); tfree(dd);
        graph_free(&g);
    }
    j_end_arr(j);
}

/* ======================= ANA PROBLEM: ölçeklenebilirlik ======================= */
static void bench_plan(Json *j, const int *sizes, int ns, int B, double shift) {
    static const char *ids[] = {"greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp"};
    j_arr(j, "rows");
    for (int si = 0; si < ns; si++) {
        PlanArgs a;
        plan_args_default(&a);
        a.n = sizes[si];
        a.seed = 42;
        a.B = B;
        a.shift = shift;
        a.paths = 0;
        PlanCtx c;
        Measure m;
        measure_begin(&m);
        planctx_build(&c, &a);
        double build_ms = measure_ms(&m);
        j_obj(j, NULL);
        j_str(j, "algo", "pipeline");
        j_int(j, "n", a.n);
        j_int(j, "candidates", c.K);
        j_num(j, "ms", build_ms);
        j_num(j, "sort_ms", c.sort_ms);
        j_num(j, "search_ms", c.search_ms);
        j_num(j, "shortest_path_ms", c.sp_ms);
        j_int(j, "bytes", (long long)measure_bytes(&m));
        j_end_obj(j);
        for (int k = 0; k < 4; k++) {
            Route r;
            route_init(&r, B + 2);
            measure_begin(&m);
            run_method(&c, ids[k], &r);
            double ms = measure_ms(&m);
            j_obj(j, NULL);
            j_str(j, "algo", ids[k]);
            j_int(j, "n", a.n);
            j_int(j, "candidates", c.K);
            j_int(j, "restored", r.len);
            j_num(j, "distance_km", r.dist / 1000);
            j_num(j, "time_min", r.time);
            j_num(j, "ms", ms);
            j_int(j, "bytes", (long long)measure_bytes(&m));
            j_bool(j, "feasible", r.feasible);
            j_end_obj(j);
            fflush(stdout);
            route_free(&r);
        }
        planctx_free(&c);
    }
    j_end_arr(j);
}

/* ======================= ANA PROBLEM: çözüm kalitesi (kesin vs yaklaşık) ======================= */
static void bench_quality(Json *j, int seeds) {
    static const char *ids[] = {"greedy_nn", "greedy_insertion", "knapsack_dp", "resource_dp", "held_karp", "branch_bound", "backtracking"};
    static const int Ks[] = {8, 10, 12, 14, 16, 18};
    j_arr(j, "rows");
    for (int ki = 0; ki < 6; ki++) {
        int K = Ks[ki];
        double sum_val[7] = {0}, sum_dist[7] = {0}, sum_ms[7] = {0}, sum_gapd[7] = {0};
        int opt_hits[7] = {0}, runs[7] = {0}, cnt_dist[7] = {0};
        long long sum_work[7] = {0};
        for (int s = 1; s <= seeds; s++) {
            PlanArgs a;
            plan_args_default(&a);
            a.n = 200;
            a.seed = (unsigned long long)(1000 + s * 13 + K);
            a.B = 8;
            a.shift = 45;
            a.max_candidates = K;
            a.paths = 0;
            PlanCtx c;
            planctx_build(&c, &a);
            if (c.K < K) { planctx_free(&c); continue; }
            Route r[7];
            double ov = 0, od = 0;
            for (int m = 0; m < 7; m++) {
                route_init(&r[m], 16);
                if (m == 6 && K > 11) continue; /* saf geri izleme çok büyür */
                double t0 = now_ms();
                run_method(&c, ids[m], &r[m]);
                sum_ms[m] += now_ms() - t0;
                runs[m]++;
                sum_work[m] += r[m].work;
                if (m == 4) { ov = r[m].value; od = r[m].dist; }
            }
            for (int m = 0; m < 7; m++) {
                if (m == 6 && K > 11) continue;
                sum_val[m] += r[m].value;
                sum_dist[m] += r[m].dist;
                if (fabs(r[m].value - ov) < 1e-9) {
                    cnt_dist[m]++;
                    sum_gapd[m] += od > 0 ? (r[m].dist - od) / od * 100 : 0;
                    if (r[m].dist <= od + 1.0) opt_hits[m]++;
                }
            }
            for (int m = 0; m < 7; m++) route_free(&r[m]);
            planctx_free(&c);
        }
        for (int m = 0; m < 7; m++) {
            if (!runs[m]) continue;
            j_obj(j, NULL);
            j_str(j, "algo", ids[m]);
            j_int(j, "K", K);
            j_int(j, "instances", runs[m]);
            j_num(j, "avg_restored", sum_val[m] / runs[m]);
            j_num(j, "avg_distance_km", sum_dist[m] / runs[m] / 1000);
            j_num(j, "avg_ms", sum_ms[m] / runs[m]);
            j_num(j, "avg_work", (double)sum_work[m] / runs[m]);
            j_num(j, "optimal_rate", 100.0 * opt_hits[m] / runs[m]);
            j_num(j, "avg_extra_distance_pct", cnt_dist[m] ? sum_gapd[m] / cnt_dist[m] : 0);
            j_end_obj(j);
        }
        fflush(stdout);
    }
    j_end_arr(j);
}

/* ======================= TSP: rota yöntemleri ======================= */
static void bench_tsp(Json *j) {
    static const int Ns[] = {6, 8, 10, 12, 14, 16, 100, 1000, 3000};
    j_arr(j, "rows");
    for (int ni = 0; ni < 9; ni++) {
        int n = Ns[ni], reps = n <= 16 ? 10 : (n <= 1000 ? 3 : 1);
        double sl[6] = {0}, st[6] = {0};
        int ran[6] = {0};
        for (int rep = 0; rep < reps; rep++) {
            Rng R;
            rng_seed(&R, 500 + n * 7 + rep);
            int K = n;
            float *M = (float *)tmalloc((size_t)(K + 1) * (K + 1) * sizeof(float));
            double *x = (double *)tmalloc((size_t)(K + 1) * sizeof(double)), *y = (double *)tmalloc((size_t)(K + 1) * sizeof(double));
            for (int i = 0; i <= K; i++) { x[i] = rng_double(&R) * 4000; y[i] = rng_double(&R) * 3000; }
            for (int i = 0; i <= K; i++)
                for (int k = 0; k <= K; k++)
                    M[(size_t)i * (K + 1) + k] = (float)(1.25 * sqrt((x[i] - x[k]) * (x[i] - x[k]) + (y[i] - y[k]) * (y[i] - y[k])));
            Problem p;
            memset(&p, 0, sizeof p);
            p.K = K;
            p.M = M;
            int *set = (int *)tmalloc((size_t)K * sizeof(int)), *o = (int *)tmalloc((size_t)K * sizeof(int));
            for (int i = 0; i < K; i++) set[i] = i + 1;
            for (int m = 0; m < 6; m++) {
                if ((m == 4 && n > 16) || (m == 5 && n > 12)) continue;
                if (m == 2 && n > 1000) continue; /* Kruskal O(n² log n) kenar listesi */
                double t0 = now_ms(), len = 0;
                long long nodes;
                switch (m) {
                    case 0: len = tsp_nearest_neighbor(&p, set, K, o); break;
                    case 1: len = tsp_mst_prim(&p, set, K, o); break;
                    case 2: len = tsp_mst_kruskal(&p, set, K, o); break;
                    case 3: tsp_nearest_neighbor(&p, set, K, o); len = tsp_two_opt(&p, o, K); break;
                    case 4: len = tsp_held_karp(&p, set, K, o); break;
                    case 5: len = tsp_branch_bound(&p, set, K, o, &nodes); break;
                }
                st[m] += now_ms() - t0;
                sl[m] += len;
                ran[m]++;
            }
            tfree(M); tfree(x); tfree(y); tfree(set); tfree(o);
        }
        static const char *names[] = {"nearest_neighbor", "mst_prim", "mst_kruskal", "nn_2opt", "held_karp", "branch_bound"};
        double ref = ran[4] ? sl[4] / ran[4] : (ran[3] ? sl[3] / ran[3] : 1);
        for (int m = 0; m < 6; m++) {
            if (!ran[m]) continue;
            j_obj(j, NULL);
            j_str(j, "algo", names[m]);
            j_int(j, "n", n);
            j_num(j, "avg_length_km", sl[m] / ran[m] / 1000);
            j_num(j, "avg_ms", st[m] / ran[m]);
            j_num(j, "gap_pct", (sl[m] / ran[m] - ref) / ref * 100);
            j_str(j, "reference", ran[4] ? "held_karp (optimal)" : "nn_2opt");
            j_end_obj(j);
        }
        fflush(stdout);
    }
    j_end_arr(j);
}

/* ======================= Böl-yönet / DP karşılaştırmaları ======================= */
static void bench_dnc(Json *j) {
    Rng R;
    rng_seed(&R, 2024);
    j_arr(j, "rows");
#define ROW(prob, algo, n, ms, bytes) do { j_obj(j, NULL); j_str(j, "problem", prob); j_str(j, "algo", algo); j_int(j, "n", n); \
    j_num(j, "ms", ms); j_int(j, "bytes", (long long)(bytes)); j_end_obj(j); } while (0)
    static const int cps[] = {100, 1000, 5000, 10000, 50000};
    for (int t = 0; t < 5; t++) {
        int n = cps[t], a, b;
        Pt *p = (Pt *)tmalloc((size_t)n * sizeof(Pt));
        for (int i = 0; i < n; i++) p[i] = (Pt){rng_double(&R) * 4200, rng_double(&R) * 2800, i};
        Measure m;
        measure_begin(&m);
        closest_pair_dnc(p, n, &a, &b);
        ROW("closest_pair", "dnc", n, measure_ms(&m), measure_bytes(&m));
        if (n <= 10000) {
            measure_begin(&m);
            closest_pair_brute(p, n, &a, &b);
            ROW("closest_pair", "brute", n, measure_ms(&m), measure_bytes(&m));
        }
        int *h = (int *)tmalloc((size_t)n * sizeof(int));
        measure_begin(&m);
        convex_hull_quickhull(p, n, h);
        ROW("convex_hull", "quickhull", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        convex_hull_monotone(p, n, h);
        ROW("convex_hull", "monotone_chain", n, measure_ms(&m), measure_bytes(&m));
        double *arr = (double *)tmalloc((size_t)n * sizeof(double));
        for (int i = 0; i < n; i++) arr[i] = rng_normal(&R);
        int l, r;
        measure_begin(&m);
        max_subarray_dnc(arr, n, &l, &r);
        ROW("max_subarray", "dnc", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        max_subarray_kadane(arr, n, &l, &r);
        ROW("max_subarray", "kadane", n, measure_ms(&m), measure_bytes(&m));
        if (n <= 10000) {
            measure_begin(&m);
            max_subarray_brute(arr, n, &l, &r);
            ROW("max_subarray", "brute", n, measure_ms(&m), measure_bytes(&m));
        }
        int *iv = (int *)tmalloc((size_t)n * sizeof(int));
        for (int i = 0; i < n; i++) iv[i] = rng_int(&R, 0, 1000000);
        measure_begin(&m);
        inversions_merge(iv, n);
        ROW("inversions", "merge", n, measure_ms(&m), measure_bytes(&m));
        if (n <= 10000) {
            measure_begin(&m);
            inversions_brute(iv, n);
            ROW("inversions", "brute", n, measure_ms(&m), measure_bytes(&m));
        }
        measure_begin(&m);
        quickselect(iv, n, n / 2);
        ROW("kth_smallest", "quickselect", n, measure_ms(&m), measure_bytes(&m));
        tfree(p); tfree(h); tfree(arr); tfree(iv);
        fflush(stdout);
    }
    static const int digs[] = {100, 1000, 5000, 10000, 50000};
    for (int t = 0; t < 5; t++) {
        int n = digs[t];
        int *a = (int *)tmalloc((size_t)n * sizeof(int)), *b = (int *)tmalloc((size_t)n * sizeof(int)), *o = (int *)tmalloc((size_t)(2 * n + 2) * sizeof(int));
        for (int i = 0; i < n; i++) { a[i] = rng_int(&R, 0, 9); b[i] = rng_int(&R, 0, 9); }
        a[n - 1] = b[n - 1] = 7;
        Measure m;
        measure_begin(&m);
        big_mul_karatsuba(a, n, b, n, o);
        ROW("big_multiplication", "karatsuba", n, measure_ms(&m), measure_bytes(&m));
        if (n <= 50000) {
            measure_begin(&m);
            big_mul_school(a, n, b, n, o);
            ROW("big_multiplication", "schoolbook", n, measure_ms(&m), measure_bytes(&m));
        }
        tfree(a); tfree(b); tfree(o);
        fflush(stdout);
    }
    static const int mats[] = {64, 128, 256, 512};
    for (int t = 0; t < 4; t++) {
        int n = mats[t];
        double *A = (double *)tmalloc((size_t)n * n * sizeof(double)), *B = (double *)tmalloc((size_t)n * n * sizeof(double)),
               *C = (double *)tmalloc((size_t)n * n * sizeof(double));
        for (int i = 0; i < n * n; i++) { A[i] = rng_double(&R); B[i] = rng_double(&R); }
        Measure m;
        measure_begin(&m);
        mat_mul_strassen(A, B, C, n);
        ROW("matrix_multiplication", "strassen", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        mat_mul_naive(A, B, C, n);
        ROW("matrix_multiplication", "naive", n, measure_ms(&m), measure_bytes(&m));
        tfree(A); tfree(B); tfree(C);
        fflush(stdout);
    }
    static const int convs[] = {100, 1000, 5000, 10000, 50000};
    for (int t = 0; t < 5; t++) {
        int n = convs[t];
        double *a = (double *)tmalloc((size_t)n * sizeof(double)), *b = (double *)tmalloc((size_t)n * sizeof(double)),
               *o = (double *)tmalloc((size_t)2 * n * sizeof(double));
        for (int i = 0; i < n; i++) { a[i] = rng_double(&R); b[i] = rng_double(&R); }
        Measure m;
        measure_begin(&m);
        convolve_fft(a, n, b, n, o);
        ROW("convolution", "fft", n, measure_ms(&m), measure_bytes(&m));
        if (n <= 50000) {
            measure_begin(&m);
            convolve_naive(a, n, b, n, o);
            ROW("convolution", "naive", n, measure_ms(&m), measure_bytes(&m));
        }
        tfree(a); tfree(b); tfree(o);
        fflush(stdout);
    }
    static const int lcsn[] = {100, 1000, 5000, 10000};
    for (int t = 0; t < 4; t++) {
        int n = lcsn[t];
        char *a = (char *)tmalloc((size_t)n + 1), *b = (char *)tmalloc((size_t)n + 1);
        for (int i = 0; i < n; i++) { a[i] = (char)('A' + rng_int(&R, 0, 3)); b[i] = (char)('A' + rng_int(&R, 0, 3)); }
        a[n] = b[n] = 0;
        Measure m;
        measure_begin(&m);
        lcs_table(a, b, NULL);
        ROW("lcs", "table", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        lcs_hirschberg(a, b, NULL);
        ROW("lcs", "hirschberg", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        edit_distance(a, b);
        ROW("edit_distance", "two_row_dp", n, measure_ms(&m), measure_bytes(&m));
        tfree(a); tfree(b);
        fflush(stdout);
    }
    for (int n = 20; n <= 36; n += 4) {
        long long calls = 0;
        Measure m;
        measure_begin(&m);
        fib_naive(n, &calls);
        ROW("fibonacci", "naive_recursion", n, measure_ms(&m), 0);
        measure_begin(&m);
        calls = 0;
        fib_memo(n, &calls);
        ROW("fibonacci", "memoization", n, measure_ms(&m), measure_bytes(&m));
    }
    static const int kn[] = {10, 20, 30, 40, 60};
    for (int t = 0; t < 5; t++) {
        int n = kn[t], cap = n * 5;
        double *v = (double *)tmalloc((size_t)n * sizeof(double));
        int *w = (int *)tmalloc((size_t)n * sizeof(int));
        double *wd = (double *)tmalloc((size_t)n * sizeof(double));
        for (int i = 0; i < n; i++) { v[i] = 1 + rng_int(&R, 0, 30); w[i] = 1 + rng_int(&R, 0, 19); wd[i] = w[i]; }
        Measure m;
        long long nodes;
        measure_begin(&m);
        double d = knapsack01(v, w, n, cap, NULL);
        ROW("knapsack01", "dp", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        double bb = knapsack01_bnb(v, w, n, cap, &nodes);
        ROW("knapsack01", "branch_bound", n, measure_ms(&m), measure_bytes(&m));
        measure_begin(&m);
        double fr = fractional_knapsack(v, wd, n, cap, NULL);
        ROW("knapsack01", "fractional_greedy_upper_bound", n, measure_ms(&m), measure_bytes(&m));
        (void)d; (void)bb; (void)fr;
        tfree(v); tfree(w); tfree(wd);
    }
#undef ROW
    j_end_arr(j);
}

int cmd_bench(const char *suite, const char *sizes_s, int B, double shift, int seeds) {
    int sizes[32];
    int ns = parse_sizes(sizes_s, sizes);
    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);
    j_str(j, "suite", suite);
    env_info(j);
    j_arr(j, "sizes");
    for (int i = 0; i < ns; i++) j_int(j, NULL, sizes[i]);
    j_end_arr(j);
    double t0 = now_ms();
    if (!strcmp(suite, "sort")) bench_sort(j, sizes, ns);
    else if (!strcmp(suite, "search")) bench_search(j, sizes, ns);
    else if (!strcmp(suite, "graph")) bench_graph(j, sizes, ns);
    else if (!strcmp(suite, "plan")) bench_plan(j, sizes, ns, B, shift);
    else if (!strcmp(suite, "quality")) bench_quality(j, seeds);
    else if (!strcmp(suite, "tsp")) bench_tsp(j);
    else if (!strcmp(suite, "dnc")) bench_dnc(j);
    else { j_str(j, "error", "bilinmeyen suite (sort|search|graph|plan|quality|tsp|dnc)"); }
    j_num(j, "total_ms", now_ms() - t0);
    j_end_obj(j);
    j_done(j);
    return 0;
}
