/*
 * dp.c - Dinamik Programlama algoritmaları (alt problem tabloları + geri izleme ile çözüm kurma).
 * Floyd-Warshall / Bellman-Ford graph.c'de, Held-Karp tsp.c ve planner.c'de,
 * Kaynak Tahsisi DP planner.c'de yer alır.
 */
#include <string.h>

#include "algos.h"

/* ---------- Fibonacci: saf özyineleme O(φ^n), memo O(n), tablo O(n) ---------- */
long long fib_naive(int n, long long *calls) {
    (*calls)++;
    return n < 2 ? n : fib_naive(n - 1, calls) + fib_naive(n - 2, calls);
}
static long long fib_m(int n, long long *memo, long long *calls) {
    (*calls)++;
    if (n < 2) return n;
    if (memo[n] >= 0) return memo[n];
    return memo[n] = fib_m(n - 1, memo, calls) + fib_m(n - 2, memo, calls);
}
long long fib_memo(int n, long long *calls) {
    long long *memo = (long long *)tmalloc((size_t)(n + 1) * sizeof(long long));
    for (int i = 0; i <= n; i++) memo[i] = -1;
    long long r = fib_m(n, memo, calls);
    tfree(memo);
    return r;
}
long long fib_tab(int n) {
    long long a = 0, b = 1;
    for (int i = 0; i < n; i++) { long long t = a + b; a = b; b = t; }
    return a;
}

/* ---------- 0/1 Knapsack: Θ(n·W) zaman, O(W) değer + O(n·W) seçim bitleri ---------- */
double knapsack01(const double *val, const int *wt, int n, int cap, int *take) {
    double *dp = (double *)tcalloc((size_t)cap + 1, sizeof(double));
    unsigned char *keep = (unsigned char *)tcalloc((size_t)n * (cap + 1), 1);
    for (int i = 0; i < n; i++)
        for (int c = cap; c >= wt[i]; c--) {
            double v = dp[c - wt[i]] + val[i];
            if (v > dp[c]) { dp[c] = v; keep[(size_t)i * (cap + 1) + c] = 1; }
        }
    double best = dp[cap];
    if (take) {
        int c = cap;
        for (int i = n - 1; i >= 0; i--) {
            take[i] = keep[(size_t)i * (cap + 1) + c];
            if (take[i]) c -= wt[i];
        }
    }
    tfree(dp);
    tfree(keep);
    return best;
}

/* ---------- 0/1 Knapsack Branch & Bound: kesirli knapsack üst sınırı ---------- */
typedef struct { const double *v; const int *w; const int *ord; int n; double best; long long nodes; } KBB;
static double kbb_bound(const KBB *b, int k, int cap, double val) {
    for (; k < b->n; k++) {
        int i = b->ord[k];
        if (b->w[i] <= cap) { cap -= b->w[i]; val += b->v[i]; }
        else return val + b->v[i] * (double)cap / b->w[i];
    }
    return val;
}
static void kbb_rec(KBB *b, int k, int cap, double val) {
    b->nodes++;
    if (val > b->best) b->best = val;
    if (k == b->n) return;
    if (kbb_bound(b, k, cap, val) <= b->best + 1e-12) return;
    int i = b->ord[k];
    if (b->w[i] <= cap) kbb_rec(b, k + 1, cap - b->w[i], val + b->v[i]);
    kbb_rec(b, k + 1, cap, val);
}
double knapsack01_bnb(const double *val, const int *wt, int n, int cap, long long *nodes) {
    double *ratio = (double *)tmalloc((size_t)n * sizeof(double));
    int *ord = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) ratio[i] = val[i] / (wt[i] > 0 ? wt[i] : 1e-9);
    argsort_double(ratio, n, ord, 1);
    KBB b = {val, wt, ord, n, 0, 0};
    kbb_rec(&b, 0, cap, 0);
    if (nodes) *nodes = b.nodes;
    tfree(ratio);
    tfree(ord);
    return b.best;
}

/* ---------- Unbounded Knapsack: O(n·W) ---------- */
double knapsack_unbounded(const double *val, const int *wt, int n, int cap, int *count) {
    double *dp = (double *)tcalloc((size_t)cap + 1, sizeof(double));
    int *ch = (int *)tmalloc((size_t)(cap + 1) * sizeof(int));
    for (int c = 0; c <= cap; c++) {
        ch[c] = -1;
        if (c > 0 && dp[c - 1] > dp[c]) { dp[c] = dp[c - 1]; ch[c] = -2; } /* kapasite boşta */
        for (int i = 0; i < n; i++)
            if (wt[i] <= c && dp[c - wt[i]] + val[i] > dp[c]) { dp[c] = dp[c - wt[i]] + val[i]; ch[c] = i; }
    }
    if (count) {
        for (int i = 0; i < n; i++) count[i] = 0;
        int c = cap;
        while (c > 0 && ch[c] != -1) {
            if (ch[c] == -2) c--;
            else { count[ch[c]]++; c -= wt[ch[c]]; }
        }
    }
    double r = dp[cap];
    tfree(dp);
    tfree(ch);
    return r;
}

/* ---------- Coin Change (DP): en az madeni para O(n·A), yol sayısı O(n·A) ---------- */
int coin_change_min(const int *coins, int nc, int amount, int *used) {
    int *dp = (int *)tmalloc((size_t)(amount + 1) * sizeof(int));
    int *ch = (int *)tmalloc((size_t)(amount + 1) * sizeof(int));
    dp[0] = 0;
    for (int a = 1; a <= amount; a++) {
        dp[a] = 1 << 29;
        ch[a] = -1;
        for (int i = 0; i < nc; i++)
            if (coins[i] <= a && dp[a - coins[i]] + 1 < dp[a]) { dp[a] = dp[a - coins[i]] + 1; ch[a] = i; }
    }
    int r = dp[amount] >= (1 << 29) ? -1 : dp[amount];
    if (used) {
        for (int i = 0; i < nc; i++) used[i] = 0;
        if (r >= 0)
            for (int a = amount; a > 0; a -= coins[ch[a]]) used[ch[a]]++;
    }
    tfree(dp);
    tfree(ch);
    return r;
}
long long coin_change_ways(const int *coins, int nc, int amount) {
    long long *dp = (long long *)tcalloc((size_t)amount + 1, sizeof(long long));
    dp[0] = 1;
    for (int i = 0; i < nc; i++)
        for (int a = coins[i]; a <= amount; a++) dp[a] += dp[a - coins[i]];
    long long r = dp[amount];
    tfree(dp);
    return r;
}

/* ---------- LCS: tablo Θ(nm) zaman/bellek ---------- */
int lcs_table(const char *a, const char *b, char *out) {
    int n = (int)strlen(a), m = (int)strlen(b);
    int *dp = (int *)tcalloc((size_t)(n + 1) * (m + 1), sizeof(int));
#define L(i, j) dp[(size_t)(i) * (m + 1) + (j)]
    for (int i = 1; i <= n; i++)
        for (int j = 1; j <= m; j++)
            L(i, j) = a[i - 1] == b[j - 1] ? L(i - 1, j - 1) + 1 : MAX(L(i - 1, j), L(i, j - 1));
    int len = L(n, m);
    if (out) {
        int i = n, j = m, k = len;
        out[k] = 0;
        while (i > 0 && j > 0) {
            if (a[i - 1] == b[j - 1]) { out[--k] = a[i - 1]; i--; j--; }
            else if (L(i - 1, j) >= L(i, j - 1)) i--;
            else j--;
        }
    }
#undef L
    tfree(dp);
    return len;
}

/* ---------- LCS Hirschberg: Θ(nm) zaman, O(n+m) bellek (böl ve yönet + DP) ---------- */
static void lcs_row(const char *a, int na, const char *b, int nb, int rev, int *row, int *prev) {
    for (int j = 0; j <= nb; j++) prev[j] = 0;
    for (int i = 1; i <= na; i++) {
        row[0] = 0;
        char ca = rev ? a[na - i] : a[i - 1];
        for (int j = 1; j <= nb; j++) {
            char cb = rev ? b[nb - j] : b[j - 1];
            row[j] = ca == cb ? prev[j - 1] + 1 : MAX(prev[j], row[j - 1]);
        }
        memcpy(prev, row, (size_t)(nb + 1) * sizeof(int));
    }
    memcpy(row, prev, (size_t)(nb + 1) * sizeof(int));
}
static int hirsch(const char *a, int na, const char *b, int nb, char *out, int *w1, int *w2, int *w3) {
    if (na == 0 || nb == 0) return 0;
    if (na == 1) {
        for (int j = 0; j < nb; j++)
            if (b[j] == a[0]) { out[0] = a[0]; return 1; }
        return 0;
    }
    int mid = na / 2;
    int *L1 = w1, *L2 = w2;
    lcs_row(a, mid, b, nb, 0, L1, w3);
    lcs_row(a + mid, na - mid, b, nb, 1, L2, w3);
    int bk = 0, bv = -1;
    for (int k = 0; k <= nb; k++) {
        int v = L1[k] + L2[nb - k];
        if (v > bv) { bv = v; bk = k; }
    }
    int c1 = hirsch(a, mid, b, bk, out, w1, w2, w3);
    int c2 = hirsch(a + mid, na - mid, b + bk, nb - bk, out + c1, w1, w2, w3);
    return c1 + c2;
}
int lcs_hirschberg(const char *a, const char *b, char *out) {
    int n = (int)strlen(a), m = (int)strlen(b);
    int *w = (int *)tmalloc((size_t)3 * (m + 1) * sizeof(int));
    char *tmp = out ? out : (char *)tmalloc((size_t)MIN(n, m) + 1);
    int len = hirsch(a, n, b, m, tmp, w, w + m + 1, w + 2 * (m + 1));
    tmp[len] = 0;
    if (!out) tfree(tmp);
    tfree(w);
    return len;
}

/* ---------- LIS ---------- */
int lis_quadratic(const int *a, int n) {
    int *dp = (int *)tmalloc((size_t)n * sizeof(int));
    int best = 0;
    for (int i = 0; i < n; i++) {
        dp[i] = 1;
        for (int j = 0; j < i; j++)
            if (a[j] < a[i] && dp[j] + 1 > dp[i]) dp[i] = dp[j] + 1;
        best = MAX(best, dp[i]);
    }
    tfree(dp);
    return best;
}
/* Patience sorting + ikili arama: O(n log n) */
int lis_nlogn(const int *a, int n, int *seq) {
    int *tail = (int *)tmalloc((size_t)n * sizeof(int)); /* indeks */
    int *par = (int *)tmalloc((size_t)n * sizeof(int));
    int len = 0;
    for (int i = 0; i < n; i++) {
        int lo = 0, hi = len;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (a[tail[mid]] < a[i]) lo = mid + 1; else hi = mid;
        }
        par[i] = lo > 0 ? tail[lo - 1] : -1;
        tail[lo] = i;
        if (lo == len) len++;
    }
    if (seq && len > 0)
        for (int k = len - 1, v = tail[len - 1]; k >= 0; k--, v = par[v]) seq[k] = a[v];
    tfree(tail);
    tfree(par);
    return len;
}

/* ---------- Edit Distance (Levenshtein): Θ(nm) zaman, O(m) bellek ---------- */
int edit_distance(const char *a, const char *b) {
    int n = (int)strlen(a), m = (int)strlen(b);
    int *prev = (int *)tmalloc((size_t)(m + 1) * sizeof(int));
    int *cur = (int *)tmalloc((size_t)(m + 1) * sizeof(int));
    for (int j = 0; j <= m; j++) prev[j] = j;
    for (int i = 1; i <= n; i++) {
        cur[0] = i;
        for (int j = 1; j <= m; j++) {
            int sub = prev[j - 1] + (a[i - 1] != b[j - 1]);
            cur[j] = MIN(sub, MIN(prev[j] + 1, cur[j - 1] + 1));
        }
        int *t = prev; prev = cur; cur = t;
    }
    int r = prev[m];
    tfree(prev);
    tfree(cur);
    return r;
}

/* ---------- Matrix Chain Multiplication: Θ(n^3) ---------- */
static int paren_rec(const int *split, int n, int i, int j, char *out, int pos, int cap) {
    if (pos >= cap - 8) return pos;
    if (i == j) return pos + snprintf(out + pos, (size_t)(cap - pos), "M%d", i + 1);
    pos += snprintf(out + pos, (size_t)(cap - pos), "(");
    pos = paren_rec(split, n, i, split[i * n + j], out, pos, cap);
    pos = paren_rec(split, n, split[i * n + j] + 1, j, out, pos, cap);
    pos += snprintf(out + pos, (size_t)(cap - pos), ")");
    return pos;
}
long long matrix_chain(const int *d, int n, char *paren, int cap) {
    long long *m = (long long *)tcalloc((size_t)n * n, sizeof(long long));
    int *s = (int *)tcalloc((size_t)n * n, sizeof(int));
    for (int len = 2; len <= n; len++)
        for (int i = 0; i + len - 1 < n; i++) {
            int j = i + len - 1;
            m[i * n + j] = (long long)1 << 62;
            for (int k = i; k < j; k++) {
                long long c = m[i * n + k] + m[(k + 1) * n + j] + (long long)d[i] * d[k + 1] * d[j + 1];
                if (c < m[i * n + j]) { m[i * n + j] = c; s[i * n + j] = k; }
            }
        }
    long long r = m[n - 1];
    if (paren) paren_rec(s, n, 0, n - 1, paren, 0, cap);
    tfree(m);
    tfree(s);
    return r;
}

/* ---------- Rod Cutting: Θ(n^2) ---------- */
double rod_cutting(const double *price, int n, int *cuts, int *ncuts) {
    double *dp = (double *)tcalloc((size_t)n + 1, sizeof(double));
    int *ch = (int *)tcalloc((size_t)n + 1, sizeof(int));
    for (int L = 1; L <= n; L++)
        for (int k = 1; k <= L; k++)
            if (price[k] + dp[L - k] > dp[L]) { dp[L] = price[k] + dp[L - k]; ch[L] = k; }
    int c = 0;
    for (int L = n; L > 0 && ch[L] > 0; L -= ch[L]) if (cuts) cuts[c++] = ch[L];
    if (ncuts) *ncuts = c;
    double r = dp[n];
    tfree(dp);
    tfree(ch);
    return r;
}

/* ---------- Subset Sum: Θ(n·S) ---------- */
int subset_sum(const int *a, int n, int target, int *take) {
    char *dp = (char *)tcalloc((size_t)(n + 1) * (target + 1), 1);
#define S(i, s) dp[(size_t)(i) * (target + 1) + (s)]
    S(0, 0) = 1;
    for (int i = 1; i <= n; i++)
        for (int s = 0; s <= target; s++) S(i, s) = S(i - 1, s) || (s >= a[i - 1] && S(i - 1, s - a[i - 1]));
    int ok = S(n, target);
    if (ok && take) {
        int s = target;
        for (int i = n; i >= 1; i--) {
            if (S(i - 1, s)) take[i - 1] = 0;
            else { take[i - 1] = 1; s -= a[i - 1]; }
        }
    }
#undef S
    tfree(dp);
    return ok;
}

/* ---------- Partition Equal Subset Sum ---------- */
int partition_equal(const int *a, int n, int *side) {
    long long sum = 0;
    for (int i = 0; i < n; i++) sum += a[i];
    if (sum % 2) return 0;
    return subset_sum(a, n, (int)(sum / 2), side);
}

/* ---------- Weighted Interval Scheduling: O(n log n) ---------- */
double weighted_interval(const Interval *iv, int n, int *chosen, int *nchosen) {
    double *f = (double *)tmalloc((size_t)n * sizeof(double));
    int *ord = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) f[i] = iv[i].f;
    argsort_double(f, n, ord, 0);
    int *p = (int *)tmalloc((size_t)n * sizeof(int));   /* p[j]: j ile çakışmayan son aralık (+1) */
    for (int j = 0; j < n; j++) {
        double s = iv[ord[j]].s;
        int lo = 0, hi = j; /* bitişi <= s olan son indeks: ikili arama */
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (iv[ord[mid]].f <= s) lo = mid + 1; else hi = mid;
        }
        p[j] = lo; /* dp indeksi (1 tabanlı sayım) */
    }
    double *dp = (double *)tcalloc((size_t)n + 1, sizeof(double));
    for (int j = 1; j <= n; j++) {
        double inc = iv[ord[j - 1]].w + dp[p[j - 1]];
        dp[j] = inc > dp[j - 1] ? inc : dp[j - 1];
    }
    int c = 0;
    for (int j = n; j > 0;) {
        double inc = iv[ord[j - 1]].w + dp[p[j - 1]];
        if (inc >= dp[j - 1] && inc == dp[j]) { if (chosen) chosen[c] = ord[j - 1]; c++; j = p[j - 1]; }
        else j--;
    }
    if (nchosen) *nchosen = c;
    double r = dp[n];
    tfree(f); tfree(ord); tfree(p); tfree(dp);
    return r;
}

/* ---------- Longest Palindromic Subsequence: Θ(n^2) ---------- */
int lps(const char *s, char *out) {
    int n = (int)strlen(s);
    if (n == 0) { if (out) out[0] = 0; return 0; }
    int *dp = (int *)tcalloc((size_t)n * n, sizeof(int));
#define P(i, j) dp[(size_t)(i) * n + (j)]
    for (int i = n - 1; i >= 0; i--) {
        P(i, i) = 1;
        for (int j = i + 1; j < n; j++)
            P(i, j) = s[i] == s[j] ? P(i + 1, j - 1) + 2 : MAX(P(i + 1, j), P(i, j - 1));
    }
    int len = P(0, n - 1);
    if (out) {
        int i = 0, j = n - 1, l = 0, r = len - 1;
        while (i <= j) {
            if (i == j) { out[l] = s[i]; break; }
            if (s[i] == s[j]) { out[l++] = s[i]; out[r--] = s[j]; i++; j--; }
            else if (P(i + 1, j) >= P(i, j - 1)) i++;
            else j--;
        }
        out[len] = 0;
    }
#undef P
    tfree(dp);
    return len;
}

/* ---------- Minimum Path Sum (sağ/aşağı): Θ(RC) ---------- */
double min_path_sum(const double *g, int R, int C, int *path_len) {
    double *dp = (double *)tmalloc((size_t)R * C * sizeof(double));
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            double best = (r == 0 && c == 0) ? 0 : INF_D;
            if (r > 0) best = MIN(best, dp[(r - 1) * C + c]);
            if (c > 0) best = MIN(best, dp[r * C + c - 1]);
            dp[r * C + c] = best + g[r * C + c];
        }
    double res = dp[R * C - 1];
    if (path_len) *path_len = R + C - 1;
    tfree(dp);
    return res;
}

/* ---------- Grid Path Counting (engelli): Θ(RC) ---------- */
long long grid_paths(const char *blocked, int R, int C) {
    long long *dp = (long long *)tcalloc((size_t)R * C, sizeof(long long));
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            if (blocked[r * C + c]) continue;
            if (r == 0 && c == 0) { dp[0] = 1; continue; }
            dp[r * C + c] = (r > 0 ? dp[(r - 1) * C + c] : 0) + (c > 0 ? dp[r * C + c - 1] : 0);
        }
    long long res = dp[R * C - 1];
    tfree(dp);
    return res;
}

/* ---------- Optimal Binary Search Tree: Θ(n^3) ---------- */
double optimal_bst(const double *freq, int n, int *root) {
    double *e = (double *)tcalloc((size_t)(n + 1) * (n + 1), sizeof(double));
    double *w = (double *)tcalloc((size_t)(n + 1) * (n + 1), sizeof(double));
    int *rt = (int *)tcalloc((size_t)(n + 1) * (n + 1), sizeof(int));
    /* e[i][j]: anahtarlar i..j-1 (yarı açık) */
#define E(i, j) e[(size_t)(i) * (n + 1) + (j)]
#define W(i, j) w[(size_t)(i) * (n + 1) + (j)]
    for (int len = 1; len <= n; len++)
        for (int i = 0; i + len <= n; i++) {
            int j = i + len;
            W(i, j) = W(i, j - 1) + freq[j - 1];
            E(i, j) = INF_D;
            for (int r = i; r < j; r++) {
                double c = E(i, r) + E(r + 1, j) + W(i, j);
                if (c < E(i, j)) { E(i, j) = c; rt[(size_t)i * (n + 1) + j] = r; }
            }
        }
    double res = E(0, n);
    if (root) *root = rt[n];
#undef E
#undef W
    tfree(e); tfree(w); tfree(rt);
    return res;
}

/* ---------- Word Break: Θ(n^2 · L) ---------- */
int word_break(const char *s, const char **dict, int nd, char *out) {
    int n = (int)strlen(s);
    int *dp = (int *)tmalloc((size_t)(n + 1) * sizeof(int)); /* dp[i]: s[0..i) bölünebilirse son kelime başlangıcı, aksi -1 */
    dp[0] = 0;
    for (int i = 1; i <= n; i++) {
        dp[i] = -1;
        for (int k = 0; k < nd && dp[i] < 0; k++) {
            int L = (int)strlen(dict[k]);
            if (L <= i && dp[i - L] >= 0 && strncmp(s + i - L, dict[k], (size_t)L) == 0) dp[i] = i - L;
        }
    }
    int ok = dp[n] >= 0;
    if (ok && out) {
        int cuts[256], nc = 0;
        for (int i = n; i > 0 && nc < 256; i = dp[i]) cuts[nc++] = i;
        int pos = 0, start = 0;
        for (int k = nc - 1; k >= 0; k--) {
            if (pos) out[pos++] = ' ';
            memcpy(out + pos, s + start, (size_t)(cuts[k] - start));
            pos += cuts[k] - start;
            start = cuts[k];
        }
        out[pos] = 0;
    }
    tfree(dp);
    return ok;
}
