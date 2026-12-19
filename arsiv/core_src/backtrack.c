/*
 * backtrack.c - Geri izleme ve diğer yaklaşımlar: N-Queens, Sudoku, Graph Coloring,
 * Hamiltonian Path, Sliding Window, Two Pointers, Hashing.
 * (TSP / Branch & Bound: tsp.c ve planner.c; Binary Search on Answer: planner.c)
 */
#include <string.h>

#include "algos.h"

/* ---------- N-Queens: bitmask geri izleme, O(n!) üst sınır ---------- */
static long long nq_rec(int n, int row, unsigned cols, unsigned d1, unsigned d2, int *cur, int *first, int *found) {
    if (row == n) {
        if (!*found && first) { memcpy(first, cur, (size_t)n * sizeof(int)); *found = 1; }
        return 1;
    }
    long long cnt = 0;
    unsigned avail = ~(cols | d1 | d2) & ((1u << n) - 1);
    while (avail) {
        unsigned bit = avail & (~avail + 1);
        avail ^= bit;
        cur[row] = __builtin_ctz(bit);
        cnt += nq_rec(n, row + 1, cols | bit, (d1 | bit) << 1, (d2 | bit) >> 1, cur, first, found);
    }
    return cnt;
}
long long n_queens(int n, int *first) {
    int cur[32], found = 0;
    return nq_rec(n, 0, 0, 0, 0, cur, first, &found);
}

/* ---------- Sudoku: en az adaylı hücreyi seçen geri izleme ---------- */
static int sd_ok(const int *g, int cell, int v) {
    int r = cell / 9, c = cell % 9, br = r / 3 * 3, bc = c / 3 * 3;
    for (int k = 0; k < 9; k++) {
        if (g[r * 9 + k] == v || g[k * 9 + c] == v) return 0;
        if (g[(br + k / 3) * 9 + bc + k % 3] == v) return 0;
    }
    return 1;
}
static int sd_rec(int *g, long long *nodes) {
    (*nodes)++;
    int best = -1, bc = 10;
    for (int i = 0; i < 81; i++) {
        if (g[i]) continue;
        int c = 0;
        for (int v = 1; v <= 9; v++) c += sd_ok(g, i, v);
        if (c < bc) { bc = c; best = i; }
        if (c == 0) return 0;
    }
    if (best < 0) return 1;
    for (int v = 1; v <= 9; v++)
        if (sd_ok(g, best, v)) {
            g[best] = v;
            if (sd_rec(g, nodes)) return 1;
            g[best] = 0;
        }
    return 0;
}
int sudoku_solve(int *g, long long *nodes) {
    *nodes = 0;
    return sd_rec(g, nodes);
}

/* ---------- Graph Coloring ---------- */
static int gc_rec(int n, const char *adj, int *color, int v, int m, long long *nodes) {
    (*nodes)++;
    if (v == n) return 1;
    for (int c = 0; c < m; c++) {
        int ok = 1;
        for (int u = 0; u < n && ok; u++)
            if (adj[v * n + u] && color[u] == c) ok = 0;
        if (!ok) continue;
        color[v] = c;
        if (gc_rec(n, adj, color, v + 1, m, nodes)) return 1;
        color[v] = -1;
    }
    return 0;
}
/* en küçük m için m-renklendirme ara (kromatik sayı) */
int graph_color_backtrack(int n, const char *adj, int *color, long long *nodes) {
    *nodes = 0;
    for (int m = 1; m <= n; m++) {
        for (int i = 0; i < n; i++) color[i] = -1;
        if (gc_rec(n, adj, color, 0, m, nodes)) return m;
    }
    return n;
}
/* Welsh-Powell: dereceye göre azalan sırada en küçük uygun renk, O(n^2) */
int graph_color_greedy(int n, const char *adj, int *color) {
    double *deg = (double *)tmalloc((size_t)n * sizeof(double));
    int *ord = (int *)tmalloc((size_t)n * sizeof(int));
    char *usedc = (char *)tmalloc((size_t)n + 1);
    for (int i = 0; i < n; i++) {
        deg[i] = 0;
        for (int j = 0; j < n; j++) deg[i] += adj[i * n + j];
        color[i] = -1;
    }
    argsort_double(deg, n, ord, 1);
    int maxc = 0;
    for (int k = 0; k < n; k++) {
        int v = ord[k];
        memset(usedc, 0, (size_t)n + 1);
        for (int u = 0; u < n; u++)
            if (adj[v * n + u] && color[u] >= 0) usedc[color[u]] = 1;
        int c = 0;
        while (usedc[c]) c++;
        color[v] = c;
        maxc = MAX(maxc, c + 1);
    }
    tfree(deg); tfree(ord); tfree(usedc);
    return maxc;
}

/* ---------- Hamiltonian Path: geri izleme, O(n!) ---------- */
static int hp_rec(int n, const char *adj, int *path, char *vis, int depth, long long *nodes) {
    (*nodes)++;
    if (depth == n) return 1;
    int last = path[depth - 1];
    for (int v = 0; v < n; v++)
        if (!vis[v] && adj[last * n + v]) {
            vis[v] = 1;
            path[depth] = v;
            if (hp_rec(n, adj, path, vis, depth + 1, nodes)) return 1;
            vis[v] = 0;
        }
    return 0;
}
int hamiltonian_path(int n, const char *adj, int *path, long long *nodes) {
    char *vis = (char *)tcalloc((size_t)n, 1);
    *nodes = 0;
    int ok = 0;
    for (int s = 0; s < n && !ok; s++) {
        memset(vis, 0, (size_t)n);
        vis[s] = 1;
        path[0] = s;
        ok = hp_rec(n, adj, path, vis, 1, nodes);
    }
    tfree(vis);
    return ok;
}

/* ---------- Sliding Window: sıralı zaman damgalarında w uzunluklu pencerede en çok olay, O(n) ---------- */
int sliding_window_max(const double *t, int n, double w, int *best_start) {
    int best = 0, l = 0;
    *best_start = 0;
    for (int r = 0; r < n; r++) {
        while (t[r] - t[l] > w) l++;
        if (r - l + 1 > best) { best = r - l + 1; *best_start = l; }
    }
    return best;
}

/* ---------- Two Pointers: sıralı dizide a[i]+a[j] <= hedef çift sayısı, O(n) ---------- */
long long two_pointer_pairs(const int *a, int n, int target) {
    long long cnt = 0;
    int i = 0, j = n - 1;
    while (i < j) {
        if (a[i] + a[j] <= target) { cnt += j - i; i++; }
        else j--;
    }
    return cnt;
}

/* ---------- Hashing: açık adresleme (doğrusal sondalama), FNV-1a özeti ---------- */
unsigned long long hash_str(const char *s) {
    unsigned long long h = 1469598103934665603ULL;
    for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; }
    return h;
}
void hm_init(HashMap *h, int cap) {
    int c = 16;
    while (c < cap * 2) c <<= 1; /* yük faktörü <= 0.5 */
    h->cap = c;
    h->size = 0;
    h->probes = 0;
    h->keys = (char **)tcalloc((size_t)c, sizeof(char *));
    h->vals = (int *)tmalloc((size_t)c * sizeof(int));
}
void hm_free(HashMap *h) {
    for (int i = 0; i < h->cap; i++) tfree(h->keys[i]);
    tfree(h->keys);
    tfree(h->vals);
}
static void hm_grow(HashMap *h) {
    /* yük faktörü 0.5'i aşınca kapasiteyi ikiye katla ve yeniden yerleştir: amortize O(1) */
    int oc = h->cap;
    char **ok = h->keys;
    int *ov = h->vals;
    h->cap = oc * 2;
    h->keys = (char **)tcalloc((size_t)h->cap, sizeof(char *));
    h->vals = (int *)tmalloc((size_t)h->cap * sizeof(int));
    for (int k = 0; k < oc; k++)
        if (ok[k]) {
            unsigned i = (unsigned)(hash_str(ok[k]) & (unsigned long long)(h->cap - 1));
            while (h->keys[i]) i = (i + 1) & (h->cap - 1);
            h->keys[i] = ok[k];
            h->vals[i] = ov[k];
        }
    tfree(ok);
    tfree(ov);
}

void hm_put(HashMap *h, const char *key, int val) {
    if ((h->size + 1) * 2 > h->cap) hm_grow(h);
    unsigned i = (unsigned)(hash_str(key) & (unsigned long long)(h->cap - 1));
    while (h->keys[i] && strcmp(h->keys[i], key) != 0) { i = (i + 1) & (h->cap - 1); h->probes++; }
    if (!h->keys[i]) {
        size_t L = strlen(key) + 1;
        h->keys[i] = (char *)tmalloc(L);
        memcpy(h->keys[i], key, L);
        h->size++;
    }
    h->vals[i] = val;
}
int hm_get(HashMap *h, const char *key) {
    unsigned i = (unsigned)(hash_str(key) & (unsigned long long)(h->cap - 1));
    while (h->keys[i]) {
        h->probes++;
        if (strcmp(h->keys[i], key) == 0) return h->vals[i];
        i = (i + 1) & (h->cap - 1);
    }
    return -1;
}
