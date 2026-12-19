/*
 * planner.c - Seçim + rota yöntemleri (Greedy, DP, Branch & Bound, Backtracking).
 */
#include "planner.h"

#include <math.h>
#include <string.h>

#define EPS 1e-9

/* ======================= Route yardımcıları ======================= */
void route_init(Route *r, int cap) {
    memset(r, 0, sizeof(*r));
    r->cap = cap > 0 ? cap : 1;
    r->stops = (int *)tmalloc((size_t)r->cap * sizeof(int));
}
void route_free(Route *r) {
    tfree(r->stops);
    r->stops = NULL;
}
static void route_push(Route *r, int s) {
    if (r->len == r->cap) {
        r->cap *= 2;
        r->stops = (int *)trealloc(r->stops, (size_t)r->cap * sizeof(int));
    }
    r->stops[r->len++] = s;
}
void route_copy(Route *dst, const Route *src) {
    if (dst->cap < src->len) {
        dst->cap = src->len;
        dst->stops = (int *)trealloc(dst->stops, (size_t)dst->cap * sizeof(int));
    }
    memcpy(dst->stops, src->stops, (size_t)src->len * sizeof(int));
    dst->len = src->len;
    dst->value = src->value;
    dst->dist = src->dist;
    dst->time = src->time;
    dst->feasible = src->feasible;
}
void route_eval(const Problem *p, Route *r) {
    r->dist = tour_length(p, r->stops, r->len);
    r->time = r->dist / p->speed + r->len * p->swap;
    r->value = 0;
    for (int i = 0; i < r->len; i++) r->value += p->val[r->stops[i]];
    r->feasible = (r->time <= p->shift + 1e-6) && (r->len <= p->B);
}

/* (v1,d1) daha iyi mi (v2,d2)'den? Önce değer büyük, eşitse yol kısa */
static int better(double v1, double d1, double v2, double d2) {
    if (v1 > v2 + EPS) return 1;
    if (v1 < v2 - EPS) return 0;
    return d1 < d2 - 1e-6;
}

/* ======================= 1) Açgözlü En Yakın Komşu: O(B·K) ======================= */
/* Her adımda "değer / (yol süresi + değişim süresi)" oranı en yüksek ve
 * depoya dönüşü hâlâ mümkün olan scooter seçilir. Sayım modunda bu en yakın scooterdır. */
void plan_greedy_nn(const Problem *p, Route *r) {
    char *used = (char *)tcalloc((size_t)p->K + 1, 1);
    r->len = 0;
    int cur = 0;
    double t = 0;
    while (r->len < p->B) {
        int best = -1;
        double bs = -1, bd = 0;
        for (int i = 1; i <= p->K; i++) {
            if (used[i]) continue;
            double dd = pdist(p, cur, i);
            double need = t + dd / p->speed + p->swap + pdist(p, i, 0) / p->speed;
            if (need > p->shift) continue;
            double score = p->val[i] / (dd / p->speed + p->swap);
            if (score > bs + EPS || (fabs(score - bs) <= EPS && dd < bd)) {
                bs = score; bd = dd; best = i;
            }
        }
        r->work += p->K;
        if (best < 0) break;
        used[best] = 1;
        t += bd / p->speed + p->swap;
        route_push(r, best);
        cur = best;
    }
    tfree(used);
    route_eval(p, r);
}

/* ======================= 2) Açgözlü En Ucuz Ekleme: O(B^2·K) ======================= */
void plan_greedy_insertion(const Problem *p, Route *r) {
    char *used = (char *)tcalloc((size_t)p->K + 1, 1);
    r->len = 0;
    double dist = 0;
    while (r->len < p->B) {
        int best = -1, bpos = 0;
        double bscore = -1, bdelta = 0;
        for (int i = 1; i <= p->K; i++) {
            if (used[i]) continue;
            /* i için en ucuz ekleme konumu */
            double md = INF_D;
            int mp = 0;
            for (int pos = 0; pos <= r->len; pos++) {
                int a = pos ? r->stops[pos - 1] : 0;
                int b = pos < r->len ? r->stops[pos] : 0;
                double delta = pdist(p, a, i) + pdist(p, i, b) - pdist(p, a, b);
                if (delta < md) { md = delta; mp = pos; }
            }
            r->work += r->len + 1;
            double nt = (dist + md) / p->speed + (r->len + 1) * p->swap;
            if (nt > p->shift) continue;
            double score = p->val[i] / (md / p->speed + p->swap);
            if (score > bscore + EPS || (fabs(score - bscore) <= EPS && md < bdelta)) {
                bscore = score; bdelta = md; best = i; bpos = mp;
            }
        }
        if (best < 0) break;
        used[best] = 1;
        route_push(r, 0);
        for (int k = r->len - 1; k > bpos; k--) r->stops[k] = r->stops[k - 1];
        r->stops[bpos] = best;
        dist += bdelta;
    }
    tfree(used);
    route_eval(p, r);
}

/* ======================= Rota iyileştirme ve onarım ======================= */
void route_two_opt(const Problem *p, Route *r) {
    tsp_two_opt(p, r->stops, r->len);
    route_eval(p, r);
}

/* Süre aşılıyorsa: "kazanılan süre / kaybedilen değer" oranı en yüksek durağı çıkar.
 * Sonra boş kapasite kaldıysa en ucuz eklemeyle yeni scooter ekle. */
void route_repair_and_fill(const Problem *p, Route *r) {
    route_eval(p, r);
    while (r->len > 0 && (r->time > p->shift + 1e-6 || r->len > p->B)) {
        int worst = 0;
        double ws = -1;
        for (int k = 0; k < r->len; k++) {
            int a = k ? r->stops[k - 1] : 0, b = k + 1 < r->len ? r->stops[k + 1] : 0, s = r->stops[k];
            double save = (pdist(p, a, s) + pdist(p, s, b) - pdist(p, a, b)) / p->speed + p->swap;
            double sc = save / (p->val[s] + EPS);
            if (sc > ws) { ws = sc; worst = k; }
        }
        for (int k = worst; k + 1 < r->len; k++) r->stops[k] = r->stops[k + 1];
        r->len--;
        route_eval(p, r);
    }
    /* doldurma */
    char *in = (char *)tcalloc((size_t)p->K + 1, 1);
    for (int k = 0; k < r->len; k++) in[r->stops[k]] = 1;
    double dist = r->dist;
    while (r->len < p->B) {
        int best = -1, bpos = 0;
        double bscore = -1, bdelta = 0;
        for (int i = 1; i <= p->K; i++) {
            if (in[i]) continue;
            double md = INF_D;
            int mp = 0;
            for (int pos = 0; pos <= r->len; pos++) {
                int a = pos ? r->stops[pos - 1] : 0, b = pos < r->len ? r->stops[pos] : 0;
                double delta = pdist(p, a, i) + pdist(p, i, b) - pdist(p, a, b);
                if (delta < md) { md = delta; mp = pos; }
            }
            double nt = (dist + md) / p->speed + (r->len + 1) * p->swap;
            if (nt > p->shift) continue;
            double score = p->val[i] / (md / p->speed + p->swap);
            if (score > bscore + EPS || (fabs(score - bscore) <= EPS && md < bdelta)) {
                bscore = score; bdelta = md; best = i; bpos = mp;
            }
        }
        if (best < 0) break;
        in[best] = 1;
        route_push(r, 0);
        for (int k = r->len - 1; k > bpos; k--) r->stops[k] = r->stops[k - 1];
        r->stops[bpos] = best;
        dist += bdelta;
    }
    tfree(in);
    route_eval(p, r);
}

/* Seçilmiş küme -> NN sırası -> 2-opt -> onarım/doldurma -> 2-opt */
static void route_from_selection(const Problem *p, const int *sel, int n, Route *r) {
    if (r->cap < n + p->B + 1) {
        r->cap = n + p->B + 1;
        r->stops = (int *)trealloc(r->stops, (size_t)r->cap * sizeof(int));
    }
    if (n > 0) tsp_nearest_neighbor(p, sel, n, r->stops);
    r->len = n;
    tsp_two_opt(p, r->stops, r->len);
    route_repair_and_fill(p, r);
    tsp_two_opt(p, r->stops, r->len);
    route_eval(p, r);
}

/* Her aday için yaklaşık zaman maliyeti (dk): değişim + yerel komşuluk yolu + depo payı */
static double *estimate_weights(const Problem *p) {
    double *w = (double *)tmalloc((size_t)(p->K + 1) * sizeof(double));
    w[0] = 0;
    for (int i = 1; i <= p->K; i++) {
        float n1 = INF_F, n2 = INF_F;
        for (int j = 0; j <= p->K; j++) {
            if (j == i) continue;
            float d = pdist(p, i, j);
            if (d < n1) { n2 = n1; n1 = d; }
            else if (d < n2) n2 = d;
        }
        if (n2 >= INF_F) n2 = n1;
        double depot_share = 2.0 * pdist(p, 0, i) / (p->B > 0 ? p->B : 1);
        w[i] = p->swap + (0.5 * (n1 + n2) + depot_share) / p->speed;
    }
    return w;
}

/* ======================= 3) 0/1 Knapsack DP (iki kısıtlı: batarya + süre) ======================= */
/* dp[b][t] = en çok b batarya ve t süre birimiyle elde edilebilecek en büyük değer.
 * Zaman: O(K · B · T), bellek: O(B · T) + seçim bitleri O(K · B · T / 8) */
void plan_knapsack_dp(const Problem *p, Route *r) {
    const double RES = 0.5; /* süre çözünürlüğü: 0.5 dk */
    int T = (int)(p->shift / RES);
    int B = p->B;
    double *w = estimate_weights(p);
    /* çok büyük örneklerde aday havuzunu değer/ağırlık oranına göre daralt */
    int K = p->K;
    int *items = (int *)tmalloc((size_t)K * sizeof(int));
    for (int i = 0; i < K; i++) items[i] = i + 1;
    double cells = (double)(B + 1) * (T + 1);
    int maxK = (int)(4.0e8 / cells);
    if (maxK < 1) maxK = 1;
    if (K > maxK) {
        /* değer/ağırlık oranına göre azalan sıralama (Shell sort) ve ilk maxK aday */
        for (int gap = K / 2; gap > 0; gap /= 2)
            for (int i = gap; i < K; i++) {
                int v = items[i];
                double rv = p->val[v] / w[v];
                int j = i;
                while (j >= gap && p->val[items[j - gap]] / w[items[j - gap]] < rv) {
                    items[j] = items[j - gap];
                    j -= gap;
                }
                items[j] = v;
            }
        K = maxK;
    }
    size_t stride = (size_t)(T + 1);
    double *dp = (double *)tcalloc((size_t)(B + 1) * stride, sizeof(double));
    size_t bits = (size_t)K * (B + 1) * stride;
    unsigned char *keep = (unsigned char *)tcalloc(bits / 8 + 1, 1);
    for (int k = 0; k < K; k++) {
        int it = items[k];
        int wt = (int)ceil(w[it] / RES - 1e-9);
        if (wt > T) continue;
        double v = p->val[it];
        for (int b = B; b >= 1; b--)
            for (int t = T; t >= wt; t--) {
                double cand = dp[(size_t)(b - 1) * stride + t - wt] + v;
                if (cand > dp[(size_t)b * stride + t] + EPS) {
                    dp[(size_t)b * stride + t] = cand;
                    size_t bit = ((size_t)k * (B + 1) + b) * stride + t;
                    keep[bit >> 3] |= (unsigned char)(1u << (bit & 7));
                }
            }
        r->work += (long long)B * (T - wt + 1);
    }
    /* en iyi değere en küçük süreyle ulaşan hücre */
    double bestv = dp[(size_t)B * stride + T];
    int bt = T;
    for (int t = 0; t <= T; t++)
        if (dp[(size_t)B * stride + t] >= bestv - EPS) { bt = t; break; }
    int *sel = (int *)tmalloc((size_t)(B + 1) * sizeof(int));
    int ns = 0, b = B, t = bt;
    for (int k = K - 1; k >= 0 && b > 0; k--) {
        size_t bit = ((size_t)k * (B + 1) + b) * stride + t;
        if (keep[bit >> 3] >> (bit & 7) & 1) {
            int it = items[k];
            sel[ns++] = it;
            t -= (int)ceil(w[it] / RES - 1e-9);
            b--;
        }
    }
    tfree(keep);
    tfree(dp);
    tfree(w);
    tfree(items);
    route_from_selection(p, sel, ns, r);
    tfree(sel);
}

/* ======================= 4) Kaynak Tahsisi DP (bölgelere batarya dağıtımı) ======================= */
/* Her bölge z için k batarya verildiğinde: değer V_z(k), süre C_z(k) (bölge içi NN zinciri).
 * F[z][b][t] = max_k F[z-1][b-k][t-C_z(k)] + V_z(k)  — çoklu seçimli knapsack.
 * Zaman: O(Z · B^2 · T) */
void plan_resource_dp(const Problem *p, const int *zone, int Z, Route *r) {
    const double RES = 0.5;
    int T = (int)(p->shift / RES), B = p->B;
    size_t stride = (size_t)(T + 1);
    /* bölge zincirleri */
    int *chain = (int *)tmalloc((size_t)Z * (B + 1) * sizeof(int));
    int *clen = (int *)tcalloc((size_t)Z, sizeof(int));
    int *cw = (int *)tmalloc((size_t)Z * (B + 1) * sizeof(int));
    double *cv = (double *)tmalloc((size_t)Z * (B + 1) * sizeof(double));
    char *used = (char *)tcalloc((size_t)p->K + 1, 1);
    for (int z = 0; z < Z; z++) {
        int cur = 0;
        double dist = 0, val = 0;
        cw[z * (B + 1)] = 0;
        cv[z * (B + 1)] = 0;
        for (int k = 1; k <= B; k++) {
            int best = -1;
            float bd = INF_F;
            for (int i = 1; i <= p->K; i++)
                if (zone[i] == z && !used[i]) {
                    float d = pdist(p, cur, i);
                    if (d < bd) { bd = d; best = i; }
                }
            r->work += p->K;
            if (best < 0) break;
            used[best] = 1;
            chain[z * (B + 1) + k] = best;
            dist += bd;
            val += p->val[best];
            cur = best;
            clen[z] = k;
            /* bölgeye giriş + iç yol + değişimler (dönüş yolunun yarısı payı) */
            double tmin = (dist + 0.5 * pdist(p, cur, 0)) / p->speed + k * p->swap;
            cw[z * (B + 1) + k] = (int)ceil(tmin / RES);
            cv[z * (B + 1) + k] = val;
        }
    }
    double *F = (double *)tcalloc((size_t)(B + 1) * stride, sizeof(double));
    double *G = (double *)tmalloc((size_t)(B + 1) * stride * sizeof(double));
    unsigned char *choice = (unsigned char *)tcalloc((size_t)Z * (B + 1) * stride, 1);
    for (int z = 0; z < Z; z++) {
        memcpy(G, F, (size_t)(B + 1) * stride * sizeof(double));
        for (int b = 0; b <= B; b++)
            for (int t = 0; t <= T; t++) {
                double best = F[(size_t)b * stride + t];
                int bk = 0;
                for (int k = 1; k <= clen[z] && k <= b; k++) {
                    int wt = cw[z * (B + 1) + k];
                    if (wt > t) break;
                    double c = F[(size_t)(b - k) * stride + t - wt] + cv[z * (B + 1) + k];
                    if (c > best + EPS) { best = c; bk = k; }
                }
                G[(size_t)b * stride + t] = best;
                choice[((size_t)z * (B + 1) + b) * stride + t] = (unsigned char)bk;
            }
        r->work += (long long)(B + 1) * (T + 1) * (clen[z] + 1);
        double *tmp = F; F = G; G = tmp;
    }
    /* geri izleme */
    int *sel = (int *)tmalloc((size_t)(B + 1) * sizeof(int));
    int ns = 0, b = B, t = T;
    double bestv = F[(size_t)B * stride + T];
    for (int tt = 0; tt <= T; tt++)
        if (F[(size_t)B * stride + tt] >= bestv - EPS) { t = tt; break; }
    for (int z = Z - 1; z >= 0; z--) {
        int k = choice[((size_t)z * (B + 1) + b) * stride + t];
        for (int j = 1; j <= k; j++) sel[ns++] = chain[z * (B + 1) + j];
        b -= k;
        t -= k ? cw[z * (B + 1) + k] : 0;
    }
    tfree(F); tfree(G); tfree(choice); tfree(chain); tfree(clen); tfree(cw); tfree(cv); tfree(used);
    route_from_selection(p, sel, ns, r);
    tfree(sel);
}

/* ======================= 5) Held-Karp Orienteering (bitmask DP) — KESİN ======================= */
/* dp[S][j] = depodan çıkıp S kümesini ziyaret eden ve j'de biten en kısa yol.
 * Zaman O(2^K · K^2), bellek O(2^K · K). K <= 18. */
void plan_held_karp(const Problem *p, Route *r) {
    int K = p->K;
    r->len = 0;
    if (K == 0) { route_eval(p, r); r->complete = 1; return; }
    if (K > 20) die("Held-Karp orienteering icin K <= 20 olmali");
    size_t S = (size_t)1 << K;
    float *dp = (float *)tmalloc(S * K * sizeof(float));
    signed char *par = (signed char *)tmalloc(S * K);
    double *mval = (double *)tmalloc(S * sizeof(double));
    unsigned char *pc = (unsigned char *)tmalloc(S);
    float *d = (float *)tmalloc((size_t)K * K * sizeof(float));
    for (int i = 0; i < K; i++)
        for (int j = 0; j < K; j++) d[i * K + j] = pdist(p, i + 1, j + 1);
    mval[0] = 0;
    pc[0] = 0;
    for (size_t m = 1; m < S; m++) {
        int low = __builtin_ctzll((unsigned long long)m);
        mval[m] = mval[m & (m - 1)] + p->val[low + 1];
        pc[m] = (unsigned char)(pc[m & (m - 1)] + 1);
    }
    for (size_t i = 0; i < S * K; i++) dp[i] = INF_F;
    for (int j = 0; j < K; j++) {
        dp[((size_t)1 << j) * K + j] = pdist(p, 0, j + 1);
        par[((size_t)1 << j) * K + j] = -1;
    }
    double bv = 0, bd = 0;
    size_t bmask = 0;
    int blast = -1;
    for (size_t m = 1; m < S; m++) {
        int cnt = pc[m];
        if (cnt > p->B) continue;
        for (int j = 0; j < K; j++) {
            float cur = dp[m * K + j];
            if (cur >= INF_F) continue;
            r->work++;
            double back = pdist(p, j + 1, 0);
            double tm = (cur + back) / p->speed + cnt * p->swap;
            if (tm > p->shift + 1e-9) continue; /* üçgen eşitsizliği: uzatmak da olmaz */
            if (better(mval[m], cur + back, bv, bd)) {
                bv = mval[m]; bd = cur + back; bmask = m; blast = j;
            }
            if (cnt == p->B) continue;
            for (int k = 0; k < K; k++) {
                if (m >> k & 1) continue;
                size_t nm = m | ((size_t)1 << k);
                float nd = cur + d[j * K + k];
                if (nd < dp[nm * K + k]) {
                    dp[nm * K + k] = nd;
                    par[nm * K + k] = (signed char)j;
                }
            }
        }
    }
    if (blast >= 0) {
        int cnt = pc[bmask];
        if (r->cap < cnt) { r->cap = cnt; r->stops = (int *)trealloc(r->stops, (size_t)cnt * sizeof(int)); }
        size_t m = bmask;
        int last = blast;
        for (int pos = cnt - 1; pos >= 0; pos--) {
            r->stops[pos] = last + 1;
            int pj = par[m * K + last];
            m &= ~((size_t)1 << last);
            last = pj;
        }
        r->len = cnt;
    }
    r->complete = 1;
    tfree(dp); tfree(par); tfree(mval); tfree(pc); tfree(d);
    route_eval(p, r);
}

/* ======================= 6) Branch & Bound Orienteering — KESİN ======================= */
typedef struct {
    const Problem *p;
    double *w;        /* en ucuz giriş maliyeti (dk) */
    int *ratio_ord;   /* değer/ağırlık oranına göre azalan sıra */
    char *used;
    int *cur;
    Route *best;
    double bv, bd;
    long long nodes, limit;
    int bound;        /* 0 => saf geri izleme */
    int *cand_buf;    /* derinlik başına aday listesi */
} OrBB;

static double or_upper_bound(OrBB *b, int curnode, double t, int len) {
    const Problem *p = b->p;
    double cap = p->shift - t, ub = 0;
    int slots = p->B - len;
    for (int k = 0; k < p->K && slots > 0 && cap > 0; k++) {
        int i = b->ratio_ord[k];
        if (b->used[i]) continue;
        /* tek başına bile ulaşılamıyorsa atla */
        if (t + (pdist(p, curnode, i) + pdist(p, i, 0)) / p->speed + p->swap > p->shift) continue;
        if (b->w[i] <= cap) { ub += p->val[i]; cap -= b->w[i]; slots--; }
        else { ub += p->val[i] * cap / b->w[i]; break; } /* kesirli knapsack gevşetmesi */
    }
    return ub;
}

static void or_rec(OrBB *b, int depth, int curnode, double t, double dist, double val) {
    const Problem *p = b->p;
    b->nodes++;
    double total = dist + pdist(p, curnode, 0);
    if (better(val, total, b->bv, b->bd)) {
        b->bv = val; b->bd = total;
        memcpy(b->best->stops, b->cur, (size_t)depth * sizeof(int));
        b->best->len = depth;
    }
    if (depth >= p->B || b->nodes > b->limit) return;
    if (b->bound) {
        double ub = val + or_upper_bound(b, curnode, t, depth);
        if (ub < b->bv - EPS) return;
        if (ub < b->bv + EPS && total >= b->bd - 1e-6) return;
    }
    /* uygun adaylar, en yakından uzağa */
    int *cl = b->cand_buf + (size_t)depth * p->K;
    int nc = 0;
    for (int i = 1; i <= p->K; i++) {
        if (b->used[i]) continue;
        double nt = t + pdist(p, curnode, i) / p->speed + p->swap;
        if (nt + pdist(p, i, 0) / p->speed > p->shift + 1e-9) continue;
        int j = nc++;
        float di = pdist(p, curnode, i);
        while (j > 0 && pdist(p, curnode, cl[j - 1]) > di) { cl[j] = cl[j - 1]; j--; }
        cl[j] = i;
    }
    for (int c = 0; c < nc; c++) {
        int i = cl[c];
        double dd = pdist(p, curnode, i);
        b->used[i] = 1;
        b->cur[depth] = i;
        or_rec(b, depth + 1, i, t + dd / p->speed + p->swap, dist + dd, val + p->val[i]);
        b->used[i] = 0;
        if (b->nodes > b->limit) return;
    }
}

static void orienteering_search(const Problem *p, Route *r, long long limit, int bound) {
    OrBB b;
    memset(&b, 0, sizeof(b));
    b.p = p;
    b.bound = bound;
    b.limit = limit;
    b.used = (char *)tcalloc((size_t)p->K + 1, 1);
    b.cur = (int *)tmalloc((size_t)(p->B + 1) * sizeof(int));
    b.cand_buf = (int *)tmalloc((size_t)(p->B + 1) * (p->K + 1) * sizeof(int));
    b.w = (double *)tmalloc((size_t)(p->K + 1) * sizeof(double));
    b.ratio_ord = (int *)tmalloc((size_t)p->K * sizeof(int));
    for (int i = 1; i <= p->K; i++) {
        float mn = INF_F;
        for (int j = 0; j <= p->K; j++)
            if (j != i && pdist(p, j, i) < mn) mn = pdist(p, j, i);
        b.w[i] = mn / p->speed + p->swap;
    }
    for (int k = 0; k < p->K; k++) { /* oran sırası: insertion sort (K küçük) */
        int i = k + 1, j = k;
        double ri = p->val[i] / b.w[i];
        while (j > 0 && p->val[b.ratio_ord[j - 1]] / b.w[b.ratio_ord[j - 1]] < ri) {
            b.ratio_ord[j] = b.ratio_ord[j - 1];
            j--;
        }
        b.ratio_ord[j] = i;
    }
    /* başlangıç çözümü: açgözlü (B&B için iyi bir alt sınır) */
    Route init;
    route_init(&init, p->B + 1);
    plan_greedy_nn(p, &init);
    if (r->cap < p->B + 1) { r->cap = p->B + 1; r->stops = (int *)trealloc(r->stops, (size_t)r->cap * sizeof(int)); }
    r->len = 0;
    b.best = r;
    if (bound) {
        route_copy(r, &init);
        b.bv = init.value;
        b.bd = init.dist;
    } else {
        b.bv = 0;
        b.bd = 0;
    }
    route_free(&init);
    or_rec(&b, 0, 0, 0, 0, 0);
    r->work = b.nodes;
    r->complete = b.nodes <= b.limit;
    tfree(b.used); tfree(b.cur); tfree(b.cand_buf); tfree(b.w); tfree(b.ratio_ord);
    route_eval(p, r);
}

void plan_branch_bound(const Problem *p, Route *r, long long limit) { orienteering_search(p, r, limit, 1); }
void plan_backtracking(const Problem *p, Route *r, long long limit) { orienteering_search(p, r, limit, 0); }

/* ======================= Binary Search on Answer ======================= */
/* Soru: "B bataryayla hedef sayıda scooter kurtarmak için vardiya en az kaç dakika olmalı?"
 * Yüklem P(T) = [planlayıcı(T) >= hedef]. Kesin planlayıcıda (Held-Karp) P monotondur:
 * T büyüdükçe uygun rota kümesi genişler. Açgözlü planlayıcıda monotonluk deneyseldir.
 * İkili arama: O(log Tmax) planlayıcı çağrısı. */
int min_shift_for_target(const Problem *p, int target, int exact, int *probes) {
    Problem q = *p;
    int lo = 1, hi = 1440, pr = 0;
    Route r;
    route_init(&r, p->B + 2);
    q.shift = hi;
    if (exact) plan_held_karp(&q, &r); else plan_greedy_nn(&q, &r);
    pr++;
    if (r.len < target) { route_free(&r); if (probes) *probes = pr; return -1; }
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        q.shift = mid;
        r.work = 0;
        if (exact) plan_held_karp(&q, &r); else plan_greedy_nn(&q, &r);
        pr++;
        if (r.len >= target) hi = mid;
        else lo = mid + 1;
    }
    route_free(&r);
    if (probes) *probes = pr;
    return lo;
}
