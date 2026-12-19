/* sorting.h - Merge Sort (böl ve yönet) ile Binary Search; karşılaştırma için Linear Search. */
#ifndef SORTING_H
#define SORTING_H
#include "common.h"

typedef struct { int key, id; } SortRec;

/* Kararlı. Zaman O(n log n), ek bellek O(n). Dönüş: karşılaştırma sayısı */
long long merge_sort(SortRec *a, int n);

/* key >= x olan ilk indeks (yoksa n): a[0..sonuç-1] eşiğin altındakilerdir */
int binary_search(const SortRec *a, int n, int x, int *probes);   /* O(log n), sıralı dizi */
int linear_search(const SortRec *a, int n, int x, int *probes);   /* O(n) */
#endif
