/* bench.c - Deneyler. Süreler tekrarların ortalamasıdır; bellek izlenen yığın tepe değeridir. */
#include <math.h>
#include <string.h>

#include "app.h"

static const int SIZES[] = {100, 1000, 5000, 10000, 50000};

static void bench_sort(Json *j) {
    Rng R;
    rng_seed(&R, 7);
    for (int s = 0; s < 5; s++) {
        int n = SIZES[s], reps = MAX(20, 2000000 / n), q = 200000, ql = MAX(500, 20000000 / n);
        int pb = 0;
        long long pl = 0, cmp = 0;
        SortRec *src = tmalloc((size_t)n * sizeof *src), *a = tmalloc((size_t)n * sizeof *a);
        double ms = 0;
        size_t mem = 0;
        for (int r = 0; r < reps; r++) {
            for (int i = 0; i < n; i++) src[i] = (SortRec){rng_int(&R, 0, 1000000), i};
            memcpy(a, src, (size_t)n * sizeof *a);
            Measure m;
            measure_begin(&m);
            cmp += merge_sort(a, n);
            ms += measure_ms(&m);
            mem = measure_bytes(&m);
        }
        volatile int sink = 0;
        double t0 = now_ms();
        for (int i = 0; i < q; i++) sink += binary_search(a, n, rng_int(&R, 0, 1000000), &pb);
        double tb = now_ms() - t0;
        t0 = now_ms();
        for (int i = 0; i < ql; i++) {
            int c = 0;
            sink += linear_search(a, n, rng_int(&R, 0, 1000000), &c);
            pl += c;
        }
        double tl = now_ms() - t0;
        j_obj(j, NULL);
        j_int(j, "n", n); j_int(j, "reps", reps);
        j_num(j, "merge_ms", ms / reps); j_num(j, "merge_cmp", (double)cmp / reps); j_int(j, "merge_bytes", (long long)mem);
        j_num(j, "binary_us", tb / q * 1000); j_num(j, "binary_probes", (double)pb / q);
        j_num(j, "linear_us", tl / ql * 1000); j_num(j, "linear_probes", (double)pl / ql);
        j_end_obj(j);
        tfree(src); tfree(a);
    }
}

/* Dijkstra ve A*: kuş uçuşu mesafeye göre rastgele sorgular */
static void bench_path(Json *j, const Net *g) {
    static const double KM[] = {1, 2, 4, 8, 14};
    const float *sec = g->van; /* uygulamadaki gibi kamyonet süreleri */
    Rng R;
    rng_seed(&R, 99);
    for (int b = 0; b < 5; b++) {
        double ms[2] = {0}, st[2] = {0}, worst = 0, hops = 0;
        size_t mem[2] = {0};
        int N = 150;
        for (int c = 0; c < N;) {
            int u = rng_int(&R, 0, g->n - 1), v = rng_int(&R, 0, g->n - 1);
            double d = haversine_m(g->lat[u], g->lon[u], g->lat[v], g->lon[v]) / 1000;
            if (d < KM[b] * 0.85 || d > KM[b] * 1.15) continue;
            Snap s = net_snap(g, g->lat[u], g->lon[u], F_CLOSED), t = net_snap(g, g->lat[v], g->lon[v], F_CLOSED);
            double cost[2];
            for (int q = 0; q < 2; q++) {
                int k = (q + c) & 1; /* önbellek yanlılığına karşı sıra değişimli */
                Path p;
                Measure m;
                measure_begin(&m);
                shortest_path(g, sec, s, t, k ? VMAX_VAN : 0, &p);
                ms[k] += measure_ms(&m);
                mem[k] = MAX(mem[k], measure_bytes(&m));
                st[k] += (double)p.settled;
                cost[k] = p.cost;
                if (k) hops += p.n;
                path_free(&p);
            }
            worst = MAX(worst, fabs(cost[0] - cost[1]));
            c++;
        }
        j_obj(j, NULL);
        j_num(j, "km", KM[b]); j_int(j, "queries", N); j_int(j, "nodes", g->n); j_int(j, "arcs", g->m);
        j_num(j, "dijkstra_ms", ms[0] / N); j_num(j, "astar_ms", ms[1] / N);
        j_num(j, "dijkstra_settled", st[0] / N); j_num(j, "astar_settled", st[1] / N);
        j_int(j, "dijkstra_bytes", (long long)mem[0]); j_int(j, "astar_bytes", (long long)mem[1]);
        j_num(j, "path_arcs", hops / N); j_num(j, "max_cost_diff_s", worst);
        j_end_obj(j);
    }
}

typedef void (*Method)(const Problem *, Route *);
static const Method M[3] = {plan_greedy, plan_dp, plan_held_karp};
static const char  *MID[3] = {"greedy", "dp", "held_karp"};

/* Filo boyutuna göre ölçeklenme */
static void bench_plan(Json *j, const Net *g) {
    const float *sec = g->van;
    for (int s = 0; s < 5; s++) {
        enum { SEEDS = 5, REPS = 5 };
        double v[2][4] = {{0}}, pre = 0, mat = 0, low = 0, K = 0;
        size_t mem[2] = {0};
        for (int q = 0; q < SEEDS; q++) {
            PlanArgs a;
            PlanCtx c;
            plan_args_default(&a);
            a.n = SIZES[s];
            a.seed = 1 + q;
            a.B = 30;
            a.C = 10;
            plan_build(&c, g, sec, &a);
            pre += c.sort_ms + c.search_ms; mat += c.matrix_ms; low += c.low + c.broken; K += c.P.K;
            for (int m = 0; m < 2; m++) {
                Route r;
                route_init(&r, a.B + a.C);
                for (int rep = 0; rep < REPS; rep++) {
                    Measure x;
                    measure_begin(&x);
                    M[m](&c.P, &r);
                    v[m][2] += measure_ms(&x) / REPS;
                    mem[m] = MAX(mem[m], measure_bytes(&x));
                }
                v[m][0] += r.len;
                v[m][1] += r.drive;
                v[m][3] += r.len - r.swaps;
                route_free(&r);
            }
            plan_free(&c);
        }
        j_obj(j, NULL);
        j_int(j, "n", SIZES[s]); j_int(j, "seeds", SEEDS);
        j_num(j, "low", low / SEEDS); j_num(j, "K", K / SEEDS);
        j_num(j, "select_ms", pre / SEEDS); j_num(j, "matrix_ms", mat / SEEDS);
        for (int m = 0; m < 2; m++) {
            j_obj(j, MID[m]);
            j_num(j, "restored", v[m][0] / SEEDS); j_num(j, "collected", v[m][3] / SEEDS); j_num(j, "drive_min", v[m][1] / SEEDS);
            j_num(j, "ms", v[m][2] / SEEDS); j_int(j, "bytes", (long long)mem[m]);
            j_end_obj(j);
        }
        j_end_obj(j);
    }
}

/* Küçük örneklerde en iyi çözüme uzaklık */
static void bench_quality(Json *j, const Net *g) {
    static const int KS[] = {8, 10, 12, 14, 16, 18};
    const float *sec = g->van;
    for (int s = 0; s < 6; s++) {
        enum { SEEDS = 20 };
        double len[3] = {0}, col[3] = {0}, drv[3] = {0}, ms[3] = {0}, gap[3] = {0};
        int full[3] = {0}, opt[3] = {0}, runs = 0;
        size_t mem[3] = {0};
        for (int q = 0; q < SEEDS; q++) {
            PlanArgs a;
            PlanCtx c;
            plan_args_default(&a);
            a.n = 200; a.seed = 1000 + q; a.max_k = KS[s]; a.B = 8; a.C = 3; a.shift = 60;
            plan_build(&c, g, sec, &a);
            if (c.P.K < KS[s]) { plan_free(&c); continue; }
            runs++;
            double best_len = 0, best_drive = 0;
            for (int m = 2; m >= 0; m--) { /* önce kesin çözüm */
                Route r;
                Measure x;
                route_init(&r, a.B + a.C);
                measure_begin(&x);
                M[m](&c.P, &r);
                ms[m] += measure_ms(&x);
                mem[m] = MAX(mem[m], measure_bytes(&x));
                if (m == 2) { best_len = r.len; best_drive = r.drive; }
                len[m] += r.len;
                col[m] += r.len - r.swaps;
                drv[m] += r.drive;
                if (r.len == best_len) {
                    full[m]++;
                    gap[m] += (r.drive / best_drive - 1) * 100;
                    opt[m] += r.drive <= best_drive + 0.01;
                }
                route_free(&r);
            }
            plan_free(&c);
        }
        if (!runs) continue;
        j_obj(j, NULL);
        j_int(j, "K", KS[s]); j_int(j, "instances", runs);
        for (int m = 0; m < 3; m++) {
            j_obj(j, MID[m]);
            j_num(j, "restored", len[m] / runs); j_num(j, "collected", col[m] / runs); j_num(j, "drive_min", drv[m] / runs);
            j_num(j, "same_count_pct", 100.0 * full[m] / runs); j_num(j, "optimal_pct", 100.0 * opt[m] / runs);
            j_num(j, "extra_drive_pct", full[m] ? gap[m] / full[m] : 0);
            j_num(j, "ms", ms[m] / runs); j_int(j, "bytes", (long long)mem[m]);
            j_end_obj(j);
        }
        j_end_obj(j);
    }
}

int cmd_bench(const Net *g, const char *suite) {
    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);
    j_str(j, "suite", suite);
    j_arr(j, "rows");
    if (!strcmp(suite, "sort")) bench_sort(j);
    else if (!strcmp(suite, "path")) bench_path(j, g);
    else if (!strcmp(suite, "plan")) bench_plan(j, g);
    else if (!strcmp(suite, "quality")) bench_quality(j, g);
    else die("suite: sort | path | plan | quality");
    j_end_arr(j);
    j_end_obj(j);
    j_done(j);
    return 0;
}
