#include "app.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "analysis.h"
#include "sorting.h"

void plan_args_default(PlanArgs *a) {
    memset(a, 0, sizeof(*a));
    a->n = 400;
    a->seed = 42;
    a->B = 30;
    a->shift = 150;
    a->speed_kmh = 20;
    a->swap = 4;
    a->threshold = 25;
    a->sort_id = "merge";
    a->search_id = "binary";
    a->sp_id = "dijkstra";
    a->methods = "greedy_nn,greedy_insertion,knapsack_dp,resource_dp,held_karp,branch_bound";
    a->paths = 1;
}

const MethodInfo METHODS[] = {
    {"greedy_nn", "Açgözlü En Yakın Komşu", "Greedy", "O(B·K)", "O(K)", 0, 0},
    {"greedy_insertion", "Açgözlü En Ucuz Ekleme", "Greedy", "O(B²·K)", "O(K)", 0, 0},
    {"knapsack_dp", "0/1 Knapsack DP + 2-opt", "Dinamik Programlama", "O(K·B·T) + O(K²)", "O(B·T + K·B·T/8)", 0, 0},
    {"resource_dp", "Kaynak Tahsisi DP (bölgeler)", "Dinamik Programlama", "O(Z·B²·T + B·K)", "O(Z·B·T)", 0, 0},
    {"held_karp", "Held–Karp Orienteering (bitmask DP)", "Dinamik Programlama (kesin)", "O(2^K·K²)", "O(2^K·K)", 1, 18},
    {"branch_bound", "Branch & Bound (kesirli knapsack sınırı)", "Dal-Sınır (kesin)", "O(K!) en kötü", "O(K·B)", 1, 40},
    {"backtracking", "Saf Geri İzleme (tüm sıralar)", "Backtracking (kesin)", "O(K!/(K−B)!)", "O(K·B)", 1, 11},
};
const int METHOD_COUNT = (int)(sizeof(METHODS) / sizeof(METHODS[0]));

const MethodInfo *method_find(const char *id) {
    for (int i = 0; i < METHOD_COUNT; i++)
        if (strcmp(METHODS[i].id, id) == 0) return &METHODS[i];
    return NULL;
}

int run_method(const PlanCtx *c, const char *id, Route *r) {
    const Problem *p = &c->P;
    r->work = 0;
    r->complete = 0;
    if (!strcmp(id, "greedy_nn")) plan_greedy_nn(p, r);
    else if (!strcmp(id, "greedy_insertion")) plan_greedy_insertion(p, r);
    else if (!strcmp(id, "knapsack_dp")) plan_knapsack_dp(p, r);
    else if (!strcmp(id, "resource_dp")) plan_resource_dp(p, c->zone, c->city.zr * c->city.zc, r);
    else if (!strcmp(id, "held_karp")) plan_held_karp(p, r);
    else if (!strcmp(id, "branch_bound")) plan_branch_bound(p, r, 30000000LL);
    else if (!strcmp(id, "backtracking")) plan_backtracking(p, r, 30000000LL);
    else return 0;
    return 1;
}

static const SearchAlgo *search_find(const char *id) {
    for (int i = 0; i < SEARCH_ALGO_COUNT; i++)
        if (!strcmp(SEARCH_ALGOS[i].id, id)) return &SEARCH_ALGOS[i];
    return NULL;
}

/* ======================= hattın kurulumu ======================= */
void planctx_build(PlanCtx *c, const PlanArgs *a) {
    memset(c, 0, sizeof(*c));
    CitySpec cs;
    city_default_spec(&cs);
    cs.n_scooters = a->n;
    cs.seed = a->seed;
    city_build(&c->city, &cs);
    City *ci = &c->city;

    /* (2) sıralama */
    const SortAlgo *sa = sort_find(a->sort_id);
    if (!sa) die("bilinmeyen siralama algoritmasi");
    SortRec *rec = (SortRec *)tmalloc((size_t)ci->ns * sizeof(SortRec));
    for (int i = 0; i < ci->ns; i++) rec[i] = (SortRec){ci->sc[i].battery, i};
    SortStats st = {0, 0};
    Measure m;
    measure_begin(&m);
    sa->fn(rec, ci->ns, &st);
    c->sort_ms = measure_ms(&m);
    c->sort_mem = measure_bytes(&m);
    c->sort_cmp = st.cmp;
    if (!sort_is_sorted(rec, ci->ns)) die("siralama hatali");

    /* (3) arama: batarya < eşik olan ilk konum */
    int *keys = (int *)tmalloc((size_t)ci->ns * sizeof(int));
    for (int i = 0; i < ci->ns; i++) keys[i] = rec[i].key;
    const SearchAlgo *se = search_find(a->search_id);
    if (!se) die("bilinmeyen arama algoritmasi");
    long long probes = 0;
    double t0 = now_ms();
    int cut = se->fn(keys, ci->ns, a->threshold, &probes);
    c->search_ms = now_ms() - t0;
    c->search_probes = probes;
    long long pl = 0;
    c->search_check = (cut == search_linear(keys, ci->ns, a->threshold, &pl));

    /* aday durakları */
    int K = cut;
    int *pick = (int *)tmalloc((size_t)(K > 0 ? K : 1) * sizeof(int));
    for (int i = 0; i < K; i++) pick[i] = rec[i].id;

    /* (4) en kısa yollar: depodan başla, her benzersiz düğümden tek kaynaklı yol */
    Graph *g = &ci->g;
    c->row_of_node = (int *)tmalloc((size_t)g->n * sizeof(int));
    for (int i = 0; i < g->n; i++) c->row_of_node[i] = -1;
    int nrows = 0;
    c->row_of_node[ci->depot] = nrows++;
    for (int i = 0; i < K; i++) {
        int nd = ci->sc[pick[i]].node;
        if (c->row_of_node[nd] < 0) c->row_of_node[nd] = nrows++;
    }
    c->nrows = nrows;
    c->D = (float *)tmalloc((size_t)nrows * g->n * sizeof(float));
    int *src_of_row = (int *)tmalloc((size_t)nrows * sizeof(int));
    for (int i = 0; i < g->n; i++)
        if (c->row_of_node[i] >= 0) src_of_row[c->row_of_node[i]] = i;
    measure_begin(&m);
    PathStats ps = {0, 0};
    for (int r = 0; r < nrows; r++) {
        float *row = c->D + (size_t)r * g->n;
        if (!strcmp(a->sp_id, "bellman_ford")) {
            double *dd = (double *)tmalloc((size_t)g->n * sizeof(double));
            bellman_ford(g, src_of_row[r], 0, dd, NULL, &ps);
            for (int i = 0; i < g->n; i++) row[i] = (float)dd[i];
            tfree(dd);
        } else {
            dijkstra(g, src_of_row[r], -1, row, NULL, &ps);
        }
    }
    c->sp_ms = measure_ms(&m);
    c->sp_mem = measure_bytes(&m);
    c->sp_settled = ps.settled;
    tfree(src_of_row);

    /* kesin yöntemler için aday sayısını sınırla: depoya en yakın N aday (merge sort ile) */
    if (a->max_candidates > 0 && K > a->max_candidates) {
        SortRec *dr = (SortRec *)tmalloc((size_t)K * sizeof(SortRec));
        for (int i = 0; i < K; i++) {
            const Scooter *s = &ci->sc[pick[i]];
            dr[i] = (SortRec){(int)(c->D[s->node] + s->off), pick[i]}; /* D satır 0 = depo */
        }
        SortStats s2 = {0, 0};
        sort_merge(dr, K, &s2);
        K = a->max_candidates;
        for (int i = 0; i < K; i++) pick[i] = dr[i].id;
        tfree(dr);
    }

    c->K = K;
    c->cand = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
    c->node = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
    c->off = (float *)tmalloc((size_t)(K + 1) * sizeof(float));
    c->val = (double *)tmalloc((size_t)(K + 1) * sizeof(double));
    c->zone = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
    c->cand[0] = -1;
    c->node[0] = ci->depot;
    c->off[0] = 0;
    c->val[0] = 0;
    c->zone[0] = -1;
    for (int s = 1; s <= K; s++) {
        const Scooter *sc = &ci->sc[pick[s - 1]];
        c->cand[s] = sc->id;
        c->node[s] = sc->node;
        c->off[s] = sc->off;
        c->val[s] = a->demand_mode ? 1.0 + sc->demand / 10.0 : 1.0;
        c->zone[s] = sc->zone;
    }
    tfree(pick);
    tfree(keys);
    tfree(rec);

    Problem *p = &c->P;
    memset(p, 0, sizeof(*p));
    p->K = K;
    p->val = c->val;
    p->speed = a->speed_kmh * 1000.0 / 60.0;
    p->swap = a->swap;
    p->shift = a->shift;
    p->B = a->B;
    p->D = c->D;
    p->row_of_node = c->row_of_node;
    p->gn = g->n;
    p->node = c->node;
    p->off = c->off;
}

void planctx_free(PlanCtx *c) {
    city_free(&c->city);
    tfree(c->cand); tfree(c->node); tfree(c->off); tfree(c->val); tfree(c->zone);
    tfree(c->D); tfree(c->row_of_node);
    memset(c, 0, sizeof(*c));
}

/* ======================= harita yolu (A*) ======================= */
static void emit_leg(Json *j, const Graph *g, int from, int to, int *prev, int *buf) {
    if (from == to) return;
    astar(g, from, to, prev, NULL);
    int n = 0;
    for (int v = to; v != -1 && v != from; v = prev[v]) buf[n++] = v;
    for (int k = n - 1; k >= 0; k--) {
        j_arr(j, NULL);
        j_num(j, NULL, g->lat[buf[k]]);
        j_num(j, NULL, g->lon[buf[k]]);
        j_end_arr(j);
    }
}

static void emit_path(Json *j, const PlanCtx *c, const Route *r) {
    const Graph *g = &c->city.g;
    int *prev = (int *)tmalloc((size_t)g->n * sizeof(int));
    int *buf = (int *)tmalloc((size_t)g->n * sizeof(int));
    j_arr(j, "path");
    int cur = c->city.depot;
    j_arr(j, NULL); j_num(j, NULL, g->lat[cur]); j_num(j, NULL, g->lon[cur]); j_end_arr(j);
    for (int k = 0; k <= r->len; k++) {
        int nd = k < r->len ? c->node[r->stops[k]] : c->city.depot;
        emit_leg(j, g, cur, nd, prev, buf);
        if (k < r->len) {
            const Scooter *s = &c->city.sc[c->cand[r->stops[k]]];
            j_arr(j, NULL); j_num(j, NULL, s->lat); j_num(j, NULL, s->lon); j_end_arr(j);
            j_arr(j, NULL); j_num(j, NULL, g->lat[nd]); j_num(j, NULL, g->lon[nd]); j_end_arr(j);
        }
        cur = nd;
    }
    j_end_arr(j);
    tfree(prev);
    tfree(buf);
}

/* ======================= plan komutu ======================= */
int cmd_plan(const PlanArgs *a) {
    PlanCtx c;
    double t_all = now_ms();
    planctx_build(&c, a);
    const City *ci = &c.city;
    const Graph *g = &ci->g;
    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);

    j_obj(j, "params");
    j_int(j, "n", a->n); j_int(j, "seed", (long long)a->seed); j_int(j, "batteries", a->B);
    j_num(j, "shift_min", a->shift); j_num(j, "speed_kmh", a->speed_kmh); j_num(j, "swap_min", a->swap);
    j_int(j, "threshold", a->threshold); j_str(j, "objective", a->demand_mode ? "demand" : "count");
    j_str(j, "sort", a->sort_id); j_str(j, "search", a->search_id); j_str(j, "shortest_path", a->sp_id);
    j_int(j, "max_candidates", a->max_candidates);
    j_end_obj(j);

    j_obj(j, "city");
    j_num(j, "lat0", ci->lat0); j_num(j, "lon0", ci->lon0); j_num(j, "lat1", ci->lat1); j_num(j, "lon1", ci->lon1);
    j_int(j, "nodes", g->n); j_int(j, "edges", g->ne); j_int(j, "zr", ci->zr); j_int(j, "zc", ci->zc);
    j_obj(j, "depot");
    j_num(j, "lat", g->lat[ci->depot]); j_num(j, "lon", g->lon[ci->depot]); j_int(j, "node", ci->depot);
    j_end_obj(j);
    if (a->paths) {
        j_arr(j, "streets");
        for (int k = 0; k < g->ne; k++) {
            j_arr(j, NULL);
            j_num(j, NULL, g->lat[g->edges[k].u]); j_num(j, NULL, g->lon[g->edges[k].u]);
            j_num(j, NULL, g->lat[g->edges[k].v]); j_num(j, NULL, g->lon[g->edges[k].v]);
            j_end_arr(j);
        }
        j_end_arr(j);
    }
    j_end_obj(j);

    /* scooterlar: [id, lat, lon, batarya, talep, bölge, aday mı] */
    char *is_cand = (char *)tcalloc((size_t)ci->ns, 1);
    for (int s = 1; s <= c.K; s++) is_cand[c.cand[s]] = 1;
    if (a->paths || ci->ns <= 5000) {
        j_arr(j, "scooters");
        for (int i = 0; i < ci->ns; i++) {
            const Scooter *s = &ci->sc[i];
            j_arr(j, NULL);
            j_int(j, NULL, s->id); j_num(j, NULL, s->lat); j_num(j, NULL, s->lon);
            j_int(j, NULL, s->battery); j_int(j, NULL, s->demand); j_int(j, NULL, s->zone); j_int(j, NULL, is_cand[i]);
            j_end_arr(j);
        }
        j_end_arr(j);
    }

    j_obj(j, "pipeline");
    j_obj(j, "sort");
    j_str(j, "algo", a->sort_id); j_num(j, "ms", c.sort_ms); j_int(j, "bytes", (long long)c.sort_mem);
    j_int(j, "comparisons", c.sort_cmp);
    j_end_obj(j);
    j_obj(j, "search");
    j_str(j, "algo", a->search_id); j_num(j, "ms", c.search_ms); j_int(j, "probes", c.search_probes);
    j_bool(j, "verified", c.search_check);
    j_end_obj(j);
    j_obj(j, "shortest_path");
    j_str(j, "algo", a->sp_id); j_num(j, "ms", c.sp_ms); j_int(j, "bytes", (long long)c.sp_mem);
    j_int(j, "sources", c.nrows); j_int(j, "settled", c.sp_settled);
    j_end_obj(j);
    j_int(j, "candidates", c.K);
    j_end_obj(j);

    /* yöntemler */
    j_arr(j, "methods");
    Route kept[16];
    const char *kept_names[16];
    int nkept = 0;
    char buf[64];
    const char *s = a->methods;
    while (*s) {
        int n = 0;
        while (*s && *s != ',' && n < 63) buf[n++] = *s++;
        buf[n] = 0;
        if (*s == ',') s++;
        const MethodInfo *mi = method_find(buf);
        if (!mi) continue;
        j_obj(j, NULL);
        j_str(j, "id", mi->id); j_str(j, "name", mi->name); j_str(j, "approach", mi->approach);
        j_str(j, "time_complexity", mi->time); j_str(j, "space_complexity", mi->space); j_bool(j, "exact", mi->exact);
        if (mi->max_k && c.K > mi->max_k) {
            j_bool(j, "skipped", 1);
            char why[160];
            snprintf(why, sizeof why, "Aday sayısı K=%d > %d: üstel karmaşıklık nedeniyle çalıştırılmadı (\"Kesin yöntemler için aday sınırı\" kullanın)", c.K, mi->max_k);
            j_str(j, "reason", why);
            j_end_obj(j);
            continue;
        }
        Route r;
        route_init(&r, a->B + 2);
        Measure m;
        measure_begin(&m);
        run_method(&c, mi->id, &r);
        double ms = measure_ms(&m);
        size_t bytes = measure_bytes(&m);
        j_bool(j, "skipped", 0);
        j_int(j, "restored", r.len);
        j_num(j, "value", r.value);
        j_num(j, "distance_km", r.dist / 1000.0);
        j_num(j, "time_min", r.time);
        j_bool(j, "feasible", r.feasible);
        j_num(j, "runtime_ms", ms);
        j_int(j, "memory_bytes", (long long)bytes);
        j_int(j, "work", r.work);
        j_bool(j, "complete", r.complete);
        j_arr(j, "stops");
        for (int k = 0; k < r.len; k++) j_int(j, NULL, c.cand[r.stops[k]]);
        j_end_arr(j);
        if (a->paths) emit_path(j, &c, &r);
        j_end_obj(j);
        if (nkept < 16) {
            kept[nkept] = r;
            kept_names[nkept++] = mi->id;
        } else {
            route_free(&r);
        }
    }
    j_end_arr(j);

    analysis_emit_similarity(j, &c, kept_names, kept, nkept);
    for (int k = 0; k < nkept; k++) route_free(&kept[k]);

    /* harita analizleri (böl-yönet, açgözlü vb.) */
    analysis_emit_plan(j, &c);

    j_num(j, "total_ms", now_ms() - t_all);
    j_end_obj(j);
    j_done(j);
    tfree(is_cand);
    planctx_free(&c);
    return 0;
}
