#include "net.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define RAD (3.14159265358979323846 / 180.0)
#define CELL 0.002 /* ızgara hücresi, derece (~200 m) */

double haversine_m(double lat1, double lon1, double lat2, double lon2) {
    double a = sin((lat2 - lat1) * RAD / 2), b = sin((lon2 - lon1) * RAD / 2);
    return 2 * 6371000.0 * asin(sqrt(a * a + cos(lat1 * RAD) * cos(lat2 * RAD) * b * b));
}

/* ======================= yükleme ======================= */
static void *rd(FILE *f, size_t count, size_t size) {
    void *p = tmalloc(count * size + 1);
    if (fread(p, size, count, f) != count) die("harita dosyasi eksik ya da bozuk");
    return p;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int row_of(const Net *g, double lat) { return clampi((int)floor((lat - g->lat0) / CELL), 0, g->gr - 1); }
static int col_of(const Net *g, double lon) { return clampi((int)floor((lon - g->lon0) / CELL), 0, g->gc - 1); }

static void grid_build(Net *g) {
    g->gr = (int)((g->lat1 - g->lat0) / CELL) + 1;
    g->gc = (int)((g->lon1 - g->lon0) / CELL) + 1;
    int C = g->gr * g->gc;
    g->cell_off = (int *)tcalloc((size_t)C + 1, sizeof(int));
    g->cell_arc = NULL;
    for (int pass = 0; pass < 2; pass++) { /* 1. geçiş sayar, 2. geçiş yerleştirir */
        for (int a = 0; a < g->m; a++) {
            if (g->rev[a] >= 0 && g->rev[a] < a) continue; /* çift yönlü sokak bir kez */
            int r0 = g->gr, r1 = 0, c0 = g->gc, c1 = 0;
            for (int k = g->goff[a]; k < g->goff[a + 1]; k++) {
                int r = row_of(g, g->pts[2 * k] / 1e6), c = col_of(g, g->pts[2 * k + 1] / 1e6);
                r0 = MIN(r0, r); r1 = MAX(r1, r); c0 = MIN(c0, c); c1 = MAX(c1, c);
            }
            for (int r = r0; r <= r1; r++)
                for (int c = c0; c <= c1; c++) {
                    int id = r * g->gc + c;
                    if (pass) g->cell_arc[g->cell_off[id]++] = a;
                    else g->cell_off[id + 1]++;
                }
        }
        if (!pass) {
            for (int i = 0; i < C; i++) g->cell_off[i + 1] += g->cell_off[i];
            g->cell_arc = (int *)tmalloc(((size_t)g->cell_off[C] + 1) * sizeof(int));
        } else {
            for (int i = C; i > 0; i--) g->cell_off[i] = g->cell_off[i - 1];
            g->cell_off[0] = 0;
        }
    }
}

void net_load(Net *g) {
    memset(g, 0, sizeof *g);
    const char *file = getenv("SCOOTER_MAP");
    FILE *f = file ? fopen(file, "rb") : NULL;
#ifdef _WIN32
    /* proje başka bir klasöre taşınsa da harita bulunsun: core/build/scooter.exe -> core/data */
    char near_exe[1024];
    if (!file && _pgmptr) {
        const char *cut = strrchr(_pgmptr, '\\');
        int len = cut ? (int)(cut - _pgmptr) + 1 : 0;
        snprintf(near_exe, sizeof near_exe, "%.*s..\\data\\ankara.bin", len, _pgmptr);
        f = fopen(near_exe, "rb");
    }
#endif
    if (!file && !f) f = fopen(MAP_FILE, "rb");
    if (!f) die("harita bulunamadi: once core/data/fetch.sh ve build_map.js calistirin");
    int h[6];
    if (fread(h, 4, 6, f) != 6 || h[0] != 0x504d4354) die("harita dosyasi taninmadi");
    int n = g->n = h[1], m = g->m = h[2];
    g->n_names = h[4];
    g->lat = rd(f, n, 8); g->lon = rd(f, n, 8);
    g->off = rd(f, (size_t)n + 1, 4);
    g->to = rd(f, m, 4); g->len = rd(f, m, 4); g->sec = rd(f, m, 4); g->van = rd(f, m, 4);
    g->name = rd(f, m, 4); g->flags = rd(f, m, 4); g->rev = rd(f, m, 4);
    g->goff = rd(f, (size_t)m + 1, 4); g->pts = rd(f, (size_t)h[3] * 2, 4);
    g->noff = rd(f, (size_t)h[4] + 1, 4); g->names = rd(f, h[5], 1);
    fclose(f);
    g->from = (int *)tmalloc((size_t)m * 4);
    g->lat0 = g->lon0 = 1e9; g->lat1 = g->lon1 = -1e9;
    for (int u = 0; u < n; u++) {
        for (int a = g->off[u]; a < g->off[u + 1]; a++) g->from[a] = u;
        g->lat0 = MIN(g->lat0, g->lat[u]); g->lat1 = MAX(g->lat1, g->lat[u]);
        g->lon0 = MIN(g->lon0, g->lon[u]); g->lon1 = MAX(g->lon1, g->lon[u]);
    }
    grid_build(g);
}

void net_free(Net *g) {
    tfree(g->lat); tfree(g->lon); tfree(g->off); tfree(g->from); tfree(g->to); tfree(g->name);
    tfree(g->flags); tfree(g->rev); tfree(g->len); tfree(g->sec); tfree(g->van); tfree(g->goff); tfree(g->pts);
    tfree(g->noff); tfree(g->names); tfree(g->cell_off); tfree(g->cell_arc);
}

const char *net_name(const Net *g, int a) { return g->names + g->noff[g->name[a]]; }

/* ======================= konumu sokağa oturtma ======================= */
static void try_arc(const Net *g, int a, double lat, double lon, Snap *best) {
    double kx = cos(lat * RAD) * 111194.93, ky = 111194.93, acc = 0;
    for (int k = g->goff[a]; k + 1 < g->goff[a + 1]; k++) {
        const int *p = g->pts + 2 * k;
        double y0 = (p[0] / 1e6 - lat) * ky, x0 = (p[1] / 1e6 - lon) * kx;
        double y1 = (p[2] / 1e6 - lat) * ky, x1 = (p[3] / 1e6 - lon) * kx;
        double dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy, L = sqrt(L2);
        double u = L2 > 0 ? -(x0 * dx + y0 * dy) / L2 : 0;
        u = u < 0 ? 0 : (u > 1 ? 1 : u);
        double d = hypot(x0 + u * dx, y0 + u * dy);
        if (d < best->dist) {
            best->dist = d;
            best->arc = a;
            best->t = MIN(1.0, (acc + u * L) / g->len[a]);
            best->lat = lat + (y0 + u * dy) / ky;
            best->lon = lon + (x0 + u * dx) / kx;
        }
        acc += L;
    }
}

Snap net_snap_linear(const Net *g, double lat, double lon, int avoid) {
    Snap s = {-1, 0, lat, lon, INF_D};
    for (int a = 0; a < g->m; a++)
        if (!(g->flags[a] & avoid) && !(g->rev[a] >= 0 && g->rev[a] < a)) try_arc(g, a, lat, lon, &s);
    return s;
}

Snap net_snap(const Net *g, double lat, double lon, int avoid) {
    Snap s = {-1, 0, lat, lon, INF_D};
    int r = row_of(g, lat), c = col_of(g, lon), far = MAX(g->gr, g->gc);
    double cell_m = CELL * 111194.93 * cos(lat * RAD); /* hücrenin dar kenarı */
    for (int ring = 0; ring <= far; ring++) {
        /* bu halkadaki her şey en az (ring-1) hücre uzakta */
        if (s.arc >= 0 && (ring - 1) * cell_m > s.dist) break;
        for (int i = r - ring; i <= r + ring; i++) {
            if (i < 0 || i >= g->gr) continue;
            int step = (i == r - ring || i == r + ring || !ring) ? 1 : 2 * ring;
            for (int j = c - ring; j <= c + ring; j += step) {
                if (j < 0 || j >= g->gc) continue;
                int id = i * g->gc + j;
                for (int k = g->cell_off[id]; k < g->cell_off[id + 1]; k++)
                    if (!(g->flags[g->cell_arc[k]] & avoid)) try_arc(g, g->cell_arc[k], lat, lon, &s);
            }
        }
    }
    return s;
}

/* ======================= ikili yığın ======================= */
void heap_init(MinHeap *h, int n) {
    h->heap = (int *)tmalloc((size_t)n * sizeof(int));
    h->pos = (int *)tmalloc((size_t)n * sizeof(int));
    h->key = (double *)tmalloc((size_t)n * sizeof(double));
    memset(h->pos, 0xff, (size_t)n * sizeof(int)); /* -1: hiç eklenmedi, -2: çıkarıldı */
    h->size = 0;
}
void heap_free(MinHeap *h) { tfree(h->heap); tfree(h->pos); tfree(h->key); }

static void sift_up(MinHeap *h, int i) {
    int v = h->heap[i];
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h->key[h->heap[p]] <= h->key[v]) break;
        h->heap[i] = h->heap[p];
        h->pos[h->heap[i]] = i;
        i = p;
    }
    h->heap[i] = v;
    h->pos[v] = i;
}
static void sift_down(MinHeap *h, int i) {
    int v = h->heap[i];
    for (;;) {
        int c = 2 * i + 1;
        if (c >= h->size) break;
        if (c + 1 < h->size && h->key[h->heap[c + 1]] < h->key[h->heap[c]]) c++;
        if (h->key[h->heap[c]] >= h->key[v]) break;
        h->heap[i] = h->heap[c];
        h->pos[h->heap[i]] = i;
        i = c;
    }
    h->heap[i] = v;
    h->pos[v] = i;
}
void heap_push(MinHeap *h, int v, double k) {
    if (h->pos[v] >= 0) {
        if (k >= h->key[v]) return;
        h->key[v] = k;
        sift_up(h, h->pos[v]);
        return;
    }
    h->key[v] = k;
    h->heap[h->size] = v;
    sift_up(h, h->size++);
}
int heap_pop(MinHeap *h) {
    int top = h->heap[0];
    h->pos[top] = -2;
    if (--h->size > 0) {
        h->heap[0] = h->heap[h->size];
        sift_down(h, 0);
    }
    return top;
}

/* ======================= en kısa yol ======================= */
/* Nokta bir sokağın ortasında olabilir: kaynaktan iki uca, iki uçtan hedefe kısmi yay vardır. */
typedef struct { int node, arc; double c; } End;

static int seeds_of(const Net *g, const float *w, Snap s, End e[2]) {
    int a = s.arc, b = g->rev[a];
    e[0] = (End){g->to[a], a, (1 - s.t) * w[a]};
    if (b < 0) return 1;
    e[1] = (End){g->to[b], b, s.t * w[b]};
    return 2;
}
static int goals_of(const Net *g, const float *w, Snap t, End e[2]) {
    int a = t.arc, b = g->rev[a];
    e[0] = (End){g->from[a], a, t.t * w[a]};
    if (b < 0) return 1;
    e[1] = (End){g->from[b], b, (1 - t.t) * w[b]};
    return 2;
}
/* İki nokta aynı sokaktaysa kavşağa çıkmadan doğrudan gidiş; yoksa INF */
static double direct(const Net *g, const float *w, Snap s, Snap t, int *arc) {
    if (s.arc != t.arc) return INF_D;
    if (t.t >= s.t) { *arc = s.arc; return (t.t - s.t) * w[s.arc]; }
    int b = g->rev[s.arc];
    if (b < 0) return INF_D;
    *arc = b;
    return (s.t - t.t) * w[b];
}

void path_free(Path *p) { tfree(p->arcs); p->arcs = NULL; p->n = 0; }

void shortest_path(const Net *g, const float *w, Snap s, Snap t, double vmax, Path *out) {
    End S[2], T[2];
    int ns = seeds_of(g, w, s, S), nt = goals_of(g, w, t, T), dir_arc = -1, goal = -1;
    memset(out, 0, sizeof *out);
    double best = direct(g, w, s, t, &dir_arc);
    /* Sezgisel: düzlemsel kuş uçuşu / vmax. Trigonometri yerine tek karekök gerekir. Ankara
     * ölçeğinde düzlem hatası %0,3'ün altında; 0.995 payı alt sınır olmasını garanti eder. */
    double hk = vmax > 0 ? 0.995 / vmax : 0, ky = 6371000.0 * RAD, kx = ky * cos(t.lat * RAD);
#define HEUR(v) (hk > 0 ? hk * sqrt((g->lat[v] - t.lat) * ky * (g->lat[v] - t.lat) * ky + \
                                    (g->lon[v] - t.lon) * kx * (g->lon[v] - t.lon) * kx) : 0)
    MinHeap h;
    heap_init(&h, g->n);
    double *d = (double *)tmalloc((size_t)g->n * sizeof(double));
    int *prev = (int *)tmalloc((size_t)g->n * sizeof(int)); /* düğüme giren yay */
    for (int i = 0; i < g->n; i++) { d[i] = INF_D; prev[i] = -1; }
    for (int i = 0; i < ns; i++)
        if (S[i].c < d[S[i].node]) {
            d[S[i].node] = S[i].c;
            heap_push(&h, S[i].node, S[i].c + HEUR(S[i].node));
        }
    while (h.size) {
        if (h.key[h.heap[0]] >= best) break; /* kalan hiçbir yol daha iyi olamaz */
        int u = heap_pop(&h);
        out->settled++;
        for (int i = 0; i < nt; i++)
            if (T[i].node == u && d[u] + T[i].c < best) { best = d[u] + T[i].c; goal = i; }
        for (int a = g->off[u]; a < g->off[u + 1]; a++) {
            int v = g->to[a];
            double nd = d[u] + w[a];
            if (nd < d[v] && h.pos[v] != -2) {
                d[v] = nd;
                prev[v] = a;
                heap_push(&h, v, nd + HEUR(v));
            }
        }
    }
#undef HEUR
    out->cost = best;
    if (goal >= 0) {
        int n = 2, v = T[goal].node;
        for (int x = v; prev[x] >= 0; x = g->from[prev[x]]) n++;
        out->arcs = (int *)tmalloc((size_t)n * sizeof(int));
        out->n = n;
        out->arcs[n - 1] = T[goal].arc;
        for (int k = n - 2; k >= 1; k--) { out->arcs[k] = prev[v]; v = g->from[prev[v]]; }
        int si = (ns == 2 && S[1].node == v && (S[0].node != v || S[1].c < S[0].c)) ? 1 : 0;
        out->arcs[0] = S[si].arc;
        out->t0 = si ? 1 - s.t : s.t;
        out->t1 = goal ? 1 - t.t : t.t;
    } else if (best < INF_D) {
        out->arcs = (int *)tmalloc(sizeof(int));
        out->n = 1;
        out->arcs[0] = dir_arc;
        int r = dir_arc != s.arc;
        out->t0 = r ? 1 - s.t : s.t;
        out->t1 = r ? 1 - t.t : t.t;
    }
    tfree(d); tfree(prev);
    heap_free(&h);
}

long long one_to_many(const Net *g, const float *w, Snap s, const Snap *t, int nt, float *out) {
    MinHeap h;
    heap_init(&h, g->n);
    double *d = (double *)tmalloc((size_t)g->n * sizeof(double));
    char *want = (char *)tcalloc((size_t)g->n, 1);
    int left = 0;
    long long settled = 0;
    End e[2];
    for (int i = 0; i < g->n; i++) d[i] = INF_D;
    for (int i = 0; i < nt; i++)
        for (int k = goals_of(g, w, t[i], e) - 1; k >= 0; k--)
            if (!want[e[k].node]) { want[e[k].node] = 1; left++; }
    for (int k = seeds_of(g, w, s, e) - 1; k >= 0; k--)
        if (e[k].c < d[e[k].node]) { d[e[k].node] = e[k].c; heap_push(&h, e[k].node, e[k].c); }
    while (h.size && left) {
        int u = heap_pop(&h);
        settled++;
        left -= want[u];
        for (int a = g->off[u]; a < g->off[u + 1]; a++) {
            int v = g->to[a];
            double nd = d[u] + w[a];
            if (nd < d[v] && h.pos[v] != -2) { d[v] = nd; heap_push(&h, v, nd); }
        }
    }
    for (int i = 0; i < nt; i++) {
        int x;
        double b = direct(g, w, s, t[i], &x);
        for (int k = goals_of(g, w, t[i], e) - 1; k >= 0; k--) b = MIN(b, d[e[k].node] + e[k].c);
        out[i] = b < INF_D ? (float)b : INF_F;
    }
    tfree(d); tfree(want);
    heap_free(&h);
    return settled;
}
