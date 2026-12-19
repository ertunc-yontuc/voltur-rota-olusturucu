/*
 * sorting.h - Scooter kayıtlarını anahtara göre sıralayan 10 (+1) algoritma.
 * Anahtar örnekleri: batarya yüzdesi (0..100), öncelik puanı, son sinyal zamanı.
 * Tüm algoritmalar elle kodlanmıştır (qsort vb. kullanılmaz).
 */
#ifndef SORTING_H
#define SORTING_H

#include "common.h"

typedef struct {
    int key;   /* sıralama anahtarı (negatif olmayan tamsayı) */
    int id;    /* scooter indeksi */
} SortRec;

typedef struct {
    long long cmp;   /* karşılaştırma sayısı */
    long long move;  /* yazma/taşıma sayısı */
} SortStats;

typedef void (*SortFn)(SortRec *a, int n, SortStats *st);

void sort_bubble(SortRec *a, int n, SortStats *st);
void sort_selection(SortRec *a, int n, SortStats *st);
void sort_insertion(SortRec *a, int n, SortStats *st);
void sort_shell(SortRec *a, int n, SortStats *st);
void sort_merge(SortRec *a, int n, SortStats *st);
void sort_quick(SortRec *a, int n, SortStats *st);
void sort_quick_random(SortRec *a, int n, SortStats *st);
void sort_heap(SortRec *a, int n, SortStats *st);
void sort_counting(SortRec *a, int n, SortStats *st);
void sort_radix(SortRec *a, int n, SortStats *st);
void sort_bucket(SortRec *a, int n, SortStats *st);

typedef struct {
    const char *id, *name, *approach, *time_best, *time_avg, *time_worst, *space;
    int stable;
    SortFn fn;
} SortAlgo;

extern const SortAlgo SORT_ALGOS[];
extern const int SORT_ALGO_COUNT;
const SortAlgo *sort_find(const char *id);

int sort_is_sorted(const SortRec *a, int n);

/* ---------- arama ---------- */
/* Hepsi "lower bound" döndürür: key >= x olan ilk indeks (yoksa n).
 * Böylece "bataryası %x'in altındaki scooterlar" = a[0 .. sonuç-1]. */
typedef int (*SearchFn)(const int *a, int n, int x, long long *probes);

int search_linear(const int *a, int n, int x, long long *probes);
int search_binary(const int *a, int n, int x, long long *probes);
int search_jump(const int *a, int n, int x, long long *probes);
int search_exponential(const int *a, int n, int x, long long *probes);
int search_interpolation(const int *a, int n, int x, long long *probes);

typedef struct {
    const char *id, *name, *time_avg, *time_worst, *space, *note;
    SearchFn fn;
} SearchAlgo;

extern const SearchAlgo SEARCH_ALGOS[];
extern const int SEARCH_ALGO_COUNT;

#endif
