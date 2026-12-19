/*
 * planner.h - Gece planı: hangi scooterlara, hangi sırayla?
 * Durak 0 başlangıç konumu, 1..K adaylar. Ekip kamyonetle çıkar; kasada en çok B yedek batarya ve
 * C scooterlık yer vardır. Adayın bataryası ya yerinde değişir (1 yedek batarya harcar) ya da
 * scooter toplanıp başlangıca getirilir (1 yer harcar). Vardiya bitmeden geri dönülür.
 * Amaç: önce hizmet verilen scooter sayısı en çok, eşitlikte sürüş süresi en az. Tek yönlü
 * sokaklar yüzünden süreler asimetriktir.
 */
#ifndef PLANNER_H
#define PLANNER_H
#include "common.h"

#define HK_MAX 18 /* kesin yöntemin aday sınırı */

typedef struct {
    int K, B, C, Z;             /* aday, yedek batarya, scooter kapasitesi, bölge sayısı */
    double swap, load, shift;   /* batarya değişimi, scooter yükleme, vardiya (dk) */
    const float *T;       /* (K+1)x(K+1) sürüş süresi, dk: T[a*(K+1)+b] = a'dan b'ye */
    const int *zone;      /* zone[1..K] = 0..Z-1 */
    const char *kind;     /* kind[1..K]: 0 batarya değişimi, 1 toplama */
} Problem;

static inline double td(const Problem *p, int a, int b) { return p->T[(size_t)a * (p->K + 1) + b]; }

static inline double service(const Problem *p, int i) { return p->kind[i] ? p->load : p->swap; }

typedef struct { int *stops, len, swaps; double drive, time; } Route;  /* time = sürüş + hizmet; len - swaps = toplanan */
void route_init(Route *r, int cap);
void route_free(Route *r);
void route_eval(const Problem *p, Route *r);
int  route_feasible(const Problem *p, const Route *r);

void plan_greedy(const Problem *p, Route *r);     /* Greedy Nearest Neighbor (açgözlü): O(N·K), N = B + C */
void plan_dp(const Problem *p, Route *r);         /* Kaynak tahsisi DP + 2-opt + yerel arama: O(Z·B²·C² + B·C·N·K + tur·N²·K) */
void plan_held_karp(const Problem *p, Route *r);  /* Bitmask DP, KESİN: O(2^K·K²), K <= HK_MAX */
void two_opt(const Problem *p, Route *r);         /* Yerel iyileştirme: tur başına O(N²) */
#endif
