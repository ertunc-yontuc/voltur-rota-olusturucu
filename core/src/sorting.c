#include "sorting.h"

#include <string.h>

static long long merge_rec(SortRec *a, SortRec *buf, int lo, int hi) {
    if (lo >= hi) return 0;
    int mid = lo + (hi - lo) / 2;
    long long cmp = merge_rec(a, buf, lo, mid) + merge_rec(a, buf, mid + 1, hi);
    cmp++;
    if (a[mid].key <= a[mid + 1].key) return cmp; /* iki yarı zaten sıralı */
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        cmp++;
        if (a[j].key < a[i].key) buf[k++] = a[j++];
        else buf[k++] = a[i++]; /* eşitlikte soldaki önce: kararlılık */
    }
    while (i <= mid) buf[k++] = a[i++];
    while (j <= hi) buf[k++] = a[j++];
    memcpy(a + lo, buf + lo, (size_t)(hi - lo + 1) * sizeof(SortRec));
    return cmp;
}

long long merge_sort(SortRec *a, int n) {
    if (n < 2) return 0;
    SortRec *buf = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
    long long cmp = merge_rec(a, buf, 0, n - 1);
    tfree(buf);
    return cmp;
}

int binary_search(const SortRec *a, int n, int x, int *probes) {
    int lo = 0, hi = n; /* değişmez: a[0..lo) < x <= a[hi..n) */
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (probes) (*probes)++;
        if (a[mid].key < x) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

int linear_search(const SortRec *a, int n, int x, int *probes) {
    for (int i = 0; i < n; i++) {
        if (probes) (*probes)++;
        if (a[i].key >= x) return i;
    }
    return n;
}
