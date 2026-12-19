/* tests.c - Her algoritma bağımsız bir referansla karşılaştırılır. */
#include <math.h>
#include <string.h>

#include "app.h"

static Json J;
static int  fails;
static void check(const char *name, int ok, const char *how, long long cases) {
    j_obj(&J, NULL);
    j_str(&J, "name", name);
    j_str(&J, "reference", how);
    j_int(&J, "cases", cases);
    j_bool(&J, "ok", ok);
    j_end_obj(&J);
    fails += !ok;
}

/* referans: Bellman-Ford gevşetmesi, değişiklik kalmayana dek */
static double reference_path(const Net *g, const float *w, Snap s, Snap t) {
    double *d = (double *)tmalloc((size_t)g->n * sizeof(double)), best;
    for (int i = 0; i < g->n; i++) d[i] = INF_D;
    int a = s.arc, b = g->rev[a];
    d[g->to[a]] = (1 - s.t) * w[a];
    if (b >= 0) d[g->to[b]] = MIN(d[g->to[b]], s.t * w[b]);
    for (int ch = 1; ch;) {
        ch = 0;
        for (int e = 0; e < g->m; e++) {
            double nd = d[g->from[e]] + w[e];
            if (d[g->from[e]] < INF_D && nd < d[g->to[e]] - 1e-9) { d[g->to[e]] = nd; ch = 1; }
        }
    }
    a = t.arc; b = g->rev[a];
    best = d[g->from[a]] + t.t * w[a];
    if (b >= 0) best = MIN(best, d[g->from[b]] + (1 - t.t) * w[b]);
    if (s.arc == t.arc && t.t >= s.t) best = MIN(best, (t.t - s.t) * w[a]);
    if (s.arc == t.arc && t.t < s.t && b >= 0) best = MIN(best, (s.t - t.t) * w[b]);
    tfree(d);
    return best;
}

/* yol gerçekten bağlı mı ve yay maliyetleri toplamı bildirilen maliyete eşit mi */
static int path_ok(const Net *g, const float *w, const Path *p) {
    double c = 0;
    for (int i = 0; i < p->n; i++) {
        double a = i ? 0 : p->t0, b = i == p->n - 1 ? p->t1 : 1;
        if (b < a - 1e-9 || (i && g->to[p->arcs[i - 1]] != g->from[p->arcs[i]])) return 0;
        c += (b - a) * w[p->arcs[i]];
    }
    return fabs(c - p->cost) < 1e-3 + 1e-6 * c;
}

static int best_len;
static double best_drive;
static void brute(const Problem *p, int cur, int used, int len, double drive) {
    double back = drive + td(p, cur, 0);
    if (back + len * p->swap <= p->shift && (len > best_len || (len == best_len && back < best_drive))) {
        best_len = len;
        best_drive = back;
    }
    if (len == p->B) return;
    for (int i = 1; i <= p->K; i++)
        if (!(used >> i & 1) && drive + td(p, cur, i) + (len + 1) * p->swap <= p->shift)
            brute(p, i, used | 1 << i, len + 1, drive + td(p, cur, i));
}

static int distinct(const Problem *p, const Route *r) {
    char seen[512] = {0};
    for (int i = 0; i < r->len; i++)
        if (r->stops[i] < 1 || r->stops[i] > p->K || seen[r->stops[i]]++) return 0;
    return 1;
}

int cmd_test(const Net *g) {
    Rng R;
    rng_seed(&R, 12345);
    j_init(&J, stdout);
    j_obj(&J, NULL);
    j_arr(&J, "tests");

    { /* sıralama ve arama */
        int ok = 1, st = 1, bs = 1, cases = 0;
        for (int n = 0; n <= 5000; n = n < 20 ? n + 1 : n * 3)
            for (int kind = 0; kind < 3; kind++, cases++) {
                SortRec *a = (SortRec *)tmalloc((size_t)(n + 1) * sizeof(SortRec));
                int h1[101] = {0}, h2[101] = {0};
                for (int i = 0; i < n; i++) {
                    int up = i * 100 / n;
                    a[i] = (SortRec){kind == 0 ? rng_int(&R, 0, 100) : (kind == 1 ? up : 100 - up), i};
                    h1[a[i].key]++;
                }
                merge_sort(a, n);
                for (int i = 0; i < n; i++) {
                    h2[a[i].key]++;
                    if (i && a[i - 1].key > a[i].key) ok = 0;
                    if (i && a[i - 1].key == a[i].key && a[i - 1].id > a[i].id) st = 0;
                }
                if (memcmp(h1, h2, sizeof h1)) ok = 0;
                for (int x = -1; x <= 102; x++) bs &= binary_search(a, n, x, NULL) == linear_search(a, n, x, NULL);
                tfree(a);
            }
        check("Merge Sort sıralı ve eksiksiz", ok, "anahtar sayımı ve sıralılık", cases);
        check("Merge Sort kararlı", st, "eşit anahtarlarda kimlik sırası", cases);
        check("Binary Search", bs, "Linear Search", cases * 104);
    }
    { /* yığın */
        int ok = 1;
        for (int c = 0; c < 200; c++) {
            MinHeap h;
            double key[100], last = -1;
            heap_init(&h, 100);
            for (int i = 0; i < 100; i++) { key[i] = 100 + rng_double(&R) * 900; heap_push(&h, i, key[i]); }
            for (int i = 0; i < 50; i++) {
                int v = rng_int(&R, 0, 99);
                double k = rng_double(&R) * 1000;
                heap_push(&h, v, k);
                key[v] = MIN(key[v], k);
            }
            for (int i = 0; i < 100; i++) { int v = heap_pop(&h); ok &= key[v] >= last; last = key[v]; }
            heap_free(&h);
        }
        check("Binary Heap (anahtar azaltma)", ok, "çıkış sırası", 200);
    }
    { /* en yakın sokak */
        int ok = 1;
        for (int c = 0; c < 60; c++) {
            double la = g->lat0 + rng_double(&R) * (g->lat1 - g->lat0), lo = g->lon0 + rng_double(&R) * (g->lon1 - g->lon0);
            int av = c % 2 ? F_SERVICE : 0;
            ok &= fabs(net_snap(g, la, lo, av).dist - net_snap_linear(g, la, lo, av).dist) < 1e-6;
        }
        check("En yakın sokak (ızgara dizini)", ok, "bütün sokakları tarama", 60);
    }
    { /* en kısa yol */
        const float *W[2] = {g->sec, g->len};
        double V[2] = {VMAX, 1};
        int same = 1, valid = 1, ref = 1, many = 1, N = 150, nref = 0;
        for (int c = 0; c < N; c++) {
            Snap s[2];
            for (int k = 0; k < 2; k++) {
                int u = rng_int(&R, 0, g->n - 1);
                s[k] = net_snap(g, g->lat[u] + rng_normal(&R) * 2e-4, g->lon[u] + rng_normal(&R) * 2e-4, 0);
            }
            if (c % 10 == 0) { s[1] = s[0]; s[1].t = rng_double(&R); } /* aynı sokakta iki nokta */
            const float *w = W[c % 2];
            Path d, a;
            float m;
            shortest_path(g, w, s[0], s[1], 0, &d);
            shortest_path(g, w, s[0], s[1], V[c % 2], &a);
            one_to_many(g, w, s[0], &s[1], 1, &m);
            double tol = 1e-3 + 1e-6 * d.cost;
            same &= fabs(d.cost - a.cost) < tol;
            many &= fabs(d.cost - m) < tol;
            valid &= path_ok(g, w, &d) && path_ok(g, w, &a);
            if (c < 15) { ref &= fabs(d.cost - reference_path(g, w, s[0], s[1])) < tol; nref++; }
            path_free(&d); path_free(&a);
        }
        check("Dijkstra en kısa yol", ref, "Bellman–Ford gevşetmesi", nref);
        check("A* en kısa yol", same, "Dijkstra maliyeti", N);
        check("Dijkstra (tek kaynak, çok hedef)", many, "tek hedefli Dijkstra", N);
        check("Yollar bağlı, maliyetler tutarlı", valid, "yay yay yeniden toplama", 2 * N);
    }
    { /* planlama: rastgele asimetrik küçük örnekler */
        int hk = 1, feas = 1, bound = 1, opt2 = 1, N = 300;
        for (int c = 0; c < N; c++) {
            int K = rng_int(&R, 1, 7), zone[8];
            float T[64], x[8], y[8];
            for (int i = 0; i <= K; i++) {
                x[i] = (float)rng_double(&R) * 10;
                y[i] = (float)rng_double(&R) * 10;
                zone[i] = (x[i] > 5) + 2 * (y[i] > 5);
            }
            for (int i = 0; i <= K; i++)
                for (int k = 0; k <= K; k++)
                    T[i * (K + 1) + k] = i == k ? 0 : hypotf(x[i] - x[k], y[i] - y[k]) * (1 + 0.15f * (float)rng_double(&R));
            Problem p = {K, rng_int(&R, 1, 7), 4, 2, 10 + rng_double(&R) * 45, T, zone};
            Route a, d, h;
            route_init(&a, p.B); route_init(&d, p.B); route_init(&h, p.B);
            plan_greedy(&p, &a); plan_dp(&p, &d); plan_held_karp(&p, &h);
            best_len = 0; best_drive = 0;
            brute(&p, 0, 0, 0, 0);
            hk &= h.len == best_len && fabs(h.drive - best_drive) < 1e-3;
            feas &= route_feasible(&p, &a) && route_feasible(&p, &d) && route_feasible(&p, &h) &&
                    distinct(&p, &a) && distinct(&p, &d) && distinct(&p, &h);
            bound &= a.len <= h.len && d.len <= h.len && (a.len < h.len || a.drive >= h.drive - 1e-3) &&
                     (d.len < h.len || d.drive >= h.drive - 1e-3);
            double before = a.drive;
            two_opt(&p, &a);
            opt2 &= a.drive <= before + 1e-6 && distinct(&p, &a);
            route_free(&a); route_free(&d); route_free(&h);
        }
        check("Held–Karp en iyi çözümü bulur", hk, "bütün sıraları deneme", N);
        check("Planlar kısıtlara uyuyor", feas, "batarya, vardiya, tekrarsız durak", 3 * N);
        check("Greedy ve Dynamic Programming en iyiyi aşmıyor", bound, "Held–Karp", 2 * N);
        check("2-opt Local Search turu uzatmıyor", opt2, "önceki tur süresi", N);
    }
    { /* gerçek ağda uçtan uca */
        const float *sec = g->sec;
        int ok = 1;
        for (int c = 0; c < 4; c++) {
            PlanArgs a;
            PlanCtx x;
            plan_args_default(&a);
            a.seed = 100 + c;
            a.max_k = 40;
            ok &= plan_build(&x, g, sec, &a);
            int low = 0;
            for (int i = 0; i < a.n; i++) low += x.fleet[i].battery < a.threshold;
            Route r;
            route_init(&r, a.B);
            plan_dp(&x.P, &r);
            ok &= low == x.low && route_feasible(&x.P, &r) && distinct(&x.P, &r) && r.len > 0;
            route_free(&r);
            plan_free(&x);
        }
        check("Gerçek yol ağında gece planı", ok, "eşik sayımı ve kısıtlar", 4);
    }
    { /* elle seçim: yalnızca seçilenlere gidilir, tekrar eden ve geçersiz kimlik sayılmaz */
        int ok = 1;
        Rng q;
        rng_seed(&q, 77);
        for (int c = 0; c < 4; c++) {
            PlanArgs a;
            PlanCtx x;
            plan_args_default(&a);
            a.shift = 720;
            char want[400] = {0};
            int uniq = 0;
            for (int i = 0; i < 10; i++) {
                int id = rng_int(&q, 0, a.n - 1);
                a.ids[a.n_ids++] = id;
                uniq += !want[id];
                want[id] = 1;
            }
            a.ids[a.n_ids++] = a.ids[0];
            a.ids[a.n_ids++] = -5;
            a.ids[a.n_ids++] = a.n;
            ok &= plan_build(&x, g, g->sec, &a) && x.low == uniq && x.P.K == uniq;
            void (*fn[3])(const Problem *, Route *) = {plan_greedy, plan_dp, plan_held_karp};
            for (int k = 0; k < 3; k++) { /* vardiya uzun: üç yöntem de hepsine yetişmeli */
                Route r;
                route_init(&r, a.B);
                fn[k](&x.P, &r);
                ok &= r.len == uniq && route_feasible(&x.P, &r) && distinct(&x.P, &r);
                for (int i = 0; i < r.len; i++) ok &= want[x.cand[r.stops[i]]];
                route_free(&r);
            }
            plan_free(&x);
        }
        check("Elle seçilen scooterların planı", ok, "seçilen küme ve kısıtlar", 12);
    }
    j_end_arr(&J);
    j_int(&J, "failed", fails);
    j_end_obj(&J);
    j_done(&J);
    return fails ? 1 : 0;
}
