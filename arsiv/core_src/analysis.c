#include "analysis.h"

#include <math.h>
#include <string.h>

#include "algos.h"
#include "sorting.h"

#define DEG2RAD (3.14159265358979323846 / 180.0)

static void to_xy(const City *ci, double lat, double lon, double *x, double *y) {
    *x = (lon - ci->lon0) * 111320.0 * cos(ci->lat0 * DEG2RAD);
    *y = (lat - ci->lat0) * 111320.0;
}

void analysis_emit_plan(Json *j, const PlanCtx *c) {
    const City *ci = &c->city;
    const Graph *g = &ci->g;
    int K = c->K;
    j_obj(j, "analysis");

    Pt *pts = (Pt *)tmalloc((size_t)(K > 0 ? K : 1) * sizeof(Pt));
    for (int s = 1; s <= K; s++) {
        const Scooter *sc = &ci->sc[c->cand[s]];
        to_xy(ci, sc->lat, sc->lon, &pts[s - 1].x, &pts[s - 1].y);
        pts[s - 1].id = s;
    }

    /* --- Convex Hull: hizmet alanı sınırı (QuickHull D&C vs Monotone Chain) --- */
    if (K >= 3) {
        int *h1 = (int *)tmalloc((size_t)K * sizeof(int)), *h2 = (int *)tmalloc((size_t)K * sizeof(int));
        double t0 = now_ms();
        int n1 = convex_hull_quickhull(pts, K, h1);
        double t1 = now_ms();
        int n2 = convex_hull_monotone(pts, K, h2);
        double t2 = now_ms();
        double area = 0;
        for (int i = 0; i < n1; i++) {
            const Pt *a = &pts[h1[i]], *b = &pts[h1[(i + 1) % n1]];
            area += a->x * b->y - a->y * b->x;
        }
        j_obj(j, "convex_hull");
        j_num(j, "quickhull_ms", t1 - t0);
        j_num(j, "monotone_ms", t2 - t1);
        j_int(j, "vertices", n1);
        j_bool(j, "agree", n1 == n2);
        j_num(j, "area_km2", fabs(area) / 2e6);
        j_arr(j, "polygon");
        for (int i = 0; i < n1; i++) {
            const Scooter *sc = &ci->sc[c->cand[pts[h1[i]].id]];
            j_arr(j, NULL); j_num(j, NULL, sc->lat); j_num(j, NULL, sc->lon); j_end_arr(j);
        }
        j_end_arr(j);
        j_end_obj(j);
        tfree(h1);
        tfree(h2);
    }

    /* --- Closest Pair: tek durakta birleştirilebilecek en yakın iki scooter --- */
    if (K >= 2) {
        int a, b, a2 = -1, b2 = -1;
        double t0 = now_ms();
        double d = closest_pair_dnc(pts, K, &a, &b);
        double t1 = now_ms();
        double d2 = -1;
        if (K <= 6000) d2 = closest_pair_brute(pts, K, &a2, &b2);
        double t2 = now_ms();
        j_obj(j, "closest_pair");
        j_num(j, "distance_m", d);
        j_num(j, "dnc_ms", t1 - t0);
        if (d2 >= 0) { j_num(j, "brute_ms", t2 - t1); j_bool(j, "agree", fabs(d - d2) < 1e-6); }
        j_int(j, "a", ci->sc[c->cand[a]].id);
        j_int(j, "b", ci->sc[c->cand[b]].id);
        j_end_obj(j);
    }

    /* --- Bölge istatistikleri: Majority (Boyer-Moore & D&C), K-way merge, Min-Max, Quickselect --- */
    {
        int Z = ci->zr * ci->zc;
        int *zarr = (int *)tmalloc((size_t)(K > 0 ? K : 1) * sizeof(int));
        int *zc = (int *)tcalloc((size_t)Z, sizeof(int));
        for (int s = 1; s <= K; s++) { zarr[s - 1] = c->zone[s]; zc[c->zone[s]]++; }
        int m1 = K ? majority_boyer_moore(zarr, K) : -1, m2 = K ? majority_dnc(zarr, K) : -1;
        j_obj(j, "zones");
        j_int(j, "count", Z);
        j_int(j, "majority_zone", m1);
        j_bool(j, "majority_agree", m1 == m2);
        j_arr(j, "candidates_per_zone");
        for (int z = 0; z < Z; z++) j_int(j, NULL, zc[z]);
        j_end_arr(j);

        /* K-way merge: bölge bazında sıralı batarya listelerini birleştir */
        int **lists = (int **)tmalloc((size_t)Z * sizeof(int *));
        int *lens = (int *)tcalloc((size_t)Z, sizeof(int));
        int *zcount_all = (int *)tcalloc((size_t)Z, sizeof(int));
        for (int i = 0; i < ci->ns; i++) zcount_all[ci->sc[i].zone]++;
        for (int z = 0; z < Z; z++) lists[z] = (int *)tmalloc((size_t)(zcount_all[z] + 1) * sizeof(int));
        for (int i = 0; i < ci->ns; i++) { int z = ci->sc[i].zone; lists[z][lens[z]++] = ci->sc[i].battery; }
        for (int z = 0; z < Z; z++) { /* her bölgeyi counting sort ile sırala */
            SortRec *r = (SortRec *)tmalloc((size_t)(lens[z] + 1) * sizeof(SortRec));
            for (int k = 0; k < lens[z]; k++) r[k] = (SortRec){lists[z][k], k};
            SortStats st = {0, 0};
            sort_counting(r, lens[z], &st);
            for (int k = 0; k < lens[z]; k++) lists[z][k] = r[k].key;
            tfree(r);
        }
        int *merged = (int *)tmalloc((size_t)ci->ns * sizeof(int));
        int *merged2 = (int *)tmalloc((size_t)ci->ns * sizeof(int));
        double t0 = now_ms();
        kway_merge_heap(lists, lens, Z, merged);
        double t1 = now_ms();
        kway_merge_sequential(lists, lens, Z, merged2);
        double t2 = now_ms();
        int ok = 1;
        for (int i = 1; i < ci->ns; i++) ok &= merged[i - 1] <= merged[i];
        ok &= memcmp(merged, merged2, (size_t)ci->ns * sizeof(int)) == 0;
        j_num(j, "kway_heap_ms", t1 - t0);
        j_num(j, "kway_sequential_ms", t2 - t1);
        j_bool(j, "kway_sorted", ok);
        /* Min-Max ve medyan (Quickselect) */
        int mn, mx, mn2, mx2;
        long long c1, c2;
        int *bat = (int *)tmalloc((size_t)ci->ns * sizeof(int));
        for (int i = 0; i < ci->ns; i++) bat[i] = ci->sc[i].battery;
        minmax_dnc(bat, ci->ns, &mn, &mx, &c1);
        minmax_naive(bat, ci->ns, &mn2, &mx2, &c2);
        int med = quickselect(bat, ci->ns, ci->ns / 2);
        j_int(j, "battery_min", mn);
        j_int(j, "battery_max", mx);
        j_int(j, "minmax_dnc_comparisons", c1);
        j_int(j, "minmax_naive_comparisons", c2);
        j_int(j, "battery_median", med);
        j_end_obj(j);
        for (int z = 0; z < Z; z++) tfree(lists[z]);
        tfree(lists); tfree(lens); tfree(zcount_all); tfree(merged); tfree(merged2); tfree(bat); tfree(zarr); tfree(zc);
    }

    /* --- Graf bağlantılılığı, A* vs Dijkstra, Bellman-Ford enerjisi, MST --- */
    {
        int *hops = (int *)tmalloc((size_t)g->n * sizeof(int));
        int *comp = (int *)tmalloc((size_t)g->n * sizeof(int));
        int reach = bfs(g, ci->depot, hops);
        int maxh = 0;
        for (int i = 0; i < g->n; i++) maxh = MAX(maxh, hops[i]);
        int nc = dfs_components(g, comp);
        j_obj(j, "network");
        j_int(j, "bfs_reachable", reach);
        j_int(j, "bfs_max_hops", maxh);
        j_int(j, "dfs_components", nc);
        /* en uzak aday için A* ve Dijkstra karşılaştırması */
        int far = ci->depot;
        float fd = -1;
        for (int s = 1; s <= K; s++) {
            float d = c->D[c->node[s]]; /* D satır 0 = depo */
            if (d > fd) { fd = d; far = c->node[s]; }
        }
        float *dist = (float *)tmalloc((size_t)g->n * sizeof(float));
        PathStats p1 = {0, 0}, p2 = {0, 0};
        double t0 = now_ms();
        dijkstra(g, ci->depot, far, dist, NULL, &p1);
        double t1 = now_ms();
        double da = astar(g, ci->depot, far, NULL, &p2);
        double t2 = now_ms();
        j_num(j, "farthest_m", dist[far]);
        j_int(j, "dijkstra_settled", p1.settled);
        j_int(j, "astar_settled", p2.settled);
        j_num(j, "dijkstra_ms", t1 - t0);
        j_num(j, "astar_ms", t2 - t1);
        j_bool(j, "astar_agree", fabs(da - dist[far]) < 0.5);
        /* enerji (negatif kenarlar) — Bellman-Ford */
        int neg = 0;
        for (int k = 0; k < g->m; k++) neg += g->arc[k].e < 0;
        double *en = (double *)tmalloc((size_t)g->n * sizeof(double));
        PathStats p3 = {0, 0};
        t0 = now_ms();
        int okbf = bellman_ford(g, ci->depot, 1, en, NULL, &p3);
        t1 = now_ms();
        double avg = 0;
        for (int s = 1; s <= K; s++) avg += en[c->node[s]];
        j_int(j, "negative_energy_arcs", neg);
        j_bool(j, "bf_no_negative_cycle", okbf);
        j_num(j, "bf_ms", t1 - t0);
        j_int(j, "bf_rounds", p3.settled);
        j_num(j, "avg_energy_to_candidate_wh", K ? avg / K : 0);
        /* MST: tüm kavşakları bağlayan en kısa sokak alt kümesi (bakım/kablo hattı) */
        t0 = now_ms();
        int cnt = 0;
        double wk = kruskal(g, NULL, &cnt);
        t1 = now_ms();
        double wp = prim(g, NULL);
        t2 = now_ms();
        j_num(j, "mst_km", wk / 1000.0);
        j_num(j, "kruskal_ms", t1 - t0);
        j_num(j, "prim_ms", t2 - t1);
        j_bool(j, "mst_agree", fabs(wk - wp) < 1.0);
        j_end_obj(j);
        tfree(hops); tfree(comp); tfree(dist); tfree(en);
    }

    /* --- Max Flow: 3 mikro-depodan bölgelere batarya dağıtımı (FF vs EK) --- */
    {
        int Z = ci->zr * ci->zc, H = 3;
        int n = 2 + H + Z, S = 0, T = n - 1;
        int *cap = (int *)tcalloc((size_t)n * n, sizeof(int));
        int *flow = (int *)tmalloc((size_t)n * n * sizeof(int));
        static const double HX[3] = {0.10, 0.50, 0.85}, HY[3] = {0.45, 0.80, 0.25};
        static const int STOCK[3] = {40, 25, 25};
        int need = 0;
        for (int h = 0; h < H; h++) cap[S * n + 1 + h] = STOCK[h];
        for (int z = 0; z < Z; z++) {
            int d = 0;
            for (int s = 1; s <= K; s++) d += c->zone[s] == z;
            cap[(1 + H + z) * n + T] = d;
            need += d;
            double zx = ((z % ci->zc) + 0.5) / ci->zc, zy = ((z / ci->zc) + 0.5) / ci->zr;
            for (int h = 0; h < H; h++) {
                double dx = (zx - HX[h]) * 4.2, dy = (zy - HY[h]) * 2.8; /* km */
                if (sqrt(dx * dx + dy * dy) <= 2.2) cap[(1 + h) * n + 1 + H + z] = 15; /* araç turu kapasitesi */
            }
        }
        int a1, a2;
        double t0 = now_ms();
        int f1 = ford_fulkerson(n, cap, S, T, flow, &a1);
        double t1 = now_ms();
        int f2 = edmonds_karp(n, cap, S, T, flow, &a2);
        double t2 = now_ms();
        j_obj(j, "max_flow");
        j_int(j, "demand", need);
        j_int(j, "supply", STOCK[0] + STOCK[1] + STOCK[2]);
        j_int(j, "max_flow", f2);
        j_bool(j, "agree", f1 == f2);
        j_int(j, "ff_augmentations", a1);
        j_int(j, "ek_augmentations", a2);
        j_num(j, "ff_ms", t1 - t0);
        j_num(j, "ek_ms", t2 - t1);
        j_arr(j, "hubs");
        for (int h = 0; h < H; h++) {
            j_obj(j, NULL);
            j_num(j, "lat", ci->lat0 + HY[h] * (ci->lat1 - ci->lat0));
            j_num(j, "lon", ci->lon0 + HX[h] * (ci->lon1 - ci->lon0));
            j_int(j, "stock", STOCK[h]);
            j_int(j, "sent", flow[S * n + 1 + h]);
            j_end_obj(j);
        }
        j_end_arr(j);
        j_end_obj(j);
        tfree(cap);
        tfree(flow);
    }

    /* --- Set Cover: 250 m yarıçaplı batarya toplama noktaları (aday konumlarından) --- */
    if (K > 0 && K <= 3000) {
        const double R = 250.0;
        int *off = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
        int cap = K * 8 + 16, used = 0;
        int *items = (int *)tmalloc((size_t)cap * sizeof(int));
        for (int a = 0; a < K; a++) {
            off[a] = used;
            for (int b = 0; b < K; b++) {
                double dx = pts[a].x - pts[b].x, dy = pts[a].y - pts[b].y;
                if (dx * dx + dy * dy <= R * R) {
                    if (used == cap) { cap *= 2; items = (int *)trealloc(items, (size_t)cap * sizeof(int)); }
                    items[used++] = b;
                }
            }
        }
        off[K] = used;
        int *chosen = (int *)tmalloc((size_t)K * sizeof(int));
        double t0 = now_ms();
        int nch = set_cover_greedy(K, K, off, items, chosen);
        double t1 = now_ms();
        j_obj(j, "set_cover");
        j_num(j, "radius_m", R);
        j_int(j, "points", nch);
        j_num(j, "ms", t1 - t0);
        j_arr(j, "centers");
        for (int k = 0; k < nch; k++) {
            const Scooter *sc = &ci->sc[c->cand[pts[chosen[k]].id]];
            j_arr(j, NULL); j_num(j, NULL, sc->lat); j_num(j, NULL, sc->lon); j_end_arr(j);
        }
        j_end_arr(j);
        j_end_obj(j);
        tfree(off); tfree(items); tfree(chosen);
    }

    /* --- Graph Coloring: komşu bölgeler farklı ekip/gece (greedy vs backtracking) --- */
    {
        int Z = ci->zr * ci->zc;
        char *adj = (char *)tcalloc((size_t)Z * Z, 1);
        for (int a = 0; a < Z; a++)
            for (int b = 0; b < Z; b++) {
                int ra = a / ci->zc, ca = a % ci->zc, rb = b / ci->zc, cb = b % ci->zc;
                if (a != b && abs(ra - rb) <= 1 && abs(ca - cb) <= 1) adj[a * Z + b] = 1; /* 8-komşuluk */
            }
        int *col1 = (int *)tmalloc((size_t)Z * sizeof(int)), *col2 = (int *)tmalloc((size_t)Z * sizeof(int));
        long long nodes;
        int k1 = graph_color_greedy(Z, adj, col1);
        int k2 = graph_color_backtrack(Z, adj, col2, &nodes);
        j_obj(j, "zone_coloring");
        j_int(j, "greedy_colors", k1);
        j_int(j, "backtracking_colors", k2);
        j_int(j, "backtracking_nodes", nodes);
        j_arr(j, "colors");
        for (int z = 0; z < Z; z++) j_int(j, NULL, col2[z]);
        j_end_arr(j);
        j_end_obj(j);
        tfree(adj); tfree(col1); tfree(col2);
    }

    /* --- Binary Search on Answer: tüm yedek bataryaları kullanmak için gereken en kısa vardiya --- */
    if (K > 0) {
        int target = MIN(K, c->P.B), probes = 0;
        int exact = K <= 18;
        double t0 = now_ms();
        int need = min_shift_for_target(&c->P, target, exact, &probes);
        double t1 = now_ms();
        j_obj(j, "min_shift");
        j_int(j, "target", target);
        j_int(j, "minutes", need);
        j_str(j, "oracle", exact ? "held_karp" : "greedy_nn");
        j_int(j, "probes", probes);
        j_num(j, "ms", t1 - t0);
        j_end_obj(j);
    }

    tfree(pts);
    j_end_obj(j);
}

/* Rota benzerliği: ortak durakların sırası — LCS, Edit Distance, Counting Inversions */
void analysis_emit_similarity(Json *j, const PlanCtx *c, const char **names, Route *routes, int n) {
    j_arr(j, "similarity");
    if (n < 2) { j_end_arr(j); return; }
    int K = c->K;
    int *sym = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
    int *pos = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
    for (int a = 1; a < n; a++) {
        Route *A = &routes[0], *Bv = &routes[a];
        for (int i = 0; i <= K; i++) { sym[i] = 0; pos[i] = -1; }
        int ns = 0;
        for (int i = 0; i < A->len; i++) if (!sym[A->stops[i]]) sym[A->stops[i]] = ++ns;
        for (int i = 0; i < Bv->len; i++) if (!sym[Bv->stops[i]]) sym[Bv->stops[i]] = ++ns;
        j_obj(j, NULL);
        j_str(j, "a", names[0]);
        j_str(j, "b", names[a]);
        if (ns <= 250) {
            char *sa = (char *)tmalloc((size_t)A->len + 1), *sb = (char *)tmalloc((size_t)Bv->len + 1);
            for (int i = 0; i < A->len; i++) sa[i] = (char)sym[A->stops[i]];
            for (int i = 0; i < Bv->len; i++) sb[i] = (char)sym[Bv->stops[i]];
            sa[A->len] = sb[Bv->len] = 0;
            int lcs = lcs_hirschberg(sa, sb, NULL);
            int ed = edit_distance(sa, sb);
            j_int(j, "lcs", lcs);
            j_int(j, "edit_distance", ed);
            tfree(sa);
            tfree(sb);
        }
        /* ortak duraklar: A'daki sıra numaralarının B sırasındaki ters çevrimleri */
        for (int i = 0; i < A->len; i++) pos[A->stops[i]] = i;
        int *seq = (int *)tmalloc((size_t)(Bv->len + 1) * sizeof(int));
        int m = 0;
        for (int i = 0; i < Bv->len; i++) if (pos[Bv->stops[i]] >= 0) seq[m++] = pos[Bv->stops[i]];
        long long inv = inversions_merge(seq, m);
        long long inv_rev = (long long)m * (m - 1) / 2 - inv; /* ters yönde gezilmiş tur da aynıdır */
        j_int(j, "common", m);
        j_int(j, "inversions", inv < inv_rev ? inv : inv_rev);
        j_int(j, "max_inversions", (long long)m * (m - 1) / 2);
        j_end_obj(j);
        tfree(seq);
    }
    tfree(sym);
    tfree(pos);
    j_end_arr(j);
}
