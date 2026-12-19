/*
 * net.h - Ankara'nın gerçek yol ağı (OpenStreetMap) ve en kısa yol algoritmaları.
 * Yönlü graf, CSR gösterimi: u düğümünün yayları off[u] .. off[u+1]-1.
 */
#ifndef NET_H
#define NET_H
#include "common.h"

enum { F_ROUND = 1, F_LINK = 2, F_SERVICE = 4, F_CLOSED = 8 }; /* dönel kavşak, bağlantı kolu, servis yolu, scootera kapalı */

typedef struct {
    int     n, m;
    double *lat, *lon;
    int    *off, *from, *to, *name, *flags, *rev;  /* rev: ters yöndeki yay, tek yönse -1 */
    float  *len, *sec, *van;                       /* metre; e-scooter ve kamyonet süresi (saniye) */
    int    *goff, *pts;                            /* sokak geometrisi: (enlem, boylam)·1e6 */
    int     n_names;
    int    *noff;
    char   *names;
    double  lat0, lon0, lat1, lon1;
    /* uzamsal ızgara: her hücrede oradan geçen yaylar */
    int     gr, gc, *cell_off, *cell_arc;
} Net;

/* Ağ üzerindeki bir nokta: arc yayının t oranındaki yeri (t = 0 baş, 1 son) */
typedef struct { int arc; double t, lat, lon, dist; } Snap;

double haversine_m(double lat1, double lon1, double lat2, double lon2);
void   net_load(Net *g);
void   net_free(Net *g);
const char *net_name(const Net *g, int arc);

/* Verilen konuma en yakın sokak noktası; avoid bayraklarını taşıyan yaylar atlanır */
Snap   net_snap(const Net *g, double lat, double lon, int avoid);
Snap   net_snap_linear(const Net *g, double lat, double lon, int avoid); /* test referansı */

/* ---------- ikili min-yığın (konum dizili, anahtar azaltma O(log n)) ---------- */
typedef struct { int *heap, *pos, size; double *key; } MinHeap;
void heap_init(MinHeap *h, int n);
void heap_free(MinHeap *h);
void heap_push(MinHeap *h, int v, double k);  /* ekler ya da anahtarı azaltır */
int  heap_pop(MinHeap *h);

/* ---------- en kısa yol ---------- */
typedef struct {
    int   *arcs, n;
    double t0, t1;     /* ilk yayda başlangıç, son yayda bitiş oranı */
    double cost;       /* INF_D: yol yok */
    long long settled; /* kesinleşen düğüm sayısı */
} Path;
void path_free(Path *p);

/* cost[a]: yayın negatif olmayan maliyeti.
 * vmax = 0      -> Dijkstra
 * vmax > 0      -> A*, sezgisel = kuş uçuşu / vmax (maliyet metre ise vmax = 1) */
void shortest_path(const Net *g, const float *cost, Snap s, Snap t, double vmax, Path *out);

/* Dijkstra ile tek kaynaktan çok hedefe; out[i] = s -> t[i] maliyeti. Tüm hedefler bitince durur. */
long long one_to_many(const Net *g, const float *cost, Snap s, const Snap *t, int nt, float *out);
#endif
