/* route.c - Konumdan konuma seçenekli yol tarifi: en hızlı, en kısa ve alternatif güzergâhlar */
#include <math.h>
#include <string.h>

#include "app.h"

#define RAD (3.14159265358979323846 / 180.0)

/* Yolun i. yayında kullanılan aralık */
static void span(const Path *p, int i, double *a, double *b) {
    *a = i == 0 ? p->t0 : 0;
    *b = i == p->n - 1 ? p->t1 : 1;
}

void path_measure(const Net *g, const Path *p, const float *sec, double *m, double *s) {
    *m = *s = 0;
    for (int i = 0; i < p->n; i++) {
        double a, b;
        span(p, i, &a, &b);
        *m += (b - a) * g->len[p->arcs[i]];
        *s += (b - a) * sec[p->arcs[i]];
    }
}

/* Yayın [a,b] aralığını çizgi olarak yazar; ilk yay dışında baş nokta tekrarlanmaz */
static void emit_arc(Json *j, const Net *g, int arc, double a, double b, int first) {
    double acc = 0, total = 0;
    const int *p = g->pts;
    for (int k = g->goff[arc] + 1; k < g->goff[arc + 1]; k++)
        total += haversine_m(p[2 * k - 2] / 1e6, p[2 * k - 1] / 1e6, p[2 * k] / 1e6, p[2 * k + 1] / 1e6);
    double A = a * total, B = b * total;
    for (int k = g->goff[arc] + 1; k < g->goff[arc + 1]; k++) {
        double pa = p[2 * k - 2] / 1e6, po = p[2 * k - 1] / 1e6, la = p[2 * k] / 1e6, lo = p[2 * k + 1] / 1e6;
        double d = haversine_m(pa, po, la, lo), s0 = acc, s1 = acc + d;
        acc = s1;
        if (d <= 0 || s1 < A) continue;
        if (first) {
            double u = MAX(0, (A - s0) / d);
            j_geo(j, po + u * (lo - po), pa + u * (la - pa));
            first = 0;
        }
        if (B < s1) {
            double u = MAX(0, (B - s0) / d);
            j_geo(j, po + u * (lo - po), pa + u * (la - pa));
            return;
        }
        j_geo(j, lo, la);
    }
}

void emit_line(Json *j, const Net *g, const Path *p) {
    for (int i = 0; i < p->n; i++) {
        double a, b;
        span(p, i, &a, &b);
        emit_arc(j, g, p->arcs[i], a, b, i == 0);
    }
}

/* ======================= adım adım tarif ======================= */
/* Yayın başındaki / sonundaki ~15 m'nin yönü (derece). Uçtaki küçük kıvrımlar böylece yanıltmaz. */
static double bearing(const Net *g, int arc, int at_end) {
    int lo = g->goff[arc], hi = g->goff[arc + 1] - 1, dir = at_end ? -1 : 1;
    int k = at_end ? hi : lo, stop = at_end ? lo : hi;
    double la = g->pts[2 * k] / 1e6, ln = g->pts[2 * k + 1] / 1e6, x = 0, y = 0;
    while (k != stop) {
        k += dir;
        x = (g->pts[2 * k + 1] / 1e6 - ln) * cos(la * RAD);
        y = g->pts[2 * k] / 1e6 - la;
        if (hypot(x, y) * 111195 >= 15) break;
    }
    return at_end ? atan2(-x, -y) / RAD : atan2(x, y) / RAD;
}
static double turn_angle(const Net *g, int a, int b) { /* sağ pozitif, (-180,180] */
    double d = bearing(g, b, 0) - bearing(g, a, 1);
    while (d > 180) d -= 360;
    while (d <= -180) d += 360;
    return d;
}

typedef struct { const char *type, *name; int exit; double m, s, lat, lon; } Step;

static const char *turn_type(double ang) {
    double x = fabs(ang);
    int r = ang > 0;
    if (x > 165) return "uturn";
    if (x > 120) return r ? "sharp_right" : "sharp_left";
    if (x > 45) return r ? "right" : "left";
    return r ? "slight_right" : "slight_left";
}

static int build_steps(const Net *g, const Path *p, const float *sec, Step *st) {
    int n = 0, in_round = 0;
    for (int i = 0; i < p->n; i++) {
        int b = p->arcs[i], u = g->from[b], round = (g->flags[b] & F_ROUND) != 0;
        const char *nm = net_name(g, b), *type = NULL;
        double t0, t1;
        span(p, i, &t0, &t1);
        if (i && t1 - t0 <= 1e-9) continue;
        if (!n) type = "depart";
        else if (round && !in_round) type = "roundabout";
        else if (round) {
            /* dönel kavşakta kalınan düğümde dışarı çıkan bir yol varsa bir çıkış geçilmiştir */
            for (int a = g->off[u]; a < g->off[u + 1]; a++)
                if (!(g->flags[a] & F_ROUND)) { st[n - 1].exit++; break; }
        } else if (in_round) {
            st[n - 1].name = nm; /* çıkılan yolun adı */
        } else {
            int a = p->arcs[i - 1], choices = 0, straighter = 0;
            double ang = turn_angle(g, a, b);
            for (int k = g->off[u]; k < g->off[u + 1]; k++) {
                if (k == g->rev[a]) continue;
                choices++;
                if (k != b && fabs(turn_angle(g, a, k)) < fabs(ang)) straighter = 1;
            }
            int renamed = *nm && strcmp(nm, st[n - 1].name) != 0;
            if (b == g->rev[a]) type = "uturn";
            else if (choices > 1 && (fabs(ang) > 45 || (fabs(ang) > 18 && straighter))) type = turn_type(ang);
            else if (renamed && *st[n - 1].name) type = "straight";
            else if (renamed) st[n - 1].name = nm; /* adsız başlayan yol ad kazandı */
        }
        in_round = round;
        if (type) {
            /* bölünmüş yolda art arda iki sol (ya da sağ) dönüş = U dönüşü */
            if (n && st[n - 1].m < 30 && !strcmp(type, st[n - 1].type) && (!strcmp(type, "left") || !strcmp(type, "right"))) {
                st[n - 1].type = "uturn";
                st[n - 1].name = nm;
            } else {
                st[n++] = (Step){type, nm, 1, 0, 0, g->lat[u], g->lon[u]};
            }
        }
        st[n - 1].m += (t1 - t0) * g->len[b];
        st[n - 1].s += (t1 - t0) * sec[b];
    }
    /* 40 m'den kısa "düz devam" adımları yalnızca gürültüdür: öncekine katılır */
    int k = 1;
    for (int i = 1; i < n; i++) {
        int same = !strcmp(st[i].name, st[k - 1].name);
        if (!strcmp(st[i].type, "straight") && (st[i].m < 40 || same)) {
            st[k - 1].m += st[i].m;
            st[k - 1].s += st[i].s;
        } else {
            st[k++] = st[i];
        }
    }
    return n ? k : 0;
}

/* ======================= seçenekler ======================= */
typedef struct { const char *id; Path p; double m, s; } Option;

/* b yolunun ne kadarı a ile aynı sokaklardan geçiyor (0..1) */
static double overlap(const Net *g, const Path *a, const Path *b) {
    char *mark = (char *)tcalloc((size_t)g->m, 1);
    double same = 0, all = 0;
    for (int i = 0; i < a->n; i++) mark[a->arcs[i]] = 1;
    for (int i = 0; i < b->n; i++) {
        all += g->len[b->arcs[i]];
        if (mark[b->arcs[i]]) same += g->len[b->arcs[i]];
    }
    tfree(mark);
    return all > 0 ? same / all : 1;
}

static void measure(const Net *g, const float *sec, Option *o) {
    path_measure(g, &o->p, sec, &o->m, &o->s);
}

static int fail(const char *msg) {
    Json j;
    j_init(&j, stdout);
    j_obj(&j, NULL);
    j_str(&j, "error", msg);
    j_end_obj(&j);
    j_done(&j);
    return 0;
}

static void emit_search(Json *j, const char *key, const Path *p, double ms) {
    j_obj(j, key);
    j_int(j, "settled", p->settled);
    j_num(j, "ms", ms);
    j_num(j, "cost_s", p->cost);
    j_end_obj(j);
}

int cmd_route(const Net *g, double la0, double lo0, double la1, double lo1, int astar) {
    Snap a = net_snap(g, la0, lo0, F_CLOSED), b = net_snap(g, la1, lo1, F_CLOSED);
    if (a.dist > SNAP_LIMIT_M) return fail("Başlangıç noktası Ankara hizmet alanının dışında.");
    if (b.dist > SNAP_LIMIT_M) return fail("Varış noktası Ankara hizmet alanının dışında.");

    const float *sec = g->sec;
    float *cost = (float *)tmalloc((size_t)g->m * sizeof(float));
    size_t bytes = (size_t)g->m * sizeof(float);
    Option o[4];
    int n = 1;

    /* 1) en hızlı: seçilen algoritmayla; karşılaştırma için aynı sorgu ötekiyle de çözülür */
    double vmax = astar ? VMAX : 0; /* 0: sezgisel yok, Dijkstra */
    memcpy(cost, sec, bytes);
    Path dj, as;
    double t0 = now_ms();
    shortest_path(g, cost, a, b, 0, &dj);
    double ms_d = now_ms() - t0;
    t0 = now_ms();
    shortest_path(g, cost, a, b, VMAX, &as);
    double ms_a = now_ms() - t0;
    o[0].p = astar ? as : dj;
    if (!o[0].p.n) return fail("Bu iki nokta arasında yol bulunamadı.");
    o[0].id = "fastest";
    measure(g, sec, &o[0]);

    /* 2) en kısa: maliyet metre */
    for (int k = 0; k < g->m; k++) cost[k] = g->flags[k] & F_CLOSED ? sec[k] : g->len[k];
    shortest_path(g, cost, a, b, astar ? 1.0 : 0, &o[1].p);
    o[1].id = "shortest";
    measure(g, sec, &o[1]);
    int same = overlap(g, &o[0].p, &o[1].p) > 0.95 || o[1].m > o[0].m - 10;
    if (same) path_free(&o[1].p);
    else n = 2;

    /* 3) alternatif: bulunan yolların sokakları pahalılaştırılıp yeniden aranır (ceza yöntemi) */
    memcpy(cost, sec, bytes);
    for (int i = 0; i < n; i++)
        for (int k = 0; k < o[i].p.n; k++) cost[o[i].p.arcs[k]] *= 1.4f;
    for (int round = 0; round < 6; round++) {
        Option *c = &o[n];
        shortest_path(g, cost, a, b, vmax, &c->p);
        c->id = "alternative";
        measure(g, sec, c);
        int ok = c->s <= o[0].s * 1.6 + 60;
        for (int i = 0; i < n && ok; i++) ok = overlap(g, &o[i].p, &c->p) < 0.7;
        if (ok) { n++; break; }
        for (int k = 0; k < c->p.n; k++) cost[c->p.arcs[k]] *= 1.3f;
        path_free(&c->p);
    }

    Json J, *j = &J;
    j_init(j, stdout);
    j_obj(j, NULL);
    for (int k = 0; k < 2; k++) {
        Snap *s = k ? &b : &a;
        j_obj(j, k ? "to" : "from");
        j_arr(j, "at"); j_geo(j, s->lon, s->lat); j_end_arr(j);
        j_num(j, "snap_m", s->dist);
        j_str(j, "street", net_name(g, s->arc));
        j_end_obj(j);
    }
    j_arr(j, "options");
    for (int i = 0; i < n; i++) {
        Step *st = (Step *)tmalloc((size_t)(o[i].p.n + 1) * sizeof(Step));
        int ns = build_steps(g, &o[i].p, sec, st);
        st[0].lat = a.lat;
        st[0].lon = a.lon;
        const char *via = ""; /* en uzun mesafe gidilen adlı yol */
        double vm = 0;
        for (int k = 0; k < ns; k++) {
            double m = 0;
            for (int q = 0; q < ns; q++)
                if (!strcmp(st[q].name, st[k].name)) m += st[q].m;
            if (*st[k].name && m > vm) { vm = m; via = st[k].name; }
        }
        j_obj(j, NULL);
        j_str(j, "id", o[i].id);
        j_bool(j, "also_shortest", i == 0 && same);
        j_num(j, "km", o[i].m / 1000);
        j_num(j, "min", o[i].s / 60);
        j_str(j, "via", via);
        j_arr(j, "steps");
        for (int k = 0; k < ns; k++) {
            j_obj(j, NULL);
            j_str(j, "type", st[k].type);
            j_str(j, "name", st[k].name);
            if (!strcmp(st[k].type, "roundabout")) j_int(j, "exit", st[k].exit);
            j_num(j, "m", st[k].m);
            j_num(j, "s", st[k].s);
            j_arr(j, "at"); j_geo(j, st[k].lon, st[k].lat); j_end_arr(j);
            j_end_obj(j);
        }
        j_end_arr(j);
        j_arr(j, "line"); emit_line(j, g, &o[i].p); j_end_arr(j);
        j_end_obj(j);
        tfree(st);
    }
    j_end_arr(j);
    j_obj(j, "engine");
    j_str(j, "used", astar ? "astar" : "dijkstra");
    j_int(j, "nodes", g->n);
    emit_search(j, "dijkstra", &dj, ms_d);
    emit_search(j, "astar", &as, ms_a);
    j_end_obj(j);
    j_end_obj(j);
    j_done(j);
    for (int i = 0; i < n; i++) path_free(&o[i].p);
    path_free(astar ? &dj : &as);
    tfree(cost);
    return 0;
}
