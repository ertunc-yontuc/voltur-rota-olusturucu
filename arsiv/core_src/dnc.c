/*
 * dnc.c - Böl ve Yönet algoritmaları
 */
#include <math.h>
#include <string.h>

#include "algos.h"

/* ---------- ortak: merge sort tabanlı argsort, O(n log n), kararlı ---------- */
static void argsort_rec(int *idx, int *buf, const double *key, int lo, int hi, int desc) {
    if (hi - lo < 1) return;
    int mid = (lo + hi) / 2;
    argsort_rec(idx, buf, key, lo, mid, desc);
    argsort_rec(idx, buf, key, mid + 1, hi, desc);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        int takej = desc ? key[idx[j]] > key[idx[i]] : key[idx[j]] < key[idx[i]];
        buf[k++] = takej ? idx[j++] : idx[i++];
    }
    while (i <= mid) buf[k++] = idx[i++];
    while (j <= hi) buf[k++] = idx[j++];
    memcpy(idx + lo, buf + lo, (size_t)(hi - lo + 1) * sizeof(int));
}
void argsort_double(const double *key, int n, int *idx, int desc) {
    for (int i = 0; i < n; i++) idx[i] = i;
    if (n < 2) return;
    int *buf = (int *)tmalloc((size_t)n * sizeof(int));
    argsort_rec(idx, buf, key, 0, n - 1, desc);
    tfree(buf);
}

/* ---------- Quickselect: beklenen O(n), en kötü O(n^2) ---------- */
int quickselect(int *a, int n, int k) {
    int lo = 0, hi = n - 1;
    uint64_t s = 0x2545F4914F6CDD1DULL;
    while (lo < hi) {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        int pv = a[lo + (int)(s % (uint64_t)(hi - lo + 1))];
        int lt = lo, i = lo, gt = hi;
        while (i <= gt) {
            if (a[i] < pv) { int t = a[lt]; a[lt++] = a[i]; a[i++] = t; }
            else if (a[i] > pv) { int t = a[gt]; a[gt--] = a[i]; a[i] = t; }
            else i++;
        }
        if (k < lt) hi = lt - 1;
        else if (k > gt) lo = gt + 1;
        else return a[k];
    }
    return a[k];
}

/* ---------- Büyük sayı çarpımı ---------- */
static int normalize(long long *raw, int len, int *out) {
    long long carry = 0;
    int n = 0;
    for (int i = 0; i < len; i++) {
        long long v = raw[i] + carry;
        out[n++] = (int)(v % 10);
        carry = v / 10;
    }
    while (carry) { out[n++] = (int)(carry % 10); carry /= 10; }
    while (n > 1 && out[n - 1] == 0) n--;
    return n;
}

/* Okul yöntemi: Θ(n·m) */
int big_mul_school(const int *a, int na, const int *b, int nb, int *out) {
    long long *raw = (long long *)tcalloc((size_t)(na + nb + 1), sizeof(long long));
    for (int i = 0; i < na; i++)
        for (int j = 0; j < nb; j++) raw[i + j] += (long long)a[i] * b[j];
    int n = normalize(raw, na + nb + 1, out);
    tfree(raw);
    return n;
}

/* Karatsuba: T(n) = 3T(n/2) + O(n) => O(n^log2(3)) ≈ O(n^1.585) */
static void kara(const long long *a, const long long *b, int n, long long *out) {
    if (n <= 32) {
        memset(out, 0, (size_t)2 * n * sizeof(long long));
        for (int i = 0; i < n; i++)
            if (a[i])
                for (int j = 0; j < n; j++) out[i + j] += a[i] * b[j];
        return;
    }
    int h = n / 2, h2 = n - h;
    long long *z0 = (long long *)tmalloc((size_t)2 * h * sizeof(long long));
    long long *z2 = (long long *)tmalloc((size_t)2 * h2 * sizeof(long long));
    long long *z1 = (long long *)tmalloc((size_t)2 * h2 * sizeof(long long));
    long long *as = (long long *)tcalloc((size_t)h2, sizeof(long long));
    long long *bs = (long long *)tcalloc((size_t)h2, sizeof(long long));
    kara(a, b, h, z0);
    kara(a + h, b + h, h2, z2);
    for (int i = 0; i < h2; i++) {
        as[i] = a[h + i] + (i < h ? a[i] : 0);
        bs[i] = b[h + i] + (i < h ? b[i] : 0);
    }
    kara(as, bs, h2, z1);
    for (int i = 0; i < 2 * h; i++) z1[i] -= z0[i];
    for (int i = 0; i < 2 * h2; i++) z1[i] -= z2[i];
    memset(out, 0, (size_t)2 * n * sizeof(long long));
    for (int i = 0; i < 2 * h; i++) out[i] += z0[i];
    for (int i = 0; i < 2 * h2; i++) out[i + h] += z1[i];
    for (int i = 0; i < 2 * h2; i++) out[i + 2 * h] += z2[i];
    tfree(z0); tfree(z1); tfree(z2); tfree(as); tfree(bs);
}

int big_mul_karatsuba(const int *a, int na, const int *b, int nb, int *out) {
    int n = MAX(na, nb);
    long long *A = (long long *)tcalloc((size_t)n, sizeof(long long));
    long long *Bv = (long long *)tcalloc((size_t)n, sizeof(long long));
    long long *R = (long long *)tmalloc((size_t)2 * n * sizeof(long long));
    for (int i = 0; i < na; i++) A[i] = a[i];
    for (int i = 0; i < nb; i++) Bv[i] = b[i];
    kara(A, Bv, n, R);
    int len = normalize(R, 2 * n, out);
    tfree(A); tfree(Bv); tfree(R);
    return len;
}

/* Çarpım ağacı (D&C): lo·(lo+1)·…·hi */
static int prod_range(int lo, int hi, int *out, int use_k) {
    if (lo > hi) { out[0] = 1; return 1; }
    if (lo == hi) {
        int n = 0, v = lo;
        if (v == 0) { out[0] = 0; return 1; }
        while (v) { out[n++] = v % 10; v /= 10; }
        return n;
    }
    int mid = lo + (hi - lo) / 2;
    int cap = (hi - lo + 1) * 11 + 16;
    int *L = (int *)tmalloc((size_t)cap * sizeof(int));
    int *R = (int *)tmalloc((size_t)cap * sizeof(int));
    int nl = prod_range(lo, mid, L, use_k);
    int nr = prod_range(mid + 1, hi, R, use_k);
    int n = use_k ? big_mul_karatsuba(L, nl, R, nr, out) : big_mul_school(L, nl, R, nr, out);
    tfree(L);
    tfree(R);
    return n;
}

int big_factorial_ratio(int n, int k, int *out, int cap, int use_karatsuba) {
    (void)cap;
    return prod_range(n - k + 1, n, out, use_karatsuba);
}

/* ---------- Matris çarpımı ---------- */
void mat_mul_naive(const double *A, const double *B, double *C, int n) {
    for (int i = 0; i < n * n; i++) C[i] = 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < n; k++) {
            double a = A[i * n + k];
            if (a == 0) continue;
            for (int j = 0; j < n; j++) C[i * n + j] += a * B[k * n + j];
        }
}

static void madd(const double *A, const double *B, double *C, int n, double sb) {
    for (int i = 0; i < n * n; i++) C[i] = A[i] + sb * B[i];
}

/* Strassen: 7 özyinelemeli çarpım => O(n^log2(7)) ≈ O(n^2.807) */
void mat_mul_strassen(const double *A, const double *B, double *C, int n) {
    if (n <= 64) { mat_mul_naive(A, B, C, n); return; }
    int h = n / 2;
    size_t hs = (size_t)h * h;
    double *blk = (double *)tmalloc(hs * 21 * sizeof(double));
    double *A11 = blk, *A12 = blk + hs, *A21 = blk + 2 * hs, *A22 = blk + 3 * hs;
    double *B11 = blk + 4 * hs, *B12 = blk + 5 * hs, *B21 = blk + 6 * hs, *B22 = blk + 7 * hs;
    double *M[7];
    for (int i = 0; i < 7; i++) M[i] = blk + (8 + i) * hs;
    double *T1 = blk + 15 * hs, *T2 = blk + 16 * hs;
    for (int i = 0; i < h; i++)
        for (int j = 0; j < h; j++) {
            A11[i * h + j] = A[i * n + j];          A12[i * h + j] = A[i * n + j + h];
            A21[i * h + j] = A[(i + h) * n + j];    A22[i * h + j] = A[(i + h) * n + j + h];
            B11[i * h + j] = B[i * n + j];          B12[i * h + j] = B[i * n + j + h];
            B21[i * h + j] = B[(i + h) * n + j];    B22[i * h + j] = B[(i + h) * n + j + h];
        }
    madd(A11, A22, T1, h, 1); madd(B11, B22, T2, h, 1); mat_mul_strassen(T1, T2, M[0], h);
    madd(A21, A22, T1, h, 1); mat_mul_strassen(T1, B11, M[1], h);
    madd(B12, B22, T2, h, -1); mat_mul_strassen(A11, T2, M[2], h);
    madd(B21, B11, T2, h, -1); mat_mul_strassen(A22, T2, M[3], h);
    madd(A11, A12, T1, h, 1); mat_mul_strassen(T1, B22, M[4], h);
    madd(A21, A11, T1, h, -1); madd(B11, B12, T2, h, 1); mat_mul_strassen(T1, T2, M[5], h);
    madd(A12, A22, T1, h, -1); madd(B21, B22, T2, h, 1); mat_mul_strassen(T1, T2, M[6], h);
    for (int i = 0; i < h; i++)
        for (int j = 0; j < h; j++) {
            size_t k = (size_t)i * h + j;
            C[i * n + j] = M[0][k] + M[3][k] - M[4][k] + M[6][k];
            C[i * n + j + h] = M[2][k] + M[4][k];
            C[(i + h) * n + j] = M[1][k] + M[3][k];
            C[(i + h) * n + j + h] = M[0][k] - M[1][k] + M[2][k] + M[5][k];
        }
    tfree(blk);
}

/* Matris üssü (Binary Exponentiation): O(log e) çarpım */
void mat_pow(const double *A, double *R, int n, long long e, int use_strassen) {
    size_t sz = (size_t)n * n;
    double *base = (double *)tmalloc(sz * sizeof(double));
    double *tmp = (double *)tmalloc(sz * sizeof(double));
    memcpy(base, A, sz * sizeof(double));
    for (size_t i = 0; i < sz; i++) R[i] = 0;
    for (int i = 0; i < n; i++) R[i * n + i] = 1;
    while (e > 0) {
        if (e & 1) {
            if (use_strassen) mat_mul_strassen(R, base, tmp, n); else mat_mul_naive(R, base, tmp, n);
            memcpy(R, tmp, sz * sizeof(double));
        }
        e >>= 1;
        if (e) {
            if (use_strassen) mat_mul_strassen(base, base, tmp, n); else mat_mul_naive(base, base, tmp, n);
            memcpy(base, tmp, sz * sizeof(double));
        }
    }
    tfree(base);
    tfree(tmp);
}

long long mod_pow(long long b, long long e, long long m) {
    long long r = 1 % m;
    b %= m;
    while (e > 0) {
        if (e & 1) r = (long long)((__int128)r * b % m);
        b = (long long)((__int128)b * b % m);
        e >>= 1;
    }
    return r;
}

/* ---------- Maksimum alt dizi ---------- */
double max_subarray_brute(const double *a, int n, int *l, int *r) {
    double best = -INF_D;
    for (int i = 0; i < n; i++) {
        double s = 0;
        for (int j = i; j < n; j++) {
            s += a[j];
            if (s > best) { best = s; *l = i; *r = j; }
        }
    }
    return best;
}

static double msa_rec(const double *a, int lo, int hi, int *l, int *r) {
    if (lo == hi) { *l = lo; *r = hi; return a[lo]; }
    int mid = (lo + hi) / 2, l1, r1, l2, r2;
    double left = msa_rec(a, lo, mid, &l1, &r1);
    double right = msa_rec(a, mid + 1, hi, &l2, &r2);
    double s = 0, bl = -INF_D, br = -INF_D;
    int cl = mid, cr = mid + 1;
    for (int i = mid; i >= lo; i--) { s += a[i]; if (s > bl) { bl = s; cl = i; } }
    s = 0;
    for (int i = mid + 1; i <= hi; i++) { s += a[i]; if (s > br) { br = s; cr = i; } }
    double cross = bl + br;
    if (left >= right && left >= cross) { *l = l1; *r = r1; return left; }
    if (right >= left && right >= cross) { *l = l2; *r = r2; return right; }
    *l = cl; *r = cr;
    return cross;
}
double max_subarray_dnc(const double *a, int n, int *l, int *r) { return msa_rec(a, 0, n - 1, l, r); }

double max_subarray_kadane(const double *a, int n, int *l, int *r) {
    double best = a[0], cur = a[0];
    int s = 0;
    *l = *r = 0;
    for (int i = 1; i < n; i++) {
        if (cur < 0) { cur = a[i]; s = i; } else cur += a[i];
        if (cur > best) { best = cur; *l = s; *r = i; }
    }
    return best;
}

/* ---------- En yakın nokta çifti ---------- */
static double pdist2(const Pt *a, const Pt *b) {
    double dx = a->x - b->x, dy = a->y - b->y;
    return sqrt(dx * dx + dy * dy);
}

double closest_pair_brute(const Pt *p, int n, int *bi, int *bj) {
    double best = INF_D;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            double d = pdist2(&p[i], &p[j]);
            if (d < best) { best = d; *bi = p[i].id; *bj = p[j].id; }
        }
    return best;
}

typedef struct { Pt *a, *tmp; double best; int bi, bj; } CP;

static void cp_upd(CP *c, const Pt *x, const Pt *y) {
    double d = pdist2(x, y);
    if (d < c->best) { c->best = d; c->bi = x->id; c->bj = y->id; }
}

static void cp_rec(CP *c, int l, int r) { /* [l, r) x'e göre sıralı; çıkışta y'ye göre sıralı */
    if (r - l <= 3) {
        for (int i = l; i < r; i++)
            for (int j = i + 1; j < r; j++) cp_upd(c, &c->a[i], &c->a[j]);
        for (int i = l + 1; i < r; i++) { /* y'ye göre insertion */
            Pt v = c->a[i];
            int j = i - 1;
            while (j >= l && c->a[j].y > v.y) { c->a[j + 1] = c->a[j]; j--; }
            c->a[j + 1] = v;
        }
        return;
    }
    int m = (l + r) / 2;
    double midx = c->a[m].x;
    cp_rec(c, l, m);
    cp_rec(c, m, r);
    /* y'ye göre birleştir */
    int i = l, j = m, k = 0;
    while (i < m && j < r) c->tmp[k++] = (c->a[j].y < c->a[i].y) ? c->a[j++] : c->a[i++];
    while (i < m) c->tmp[k++] = c->a[i++];
    while (j < r) c->tmp[k++] = c->a[j++];
    memcpy(c->a + l, c->tmp, (size_t)k * sizeof(Pt));
    /* şerit: |x - midx| < best olan noktalar, her biri en fazla ~7 komşu ile */
    int ts = 0;
    for (int q = l; q < r; q++) {
        if (fabs(c->a[q].x - midx) < c->best) {
            for (int t = ts - 1; t >= 0 && c->a[q].y - c->tmp[t].y < c->best; t--) cp_upd(c, &c->a[q], &c->tmp[t]);
            c->tmp[ts++] = c->a[q];
        }
    }
}

double closest_pair_dnc(const Pt *p, int n, int *bi, int *bj) {
    if (n < 2) return INF_D;
    CP c;
    c.a = (Pt *)tmalloc((size_t)n * sizeof(Pt));
    c.tmp = (Pt *)tmalloc((size_t)n * sizeof(Pt));
    double *kx = (double *)tmalloc((size_t)n * sizeof(double));
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) kx[i] = p[i].x;
    argsort_double(kx, n, idx, 0);
    for (int i = 0; i < n; i++) c.a[i] = p[idx[i]];
    c.best = INF_D;
    c.bi = c.bj = -1;
    cp_rec(&c, 0, n);
    *bi = c.bi;
    *bj = c.bj;
    double res = c.best;
    tfree(c.a); tfree(c.tmp); tfree(kx); tfree(idx);
    return res;
}

/* ---------- Dışbükey örtü ---------- */
static double cross(const Pt *o, const Pt *a, const Pt *b) {
    return (a->x - o->x) * (b->y - o->y) - (a->y - o->y) * (b->x - o->x);
}

/* QuickHull (D&C): a->b doğrusunun SAĞINDAKİ noktalarda en uzak c'yi bul, iki alt probleme böl.
 * Ortalama O(n log n), en kötü O(n^2). */
static void qh_rec(const Pt *p, const int *set, int n, int a, int b, int *hull, int *hn) {
    if (n == 0) return;
    int c = -1;
    double best = 0;
    for (int i = 0; i < n; i++) {
        double d = -cross(&p[a], &p[b], &p[set[i]]);
        if (d > best) { best = d; c = set[i]; }
    }
    if (c < 0) return;
    int *s1 = (int *)tmalloc((size_t)n * sizeof(int));
    int *s2 = (int *)tmalloc((size_t)n * sizeof(int));
    int n1 = 0, n2 = 0;
    for (int i = 0; i < n; i++) {
        int q = set[i];
        if (q == c) continue;
        if (-cross(&p[a], &p[c], &p[q]) > 1e-12) s1[n1++] = q;
        else if (-cross(&p[c], &p[b], &p[q]) > 1e-12) s2[n2++] = q;
    }
    qh_rec(p, s1, n1, a, c, hull, hn);
    hull[(*hn)++] = c;
    qh_rec(p, s2, n2, c, b, hull, hn);
    tfree(s1);
    tfree(s2);
}

int convex_hull_quickhull(const Pt *p, int n, int *hull) {
    if (n < 3) { for (int i = 0; i < n; i++) hull[i] = i; return n; }
    int A = 0, B = 0;
    for (int i = 1; i < n; i++) {
        if (p[i].x < p[A].x || (p[i].x == p[A].x && p[i].y < p[A].y)) A = i;
        if (p[i].x > p[B].x || (p[i].x == p[B].x && p[i].y > p[B].y)) B = i;
    }
    int *lo = (int *)tmalloc((size_t)n * sizeof(int));
    int *up = (int *)tmalloc((size_t)n * sizeof(int));
    int nl = 0, nu = 0;
    for (int i = 0; i < n; i++) {
        double c = cross(&p[A], &p[B], &p[i]);
        if (c < -1e-12) lo[nl++] = i;
        else if (c > 1e-12) up[nu++] = i;
    }
    int hn = 0;
    hull[hn++] = A;
    qh_rec(p, lo, nl, A, B, hull, &hn);
    hull[hn++] = B;
    qh_rec(p, up, nu, B, A, hull, &hn);
    tfree(lo);
    tfree(up);
    return hn;
}

/* Andrew Monotone Chain: O(n log n) sıralama + O(n) tarama */
int convex_hull_monotone(const Pt *p, int n, int *hull) {
    if (n < 3) { for (int i = 0; i < n; i++) hull[i] = i; return n; }
    double *key = (double *)tmalloc((size_t)n * sizeof(double));
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    /* x, eşitlikte y: ikinci anahtarı küçük bir pertürbasyonla değil, iki geçişli kararlı sıralamayla */
    for (int i = 0; i < n; i++) key[i] = p[i].y;
    argsort_double(key, n, idx, 0);
    int *idx2 = (int *)tmalloc((size_t)n * sizeof(int));
    double *kx = (double *)tmalloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) kx[i] = p[idx[i]].x;
    argsort_double(kx, n, idx2, 0);
    int *ord = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) ord[i] = idx[idx2[i]];
    int *H = (int *)tmalloc((size_t)(2 * n + 1) * sizeof(int));
    int k = 0;
    for (int i = 0; i < n; i++) {
        while (k >= 2 && cross(&p[H[k - 2]], &p[H[k - 1]], &p[ord[i]]) <= 1e-12) k--;
        H[k++] = ord[i];
    }
    for (int i = n - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && cross(&p[H[k - 2]], &p[H[k - 1]], &p[ord[i]]) <= 1e-12) k--;
        H[k++] = ord[i];
    }
    k--; /* son nokta ilk ile aynı */
    memcpy(hull, H, (size_t)k * sizeof(int));
    tfree(key); tfree(idx); tfree(idx2); tfree(kx); tfree(ord); tfree(H);
    return k;
}

/* ---------- FFT (özyinelemeli Cooley-Tukey): T(n) = 2T(n/2) + O(n) => O(n log n) ---------- */
void fft(double *re, double *im, int n, int invert) {
    if (n == 1) return;
    int h = n / 2;
    double *er = (double *)tmalloc((size_t)h * 4 * sizeof(double));
    double *ei = er + h, *orr = er + 2 * h, *oi = er + 3 * h;
    for (int i = 0; i < h; i++) {
        er[i] = re[2 * i]; ei[i] = im[2 * i];
        orr[i] = re[2 * i + 1]; oi[i] = im[2 * i + 1];
    }
    fft(er, ei, h, invert);
    fft(orr, oi, h, invert);
    double ang = 2 * 3.14159265358979323846 / n * (invert ? -1 : 1);
    for (int k = 0; k < h; k++) {
        double wr = cos(ang * k), wi = sin(ang * k);
        double tr = wr * orr[k] - wi * oi[k], ti = wr * oi[k] + wi * orr[k];
        re[k] = er[k] + tr; im[k] = ei[k] + ti;
        re[k + h] = er[k] - tr; im[k + h] = ei[k] - ti;
        if (invert) { re[k] /= 2; im[k] /= 2; re[k + h] /= 2; im[k + h] /= 2; }
    }
    tfree(er);
}

void convolve_fft(const double *a, int na, const double *b, int nb, double *out) {
    int n = 1;
    while (n < na + nb - 1) n <<= 1;
    double *ar = (double *)tcalloc((size_t)n * 4, sizeof(double));
    double *ai = ar + n, *br = ar + 2 * n, *bi = ar + 3 * n;
    for (int i = 0; i < na; i++) ar[i] = a[i];
    for (int i = 0; i < nb; i++) br[i] = b[i];
    fft(ar, ai, n, 0);
    fft(br, bi, n, 0);
    for (int i = 0; i < n; i++) {
        double r = ar[i] * br[i] - ai[i] * bi[i], im = ar[i] * bi[i] + ai[i] * br[i];
        ar[i] = r; ai[i] = im;
    }
    fft(ar, ai, n, 1);
    for (int i = 0; i < na + nb - 1; i++) out[i] = ar[i];
    tfree(ar);
}

void convolve_naive(const double *a, int na, const double *b, int nb, double *out) {
    for (int i = 0; i < na + nb - 1; i++) out[i] = 0;
    for (int i = 0; i < na; i++)
        for (int j = 0; j < nb; j++) out[i + j] += a[i] * b[j];
}

/* ---------- Ters çevrim sayımı ---------- */
static long long inv_rec(int *a, int *buf, int lo, int hi) {
    if (hi - lo < 1) return 0;
    int mid = (lo + hi) / 2;
    long long c = inv_rec(a, buf, lo, mid) + inv_rec(a, buf, mid + 1, hi);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        if (a[j] < a[i]) { c += mid - i + 1; buf[k++] = a[j++]; }
        else buf[k++] = a[i++];
    }
    while (i <= mid) buf[k++] = a[i++];
    while (j <= hi) buf[k++] = a[j++];
    memcpy(a + lo, buf + lo, (size_t)(hi - lo + 1) * sizeof(int));
    return c;
}
long long inversions_merge(const int *a, int n) {
    if (n < 2) return 0;
    int *c = (int *)tmalloc((size_t)n * sizeof(int));
    int *buf = (int *)tmalloc((size_t)n * sizeof(int));
    memcpy(c, a, (size_t)n * sizeof(int));
    long long r = inv_rec(c, buf, 0, n - 1);
    tfree(c);
    tfree(buf);
    return r;
}
long long inversions_brute(const int *a, int n) {
    long long c = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) c += a[i] > a[j];
    return c;
}

/* ---------- Çoğunluk elemanı ---------- */
static int maj_rec(const int *a, int lo, int hi) {
    if (lo == hi) return a[lo];
    int mid = (lo + hi) / 2;
    int L = maj_rec(a, lo, mid), R = maj_rec(a, mid + 1, hi);
    if (L == R) return L;
    int cl = 0, cr = 0;
    for (int i = lo; i <= hi; i++) { cl += a[i] == L; cr += a[i] == R; }
    int half = (hi - lo + 1) / 2;
    if (cl > half) return L;
    if (cr > half) return R;
    return -1;
}
int majority_dnc(const int *a, int n) {
    if (n == 0) return -1;
    int c = maj_rec(a, 0, n - 1);
    if (c < 0) return -1;
    int cnt = 0;
    for (int i = 0; i < n; i++) cnt += a[i] == c;
    return cnt > n / 2 ? c : -1;
}
int majority_boyer_moore(const int *a, int n) {
    int cand = -1, cnt = 0;
    for (int i = 0; i < n; i++) {
        if (cnt == 0) { cand = a[i]; cnt = 1; }
        else cnt += a[i] == cand ? 1 : -1;
    }
    cnt = 0;
    for (int i = 0; i < n; i++) cnt += a[i] == cand;
    return cnt > n / 2 ? cand : -1;
}

/* ---------- Tepe bulma ---------- */
int peak_find_dnc(const double *a, int n, int *probes) {
    int lo = 0, hi = n - 1, pr = 0;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        pr++;
        if (a[mid] < a[mid + 1]) lo = mid + 1;
        else hi = mid;
    }
    if (probes) *probes = pr;
    return lo;
}
int peak_find_linear(const double *a, int n) {
    int b = 0;
    for (int i = 1; i < n; i++)
        if (a[i] > a[b]) b = i;
    return b;
}

/* ---------- Min-Max ---------- */
static void mm_rec(const int *a, int lo, int hi, int *mn, int *mx, long long *cmp) {
    if (lo == hi) { *mn = *mx = a[lo]; return; }
    if (hi == lo + 1) {
        (*cmp)++;
        if (a[lo] < a[hi]) { *mn = a[lo]; *mx = a[hi]; } else { *mn = a[hi]; *mx = a[lo]; }
        return;
    }
    int mid = (lo + hi) / 2, m1, x1, m2, x2;
    mm_rec(a, lo, mid, &m1, &x1, cmp);
    mm_rec(a, mid + 1, hi, &m2, &x2, cmp);
    *cmp += 2;
    *mn = m1 < m2 ? m1 : m2;
    *mx = x1 > x2 ? x1 : x2;
}
void minmax_dnc(const int *a, int n, int *mn, int *mx, long long *cmp) {
    *cmp = 0;
    mm_rec(a, 0, n - 1, mn, mx, cmp);
}
void minmax_naive(const int *a, int n, int *mn, int *mx, long long *cmp) {
    *mn = *mx = a[0];
    *cmp = 0;
    for (int i = 1; i < n; i++) {
        (*cmp)++;
        if (a[i] < *mn) *mn = a[i];
        (*cmp)++;
        if (a[i] > *mx) *mx = a[i];
    }
}

/* ---------- K-yollu birleştirme ---------- */
void kway_merge_heap(int **lists, const int *lens, int k, int *out) {
    int *hv = (int *)tmalloc((size_t)k * sizeof(int)); /* yığın: liste indeksleri */
    int *pos = (int *)tcalloc((size_t)k, sizeof(int));
    int hs = 0, o = 0;
#define HKEY(t) lists[hv[t]][pos[hv[t]]]
    for (int i = 0; i < k; i++)
        if (lens[i] > 0) {
            int c = hs++;
            hv[c] = i;
            while (c > 0 && HKEY((c - 1) / 2) > HKEY(c)) {
                int t = hv[c]; hv[c] = hv[(c - 1) / 2]; hv[(c - 1) / 2] = t;
                c = (c - 1) / 2;
            }
        }
    while (hs > 0) {
        int l = hv[0];
        out[o++] = lists[l][pos[l]++];
        if (pos[l] >= lens[l]) hv[0] = hv[--hs];
        int c = 0;
        for (;;) {
            int s = c, a = 2 * c + 1, b = a + 1;
            if (a < hs && HKEY(a) < HKEY(s)) s = a;
            if (b < hs && HKEY(b) < HKEY(s)) s = b;
            if (s == c) break;
            int t = hv[c]; hv[c] = hv[s]; hv[s] = t;
            c = s;
        }
    }
#undef HKEY
    tfree(hv);
    tfree(pos);
}

void kway_merge_sequential(int **lists, const int *lens, int k, int *out) {
    int total = 0;
    for (int i = 0; i < k; i++) total += lens[i];
    int *tmp = (int *)tmalloc((size_t)(total > 0 ? total : 1) * sizeof(int));
    int cur = 0;
    for (int l = 0; l < k; l++) {
        int i = 0, j = 0, o = 0;
        while (i < cur && j < lens[l]) tmp[o++] = out[i] <= lists[l][j] ? out[i++] : lists[l][j++];
        while (i < cur) tmp[o++] = out[i++];
        while (j < lens[l]) tmp[o++] = lists[l][j++];
        memcpy(out, tmp, (size_t)o * sizeof(int));
        cur = o;
    }
    tfree(tmp);
}
