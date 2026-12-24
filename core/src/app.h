/* app.h - Scootera giden yol, scooter filosu ve gece planı komutları */
#ifndef APP_H
#define APP_H
#include "net.h"
#include "planner.h"
#include "sorting.h"

#define VMAX (20.0 / 3.6)     /* ağdaki en yüksek scooter hızı, m/sn (A* sezgiseli) */
#define VMAX_VAN (80.0 / 3.6) /* ağdaki en yüksek kamyonet hızı */
#define SNAP_LIMIT_M 1500.0 /* bundan uzaktaki konum hizmet alanı dışıdır */

/* Yolun gerçek uzunluğu (m) ve süresi (sn) */
void path_measure(const Net *g, const Path *p, const float *sec, double *m, double *s);
void emit_line(Json *j, const Net *g, const Path *p); /* [lon,lat] noktaları */

typedef struct { int id, battery, broken; Snap at; } Scooter;
Scooter *fleet_build(const Net *g, int n, unsigned long long seed);

#define PICK_MAX 60
typedef struct {
    double lat, lon;
    int    n, B, C, threshold, collect, max_k; /* C: kasaya sığan scooter; collect: bunun altı toplanır (%) */
    unsigned long long seed;
    double shift, swap, load;
    int    ids[PICK_MAX], n_ids; /* elle seçilen scooterlar; n_ids = 0 ise eşik kullanılır */
} PlanArgs;
void plan_args_default(PlanArgs *a);

typedef struct {
    Problem  P;
    Scooter *fleet;
    Snap     start, *stop;   /* stop[0] = başlangıç */
    int     *cand;           /* cand[1..K] = scooter kimliği */
    float   *T;
    int     *zone;
    char    *kind;           /* kind[s] = 1: toplanacak, 0: bataryası değişecek */
    int      low, broken;    /* eşik altı (ya da elle seçilen); eşik üstü ama arızalı */
    int      reachable;      /* vardiyada erişilebilir */
    long long sort_cmp;
    int      probes;
    double   sort_ms, search_ms, matrix_ms;
} PlanCtx;
/* Filo -> Merge Sort -> Binary Search -> Dijkstra süre matrisi. Konum ağ dışındaysa 0 döner. */
int  plan_build(PlanCtx *c, const Net *g, const float *sec, const PlanArgs *a);
void plan_free(PlanCtx *c);

int cmd_route(const Net *g, double la0, double lo0, double la1, double lo1, int astar);
int cmd_fleet(const Net *g, int n, unsigned long long seed, double lat, double lon);
int cmd_plan(const Net *g, const PlanArgs *a);
int cmd_test(const Net *g);
int cmd_bench(const Net *g, const char *suite);
#endif
