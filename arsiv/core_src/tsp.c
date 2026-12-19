/*
 * tsp.c - Seçilmiş scooter kümesi için ziyaret sırası (TSP) yöntemleri.
 * Depo (durak 0) turun hem başı hem sonudur.
 */
#include <string.h>

#include "graph.h"
#include "planner.h"

double tour_length(const Problem *p, const int *order, int n) {
    if (n == 0) return 0;
    double d = pdist(p, 0, order[0]);
    for (int i = 0; i + 1 < n; i++) d += pdist(p, order[i], order[i + 1]);
    return d + pdist(p, order[n - 1], 0);
}

/* ---------- Greedy Nearest Neighbor: O(n^2) ---------- */
double tsp_nearest_neighbor(const Problem *p, const int *set, int n, int *out) {
    char *used = (char *)tcalloc((size_t)n, 1);
    int cur = 0;
    for (int step = 0; step < n; step++) {
        int best = -1;
        float bd = INF_F;
        for (int i = 0; i < n; i++)
            if (!used[i]) {
                float d = pdist(p, cur, set[i]);
                if (d < bd) { bd = d; best = i; }
            }
        used[best] = 1;
        out[step] = set[best];
        cur = set[best];
    }
    tfree(used);
    return tour_length(p, out, n);
}

/* MST ön-sıra (preorder) gezintisi: metrik TSP için 2-yaklaşım */
static void mst_preorder(int n1, const int *parent, int *order_local) {
    /* n1 = n+1 düğüm (0 = depo). Çocuk listeleri ve yinelemeli DFS. */
    int *head = (int *)tmalloc((size_t)n1 * sizeof(int));
    int *next = (int *)tmalloc((size_t)n1 * sizeof(int));
    int *stack = (int *)tmalloc((size_t)n1 * sizeof(int));
    for (int i = 0; i < n1; i++) head[i] = -1;
    for (int v = n1 - 1; v >= 1; v--) {
        next[v] = head[parent[v]];
        head[parent[v]] = v;
    }
    int top = 0, k = 0;
    stack[top++] = 0;
    while (top) {
        int u = stack[--top];
        if (u != 0) order_local[k++] = u;
        /* çocukları ters sırada yığına at => orijinal sırada ziyaret */
        int cnt = 0;
        for (int c = head[u]; c >= 0; c = next[c]) cnt++;
        int base = top;
        for (int c = head[u]; c >= 0; c = next[c]) stack[top++] = c;
        /* ters çevir */
        for (int i = 0; i < cnt / 2; i++) {
            int t = stack[base + i];
            stack[base + i] = stack[top - 1 - i];
            stack[top - 1 - i] = t;
        }
    }
    tfree(head);
    tfree(next);
    tfree(stack);
}

/* ---------- MST (Prim, yoğun graf O(n^2)) + preorder ---------- */
double tsp_mst_prim(const Problem *p, const int *set, int n, int *out) {
    int n1 = n + 1;
    /* yerel 0 = depo, yerel i = set[i-1] */
    double *key = (double *)tmalloc((size_t)n1 * sizeof(double));
    int *parent = (int *)tmalloc((size_t)n1 * sizeof(int));
    char *in = (char *)tcalloc((size_t)n1, 1);
    for (int i = 0; i < n1; i++) { key[i] = INF_D; parent[i] = 0; }
    key[0] = 0;
    for (int it = 0; it < n1; it++) {
        int u = -1;
        for (int i = 0; i < n1; i++)
            if (!in[i] && (u < 0 || key[i] < key[u])) u = i;
        in[u] = 1;
        int su = u ? set[u - 1] : 0;
        for (int v = 0; v < n1; v++)
            if (!in[v]) {
                double d = pdist(p, su, v ? set[v - 1] : 0);
                if (d < key[v]) { key[v] = d; parent[v] = u; }
            }
    }
    int *ol = (int *)tmalloc((size_t)n1 * sizeof(int));
    mst_preorder(n1, parent, ol);
    for (int i = 0; i < n; i++) out[i] = set[ol[i] - 1];
    tfree(ol);
    tfree(key);
    tfree(parent);
    tfree(in);
    return tour_length(p, out, n);
}

/* ---------- MST (Kruskal + Union-Find, O(n^2 log n)) + preorder ---------- */
double tsp_mst_kruskal(const Problem *p, const int *set, int n, int *out) {
    int n1 = n + 1;
    int m = n1 * (n1 - 1) / 2;
    Edge *e = (Edge *)tmalloc((size_t)(m > 0 ? m : 1) * sizeof(Edge));
    int k = 0;
    for (int i = 0; i < n1; i++)
        for (int j = i + 1; j < n1; j++)
            e[k++] = (Edge){i, j, pdist(p, i ? set[i - 1] : 0, j ? set[j - 1] : 0)};
    edge_merge_sort(e, m);
    UnionFind uf;
    uf_init(&uf, n1);
    /* komşuluk listesi */
    int *head = (int *)tmalloc((size_t)n1 * sizeof(int));
    int *nxt = (int *)tmalloc((size_t)(2 * n1) * sizeof(int));
    int *to = (int *)tmalloc((size_t)(2 * n1) * sizeof(int));
    for (int i = 0; i < n1; i++) head[i] = -1;
    int ec = 0, taken = 0;
    for (int i = 0; i < m && taken < n1 - 1; i++)
        if (uf_union(&uf, e[i].u, e[i].v)) {
            to[ec] = e[i].v; nxt[ec] = head[e[i].u]; head[e[i].u] = ec++;
            to[ec] = e[i].u; nxt[ec] = head[e[i].v]; head[e[i].v] = ec++;
            taken++;
        }
    /* depodan köklenmiş parent dizisi (BFS) */
    int *parent = (int *)tmalloc((size_t)n1 * sizeof(int));
    int *q = (int *)tmalloc((size_t)n1 * sizeof(int));
    for (int i = 0; i < n1; i++) parent[i] = -1;
    parent[0] = 0;
    int h = 0, t = 0;
    q[t++] = 0;
    while (h < t) {
        int u = q[h++];
        for (int c = head[u]; c >= 0; c = nxt[c])
            if (parent[to[c]] < 0) { parent[to[c]] = u; q[t++] = to[c]; }
    }
    int *ol = (int *)tmalloc((size_t)n1 * sizeof(int));
    mst_preorder(n1, parent, ol);
    for (int i = 0; i < n; i++) out[i] = set[ol[i] - 1];
    tfree(ol); tfree(parent); tfree(q); tfree(head); tfree(nxt); tfree(to); tfree(e);
    uf_free(&uf);
    return tour_length(p, out, n);
}

/* ---------- 2-opt yerel iyileştirme: iyileşme kalmayana kadar, tur başına O(n^2) ---------- */
double tsp_two_opt(const Problem *p, int *ord, int n) {
    if (n < 3) return tour_length(p, ord, n);
    int improved = 1, rounds = 0;
    while (improved && rounds < 200) {
        improved = 0;
        rounds++;
        for (int i = -1; i < n - 1; i++) {
            int a = i < 0 ? 0 : ord[i];
            int b = ord[i + 1];
            for (int j = i + 2; j < n; j++) {
                int c = ord[j];
                int d = (j + 1 < n) ? ord[j + 1] : 0;
                double delta = pdist(p, a, c) + pdist(p, b, d) - pdist(p, a, b) - pdist(p, c, d);
                if (delta < -1e-3) {
                    for (int x = i + 1, y = j; x < y; x++, y--) {
                        int tmp = ord[x]; ord[x] = ord[y]; ord[y] = tmp;
                    }
                    improved = 1;
                    b = ord[i + 1];
                }
            }
        }
    }
    return tour_length(p, ord, n);
}

/* ---------- Held-Karp DP: O(n^2 · 2^n) zaman, O(n · 2^n) bellek — KESİN ---------- */
double tsp_held_karp(const Problem *p, const int *set, int n, int *out) {
    if (n == 0) return 0;
    if (n > 20) die("Held-Karp icin n <= 20 olmali");
    size_t S = (size_t)1 << n;
    float *dp = (float *)tmalloc(S * n * sizeof(float));
    signed char *par = (signed char *)tmalloc(S * n);
    for (size_t i = 0; i < S * n; i++) dp[i] = INF_F;
    float *d = (float *)tmalloc((size_t)n * n * sizeof(float));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) d[i * n + j] = pdist(p, set[i], set[j]);
    for (int j = 0; j < n; j++) {
        dp[((size_t)1 << j) * n + j] = pdist(p, 0, set[j]);
        par[((size_t)1 << j) * n + j] = -1;
    }
    for (size_t mask = 1; mask < S; mask++)
        for (int j = 0; j < n; j++) {
            float cur = dp[mask * n + j];
            if (!(mask >> j & 1) || cur >= INF_F) continue;
            for (int k = 0; k < n; k++) {
                if (mask >> k & 1) continue;
                size_t nm = mask | ((size_t)1 << k);
                float nd = cur + d[j * n + k];
                if (nd < dp[nm * n + k]) {
                    dp[nm * n + k] = nd;
                    par[nm * n + k] = (signed char)j;
                }
            }
        }
    size_t full = S - 1;
    int last = 0;
    float best = INF_F;
    for (int j = 0; j < n; j++) {
        float v = dp[full * n + j] + pdist(p, set[j], 0);
        if (v < best) { best = v; last = j; }
    }
    size_t mask = full;
    for (int pos = n - 1; pos >= 0; pos--) {
        out[pos] = set[last];
        int pj = par[mask * n + last];
        mask &= ~((size_t)1 << last);
        last = pj;
    }
    tfree(d);
    tfree(dp);
    tfree(par);
    return best;
}

/* ---------- Branch and Bound (geri izleme + alt sınır): en kötü O(n!) ---------- */
typedef struct {
    const Problem *p;
    const int *set;
    int n;
    float *d;        /* (n+1)x(n+1), 0 = depo */
    float *min_out;  /* her düğümden en küçük çıkış kenarı */
    int *cur, *best;
    char *used;
    double best_len;
    long long nodes, limit;
} TspBB;

static void tsp_bb_rec(TspBB *b, int depth, int last, double len, double rest_lb) {
    b->nodes++;
    if (b->nodes > b->limit) return;
    if (depth == b->n) {
        double total = len + b->d[last * (b->n + 1) + 0];
        if (total < b->best_len) {
            b->best_len = total;
            memcpy(b->best, b->cur, (size_t)b->n * sizeof(int));
        }
        return;
    }
    /* alt sınır: şimdiki uzunluk + ziyaret edilmemiş her düğümün en ucuz çıkışı + son düğümün çıkışı */
    if (len + rest_lb + b->min_out[last] >= b->best_len) return;
    for (int i = 1; i <= b->n; i++) {
        if (b->used[i]) continue;
        double nl = len + b->d[last * (b->n + 1) + i];
        if (nl >= b->best_len) continue;
        b->used[i] = 1;
        b->cur[depth] = i;
        tsp_bb_rec(b, depth + 1, i, nl, rest_lb - b->min_out[i]);
        b->used[i] = 0;
    }
}

double tsp_branch_bound(const Problem *p, const int *set, int n, int *out, long long *nodes) {
    if (n == 0) return 0;
    TspBB b;
    int n1 = n + 1;
    b.p = p; b.set = set; b.n = n;
    b.d = (float *)tmalloc((size_t)n1 * n1 * sizeof(float));
    b.min_out = (float *)tmalloc((size_t)n1 * sizeof(float));
    for (int i = 0; i < n1; i++) {
        b.min_out[i] = INF_F;
        for (int j = 0; j < n1; j++) {
            b.d[i * n1 + j] = pdist(p, i ? set[i - 1] : 0, j ? set[j - 1] : 0);
            if (i != j && b.d[i * n1 + j] < b.min_out[i]) b.min_out[i] = b.d[i * n1 + j];
        }
    }
    b.cur = (int *)tmalloc((size_t)n * sizeof(int));
    b.best = (int *)tmalloc((size_t)n * sizeof(int));
    b.used = (char *)tcalloc((size_t)n1, 1);
    /* başlangıç üst sınırı: NN + 2-opt */
    int *init = (int *)tmalloc((size_t)n * sizeof(int));
    tsp_nearest_neighbor(p, set, n, init);
    b.best_len = tsp_two_opt(p, init, n) + 1e-3;
    for (int i = 0; i < n; i++) /* set değerlerini yerel indekse çevir */
        for (int j = 0; j < n; j++)
            if (set[j] == init[i]) { b.best[i] = j + 1; break; }
    double rest = 0;
    for (int i = 1; i < n1; i++) rest += b.min_out[i];
    b.nodes = 0;
    b.limit = 200000000LL;
    tsp_bb_rec(&b, 0, 0, 0, rest);
    for (int i = 0; i < n; i++) out[i] = set[b.best[i] - 1];
    if (nodes) *nodes = b.nodes;
    double res = tour_length(p, out, n);
    tfree(init); tfree(b.d); tfree(b.min_out); tfree(b.cur); tfree(b.best); tfree(b.used);
    return res;
}
