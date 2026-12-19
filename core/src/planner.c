#include "planner.h"

#include <math.h>
#include <string.h>

#define EPS 1e-6

void route_init(Route *r, int cap) {
    memset(r, 0, sizeof *r);
    r->stops = (int *)tmalloc((size_t)(cap + 1) * sizeof(int));
}
void route_free(Route *r) { tfree(r->stops); r->stops = NULL; }

void route_eval(const Problem *p, Route *r) {
    int cur = 0;
    r->drive = 0;
    r->swaps = 0;
    double work = 0;
    for (int i = 0; i < r->len; i++) {
        r->drive += td(p, cur, r->stops[i]);
        cur = r->stops[i];
        r->swaps += !p->kind[cur];
        work += service(p, cur);
    }
    r->drive += r->len ? td(p, cur, 0) : 0;
    r->time = r->drive + work;
}
int route_feasible(const Problem *p, const Route *r) {
    return r->swaps <= p->B && r->len - r->swaps <= p->C && r->time <= p->shift + 1e-3;
}
/* sw değişim ve co toplama yapılmışken i scooterına kapasite kalıyor mu */
static int room(const Problem *p, int sw, int co, int i) { return p->kind[i] ? co < p->C : sw < p->B; }

/* ======================= Greedy Nearest Neighbor (açgözlü) ======================= */
/* Her adımda, kapasitesi ve sonrasında başlangıca dönmeye vakti kalan en yakın scooter seçilir. */
void plan_greedy(const Problem *p, Route *r) {
    char *used = (char *)tcalloc((size_t)p->K + 1, 1);
    int cur = 0, sw = 0, co = 0;
    double t = 0;
    r->len = 0;
    for (;;) {
        int best = -1;
        for (int i = 1; i <= p->K; i++)
            if (!used[i] && room(p, sw, co, i) && t + td(p, cur, i) + service(p, i) + td(p, i, 0) <= p->shift &&
                (best < 0 || td(p, cur, i) < td(p, cur, best)))
                best = i;
        if (best < 0) break;
        used[best] = 1;
        t += td(p, cur, best) + service(p, best);
        p->kind[best] ? co++ : sw++;
        r->stops[r->len++] = cur = best;
    }
    tfree(used);
    route_eval(p, r);
}

/* ======================= 2-opt ======================= */
/* a->[b..c]->d parçasını ters çevirir. Süreler asimetrik olduğundan parçanın iç maliyeti de
 * hesaba katılır; j büyürken ileri ve geri toplamlar O(1)'de güncellenir. */
void two_opt(const Problem *p, Route *r) {
    int n = r->len, *s = r->stops;
    for (int improved = 1, round = 0; improved && round < 100; round++) {
        improved = 0;
        for (int i = 0; i + 1 < n; i++) {
            int a = i ? s[i - 1] : 0;
            double fwd = 0, back = 0;
            for (int j = i + 1; j < n; j++) {
                fwd += td(p, s[j - 1], s[j]);
                back += td(p, s[j], s[j - 1]);
                int d = j + 1 < n ? s[j + 1] : 0;
                double delta = td(p, a, s[j]) + back + td(p, s[i], d) - td(p, a, s[i]) - fwd - td(p, s[j], d);
                if (delta < -EPS) {
                    for (int x = i, y = j; x < y; x++, y--) { int q = s[x]; s[x] = s[y]; s[y] = q; }
                    double q = fwd; fwd = back; back = q;
                    improved = 1;
                }
            }
        }
    }
    route_eval(p, r);
}

/* Süre aşılıyorsa en çok zaman kazandıran durağı çıkarır */
static void repair(const Problem *p, Route *r) {
    route_eval(p, r);
    while (r->len && !route_feasible(p, r)) {
        int w = 0;
        double ws = -INF_D;
        for (int k = 0; k < r->len; k++) {
            int a = k ? r->stops[k - 1] : 0, b = k + 1 < r->len ? r->stops[k + 1] : 0, s = r->stops[k];
            double save = td(p, a, s) + td(p, s, b) - td(p, a, b) + service(p, s);
            if (save > ws) { ws = save; w = k; }
        }
        r->len--;
        for (int k = w; k < r->len; k++) r->stops[k] = r->stops[k + 1];
        route_eval(p, r);
    }
}
/* Kapasite kaldıkça en ucuz yere en ucuz scooterı ekler. Dönüş: eklenen sayısı */
static int fill(const Problem *p, Route *r) {
    int added = 0;
    char *in = (char *)tcalloc((size_t)p->K + 1, 1);
    for (int k = 0; k < r->len; k++) in[r->stops[k]] = 1;
    route_eval(p, r);
    for (;;) {
        int best = -1, bp = 0;
        double bd = INF_D;
        for (int i = 1; i <= p->K; i++) {
            if (in[i] || !room(p, r->swaps, r->len - r->swaps, i)) continue;
            double left = p->shift - r->time - service(p, i);
            for (int q = 0; q <= r->len; q++) {
                int a = q ? r->stops[q - 1] : 0, b = q < r->len ? r->stops[q] : 0;
                double d = td(p, a, i) + td(p, i, b) - td(p, a, b);
                if (d < bd && d <= left) { bd = d; best = i; bp = q; }
            }
        }
        if (best < 0) break;
        memmove(r->stops + bp + 1, r->stops + bp, (size_t)(r->len - bp) * sizeof(int));
        r->stops[bp] = best;
        r->len++;
        in[best] = 1;
        added++;
        route_eval(p, r);
    }
    tfree(in);
    return added;
}

/* Yerel arama: bir durağı çıkarıp yerine (rotanın herhangi bir yerine) gidilmeyen bir scooter
 * koymak sürüşü kısaltıyorsa uygula. Dönüş: iyileşme oldu mu. Tur başına O(N²·K) */
static int exchange(const Problem *p, Route *r) {
    int n = r->len, any = 0, *t = (int *)tmalloc((size_t)(n + 1) * sizeof(int));
    char *in = (char *)tcalloc((size_t)p->K + 1, 1);
    for (int k = 0; k < n; k++) in[r->stops[k]] = 1;
    route_eval(p, r);
    for (int k = 0; k < n; k++) {
        int out = r->stops[k], a = k ? r->stops[k - 1] : 0, b = k + 1 < n ? r->stops[k + 1] : 0, bi = -1, bq = 0;
        double save = td(p, a, out) + td(p, out, b) - td(p, a, b), bd = save - EPS;
        int sw = r->swaps - !p->kind[out], co = n - 1 - sw;
        double rest = p->shift - (r->time - save - service(p, out));
        for (int i = 0, m = 0; i < n; i++)
            if (i != k) t[m++] = r->stops[i];
        for (int i = 1; i <= p->K; i++) {
            if ((in[i] && i != out) || !room(p, sw, co, i)) continue;
            for (int q = 0; q < n; q++) {
                int x = q ? t[q - 1] : 0, y = q < n - 1 ? t[q] : 0;
                double d = td(p, x, i) + td(p, i, y) - td(p, x, y);
                if (d < bd && (i == out || d + service(p, i) <= rest)) { bd = d; bi = i; bq = q; }
            }
        }
        if (bi < 0) continue;
        memmove(t + bq + 1, t + bq, (size_t)(n - 1 - bq) * sizeof(int));
        t[bq] = bi;
        memcpy(r->stops, t, (size_t)n * sizeof(int));
        in[out] = 0;
        in[bi] = 1;
        any = 1;
        route_eval(p, r);
    }
    tfree(t); tfree(in);
    route_eval(p, r);
    return any;
}

/* ======================= Kaynak tahsisi DP ======================= */
/* Seçilen n durağı en yakın komşuyla sıralar, sonra iyileştirme bitene dek yerel arama yapar */
static void refine(const Problem *p, Route *r, int *sel, int n) {
    r->len = 0;
    for (int cur = 0; n;) {
        int bi = 0;
        for (int i = 1; i < n; i++)
            if (td(p, cur, sel[i]) < td(p, cur, sel[bi])) bi = i;
        r->stops[r->len++] = cur = sel[bi];
        sel[bi] = sel[--n];
    }
    two_opt(p, r);
    repair(p, r);
    for (int round = 0, more = 1; more && round < 50; round++) {
        two_opt(p, r);
        more = exchange(p, r);
        more |= fill(p, r) > 0;
    }
}

/* Bir bölgede en yakın komşuyla i batarya değişimi ve j toplama yapan zincir. Süresini döndürür,
 * durakları out'a yazar. Bölgeler art arda gezildiğinden giriş yolunun yarısı bu bölgeye yazılır. */
static double chain(const Problem *p, const int *zs, int nz, int i, int j, char *used, int *out) {
    int cur = 0, n = i + j;
    double t = 0;
    for (int x = 0; x < nz; x++) used[x] = 0;
    for (int k = 0; k < n; k++) {
        int b = -1;
        for (int x = 0; x < nz; x++)
            if (!used[x] && (p->kind[zs[x]] ? j : i) > 0 && (b < 0 || td(p, cur, zs[x]) < td(p, cur, zs[b]))) b = x;
        used[b] = 1;
        t += (k ? 1.0 : 0.5) * td(p, cur, zs[b]) + service(p, zs[b]);
        cur = zs[b];
        p->kind[cur] ? j-- : i--;
        if (out) out[k] = cur;
    }
    return t;
}

/* 1) cost[z][i][j] = z bölgesinde i batarya değiştirip j scooter toplamanın tahmini süresi.
 * 2) F[z][b][c] = ilk z bölgede toplam b değişim ve c toplamanın en az süresi
 *              = min_{i,j} F[z-1][b-i][c-j] + cost[z][i][j]
 * 3) Vardiyaya sığan paylaşımlardan başlanır; duraklar 2-opt ve yerel aramayla iyileştirilir,
 *    artan süre yeni scooterlarla doldurulur. F için iki satır yeter; seçimler ch'de saklanır. */
void plan_dp(const Problem *p, Route *r) {
    int B = p->B, C = p->C, Z = p->Z, W = (B + 1) * (C + 1);
#define AT(b, c) ((b) * (C + 1) + (c))
    int *zs = (int *)tmalloc((size_t)(p->K + 1) * sizeof(int)), *zo = (int *)tcalloc((size_t)Z + 1, sizeof(int));
    for (int z = 0, n = 0; z < Z; z++) { /* adayları bölgelere göre grupla */
        for (int i = 1; i <= p->K; i++)
            if (p->zone[i] == z) zs[n++] = i;
        zo[z + 1] = n;
    }
    char *used = (char *)tmalloc((size_t)p->K + 1);
    double *cost = (double *)tmalloc((size_t)W * sizeof(double));
    double *F = (double *)tmalloc((size_t)W * sizeof(double)), *G = (double *)tmalloc((size_t)W * sizeof(double));
    short *ch = (short *)tcalloc((size_t)Z * W, sizeof(short));
    for (int x = 0; x < W; x++) F[x] = x ? INF_D : 0;
    for (int z = 0; z < Z; z++) {
        const int *list = zs + zo[z];
        int nz = zo[z + 1] - zo[z], mb = 0, mc = 0;
        for (int x = 0; x < nz; x++) p->kind[list[x]] ? mc++ : mb++;
        mb = MIN(mb, B); mc = MIN(mc, C);
        for (int i = 0; i <= mb; i++)
            for (int j = 0; j <= mc; j++) cost[AT(i, j)] = chain(p, list, nz, i, j, used, NULL);
        for (int b = 0; b <= B; b++)
            for (int c = 0; c <= C; c++) {
                double bv = INF_D;
                for (int i = 0; i <= MIN(b, mb); i++)
                    for (int j = 0; j <= MIN(c, mc); j++) {
                        double v = F[AT(b - i, c - j)] + cost[AT(i, j)];
                        if (v < bv) { bv = v; ch[z * W + AT(b, c)] = (short)AT(i, j); }
                    }
                G[AT(b, c)] = bv;
            }
        double *q = F; F = G; G = q;
    }
    /* Tablo, yedek batarya ile kasa yerinin nasıl paylaşılacağını da söyler. Her c için vardiyaya
     * sığan en büyük b'den başlanır. Bölge maliyetleri tahmin olduğundan vardiya bir kez de %15
     * esnetilir; fazlası repair ile atılır. Her başlangıç iyileştirilir, en iyi rota kalır. */
    int *sel = (int *)tmalloc((size_t)(B + C + 1) * sizeof(int)), last = -1;
    Route t;
    route_init(&t, B + C);
    r->len = 0;
    route_eval(p, r);
    for (int c0 = 0; c0 <= C; c0++)
        for (int slack = 0; slack < 2; slack++) {
            int b = B, c = c0, n = 0;
            while (b >= 0 && F[AT(b, c)] > p->shift * (slack ? 1.15 : 1)) b--;
            if (b < 0 || (slack && b == last)) continue;
            last = b;
            for (int z = Z - 1; z >= 0; z--) {
                int x = ch[z * W + AT(b, c)], i = x / (C + 1), j = x % (C + 1);
                chain(p, zs + zo[z], zo[z + 1] - zo[z], i, j, used, sel + n);
                n += i + j;
                b -= i;
                c -= j;
            }
            refine(p, &t, sel, n);
            if (t.len > r->len || (t.len == r->len && t.drive < r->drive)) {
                memcpy(r->stops, t.stops, (size_t)t.len * sizeof(int));
                r->len = t.len;
                route_eval(p, r);
            }
        }
#undef AT
    route_free(&t);
    tfree(zs); tfree(zo); tfree(used); tfree(cost); tfree(F); tfree(G); tfree(ch); tfree(sel);
}

/* ======================= Held-Karp (bitmask DP) ======================= */
/* dp[S][j] = başlangıçtan çıkıp S kümesini gezen ve j'de biten en kısa sürüş. */
void plan_held_karp(const Problem *p, Route *r) {
    int K = p->K;
    r->len = 0;
    if (K > HK_MAX) die("Held-Karp icin aday sayisi fazla");
    size_t S = (size_t)1 << K, bm = 0;
    float *dp = (float *)tmalloc(S * (K + 1) * sizeof(float));
    signed char *par = (signed char *)tmalloc(S * (K + 1));
    for (size_t i = 0; i < S * K; i++) dp[i] = INF_F;
    for (int j = 0; j < K; j++) {
        dp[((size_t)1 << j) * K + j] = (float)td(p, 0, j + 1);
        par[((size_t)1 << j) * K + j] = -1;
    }
    size_t cm = 0; /* toplanacak adayların maskesi */
    for (int j = 0; j < K; j++) cm |= (size_t)(p->kind[j + 1] != 0) << j;
    int bc = 0, bl = -1;
    double bd = INF_D;
    for (size_t m = 1; m < S; m++) {
        int c = __builtin_popcountll(m);
        int co = __builtin_popcountll(m & cm), sw = c - co;
        if (sw > p->B || co > p->C) continue;
        double work = sw * p->swap + co * p->load;
        for (int j = 0; j < K; j++) {
            float cur = dp[m * K + j];
            if (cur >= INF_F || cur + work > p->shift) continue;
            double tot = cur + td(p, j + 1, 0);
            if (tot + work <= p->shift && (c > bc || (c == bc && tot < bd))) { bc = c; bd = tot; bm = m; bl = j; }
            for (int k = 0; k < K; k++) {
                if (m >> k & 1 || !room(p, sw, co, k + 1)) continue;
                size_t q = (m | (size_t)1 << k) * K + k;
                float nd = cur + (float)td(p, j + 1, k + 1);
                if (nd < dp[q]) { dp[q] = nd; par[q] = (signed char)j; }
            }
        }
    }
    for (int i = bc - 1; i >= 0; i--) {
        r->stops[i] = bl + 1;
        int q = par[bm * K + bl];
        bm &= ~((size_t)1 << bl);
        bl = q;
    }
    r->len = bc;
    tfree(dp); tfree(par);
    route_eval(p, r);
}
