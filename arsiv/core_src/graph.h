/*
 * graph.h - Şehir yol ağı (CSR gösterimi) ve graf algoritmaları:
 * BFS, DFS, Dijkstra, A*, Bellman-Ford, Floyd-Warshall, Union-Find, Kruskal, Prim,
 * Topological Sort (Kahn + DFS), Ford-Fulkerson, Edmonds-Karp.
 */
#ifndef GRAPH_H
#define GRAPH_H

#include "common.h"

typedef struct {
    int   to;
    float w;   /* uzunluk (metre) */
    float e;   /* enerji (Wh) - yokuş aşağı rejeneratif frenlemede NEGATİF olabilir */
} Arc;

typedef struct {
    int u, v;
    float w;
} Edge;

typedef struct {
    int     n, m;          /* düğüm sayısı, yönlü yay sayısı */
    double *lat, *lon, *elev;
    int    *off;           /* CSR: off[u] .. off[u+1]-1 */
    Arc    *arc;
    int     ne;            /* yönsüz kenar sayısı */
    Edge   *edges;
    int     rows, cols;
} Graph;

typedef struct {
    int    rows, cols;
    double lat0, lon0;      /* sol-alt köşe */
    double spacing_m;       /* kavşaklar arası ortalama mesafe */
    double remove_prob;     /* rastgele kapalı sokak olasılığı */
    double diag_prob;       /* çapraz cadde olasılığı */
    unsigned long long seed;
} GridSpec;

double haversine_m(double lat1, double lon1, double lat2, double lon2);

void graph_build_grid(Graph *g, const GridSpec *spec);
void graph_free(Graph *g);
int  graph_nearest_node(const Graph *g, double lat, double lon);

/* ---------- en kısa yol ---------- */
typedef struct {
    long long settled;     /* kuyruktan çıkarılan (kesinleşen) düğüm */
    long long relaxed;     /* gevşetme sayısı */
} PathStats;

/* target < 0 ise tüm düğümlere; aksi halde hedefe ulaşınca durur */
void   dijkstra(const Graph *g, int src, int target, float *dist, int *prev, PathStats *ps);
double astar(const Graph *g, int src, int target, int *prev, PathStats *ps);
/* use_energy=1: enerji ağırlıkları (negatif olabilir). Negatif çevrim varsa 0 döner. */
int    bellman_ford(const Graph *g, int src, int use_energy, double *dist, int *prev, PathStats *ps);
/* n x n matris (yerinde); next[i*n+j] yol yeniden kurma için */
void   floyd_warshall(int n, float *W, int *next);

/* ---------- gezinme ---------- */
int bfs(const Graph *g, int src, int *hops);          /* ulaşılan düğüm sayısı */
int dfs_components(const Graph *g, int *comp);        /* bileşen sayısı (yinelemeli DFS) */

/* ---------- Union-Find ---------- */
typedef struct {
    int *parent, *rank, n;
} UnionFind;
void uf_init(UnionFind *u, int n);
void uf_free(UnionFind *u);
int  uf_find(UnionFind *u, int x);
int  uf_union(UnionFind *u, int a, int b);  /* birleştiyse 1 */

/* ---------- MST ---------- */
double kruskal(const Graph *g, int *chosen_edges, int *count);   /* chosen: kenar indeksleri */
double prim(const Graph *g, int *parent);

/* Kenar listesini ağırlığa göre merge sort ile sıralar (Kruskal için) */
void edge_merge_sort(Edge *e, int n);

/* ---------- Topolojik sıralama (genel DAG) ---------- */
/* adj: m adet (u,v) çifti. order dizisi n eleman. Çevrim varsa 0 döner. */
int topo_kahn(int n, int m, const int *eu, const int *ev, int *order);
int topo_dfs(int n, int m, const int *eu, const int *ev, int *order);

/* ---------- Maksimum akış (kapasite matrisi n x n) ---------- */
int ford_fulkerson(int n, const int *cap, int s, int t, int *flow, int *augmentations);
int edmonds_karp(int n, const int *cap, int s, int t, int *flow, int *augmentations);

/* ---------- İndeksli min-yığın (Dijkstra / Prim / A*) ---------- */
typedef struct {
    int    *heap;   /* düğüm kimlikleri */
    int    *pos;    /* pos[v] = heap içindeki konum, -1 yok */
    double *key;
    int     size, cap;
} MinHeap;
void heap_init(MinHeap *h, int n);
void heap_free(MinHeap *h);
void heap_push_or_decrease(MinHeap *h, int v, double k);
int  heap_pop(MinHeap *h);
int  heap_empty(const MinHeap *h);

#endif
