/*
 * main.c - Komut satırı arayüzü. Tüm çıktılar JSON'dur (Node köprüsü ve React arayüzü okur).
 *
 *   scooter plan    [--n 400] [--seed 42] [--batteries 20] [--shift 240] [--speed 20] [--swap 4]
 *                   [--threshold 25] [--objective count|demand] [--sort merge] [--search binary]
 *                   [--sp dijkstra|bellman_ford] [--methods a,b,c] [--max-candidates 0] [--no-paths]
 *   scooter bench   --suite sort|search|graph|plan|quality|tsp|dnc [--sizes 100,1000,...] [--seeds 20]
 *   scooter lab     (her algoritmanın senaryolu demo sonucu)
 *   scooter test    (doğruluk testleri)
 *   scooter catalog (algoritma kataloğu + karmaşıklıklar)
 */
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "catalog.h"

int cmd_bench(const char *suite, const char *sizes, int B, double shift, int seeds);
int cmd_lab(void);
int cmd_test(void);

static const char *arg(int argc, char **argv, const char *name) {
    for (int i = 2; i < argc - 1; i++)
        if (!strcmp(argv[i], name)) return argv[i + 1];
    return NULL;
}
static int flag(int argc, char **argv, const char *name) {
    for (int i = 2; i < argc; i++)
        if (!strcmp(argv[i], name)) return 1;
    return 0;
}

static void usage(void) {
    fprintf(stderr,
            "Kullanim: scooter <plan|bench|lab|test|catalog> [secenekler]\n"
            "  plan    --n 400 --seed 42 --batteries 20 --shift 240 --speed 20 --swap 4 --threshold 25\n"
            "          --objective count|demand --sort merge --search binary --sp dijkstra\n"
            "          --methods greedy_nn,greedy_insertion,knapsack_dp,resource_dp,held_karp,branch_bound,backtracking\n"
            "          --max-candidates 0 --no-paths\n"
            "  bench   --suite sort|search|graph|plan|quality|tsp|dnc [--sizes 100,1000,5000,10000,50000]\n"
            "  lab | test | catalog\n");
}

int main(int argc, char **argv) {
    if (argc < 2) { usage(); return 2; }
    const char *cmd = argv[1];
    const char *v;
    if (!strcmp(cmd, "plan")) {
        PlanArgs a;
        plan_args_default(&a);
        if ((v = arg(argc, argv, "--n"))) a.n = atoi(v);
        if ((v = arg(argc, argv, "--seed"))) a.seed = strtoull(v, NULL, 10);
        if ((v = arg(argc, argv, "--batteries"))) a.B = atoi(v);
        if ((v = arg(argc, argv, "--shift"))) a.shift = atof(v);
        if ((v = arg(argc, argv, "--speed"))) a.speed_kmh = atof(v);
        if ((v = arg(argc, argv, "--swap"))) a.swap = atof(v);
        if ((v = arg(argc, argv, "--threshold"))) a.threshold = atoi(v);
        if ((v = arg(argc, argv, "--objective"))) a.demand_mode = !strcmp(v, "demand");
        if ((v = arg(argc, argv, "--sort"))) a.sort_id = v;
        if ((v = arg(argc, argv, "--search"))) a.search_id = v;
        if ((v = arg(argc, argv, "--sp"))) a.sp_id = v;
        if ((v = arg(argc, argv, "--methods"))) a.methods = v;
        if ((v = arg(argc, argv, "--max-candidates"))) a.max_candidates = atoi(v);
        if (flag(argc, argv, "--no-paths")) a.paths = 0;
        /* güvenlik sınırları */
        if (a.n < 1) a.n = 1;
        if (a.n > 200000) a.n = 200000;
        if (a.B < 1) a.B = 1;
        if (a.B > 200) a.B = 200;
        if (a.shift < 10) a.shift = 10;
        if (a.shift > 1440) a.shift = 1440;
        if (a.speed_kmh < 1) a.speed_kmh = 1;
        if (a.swap < 0) a.swap = 0;
        if (a.threshold < 1) a.threshold = 1;
        if (a.threshold > 101) a.threshold = 101;
        return cmd_plan(&a);
    }
    if (!strcmp(cmd, "bench")) {
        const char *suite = arg(argc, argv, "--suite");
        if (!suite) { usage(); return 2; }
        int B = (v = arg(argc, argv, "--batteries")) ? atoi(v) : 40;
        double shift = (v = arg(argc, argv, "--shift")) ? atof(v) : 180;
        int seeds = (v = arg(argc, argv, "--seeds")) ? atoi(v) : 20;
        return cmd_bench(suite, arg(argc, argv, "--sizes"), B, shift, seeds);
    }
    if (!strcmp(cmd, "lab")) return cmd_lab();
    if (!strcmp(cmd, "test")) return cmd_test();
    if (!strcmp(cmd, "catalog")) return cmd_catalog();
    usage();
    return 2;
}
