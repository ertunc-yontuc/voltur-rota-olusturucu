#include "sorting.h"

#include <math.h>
#include <string.h>

#define LESS(x, y) (st->cmp++, (x).key < (y).key)

static inline void swap_rec(SortRec *a, int i, int j, SortStats *st) {
    SortRec t = a[i];
    a[i] = a[j];
    a[j] = t;
    st->move += 3;
}

/* ---------- Bubble Sort: O(n^2), erken çıkışla en iyi O(n) ---------- */
void sort_bubble(SortRec *a, int n, SortStats *st) {
    for (int end = n - 1; end > 0; end--) {
        int swapped = 0;
        for (int i = 0; i < end; i++) {
            if (LESS(a[i + 1], a[i])) {
                swap_rec(a, i, i + 1, st);
                swapped = 1;
            }
        }
        if (!swapped) break;
    }
}

/* ---------- Selection Sort: her durumda O(n^2), en az takas ---------- */
void sort_selection(SortRec *a, int n, SortStats *st) {
    for (int i = 0; i < n - 1; i++) {
        int m = i;
        for (int j = i + 1; j < n; j++)
            if (LESS(a[j], a[m])) m = j;
        if (m != i) swap_rec(a, i, m, st);
    }
}

/* ---------- Insertion Sort: O(n^2), neredeyse sıralıda O(n) ---------- */
static void insertion_range(SortRec *a, int lo, int hi, SortStats *st) {
    for (int i = lo + 1; i <= hi; i++) {
        SortRec v = a[i];
        int j = i - 1;
        while (j >= lo && LESS(v, a[j])) {
            a[j + 1] = a[j];
            st->move++;
            j--;
        }
        a[j + 1] = v;
        st->move++;
    }
}
void sort_insertion(SortRec *a, int n, SortStats *st) { insertion_range(a, 0, n - 1, st); }

/* ---------- Shell Sort: Ciura boşluk dizisi, ~O(n^{1.3}) ampirik ---------- */
void sort_shell(SortRec *a, int n, SortStats *st) {
    int gaps[64], g = 0;
    static const int ciura[] = {1, 4, 10, 23, 57, 132, 301, 701, 1750};
    for (int i = 0; i < 9 && ciura[i] < n; i++) gaps[g++] = ciura[i];
    while (g > 0 && g < 60) {
        double nx = gaps[g - 1] * 2.25;
        if (nx >= n) break;
        gaps[g++] = (int)nx;
    }
    for (int k = g - 1; k >= 0; k--) {
        int gap = gaps[k];
        for (int i = gap; i < n; i++) {
            SortRec v = a[i];
            int j = i;
            while (j >= gap && LESS(v, a[j - gap])) {
                a[j] = a[j - gap];
                st->move++;
                j -= gap;
            }
            a[j] = v;
            st->move++;
        }
    }
}

/* ---------- Merge Sort: Θ(n log n), O(n) ek bellek, kararlı ---------- */
static void merge_rec(SortRec *a, SortRec *buf, int lo, int hi, SortStats *st) {
    if (hi - lo < 1) return;
    int mid = lo + (hi - lo) / 2;
    merge_rec(a, buf, lo, mid, st);
    merge_rec(a, buf, mid + 1, hi, st);
    if (!LESS(a[mid + 1], a[mid])) return; /* zaten sıralı */
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        if (LESS(a[j], a[i])) buf[k++] = a[j++];
        else buf[k++] = a[i++];
    }
    while (i <= mid) buf[k++] = a[i++];
    while (j <= hi) buf[k++] = a[j++];
    memcpy(a + lo, buf + lo, (size_t)(hi - lo + 1) * sizeof(SortRec));
    st->move += 2LL * (hi - lo + 1);
}
void sort_merge(SortRec *a, int n, SortStats *st) {
    if (n < 2) return;
    SortRec *buf = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
    merge_rec(a, buf, 0, n - 1, st);
    tfree(buf);
}

/* ---------- Quick Sort: 3 yollu bölme (çok tekrar eden batarya değerleri için),
 *            medyan-of-üç pivot, küçük tarafa özyineleme => O(log n) yığın ---------- */
static uint64_t g_qs_state = 0x1234567ULL;
static int qs_random = 0;

static int pick_pivot(SortRec *a, int lo, int hi, SortStats *st) {
    if (qs_random) {
        g_qs_state ^= g_qs_state << 13;
        g_qs_state ^= g_qs_state >> 7;
        g_qs_state ^= g_qs_state << 17;
        return lo + (int)(g_qs_state % (uint64_t)(hi - lo + 1));
    }
    int mid = lo + (hi - lo) / 2;
    if (LESS(a[mid], a[lo])) swap_rec(a, lo, mid, st);
    if (LESS(a[hi], a[lo])) swap_rec(a, lo, hi, st);
    if (LESS(a[hi], a[mid])) swap_rec(a, mid, hi, st);
    return mid;
}

static void quick_rec(SortRec *a, int lo, int hi, SortStats *st) {
    while (hi - lo > 16) {
        int p = pick_pivot(a, lo, hi, st);
        int pv = a[p].key;
        /* Dijkstra 3-yollu bölme: [lo,lt) < pv, [lt,i) == pv, (gt,hi] > pv */
        int lt = lo, i = lo, gt = hi;
        while (i <= gt) {
            st->cmp++;
            if (a[i].key < pv) swap_rec(a, lt++, i++, st);
            else if (st->cmp++, a[i].key > pv) swap_rec(a, i, gt--, st);
            else i++;
        }
        if (lt - lo < hi - gt) {
            quick_rec(a, lo, lt - 1, st);
            lo = gt + 1;
        } else {
            quick_rec(a, gt + 1, hi, st);
            hi = lt - 1;
        }
    }
    insertion_range(a, lo, hi, st);
}
void sort_quick(SortRec *a, int n, SortStats *st) {
    qs_random = 0;
    if (n > 1) quick_rec(a, 0, n - 1, st);
}
void sort_quick_random(SortRec *a, int n, SortStats *st) {
    qs_random = 1;
    g_qs_state = 0x9E3779B97F4A7C15ULL ^ (uint64_t)n;
    if (n > 1) quick_rec(a, 0, n - 1, st);
    qs_random = 0;
}

/* ---------- Heap Sort: Θ(n log n), O(1) ek bellek, kararsız ---------- */
static void sift_down(SortRec *a, int i, int n, SortStats *st) {
    SortRec v = a[i];
    for (;;) {
        int c = 2 * i + 1;
        if (c >= n) break;
        if (c + 1 < n && LESS(a[c], a[c + 1])) c++;
        if (!LESS(v, a[c])) break;
        a[i] = a[c];
        st->move++;
        i = c;
    }
    a[i] = v;
    st->move++;
}
void sort_heap(SortRec *a, int n, SortStats *st) {
    for (int i = n / 2 - 1; i >= 0; i--) sift_down(a, i, n, st);
    for (int end = n - 1; end > 0; end--) {
        swap_rec(a, 0, end, st);
        sift_down(a, 0, end, st);
    }
}

/* ---------- Counting Sort: O(n + k), k = anahtar aralığı, kararlı ---------- */
void sort_counting(SortRec *a, int n, SortStats *st) {
    if (n < 2) return;
    int mx = a[0].key;
    for (int i = 1; i < n; i++)
        if (a[i].key > mx) mx = a[i].key;
    int *cnt = (int *)tcalloc((size_t)mx + 2, sizeof(int));
    SortRec *out = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
    for (int i = 0; i < n; i++) cnt[a[i].key + 1]++;
    for (int k = 1; k <= mx + 1; k++) cnt[k] += cnt[k - 1];
    for (int i = 0; i < n; i++) out[cnt[a[i].key]++] = a[i];
    memcpy(a, out, (size_t)n * sizeof(SortRec));
    st->move += 2LL * n;
    tfree(out);
    tfree(cnt);
}

/* ---------- Radix Sort (LSD, taban 256): O(d·(n + 256)), kararlı ---------- */
void sort_radix(SortRec *a, int n, SortStats *st) {
    if (n < 2) return;
    int mx = 0;
    for (int i = 0; i < n; i++)
        if (a[i].key > mx) mx = a[i].key;
    SortRec *buf = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
    SortRec *src = a, *dst = buf;
    for (int shift = 0; shift < 32 && (mx >> shift) > 0; shift += 8) {
        int cnt[257] = {0};
        for (int i = 0; i < n; i++) cnt[((src[i].key >> shift) & 255) + 1]++;
        for (int k = 1; k <= 256; k++) cnt[k] += cnt[k - 1];
        for (int i = 0; i < n; i++) dst[cnt[(src[i].key >> shift) & 255]++] = src[i];
        st->move += n;
        SortRec *t = src;
        src = dst;
        dst = t;
    }
    if (src != a) memcpy(a, src, (size_t)n * sizeof(SortRec));
    tfree(buf);
}

/* ---------- Bucket Sort: n kova, kova içinde insertion sort.
 *            Düzgün dağılımda O(n), en kötü O(n^2) ---------- */
void sort_bucket(SortRec *a, int n, SortStats *st) {
    if (n < 2) return;
    int mn = a[0].key, mx = a[0].key;
    for (int i = 1; i < n; i++) {
        if (a[i].key < mn) mn = a[i].key;
        if (a[i].key > mx) mx = a[i].key;
    }
    if (mn == mx) return;
    int nb = n;
    double range = (double)(mx - mn) + 1.0;
    int *start = (int *)tcalloc((size_t)nb + 1, sizeof(int));
    SortRec *out = (SortRec *)tmalloc((size_t)n * sizeof(SortRec));
    for (int i = 0; i < n; i++) {
        int b = (int)((a[i].key - mn) / range * nb);
        start[b + 1]++;
    }
    for (int b = 1; b <= nb; b++) start[b] += start[b - 1];
    int *pos = (int *)tmalloc((size_t)nb * sizeof(int));
    memcpy(pos, start, (size_t)nb * sizeof(int));
    for (int i = 0; i < n; i++) {
        int b = (int)((a[i].key - mn) / range * nb);
        out[pos[b]++] = a[i];
    }
    for (int b = 0; b < nb; b++)
        if (start[b + 1] - start[b] > 1) insertion_range(out, start[b], start[b + 1] - 1, st);
    memcpy(a, out, (size_t)n * sizeof(SortRec));
    st->move += 2LL * n;
    tfree(pos);
    tfree(out);
    tfree(start);
}

int sort_is_sorted(const SortRec *a, int n) {
    for (int i = 1; i < n; i++)
        if (a[i].key < a[i - 1].key) return 0;
    return 1;
}

const SortAlgo SORT_ALGOS[] = {
    {"bubble", "Bubble Sort", "Kaba kuvvet", "O(n)", "O(n^2)", "O(n^2)", "O(1)", 1, sort_bubble},
    {"selection", "Selection Sort", "Kaba kuvvet", "O(n^2)", "O(n^2)", "O(n^2)", "O(1)", 0, sort_selection},
    {"insertion", "Insertion Sort", "Artımlı", "O(n)", "O(n^2)", "O(n^2)", "O(1)", 1, sort_insertion},
    {"shell", "Shell Sort", "Artımlı (boşluklu)", "O(n log n)", "~O(n^1.3)", "O(n^1.5)", "O(1)", 0, sort_shell},
    {"merge", "Merge Sort", "Böl ve Yönet", "O(n log n)", "O(n log n)", "O(n log n)", "O(n)", 1, sort_merge},
    {"quick", "Quick Sort", "Böl ve Yönet", "O(n log n)", "O(n log n)", "O(n^2)", "O(log n)", 0, sort_quick},
    {"quick_random", "Randomized Quick Sort", "Böl ve Yönet (rastgele)", "O(n log n)", "O(n log n) beklenen", "O(n^2) (çok düşük olasılık)", "O(log n)", 0, sort_quick_random},
    {"heap", "Heap Sort", "Seçim (yığın veri yapısı)", "O(n log n)", "O(n log n)", "O(n log n)", "O(1)", 0, sort_heap},
    {"counting", "Counting Sort", "Karşılaştırmasız", "O(n+k)", "O(n+k)", "O(n+k)", "O(n+k)", 1, sort_counting},
    {"radix", "Radix Sort (LSD, taban 256)", "Karşılaştırmasız", "O(d(n+b))", "O(d(n+b))", "O(d(n+b))", "O(n+b)", 1, sort_radix},
    {"bucket", "Bucket Sort", "Dağıtım", "O(n+k)", "O(n+k)", "O(n^2)", "O(n+k)", 1, sort_bucket},
};
const int SORT_ALGO_COUNT = (int)(sizeof(SORT_ALGOS) / sizeof(SORT_ALGOS[0]));

const SortAlgo *sort_find(const char *id) {
    for (int i = 0; i < SORT_ALGO_COUNT; i++)
        if (strcmp(SORT_ALGOS[i].id, id) == 0) return &SORT_ALGOS[i];
    return NULL;
}

/* ======================= ARAMA ======================= */

int search_linear(const int *a, int n, int x, long long *probes) {
    for (int i = 0; i < n; i++) {
        (*probes)++;
        if (a[i] >= x) return i;
    }
    return n;
}

static int lower_bound_range(const int *a, int lo, int hi, int x, long long *probes) {
    /* [lo, hi) aralığında key >= x olan ilk indeks */
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        (*probes)++;
        if (a[mid] < x) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

int search_binary(const int *a, int n, int x, long long *probes) {
    return lower_bound_range(a, 0, n, x, probes);
}

int search_jump(const int *a, int n, int x, long long *probes) {
    if (n == 0) return 0;
    int step = (int)sqrt((double)n);
    if (step < 1) step = 1;
    int prev = 0, cur = step;
    /* blok sonu x'ten küçük olduğu sürece ileri atla */
    while (cur < n) {
        (*probes)++;
        if (a[cur - 1] >= x) break;
        prev = cur;
        cur += step;
    }
    if (cur > n) cur = n;
    for (int i = prev; i < cur; i++) {
        (*probes)++;
        if (a[i] >= x) return i;
    }
    return cur;
}

int search_exponential(const int *a, int n, int x, long long *probes) {
    if (n == 0) return 0;
    (*probes)++;
    if (a[0] >= x) return 0;
    int bound = 1;
    while (bound < n) {
        (*probes)++;
        if (a[bound] >= x) break;
        bound *= 2;
    }
    int lo = bound / 2 + 1;
    int hi = bound < n ? bound + 1 : n;
    return lower_bound_range(a, lo, hi, x, probes);
}

int search_interpolation(const int *a, int n, int x, long long *probes) {
    int lo = 0, hi = n; /* cevap [lo, hi] aralığında */
    while (lo < hi) {
        (*probes)++;
        if (a[lo] >= x) return lo;
        (*probes)++;
        if (a[hi - 1] < x) return hi;
        /* a[lo] < x <= a[hi-1] => payda > 0 */
        long long num = (long long)(x - a[lo]) * (hi - 1 - lo);
        int pos = lo + (int)(num / (a[hi - 1] - a[lo]));
        if (pos < lo) pos = lo;
        if (pos > hi - 1) pos = hi - 1;
        (*probes)++;
        if (a[pos] < x) lo = pos + 1;
        else hi = pos;
    }
    return lo;
}

const SearchAlgo SEARCH_ALGOS[] = {
    {"linear", "Linear Search", "O(n)", "O(n)", "O(1)", "Sıralama gerektirmez", search_linear},
    {"binary", "Binary Search", "O(log n)", "O(log n)", "O(1)", "Sıralı dizi gerekir", search_binary},
    {"jump", "Jump Search", "O(sqrt n)", "O(sqrt n)", "O(1)", "Blok blok ileri atlar", search_jump},
    {"exponential", "Exponential Search", "O(log i)", "O(log n)", "O(1)", "Aranan başa yakınsa avantajlı", search_exponential},
    {"interpolation", "Interpolation Search", "O(log log n)", "O(n)", "O(1)", "Düzgün dağılımda çok hızlı", search_interpolation},
};
const int SEARCH_ALGO_COUNT = (int)(sizeof(SEARCH_ALGOS) / sizeof(SEARCH_ALGOS[0]));
