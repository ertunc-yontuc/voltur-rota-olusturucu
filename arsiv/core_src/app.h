/*
 * app.h - Uçtan uca planlama hattı (pipeline) ve komutlar.
 *
 *   1) Şehir + filo üret
 *   2) Scooterları bataryaya göre SIRALA (seçilen sıralama algoritması)
 *   3) Eşik altını ARA (seçilen arama algoritması) => aday kümesi
 *   4) Aday düğümleri arasında EN KISA YOL (Dijkstra / A* / Bellman-Ford / Floyd-Warshall)
 *   5) SEÇİM + ROTA (Greedy, DP, Branch & Bound, Backtracking)
 *   6) Haritaya çizilecek gerçek sokak yolu (A*)
 */
#ifndef APP_H
#define APP_H

#include "model.h"
#include "planner.h"

typedef struct {
    int    n;
    unsigned long long seed;
    int    B;
    double shift, speed_kmh, swap;
    int    threshold;
    int    demand_mode;     /* 0: sayım, 1: talep ağırlıklı */
    const char *sort_id, *search_id, *sp_id;
    const char *methods;    /* virgülle ayrılmış */
    int    paths;           /* harita yolu üret */
    int    max_candidates;  /* 0 = sınırsız; kesin yöntemler için en yakın N aday */
} PlanArgs;

typedef struct {
    City     city;
    int      K;
    int     *cand;          /* cand[s] = scooter indeksi, s=1..K */
    int     *node;          /* node[s] */
    float   *off;
    double  *val;
    int     *zone;
    float   *D;
    int     *row_of_node;
    int      nrows;
    Problem  P;
    /* hattın aşama ölçümleri */
    double   sort_ms, search_ms, sp_ms;
    size_t   sort_mem, sp_mem;
    long long sort_cmp, search_probes, sp_settled;
    int      search_check;  /* doğrulama: linear search ile aynı sonuç */
} PlanCtx;

void plan_args_default(PlanArgs *a);
void planctx_build(PlanCtx *c, const PlanArgs *a);
void planctx_free(PlanCtx *c);

typedef struct {
    const char *id, *name, *approach, *time, *space;
    int exact;
    int max_k;   /* bu yöntemin çalıştırılacağı en büyük aday sayısı (0 = sınırsız) */
} MethodInfo;

extern const MethodInfo METHODS[];
extern const int METHOD_COUNT;
const MethodInfo *method_find(const char *id);
int run_method(const PlanCtx *c, const char *id, Route *r);

int cmd_plan(const PlanArgs *a);
int cmd_catalog(void);

#endif
