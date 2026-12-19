#include "graph.h"

#include <math.h>
#include <string.h>

#define DEG2RAD (3.14159265358979323846 / 180.0)

double haversine_m(double lat1, double lon1, double lat2, double lon2) {
    double dlat = (lat2 - lat1) * DEG2RAD, dlon = (lon2 - lon1) * DEG2RAD;
    double a = sin(dlat / 2) * sin(dlat / 2) +
               cos(lat1 * DEG2RAD) * cos(lat2 * DEG2RAD) * sin(dlon / 2) * sin(dlon / 2);
    return 2.0 * 6371000.0 * asin(sqrt(a));
}

/* ======================= İndeksli min-yığın ======================= */
void heap_init(MinHeap *h, int n) {
    h->heap = (int *)tmalloc((size_t)n * sizeof(int));
    h->pos = (int *)tmalloc((size_t)n * sizeof(int));
    h->key = (double *)tmalloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) h->pos[i] = -1;
    h->size = 0;
    h->cap = n;
}
void heap_free(MinHeap *h) {
    tfree(h->heap);
    tfree(h->pos);
    tfree(h->key);
}
int heap_empty(const MinHeap *h) { return h->size == 0; }

static void heap_up(MinHeap *h, int i) {
    int v = h->heap[i];
    double k = h->key[v];
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h->key[h->heap[p]] <= k) break;
        h->heap[i] = h->heap[p];
        h->pos[h->heap[i]] = i;
        i = p;
    }
    h->heap[i] = v;
    h->pos[v] = i;
}
static void heap_down(MinHeap *h, int i) {
    int v = h->heap[i];
    double k = h->key[v];
    for (;;) {
        int c = 2 * i + 1;
        if (c >= h->size) break;
        if (c + 1 < h->size && h->key[h->heap[c + 1]] < h->key[h->heap[c]]) c++;
        if (h->key[h->heap[c]] >= k) break;
        h->heap[i] = h->heap[c];
        h->pos[h->heap[i]] = i;
        i = c;
    }
    h->heap[i] = v;
    h->pos[v] = i;
}
void heap_push_or_decrease(MinHeap *h, int v, double k) {
    if (h->pos[v] >= 0) {
        if (k < h->key[v]) {
            h->key[v] = k;
            heap_up(h, h->pos[v]);
        }
        return;
    }
    h->key[v] = k;
    h->heap[h->size] = v;
    h->pos[v] = h->size;
    h->size++;
    heap_up(h, h->size - 1);
}
int heap_pop(MinHeap *h) {
    int top = h->heap[0];
    h->pos[top] = -2; /* çıkarıldı */
    h->size--;
    if (h->size > 0) {
        h->heap[0] = h->heap[h->size];
        h->pos[h->heap[0]] = 0;
        heap_down(h, 0);
    }
    return top;
}

/* ======================= Union-Find ======================= */
void uf_init(UnionFind *u, int n) {
    u->n = n;
    u->parent = (int *)tmalloc((size_t)n * sizeof(int));
    u->rank = (int *)tcalloc((size_t)n, sizeof(int));
    for (int i = 0; i < n; i++) u->parent[i] = i;
}
void uf_free(UnionFind *u) {
    tfree(u->parent);
    tfree(u->rank);
}
int uf_find(UnionFind *u, int x) {
    int r = x;
    while (u->parent[r] != r) r = u->parent[r];
    while (u->parent[x] != r) { /* yol sıkıştırma */
        int nx = u->parent[x];
        u->parent[x] = r;
        x = nx;
    }
    return r;
}
int uf_union(UnionFind *u, int a, int b) {
    a = uf_find(u, a);
    b = uf_find(u, b);
    if (a == b) return 0;
    if (u->rank[a] < u->rank[b]) { int t = a; a = b; b = t; }
    u->parent[b] = a;
    if (u->rank[a] == u->rank[b]) u->rank[a]++;
    return 1;
}

/* ======================= Şehir ızgarası ======================= */
void graph_build_grid(Graph *g, const GridSpec *sp) {
    Rng rng;
    rng_seed(&rng, sp->seed);
    int R = sp->rows, C = sp->cols, n = R * C;
    memset(g, 0, sizeof(*g));
    g->n = n;
    g->rows = R;
    g->cols = C;
    g->lat = (double *)tmalloc((size_t)n * sizeof(double));
    g->lon = (double *)tmalloc((size_t)n * sizeof(double));
    g->elev = (double *)tmalloc((size_t)n * sizeof(double));

    double dlat = sp->spacing_m / 111320.0;
    double dlon = sp->spacing_m / (111320.0 * cos(sp->lat0 * DEG2RAD));

    /* tepeler: yükseklik modeli (enerji/Bellman-Ford için) */
    int hills = 4;
    double hx[4], hy[4], hh[4], hs[4];
    for (int k = 0; k < hills; k++) {
        hx[k] = rng_double(&rng) * C;
        hy[k] = rng_double(&rng) * R;
        hh[k] = 20 + rng_double(&rng) * 45;
        hs[k] = 2.0 + rng_double(&rng) * 3.0;
    }
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            int i = r * C + c;
            g->lat[i] = sp->lat0 + r * dlat + (rng_double(&rng) - 0.5) * 0.3 * dlat;
            g->lon[i] = sp->lon0 + c * dlon + (rng_double(&rng) - 0.5) * 0.3 * dlon;
            double e = 5;
            for (int k = 0; k < hills; k++) {
                double dx = c - hx[k], dy = r - hy[k];
                e += hh[k] * exp(-(dx * dx + dy * dy) / (2 * hs[k] * hs[k]));
            }
            g->elev[i] = e;
        }

    /* aday kenarlar */
    int maxe = n * 4;
    Edge *cand = (Edge *)tmalloc((size_t)maxe * sizeof(Edge));
    char *keep = (char *)tmalloc((size_t)maxe);
    int ne = 0;
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            int i = r * C + c;
            if (c + 1 < C) cand[ne++] = (Edge){i, i + 1, 0};
            if (r + 1 < R) cand[ne++] = (Edge){i, i + C, 0};
            if (r + 1 < R && c + 1 < C && rng_double(&rng) < sp->diag_prob) cand[ne++] = (Edge){i, i + C + 1, 0};
            if (r + 1 < R && c > 0 && rng_double(&rng) < sp->diag_prob * 0.5) cand[ne++] = (Edge){i, i + C - 1, 0};
        }
    UnionFind uf;
    uf_init(&uf, n);
    for (int k = 0; k < ne; k++) {
        keep[k] = rng_double(&rng) >= sp->remove_prob;
        if (keep[k]) uf_union(&uf, cand[k].u, cand[k].v);
    }
    /* bağlantılılığı garanti et: kapalı sokakları gerekiyorsa geri aç */
    for (int k = 0; k < ne; k++)
        if (!keep[k] && uf_union(&uf, cand[k].u, cand[k].v)) keep[k] = 1;
    uf_free(&uf);

    int cnt = 0;
    for (int k = 0; k < ne; k++) cnt += keep[k];
    g->ne = cnt;
    g->edges = (Edge *)tmalloc((size_t)cnt * sizeof(Edge));
    cnt = 0;
    for (int k = 0; k < ne; k++)
        if (keep[k]) {
            Edge e = cand[k];
            double base = haversine_m(g->lat[e.u], g->lon[e.u], g->lat[e.v], g->lon[e.v]);
            e.w = (float)(base * (1.0 + 0.15 * rng_double(&rng))); /* sokak kıvrımı */
            g->edges[cnt++] = e;
        }
    tfree(cand);
    tfree(keep);

    /* CSR */
    g->off = (int *)tcalloc((size_t)n + 1, sizeof(int));
    for (int k = 0; k < g->ne; k++) {
        g->off[g->edges[k].u + 1]++;
        g->off[g->edges[k].v + 1]++;
    }
    for (int i = 0; i < n; i++) g->off[i + 1] += g->off[i];
    g->m = g->off[n];
    g->arc = (Arc *)tmalloc((size_t)g->m * sizeof(Arc));
    int *fill = (int *)tmalloc((size_t)n * sizeof(int));
    memcpy(fill, g->off, (size_t)n * sizeof(int));
    const double K_WH = 0.20, CLIMB = 5.45, REGEN = 3.27; /* 2 tonluk elektrikli servis aracı */
    for (int k = 0; k < g->ne; k++) {
        Edge e = g->edges[k];
        for (int dir = 0; dir < 2; dir++) {
            int a = dir ? e.v : e.u, b = dir ? e.u : e.v;
            double dh = g->elev[b] - g->elev[a];
            double en = K_WH * e.w + (dh > 0 ? CLIMB * dh : REGEN * dh);
            g->arc[fill[a]++] = (Arc){b, e.w, (float)en};
        }
    }
    tfree(fill);
}

void graph_free(Graph *g) {
    tfree(g->lat);
    tfree(g->lon);
    tfree(g->elev);
    tfree(g->off);
    tfree(g->arc);
    tfree(g->edges);
    memset(g, 0, sizeof(*g));
}

int graph_nearest_node(const Graph *g, double lat, double lon) {
    int best = 0;
    double bd = INF_D;
    for (int i = 0; i < g->n; i++) {
        double d = haversine_m(lat, lon, g->lat[i], g->lon[i]);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ======================= Dijkstra: O((V+E) log V) ======================= */
void dijkstra(const Graph *g, int src, int target, float *dist, int *prev, PathStats *ps) {
    MinHeap h;
    heap_init(&h, g->n);
    for (int i = 0; i < g->n; i++) {
        dist[i] = INF_F;
        if (prev) prev[i] = -1;
    }
    dist[src] = 0;
    heap_push_or_decrease(&h, src, 0);
    while (!heap_empty(&h)) {
        int u = heap_pop(&h);
        if (ps) ps->settled++;
        if (u == target) break;
        for (int k = g->off[u]; k < g->off[u + 1]; k++) {
            int v = g->arc[k].to;
            float nd = dist[u] + g->arc[k].w;
            if (nd < dist[v] && h.pos[v] != -2) {
                dist[v] = nd;
                if (prev) prev[v] = u;
                heap_push_or_decrease(&h, v, nd);
                if (ps) ps->relaxed++;
            }
        }
    }
    heap_free(&h);
}

/* ======================= A*: hedefe yönelik, h = kuş uçuşu (kabul edilebilir) ======================= */
double astar(const Graph *g, int src, int target, int *prev, PathStats *ps) {
    MinHeap h;
    heap_init(&h, g->n);
    double *gs = (double *)tmalloc((size_t)g->n * sizeof(double));
    for (int i = 0; i < g->n; i++) {
        gs[i] = INF_D;
        if (prev) prev[i] = -1;
    }
    double tl = g->lat[target], tn = g->lon[target];
    gs[src] = 0;
    heap_push_or_decrease(&h, src, haversine_m(g->lat[src], g->lon[src], tl, tn));
    double result = INF_D;
    while (!heap_empty(&h)) {
        int u = heap_pop(&h);
        if (ps) ps->settled++;
        if (u == target) {
            result = gs[u];
            break;
        }
        for (int k = g->off[u]; k < g->off[u + 1]; k++) {
            int v = g->arc[k].to;
            double nd = gs[u] + g->arc[k].w;
            if (nd < gs[v] && h.pos[v] != -2) {
                gs[v] = nd;
                if (prev) prev[v] = u;
                heap_push_or_decrease(&h, v, nd + haversine_m(g->lat[v], g->lon[v], tl, tn));
                if (ps) ps->relaxed++;
            }
        }
    }
    tfree(gs);
    heap_free(&h);
    return result;
}

/* ======================= Bellman-Ford: O(V·E), negatif ağırlıklara izin verir ======================= */
int bellman_ford(const Graph *g, int src, int use_energy, double *dist, int *prev, PathStats *ps) {
    for (int i = 0; i < g->n; i++) {
        dist[i] = INF_D;
        if (prev) prev[i] = -1;
    }
    dist[src] = 0;
    for (int it = 0; it < g->n - 1; it++) {
        int changed = 0;
        for (int u = 0; u < g->n; u++) {
            if (dist[u] >= INF_D) continue;
            for (int k = g->off[u]; k < g->off[u + 1]; k++) {
                double w = use_energy ? g->arc[k].e : g->arc[k].w;
                int v = g->arc[k].to;
                if (dist[u] + w < dist[v] - 1e-9) {
                    dist[v] = dist[u] + w;
                    if (prev) prev[v] = u;
                    changed = 1;
                    if (ps) ps->relaxed++;
                }
            }
        }
        if (ps) ps->settled++; /* tur sayısı */
        if (!changed) return 1; /* erken çıkış */
    }
    /* negatif çevrim kontrolü */
    for (int u = 0; u < g->n; u++) {
        if (dist[u] >= INF_D) continue;
        for (int k = g->off[u]; k < g->off[u + 1]; k++) {
            double w = use_energy ? g->arc[k].e : g->arc[k].w;
            if (dist[u] + w < dist[g->arc[k].to] - 1e-9) return 0;
        }
    }
    return 1;
}

/* ======================= Floyd-Warshall: Θ(n^3) zaman, Θ(n^2) bellek ======================= */
void floyd_warshall(int n, float *W, int *next) {
    if (next)
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) next[i * n + j] = (W[i * n + j] < INF_F) ? j : -1;
    for (int k = 0; k < n; k++) {
        const float *rowk = W + (size_t)k * n;
        for (int i = 0; i < n; i++) {
            float dik = W[(size_t)i * n + k];
            if (dik >= INF_F) continue;
            float *rowi = W + (size_t)i * n;
            for (int j = 0; j < n; j++) {
                float nd = dik + rowk[j];
                if (nd < rowi[j]) {
                    rowi[j] = nd;
                    if (next) next[i * n + j] = next[i * n + k];
                }
            }
        }
    }
}

/* ======================= BFS / DFS ======================= */
int bfs(const Graph *g, int src, int *hops) {
    int *q = (int *)tmalloc((size_t)g->n * sizeof(int));
    for (int i = 0; i < g->n; i++) hops[i] = -1;
    int head = 0, tail = 0;
    q[tail++] = src;
    hops[src] = 0;
    while (head < tail) {
        int u = q[head++];
        for (int k = g->off[u]; k < g->off[u + 1]; k++) {
            int v = g->arc[k].to;
            if (hops[v] < 0) {
                hops[v] = hops[u] + 1;
                q[tail++] = v;
            }
        }
    }
    tfree(q);
    return tail;
}

int dfs_components(const Graph *g, int *comp) {
    int *stack = (int *)tmalloc((size_t)(g->m + 1) * sizeof(int));
    for (int i = 0; i < g->n; i++) comp[i] = -1;
    int nc = 0;
    for (int s = 0; s < g->n; s++) {
        if (comp[s] >= 0) continue;
        int top = 0;
        stack[top++] = s;
        comp[s] = nc;
        while (top > 0) {
            int u = stack[--top];
            for (int k = g->off[u]; k < g->off[u + 1]; k++) {
                int v = g->arc[k].to;
                if (comp[v] < 0) {
                    comp[v] = nc;
                    stack[top++] = v;
                }
            }
        }
        nc++;
    }
    tfree(stack);
    return nc;
}

/* ======================= MST ======================= */
static void edge_merge_rec(Edge *a, Edge *buf, int lo, int hi) {
    if (hi - lo < 1) return;
    int mid = (lo + hi) / 2;
    edge_merge_rec(a, buf, lo, mid);
    edge_merge_rec(a, buf, mid + 1, hi);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) buf[k++] = (a[j].w < a[i].w) ? a[j++] : a[i++];
    while (i <= mid) buf[k++] = a[i++];
    while (j <= hi) buf[k++] = a[j++];
    memcpy(a + lo, buf + lo, (size_t)(hi - lo + 1) * sizeof(Edge));
}
void edge_merge_sort(Edge *e, int n) {
    if (n < 2) return;
    Edge *buf = (Edge *)tmalloc((size_t)n * sizeof(Edge));
    edge_merge_rec(e, buf, 0, n - 1);
    tfree(buf);
}

/* Kruskal: O(E log E) — kenarlar sıralanır, Union-Find ile çevrim kontrolü */
double kruskal(const Graph *g, int *chosen, int *count) {
    Edge *e = (Edge *)tmalloc((size_t)g->ne * sizeof(Edge));
    int *idx = NULL;
    memcpy(e, g->edges, (size_t)g->ne * sizeof(Edge));
    edge_merge_sort(e, g->ne);
    UnionFind uf;
    uf_init(&uf, g->n);
    double total = 0;
    int c = 0;
    for (int k = 0; k < g->ne && c < g->n - 1; k++)
        if (uf_union(&uf, e[k].u, e[k].v)) {
            total += e[k].w;
            if (chosen) chosen[2 * c] = e[k].u, chosen[2 * c + 1] = e[k].v;
            c++;
        }
    if (count) *count = c;
    uf_free(&uf);
    tfree(e);
    (void)idx;
    return total;
}

/* Prim: O(E log V) — indeksli yığın */
double prim(const Graph *g, int *parent) {
    MinHeap h;
    heap_init(&h, g->n);
    double *key = (double *)tmalloc((size_t)g->n * sizeof(double));
    for (int i = 0; i < g->n; i++) {
        key[i] = INF_D;
        if (parent) parent[i] = -1;
    }
    key[0] = 0;
    heap_push_or_decrease(&h, 0, 0);
    double total = 0;
    while (!heap_empty(&h)) {
        int u = heap_pop(&h);
        total += key[u];
        for (int k = g->off[u]; k < g->off[u + 1]; k++) {
            int v = g->arc[k].to;
            if (h.pos[v] != -2 && g->arc[k].w < key[v]) {
                key[v] = g->arc[k].w;
                if (parent) parent[v] = u;
                heap_push_or_decrease(&h, v, key[v]);
            }
        }
    }
    tfree(key);
    heap_free(&h);
    return total;
}

/* ======================= Topolojik sıralama ======================= */
static void build_adj(int n, int m, const int *eu, const int *ev, int **off_out, int **adj_out) {
    int *off = (int *)tcalloc((size_t)n + 1, sizeof(int));
    int *adj = (int *)tmalloc((size_t)(m > 0 ? m : 1) * sizeof(int));
    for (int k = 0; k < m; k++) off[eu[k] + 1]++;
    for (int i = 0; i < n; i++) off[i + 1] += off[i];
    int *fill = (int *)tmalloc((size_t)n * sizeof(int));
    memcpy(fill, off, (size_t)n * sizeof(int));
    for (int k = 0; k < m; k++) adj[fill[eu[k]]++] = ev[k];
    tfree(fill);
    *off_out = off;
    *adj_out = adj;
}

int topo_kahn(int n, int m, const int *eu, const int *ev, int *order) {
    int *off, *adj;
    build_adj(n, m, eu, ev, &off, &adj);
    int *indeg = (int *)tcalloc((size_t)n, sizeof(int));
    for (int k = 0; k < m; k++) indeg[ev[k]]++;
    int head = 0, tail = 0;
    for (int i = 0; i < n; i++)
        if (!indeg[i]) order[tail++] = i;
    while (head < tail) {
        int u = order[head++];
        for (int k = off[u]; k < off[u + 1]; k++)
            if (--indeg[adj[k]] == 0) order[tail++] = adj[k];
    }
    tfree(indeg);
    tfree(off);
    tfree(adj);
    return tail == n;
}

int topo_dfs(int n, int m, const int *eu, const int *ev, int *order) {
    int *off, *adj;
    build_adj(n, m, eu, ev, &off, &adj);
    int *state = (int *)tcalloc((size_t)n, sizeof(int)); /* 0 beyaz, 1 gri, 2 siyah */
    int *stack = (int *)tmalloc((size_t)n * sizeof(int));
    int *it = (int *)tmalloc((size_t)n * sizeof(int));
    int pos = n, ok = 1;
    for (int s = 0; s < n && ok; s++) {
        if (state[s]) continue;
        int top = 0;
        stack[top++] = s;
        state[s] = 1;
        it[s] = off[s];
        while (top > 0 && ok) {
            int u = stack[top - 1];
            if (it[u] < off[u + 1]) {
                int v = adj[it[u]++];
                if (state[v] == 1) ok = 0; /* geri kenar => çevrim */
                else if (state[v] == 0) {
                    state[v] = 1;
                    it[v] = off[v];
                    stack[top++] = v;
                }
            } else {
                state[u] = 2;
                order[--pos] = u; /* bitiş sırasının tersi */
                top--;
            }
        }
    }
    tfree(state);
    tfree(stack);
    tfree(it);
    tfree(off);
    tfree(adj);
    return ok;
}

/* ======================= Maksimum akış ======================= */
static int ff_dfs(int n, const int *cap, int *flow, int u, int t, int pushed, char *vis) {
    if (u == t) return pushed;
    vis[u] = 1;
    for (int v = 0; v < n; v++) {
        int res = cap[u * n + v] - flow[u * n + v];
        if (!vis[v] && res > 0) {
            int d = ff_dfs(n, cap, flow, v, t, MIN(pushed, res), vis);
            if (d > 0) {
                flow[u * n + v] += d;
                flow[v * n + u] -= d;
                return d;
            }
        }
    }
    return 0;
}

/* Ford-Fulkerson (DFS ile artırma yolu): O(E · f*) */
int ford_fulkerson(int n, const int *cap, int s, int t, int *flow, int *aug) {
    memset(flow, 0, (size_t)n * n * sizeof(int));
    char *vis = (char *)tmalloc((size_t)n);
    int total = 0, a = 0;
    for (;;) {
        memset(vis, 0, (size_t)n);
        int d = ff_dfs(n, cap, flow, s, t, 1 << 30, vis);
        if (!d) break;
        total += d;
        a++;
    }
    tfree(vis);
    if (aug) *aug = a;
    return total;
}

/* Edmonds-Karp (BFS ile en kısa artırma yolu): O(V · E^2) */
int edmonds_karp(int n, const int *cap, int s, int t, int *flow, int *aug) {
    memset(flow, 0, (size_t)n * n * sizeof(int));
    int *par = (int *)tmalloc((size_t)n * sizeof(int));
    int *q = (int *)tmalloc((size_t)n * sizeof(int));
    int total = 0, a = 0;
    for (;;) {
        for (int i = 0; i < n; i++) par[i] = -1;
        par[s] = s;
        int head = 0, tail = 0;
        q[tail++] = s;
        while (head < tail && par[t] < 0) {
            int u = q[head++];
            for (int v = 0; v < n; v++)
                if (par[v] < 0 && cap[u * n + v] - flow[u * n + v] > 0) {
                    par[v] = u;
                    q[tail++] = v;
                }
        }
        if (par[t] < 0) break;
        int d = 1 << 30;
        for (int v = t; v != s; v = par[v]) d = MIN(d, cap[par[v] * n + v] - flow[par[v] * n + v]);
        for (int v = t; v != s; v = par[v]) {
            flow[par[v] * n + v] += d;
            flow[v * n + par[v]] -= d;
        }
        total += d;
        a++;
    }
    tfree(par);
    tfree(q);
    if (aug) *aug = a;
    return total;
}
