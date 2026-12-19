/* plan.c - Scooter filosu ve gece planı hattı */
#include <math.h>
#include <string.h>

#include "app.h"

/* ---------- filo (sentetik; aynı tohum aynı filoyu verir) ---------- */
static const double HOT[][3] = { /* enlem, boylam, yayılım (m) */
    {39.9375, 32.8220, 500}, /* Gazi Üniversitesi */
    {39.9330, 32.8290, 350}, /* Beşevler */
    {39.9365, 32.8440, 450}, /* Tandoğan */
    {39.9225, 32.8240, 500}, /* Bahçelievler / Emek */
    {39.9520, 32.8290, 450}, /* Akköprü */
    {39.9210, 32.8540, 500}, /* Kızılay */
};

Scooter *fleet_build(const Net *g, int n, unsigned long long seed) {
    Rng r;
    rng_seed(&r, seed * 7919ULL + 17);
    Rng q; /* arıza ayrı üreteçten: konum ve bataryalar değişmez */
    rng_seed(&q, seed * 104729ULL + 5);
    Scooter *f = (Scooter *)tmalloc((size_t)(n > 0 ? n : 1) * sizeof(Scooter));
    for (int i = 0; i < n; i++) {
        double la = HOT[0][0], lo = HOT[0][1], dy, dx;
        if (rng_double(&r) < 0.7) {
            const double *h = HOT[rng_int(&r, 0, 5)];
            la = h[0]; lo = h[1];
            dy = rng_normal(&r) * h[2];
            dx = rng_normal(&r) * h[2];
        } else { /* kampüs çevresinde 3,5 km'lik dairede düzgün dağılım */
            double q = 3500 * sqrt(rng_double(&r)), t = 6.283185307 * rng_double(&r);
            dy = q * sin(t);
            dx = q * cos(t);
        }
        la += dy / 111195.0;
        lo += dx / (111195.0 * cos(la * 0.017453292519943295));
        f[i].id = i;
        f[i].at = net_snap(g, la, lo, F_LINK | F_ROUND | F_CLOSED);
        f[i].battery = (int)(100 * pow(rng_double(&r), 1.3));
        f[i].broken = rng_double(&q) < 0.06;
    }
    return f;
}

void plan_args_default(PlanArgs *a) {
    *a = (PlanArgs){.lat = 39.9375, .lon = 32.8220, .n = 400, .B = 20, .C = 8, .threshold = 25, .collect = 5, .max_k = 150,
                    .seed = 42, .shift = 180, .swap = 4, .load = 5};
}

int plan_build(PlanCtx *c, const Net *g, const float *sec, const PlanArgs *a) {
    memset(c, 0, sizeof *c);
    c->start = net_snap(g, a->lat, a->lon, F_CLOSED);
    if (c->start.dist > SNAP_LIMIT_M) return 0;
    int n = a->n;
    c->fleet = fleet_build(g, n, a->seed);

    /* 1) bataryaya göre sırala, 2) eşiği ikili aramayla bul */
    SortRec *rec = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
    for (int i = 0; i < n; i++) rec[i] = (SortRec){c->fleet[i].battery, i};
    double t0 = now_ms();
    c->sort_cmp = merge_sort(rec, n);
    c->sort_ms = now_ms() - t0;
    t0 = now_ms();
    int low = c->low = binary_search(rec, n, a->threshold, &c->probes);
    c->search_ms = now_ms() - t0;
    if (a->n_ids) { /* elle seçim: eşik yerine yalnızca seçilen scooterlar aday olur */
        char *want = (char *)tcalloc((size_t)n, 1);
        for (int i = 0; i < a->n_ids; i++)
            if (a->ids[i] >= 0 && a->ids[i] < n) want[a->ids[i]] = 1;
        low = 0;
        for (int i = 0; i < n; i++)
            if (want[rec[i].id]) rec[low++] = rec[i];
        c->low = low;
        tfree(want);
    } else { /* arızalılar bataryası dolu olsa da toplanır */
        for (int i = low; i < n; i++)
            if (c->fleet[rec[i].id].broken) rec[low++] = rec[i];
        c->broken = low - c->low;
    }

    /* 3) başlangıca sürüş süresine göre sırala; vardiyaya sığmayanları ikili aramayla ele.
     *    Çok aday kalırsa en yakın max_k tanesi alınır (matris O(K²)). */
    t0 = now_ms();
    Snap *at = (Snap *)tmalloc((size_t)(low + 1) * sizeof(Snap));
    float *d = (float *)tmalloc((size_t)(low + 1) * sizeof(float));
    for (int i = 0; i < low; i++) at[i] = c->fleet[rec[i].id].at;
    one_to_many(g, sec, c->start, at, low, d);
    for (int i = 0; i < low; i++) rec[i].key = (int)MIN(d[i], 1e8f);
    merge_sort(rec, low);
    c->reachable = binary_search(rec, low, (int)((a->shift - MIN(a->swap, a->load)) * 60) + 1, NULL);
    int K = MIN(c->reachable, a->max_k);

    c->cand = (int *)tmalloc((size_t)(K + 1) * sizeof(int));
    c->stop = (Snap *)tmalloc((size_t)(K + 1) * sizeof(Snap));
    c->zone = (int *)tcalloc((size_t)K + 1, sizeof(int));
    c->kind = (char *)tcalloc((size_t)K + 1, 1);
    c->stop[0] = c->start;
    c->cand[0] = -1;
    double la0 = 90, la1 = -90, lo0 = 180, lo1 = -180;
    for (int s = 1; s <= K; s++) {
        c->cand[s] = rec[s - 1].id;
        const Scooter *f = &c->fleet[c->cand[s]];
        c->stop[s] = f->at;
        c->kind[s] = f->broken || f->battery < a->collect;
        la0 = MIN(la0, c->stop[s].lat); la1 = MAX(la1, c->stop[s].lat);
        lo0 = MIN(lo0, c->stop[s].lon); lo1 = MAX(lo1, c->stop[s].lon);
    }
    enum { ZR = 3, ZC = 4 }; /* adayların kapladığı alan 3x4 bölge */
    for (int s = 1; s <= K; s++) {
        int r = (int)((c->stop[s].lat - la0) / (la1 - la0 + 1e-9) * ZR);
        int q = (int)((c->stop[s].lon - lo0) / (lo1 - lo0 + 1e-9) * ZC);
        c->zone[s] = MIN(r, ZR - 1) * ZC + MIN(q, ZC - 1);
    }

    /* 4) süre matrisi: her duraktan bir Dijkstra */
    c->T = (float *)tmalloc((size_t)(K + 1) * (K + 1) * sizeof(float));
    for (int s = 0; s <= K; s++) {
        float *row = c->T + (size_t)s * (K + 1);
        one_to_many(g, sec, c->stop[s], c->stop, K + 1, row);
        for (int q = 0; q <= K; q++) row[q] /= 60;
        row[s] = 0;
    }
    c->matrix_ms = now_ms() - t0;
    c->P = (Problem){K, a->B, a->C, ZR * ZC, a->swap, a->load, a->shift, c->T, c->zone, c->kind};
    tfree(rec); tfree(at); tfree(d);
    return 1;
}

void plan_free(PlanCtx *c) {
    tfree(c->fleet); tfree(c->cand); tfree(c->stop); tfree(c->zone); tfree(c->kind); tfree(c->T);
}

/* ---------- komutlar ---------- */
int cmd_fleet(const Net *g, int n, unsigned long long seed, double lat, double lon) {
    Scooter *f = fleet_build(g, n, seed);
    Snap s = net_snap(g, lat, lon, F_CLOSED);
    float *d = (float *)tmalloc((size_t)n * sizeof(float)), *v = (float *)tmalloc((size_t)n * sizeof(float));
    Snap *at = (Snap *)tmalloc((size_t)n * sizeof(Snap));
    for (int i = 0; i < n; i++) at[i] = f[i].at;
    int in = s.dist <= SNAP_LIMIT_M;
    if (in) { /* konumdan bütün scooterlara: scooterla ve kamyonetle birer Dijkstra */
        one_to_many(g, g->sec, s, at, n, d);
        one_to_many(g, g->van, s, at, n, v);
    }
    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);
    j_arr(j, "area"); j_geo(j, g->lon0, g->lat0); j_geo(j, g->lon1, g->lat1); j_end_arr(j);
    j_bool(j, "inside", in);
    j_arr(j, "scooters"); /* kimlik, batarya, scooterla süre (dk), [lon,lat], sokak, arızalı mı, kamyonetle süre */
    for (int i = 0; i < n; i++) {
        j_arr(j, NULL);
        j_int(j, NULL, f[i].id);
        j_int(j, NULL, f[i].battery);
        if (in) j_num(j, NULL, d[i] / 60); else j_null(j, NULL);
        j_geo(j, f[i].at.lon, f[i].at.lat);
        j_str(j, NULL, net_name(g, f[i].at.arc));
        j_int(j, NULL, f[i].broken);
        if (in) j_num(j, NULL, v[i] / 60); else j_null(j, NULL);
        j_end_arr(j);
    }
    j_end_arr(j);
    j_end_obj(j);
    j_done(j);
    tfree(f); tfree(d); tfree(v); tfree(at);
    return 0;
}

static void emit_method(Json *j, const Net *g, const float *sec, const PlanCtx *c, const char *id,
                        void (*fn)(const Problem *, Route *)) {
    Route r;
    route_init(&r, c->P.B + c->P.C);
    Measure m;
    measure_begin(&m);
    fn(&c->P, &r);
    double ms = measure_ms(&m), km = 0, clock = 0;
    size_t mem = measure_bytes(&m);
    j_obj(j, NULL);
    j_str(j, "id", id);
    j_int(j, "restored", r.len);
    j_int(j, "swapped", r.swaps);
    j_int(j, "collected", r.len - r.swaps);
    j_num(j, "drive_min", r.drive);
    j_num(j, "time_min", r.time);
    j_bool(j, "feasible", route_feasible(&c->P, &r));
    j_num(j, "runtime_ms", ms);
    j_int(j, "memory_bytes", (long long)mem);
    j_arr(j, "legs"); /* son bacak başlangıca dönüştür (scooter = -1) */
    for (int k = 0, cur = 0; r.len && k <= r.len; k++) {
        int to = k < r.len ? r.stops[k] : 0;
        Path p;
        double lm, ls;
        shortest_path(g, sec, c->stop[cur], c->stop[to], VMAX_VAN, &p);
        path_measure(g, &p, sec, &lm, &ls);
        km += lm / 1000;
        clock += ls / 60;
        j_obj(j, NULL);
        j_int(j, "scooter", c->cand[to]);
        j_str(j, "action", !to ? "return" : c->kind[to] ? "collect" : "swap");
        j_num(j, "km", lm / 1000);
        j_num(j, "min", ls / 60);
        j_num(j, "eta_min", clock);
        j_str(j, "street", net_name(g, c->stop[to].arc));
        j_arr(j, "line"); emit_line(j, g, &p); j_end_arr(j);
        j_end_obj(j);
        clock += to ? service(&c->P, to) : 0;
        path_free(&p);
        cur = to;
    }
    j_end_arr(j);
    j_num(j, "km", km);
    j_end_obj(j);
    route_free(&r);
}

int cmd_plan(const Net *g, const PlanArgs *a) {
    const float *sec = g->van; /* ekip kamyonetle dolaşır */
    PlanCtx c;
    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);
    if (!plan_build(&c, g, sec, a)) {
        j_str(j, "error", "Başlangıç noktası Ankara hizmet alanının dışında.");
    } else {
        j_arr(j, "start"); j_geo(j, c.start.lon, c.start.lat); j_end_arr(j);
        j_int(j, "fleet", a->n);
        j_bool(j, "picked", a->n_ids > 0);
        j_int(j, "low", c.low);
        int nc = 0;
        for (int s = 1; s <= c.P.K; s++) nc += c.kind[s];
        j_int(j, "broken", c.broken);
        j_int(j, "to_collect", nc);
        j_int(j, "reachable", c.reachable);
        j_int(j, "candidates", c.P.K);
        j_num(j, "sort_ms", c.sort_ms);
        j_int(j, "sort_comparisons", c.sort_cmp);
        j_int(j, "search_probes", c.probes);
        j_num(j, "matrix_ms", c.matrix_ms);
        j_arr(j, "methods");
        emit_method(j, g, sec, &c, "greedy", plan_greedy);
        emit_method(j, g, sec, &c, "dp", plan_dp);
        if (c.P.K <= HK_MAX) emit_method(j, g, sec, &c, "held_karp", plan_held_karp);
        j_end_arr(j);
        plan_free(&c);
    }
    j_end_obj(j);
    j_done(j);
    return 0;
}
