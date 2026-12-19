/*
 * greedy.c - Açgözlü algoritmalar. Not: açgözlü seçim her problemde optimal değildir;
 * optimal olduğu durumlar (Activity Selection, Fractional Knapsack, Huffman, Optimal Merge,
 * Interval Partitioning, Gas Station) ile yaklaşık kaldığı durumlar (Coin Change - keyfi
 * para birimleri, Set Cover, Bin Packing) lab/rapor kısmında ayrıca karşılaştırılır.
 */
#include <string.h>

#include "algos.h"

/* ---------- Activity Selection / Interval Scheduling: bitiş zamanına göre sırala, O(n log n) ---------- */
int activity_selection(const Interval *iv, int n, int *chosen) {
    double *f = (double *)tmalloc((size_t)n * sizeof(double));
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) f[i] = iv[i].f;
    argsort_double(f, n, idx, 0);
    int c = 0;
    double last = -INF_D;
    for (int k = 0; k < n; k++) {
        const Interval *x = &iv[idx[k]];
        if (x->s >= last) {
            if (chosen) chosen[c] = idx[k];
            c++;
            last = x->f;
        }
    }
    tfree(f);
    tfree(idx);
    return c;
}

/* ---------- Fractional Knapsack: değer/ağırlık oranına göre, O(n log n) — OPTİMAL ---------- */
double fractional_knapsack(const double *val, const double *wt, int n, double cap, double *take) {
    double *ratio = (double *)tmalloc((size_t)n * sizeof(double));
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) {
        ratio[i] = val[i] / wt[i];
        if (take) take[i] = 0;
    }
    argsort_double(ratio, n, idx, 1);
    double total = 0;
    for (int k = 0; k < n && cap > 1e-12; k++) {
        int i = idx[k];
        double t = wt[i] <= cap ? 1.0 : cap / wt[i];
        total += val[i] * t;
        cap -= wt[i] * t;
        if (take) take[i] = t;
    }
    tfree(ratio);
    tfree(idx);
    return total;
}

/* ---------- Job Sequencing with Deadlines: kâra göre azalan, en geç boş slot (Union-Find), O(n log n) ---------- */
static int slot_find(int *par, int x) {
    while (par[x] != x) { par[x] = par[par[x]]; x = par[x]; }
    return x;
}
int job_sequencing(const int *deadline, const double *profit, int n, int *slot_job, double *total) {
    int maxd = 0;
    for (int i = 0; i < n; i++) maxd = MAX(maxd, deadline[i]);
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    argsort_double(profit, n, idx, 1);
    int *par = (int *)tmalloc((size_t)(maxd + 1) * sizeof(int));
    for (int i = 0; i <= maxd; i++) par[i] = i;
    for (int i = 1; i <= maxd && slot_job; i++) slot_job[i] = -1;
    int cnt = 0;
    double tot = 0;
    for (int k = 0; k < n; k++) {
        int j = idx[k];
        int s = slot_find(par, MIN(deadline[j], maxd));
        if (s > 0) {
            if (slot_job) slot_job[s] = j;
            par[s] = s - 1; /* bu slot doldu, bir öncekine bağla */
            cnt++;
            tot += profit[j];
        }
    }
    if (total) *total = tot;
    tfree(idx);
    tfree(par);
    return cnt;
}

/* ---------- Huffman Coding: min-yığın, O(n log n) — OPTİMAL önek kodu ---------- */
int huffman_code_lengths(const long long *freq, int n, int *len, long long *total_bits) {
    if (n == 1) { len[0] = 1; *total_bits = freq[0]; return 1; }
    int m = 2 * n - 1;
    long long *w = (long long *)tmalloc((size_t)m * sizeof(long long));
    int *parent = (int *)tmalloc((size_t)m * sizeof(int));
    int *heap = (int *)tmalloc((size_t)m * sizeof(int));
    int hs = 0;
    for (int i = 0; i < n; i++) w[i] = freq[i];
#define HUP(c) do { int _c = (c); while (_c > 0 && w[heap[(_c - 1) / 2]] > w[heap[_c]]) { int t = heap[_c]; heap[_c] = heap[(_c - 1) / 2]; heap[(_c - 1) / 2] = t; _c = (_c - 1) / 2; } } while (0)
    for (int i = 0; i < n; i++) { heap[hs++] = i; HUP(hs - 1); }
    int next = n;
    while (hs > 1) {
        int pick[2];
        for (int t = 0; t < 2; t++) {
            pick[t] = heap[0];
            heap[0] = heap[--hs];
            int c = 0;
            for (;;) {
                int s = c, a = 2 * c + 1, b = a + 1;
                if (a < hs && w[heap[a]] < w[heap[s]]) s = a;
                if (b < hs && w[heap[b]] < w[heap[s]]) s = b;
                if (s == c) break;
                int tt = heap[c]; heap[c] = heap[s]; heap[s] = tt;
                c = s;
            }
        }
        w[next] = w[pick[0]] + w[pick[1]];
        parent[pick[0]] = parent[pick[1]] = next;
        heap[hs++] = next;
        HUP(hs - 1);
        next++;
    }
#undef HUP
    parent[m - 1] = -1;
    long long bits = 0;
    int maxl = 0;
    for (int i = 0; i < n; i++) {
        int d = 0;
        for (int v = i; parent[v] >= 0; v = parent[v]) d++;
        len[i] = d;
        bits += freq[i] * d;
        maxl = MAX(maxl, d);
    }
    *total_bits = bits;
    tfree(w);
    tfree(parent);
    tfree(heap);
    return maxl;
}

/* ---------- Greedy Coin Change: en büyük birimden başla (kanonik sistemlerde optimal) ---------- */
int coin_change_greedy(const int *coins, int nc, int amount, int *used) {
    /* coins azalan sırada varsayılır */
    int cnt = 0;
    for (int i = 0; i < nc; i++) {
        int k = amount / coins[i];
        if (used) used[i] = k;
        cnt += k;
        amount -= k * coins[i];
    }
    return amount == 0 ? cnt : -1;
}

/* ---------- Interval Partitioning: başlangıca göre sırala + en erken biten oda (min-yığın), O(n log n) ---------- */
int interval_partitioning(const Interval *iv, int n, int *room) {
    double *s = (double *)tmalloc((size_t)n * sizeof(double));
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) s[i] = iv[i].s;
    argsort_double(s, n, idx, 0);
    double *endt = (double *)tmalloc((size_t)n * sizeof(double)); /* oda bitiş zamanı */
    int *heap = (int *)tmalloc((size_t)n * sizeof(int));          /* oda indeksleri */
    int hs = 0, rooms = 0;
    for (int k = 0; k < n; k++) {
        int i = idx[k];
        int r;
        if (hs > 0 && endt[heap[0]] <= iv[i].s) {
            r = heap[0];
            endt[r] = iv[i].f;
            int c = 0; /* aşağı kaydır */
            for (;;) {
                int sm = c, a = 2 * c + 1, b = a + 1;
                if (a < hs && endt[heap[a]] < endt[heap[sm]]) sm = a;
                if (b < hs && endt[heap[b]] < endt[heap[sm]]) sm = b;
                if (sm == c) break;
                int t = heap[c]; heap[c] = heap[sm]; heap[sm] = t;
                c = sm;
            }
        } else {
            r = rooms++;
            endt[r] = iv[i].f;
            int c = hs++;
            heap[c] = r;
            while (c > 0 && endt[heap[(c - 1) / 2]] > endt[heap[c]]) {
                int t = heap[c]; heap[c] = heap[(c - 1) / 2]; heap[(c - 1) / 2] = t;
                c = (c - 1) / 2;
            }
        }
        if (room) room[i] = r;
    }
    tfree(s); tfree(idx); tfree(endt); tfree(heap);
    return rooms;
}

/* ---------- Minimum Platforms (şarj istasyonu sayısı): iki sıralı dizi + iki işaretçi ---------- */
int min_platforms(const double *arr, const double *dep, int n) {
    int *ia = (int *)tmalloc((size_t)n * sizeof(int));
    int *id = (int *)tmalloc((size_t)n * sizeof(int));
    argsort_double(arr, n, ia, 0);
    argsort_double(dep, n, id, 0);
    int i = 0, j = 0, cur = 0, best = 0;
    while (i < n) {
        if (arr[ia[i]] < dep[id[j]]) { cur++; i++; best = MAX(best, cur); }
        else { cur--; j++; }
    }
    tfree(ia);
    tfree(id);
    return best;
}

/* ---------- Optimal Merge Pattern: her seferinde en küçük iki dosyayı birleştir, O(n log n) ---------- */
long long optimal_merge_pattern(const long long *sizes, int n) {
    long long *h = (long long *)tmalloc((size_t)n * sizeof(long long));
    int hs = 0;
#define PUSH(v) do { int c = hs++; h[c] = (v); while (c > 0 && h[(c - 1) / 2] > h[c]) { long long t = h[c]; h[c] = h[(c - 1) / 2]; h[(c - 1) / 2] = t; c = (c - 1) / 2; } } while (0)
    for (int i = 0; i < n; i++) PUSH(sizes[i]);
    long long cost = 0;
    while (hs > 1) {
        long long x[2];
        for (int t = 0; t < 2; t++) {
            x[t] = h[0];
            h[0] = h[--hs];
            int c = 0;
            for (;;) {
                int s = c, a = 2 * c + 1, b = a + 1;
                if (a < hs && h[a] < h[s]) s = a;
                if (b < hs && h[b] < h[s]) s = b;
                if (s == c) break;
                long long tt = h[c]; h[c] = h[s]; h[s] = tt;
                c = s;
            }
        }
        cost += x[0] + x[1];
        PUSH(x[0] + x[1]);
    }
#undef PUSH
    tfree(h);
    return cost;
}

/* ---------- Greedy Set Cover: her adımda en çok yeni elemanı kapsayan küme, H(n) yaklaşım ---------- */
int set_cover_greedy(int universe, int nsets, const int *off, const int *items, int *chosen) {
    char *cov = (char *)tcalloc((size_t)universe, 1);
    char *used = (char *)tcalloc((size_t)nsets, 1);
    int covered = 0, c = 0;
    while (covered < universe) {
        int best = -1, bg = 0;
        for (int s = 0; s < nsets; s++) {
            if (used[s]) continue;
            int g = 0;
            for (int k = off[s]; k < off[s + 1]; k++) g += !cov[items[k]];
            if (g > bg) { bg = g; best = s; }
        }
        if (best < 0) break; /* kalan elemanlar hiçbir kümede yok */
        used[best] = 1;
        chosen[c++] = best;
        for (int k = off[best]; k < off[best + 1]; k++)
            if (!cov[items[k]]) { cov[items[k]] = 1; covered++; }
    }
    tfree(cov);
    tfree(used);
    return c;
}

/* ---------- Bin Packing sezgiselleri ---------- */
int bin_pack_next_fit(const double *w, int n, double cap) {
    int bins = 0;
    double left = 0;
    for (int i = 0; i < n; i++) {
        if (bins == 0 || w[i] > left + 1e-12) { bins++; left = cap; }
        left -= w[i];
    }
    return bins;
}
int bin_pack_first_fit(const double *w, int n, double cap) {
    double *left = (double *)tmalloc((size_t)n * sizeof(double));
    int bins = 0;
    for (int i = 0; i < n; i++) {
        int b = 0;
        while (b < bins && left[b] < w[i] - 1e-12) b++;
        if (b == bins) left[bins++] = cap;
        left[b] -= w[i];
    }
    tfree(left);
    return bins;
}
int bin_pack_first_fit_decreasing(const double *w, int n, double cap) {
    int *idx = (int *)tmalloc((size_t)n * sizeof(int));
    double *s = (double *)tmalloc((size_t)n * sizeof(double));
    argsort_double(w, n, idx, 1);
    for (int i = 0; i < n; i++) s[i] = w[idx[i]];
    int r = bin_pack_first_fit(s, n, cap);
    tfree(idx);
    tfree(s);
    return r;
}
int bin_pack_best_fit(const double *w, int n, double cap) {
    double *left = (double *)tmalloc((size_t)n * sizeof(double));
    int bins = 0;
    for (int i = 0; i < n; i++) {
        int best = -1;
        for (int b = 0; b < bins; b++)
            if (left[b] >= w[i] - 1e-12 && (best < 0 || left[b] < left[best])) best = b;
        if (best < 0) { best = bins; left[bins++] = cap; }
        left[best] -= w[i];
    }
    tfree(left);
    return bins;
}

/* ---------- Gas Station (elektrikli servis aracı, dairesel tur): O(n) ---------- */
int gas_station(const double *gas, const double *cost, int n) {
    double total = 0, tank = 0;
    int start = 0;
    for (int i = 0; i < n; i++) {
        double d = gas[i] - cost[i];
        total += d;
        tank += d;
        if (tank < 0) { start = i + 1; tank = 0; }
    }
    return total >= 0 ? start % n : -1;
}
