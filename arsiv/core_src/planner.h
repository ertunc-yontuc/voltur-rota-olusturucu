/*
 * planner.h - Problemin çekirdeği: "Hangi scooterlara gidilecek + hangi sırayla?"
 *
 * Model (Orienteering / Prize-Collecting TSP türevi):
 *   - Durak 0 = depo, duraklar 1..K = bataryası eşiğin altındaki aday scooterlar
 *   - Araç depodan çıkar, en fazla B batarya değiştirir, depoya döner
 *   - Süre kısıtı: toplam_yol / hız + değişim_sayısı * değişim_süresi <= vardiya
 *   - Amaç: (1) toplam değer max (sayım modunda değer=1 => kurtarılan scooter sayısı)
 *           (2) eşitlikte toplam yol min
 */
#ifndef PLANNER_H
#define PLANNER_H

#include "common.h"

typedef struct Problem {
    int     K;          /* aday sayısı */
    double *val;        /* val[1..K]; val[0] = 0 */
    double  speed;      /* m/dk */
    double  swap;       /* dk / değişim */
    double  shift;      /* dk */
    int     B;          /* yedek batarya */
    /* mesafe kaynağı 1: tam matris (K+1)^2 */
    const float *M;
    /* mesafe kaynağı 2: düğüm tabanlı (büyük K için) */
    const float *D;     /* D[row_of_node[u] * gn + v] */
    const int   *row_of_node;
    int          gn;
    const int   *node;  /* node[s]: durak s'nin graf düğümü */
    const float *off;   /* off[s]: düğümden scooter'a yürüme/sürüş payı (m) */
} Problem;

static inline float pdist(const Problem *p, int a, int b) {
    if (a == b) return 0.0f;
    if (p->M) return p->M[(size_t)a * (p->K + 1) + b];
    return p->off[a] + p->off[b] + p->D[(size_t)p->row_of_node[p->node[a]] * p->gn + p->node[b]];
}

typedef struct {
    int    *stops;     /* depo hariç ziyaret sırası (1..K) */
    int     len, cap;
    double  value, dist, time;
    int     feasible;
    long long work;    /* algoritmaya özgü iş sayacı (durum, düğüm, vb.) */
    int     complete;  /* kesin yöntemler için: arama limite takılmadan bitti mi */
} Route;

void route_init(Route *r, int cap);
void route_free(Route *r);
void route_eval(const Problem *p, Route *r);
void route_copy(Route *dst, const Route *src);

/* ---------- seçim + rota yöntemleri ---------- */
void plan_greedy_nn(const Problem *p, Route *r);          /* Açgözlü en yakın komşu */
void plan_greedy_insertion(const Problem *p, Route *r);   /* Açgözlü en ucuz ekleme */
void plan_knapsack_dp(const Problem *p, Route *r);        /* 0/1 Knapsack DP (2 boyutlu) + rota */
void plan_resource_dp(const Problem *p, const int *zone, int Z, Route *r); /* Kaynak tahsisi DP */
void plan_held_karp(const Problem *p, Route *r);          /* Bitmask DP - KESİN (K <= 18) */
void plan_branch_bound(const Problem *p, Route *r, long long node_limit); /* KESİN */
void plan_backtracking(const Problem *p, Route *r, long long node_limit);  /* Saf geri izleme */

/* yardımcı: rota iyileştirme / onarım */
void route_two_opt(const Problem *p, Route *r);
void route_repair_and_fill(const Problem *p, Route *r);

/* Binary Search on Answer: B bataryayla hedef sayıya ulaşmak için gereken en kısa vardiya (dk).
 * exact=1: Held-Karp kahini (K <= 18, kesin monoton), exact=0: açgözlü kahin. Ulaşılamıyorsa -1. */
int min_shift_for_target(const Problem *p, int target, int exact, int *probes);

/* ---------- yalnızca rota (TSP) yöntemleri: verilen durak kümesini sırala ---------- */
/* set: durak kimlikleri (1..K), n eleman. out: sıra (n eleman). dönüş: tur uzunluğu (depo dahil) */
double tsp_nearest_neighbor(const Problem *p, const int *set, int n, int *out);
double tsp_mst_prim(const Problem *p, const int *set, int n, int *out);
double tsp_mst_kruskal(const Problem *p, const int *set, int n, int *out);
double tsp_two_opt(const Problem *p, int *order, int n);
double tsp_held_karp(const Problem *p, const int *set, int n, int *out);  /* n <= 16 */
double tsp_branch_bound(const Problem *p, const int *set, int n, int *out, long long *nodes); /* n <= 13 */
double tour_length(const Problem *p, const int *order, int n);

#endif
