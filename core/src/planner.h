/*
 * planner.h - Gece planı: hangi scooterlara, hangi sırayla?
 * Durak 0 başlangıç konumu, 1..K bataryası düşük adaylar. Görevli en çok B batarya taşır ve
 * vardiya bitmeden başlangıca döner. Amaç: önce değiştirilen batarya sayısı en çok,
 * eşitlikte sürüş süresi en az. Tek yönlü sokaklar yüzünden süreler asimetriktir.
 */
#ifndef PLANNER_H
#define PLANNER_H
#include "common.h"

#define HK_MAX 18 /* kesin yöntemin aday sınırı */

typedef struct {
    int K, B, Z;          /* aday, yedek batarya, bölge sayısı */
    double swap, shift;   /* dk */
    const float *T;       /* (K+1)x(K+1) sürüş süresi, dk: T[a*(K+1)+b] = a'dan b'ye */
    const int *zone;      /* zone[1..K] = 0..Z-1 */
} Problem;

static inline double td(const Problem *p, int a, int b) { return p->T[(size_t)a * (p->K + 1) + b]; }

typedef struct { int *stops, len; double drive, time; } Route;  /* time = sürüş + değişimler */
void route_init(Route *r, int cap);
void route_free(Route *r);
void route_eval(const Problem *p, Route *r);
int  route_feasible(const Problem *p, const Route *r);

void plan_greedy(const Problem *p, Route *r);     /* Greedy Nearest Neighbor (açgözlü): O(B·K) */
void plan_dp(const Problem *p, Route *r);         /* Kaynak tahsisi DP + 2-opt + yerel arama: O(Z·B² + K·B + tur·B²·K) */
void plan_held_karp(const Problem *p, Route *r);  /* Bitmask DP, KESİN: O(2^K·K²), K <= HK_MAX */
void two_opt(const Problem *p, Route *r);         /* Yerel iyileştirme: tur başına O(B²) */
#endif
