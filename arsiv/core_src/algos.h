/*
 * algos.h - Yardımcı alt problemler için Böl ve Yönet, Açgözlü, Dinamik Programlama
 * ve Geri İzleme algoritmaları. Her biri scooter operasyonundaki bir alt soruya bağlanır
 * (bkz. lab.c ve analysis.c).
 */
#ifndef ALGOS_H
#define ALGOS_H

#include "common.h"

typedef struct { double x, y; int id; } Pt;

/* Kararlı merge sort ile indeks sıralaması (açgözlü yöntemlerin ortak ön adımı) */
void argsort_double(const double *key, int n, int *idx, int desc);

/* ======================= BÖL VE YÖNET (dnc.c) ======================= */
int    quickselect(int *a, int n, int k);                         /* k. en küçük (0 tabanlı) */
int    big_mul_school(const int *a, int na, const int *b, int nb, int *out);   /* taban 10, küçük basamak önce */
int    big_mul_karatsuba(const int *a, int na, const int *b, int nb, int *out);
int    big_factorial_ratio(int n, int k, int *out, int cap, int use_karatsuba); /* n!/(n-k)! */
void   mat_mul_naive(const double *A, const double *B, double *C, int n);
void   mat_mul_strassen(const double *A, const double *B, double *C, int n);   /* n = 2^k */
void   mat_pow(const double *A, double *R, int n, long long e, int use_strassen); /* hızlı üs alma */
long long mod_pow(long long b, long long e, long long m);
double max_subarray_brute(const double *a, int n, int *l, int *r);
double max_subarray_dnc(const double *a, int n, int *l, int *r);
double max_subarray_kadane(const double *a, int n, int *l, int *r);
double closest_pair_brute(const Pt *p, int n, int *i, int *j);
double closest_pair_dnc(const Pt *p, int n, int *i, int *j);
int    convex_hull_quickhull(const Pt *p, int n, int *hull);       /* D&C, saat yönü tersine */
int    convex_hull_monotone(const Pt *p, int n, int *hull);        /* Andrew (sıralama tabanlı) */
void   fft(double *re, double *im, int n, int invert);             /* özyinelemeli Cooley-Tukey */
void   convolve_fft(const double *a, int na, const double *b, int nb, double *out);
void   convolve_naive(const double *a, int na, const double *b, int nb, double *out);
long long inversions_merge(const int *a, int n);
long long inversions_brute(const int *a, int n);
int    majority_dnc(const int *a, int n);                          /* yoksa -1 */
int    majority_boyer_moore(const int *a, int n);
int    peak_find_dnc(const double *a, int n, int *probes);
int    peak_find_linear(const double *a, int n);
void   minmax_dnc(const int *a, int n, int *mn, int *mx, long long *cmp);
void   minmax_naive(const int *a, int n, int *mn, int *mx, long long *cmp);
/* k sıralı dizi -> tek dizi (min-yığın): O(N log k) */
void   kway_merge_heap(int **lists, const int *lens, int k, int *out);
void   kway_merge_sequential(int **lists, const int *lens, int k, int *out);

/* ======================= AÇGÖZLÜ (greedy.c) ======================= */
typedef struct { double s, f, w; int id; } Interval;
int    activity_selection(const Interval *iv, int n, int *chosen);
double fractional_knapsack(const double *val, const double *wt, int n, double cap, double *take);
int    job_sequencing(const int *deadline, const double *profit, int n, int *slot_job, double *total);
int    huffman_code_lengths(const long long *freq, int n, int *len, long long *total_bits);
int    coin_change_greedy(const int *coins, int nc, int amount, int *used);
int    interval_partitioning(const Interval *iv, int n, int *room);
int    min_platforms(const double *arr, const double *dep, int n);
long long optimal_merge_pattern(const long long *sizes, int n);
int    set_cover_greedy(int universe, int nsets, const int *set_off, const int *set_items, int *chosen);
int    bin_pack_next_fit(const double *w, int n, double cap);
int    bin_pack_first_fit(const double *w, int n, double cap);
int    bin_pack_first_fit_decreasing(const double *w, int n, double cap);
int    bin_pack_best_fit(const double *w, int n, double cap);
int    gas_station(const double *gas, const double *cost, int n);  /* başlangıç indeksi ya da -1 */

/* ======================= DİNAMİK PROGRAMLAMA (dp.c) ======================= */
long long fib_naive(int n, long long *calls);
long long fib_memo(int n, long long *calls);
long long fib_tab(int n);
double knapsack01(const double *val, const int *wt, int n, int cap, int *take);
double knapsack01_bnb(const double *val, const int *wt, int n, int cap, long long *nodes);
double knapsack_unbounded(const double *val, const int *wt, int n, int cap, int *count);
int    coin_change_min(const int *coins, int nc, int amount, int *used);   /* -1 yoksa */
long long coin_change_ways(const int *coins, int nc, int amount);
int    lcs_table(const char *a, const char *b, char *out);                 /* O(nm) bellek */
int    lcs_hirschberg(const char *a, const char *b, char *out);            /* O(n+m) bellek */
int    lis_quadratic(const int *a, int n);
int    lis_nlogn(const int *a, int n, int *seq);
int    edit_distance(const char *a, const char *b);
long long matrix_chain(const int *dims, int n, char *paren, int cap);      /* n matris, dims n+1 */
double rod_cutting(const double *price, int n, int *cuts, int *ncuts);
int    subset_sum(const int *a, int n, int target, int *take);
int    partition_equal(const int *a, int n, int *side);
double weighted_interval(const Interval *iv, int n, int *chosen, int *nchosen);
int    lps(const char *s, char *out);
double min_path_sum(const double *grid, int R, int C, int *path_len);
long long grid_paths(const char *blocked, int R, int C);
double optimal_bst(const double *freq, int n, int *root);
int    word_break(const char *s, const char **dict, int nd, char *out);

/* ======================= GERİ İZLEME ve DİĞER (backtrack.c) ======================= */
long long n_queens(int n, int *first);
int    sudoku_solve(int *g, long long *nodes);                     /* 81 hücre, 0 = boş */
int    graph_color_backtrack(int n, const char *adj, int *color, long long *nodes);  /* en az renk */
int    graph_color_greedy(int n, const char *adj, int *color);     /* Welsh-Powell */
int    hamiltonian_path(int n, const char *adj, int *path, long long *nodes);
int    sliding_window_max(const double *t, int n, double w, int *best_start);
long long two_pointer_pairs(const int *sorted, int n, int target);  /* a[i]+a[j] <= target çift sayısı */

typedef struct {
    char  **keys;
    int    *vals;
    int     cap, size;
    long long probes;
} HashMap;
void hm_init(HashMap *h, int cap);
void hm_free(HashMap *h);
void hm_put(HashMap *h, const char *key, int val);
int  hm_get(HashMap *h, const char *key);   /* yoksa -1 */
unsigned long long hash_str(const char *s);

#endif
