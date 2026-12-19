/*
 * main.c - Komut satırı. Bütün çıktılar JSON'dur.
 *   scooter route --from enlem,boylam --to enlem,boylam [--algo astar|dijkstra]
 *   scooter fleet [--n 400] [--seed 42] [--from enlem,boylam]
 *   scooter plan  [--from ..] [--n 400] [--seed 42] [--batteries 20] [--shift 180] [--swap 4]
 *                 [--capacity 8] [--load 5] [--collect 5]
 *                 [--threshold 25] [--max-k 150] [--ids 3,17,42]
 *   scooter test
 *   scooter bench --suite path|plan|quality|sort
 */
#include <stdlib.h>
#include <string.h>

#include "app.h"

static int    g_argc;
static char **g_argv;
static const char *opt(const char *name, const char *def) {
    for (int i = 2; i < g_argc - 1; i++)
        if (!strcmp(g_argv[i], name)) return g_argv[i + 1];
    return def;
}
static double num(const char *name, double def, double lo, double hi) {
    const char *v = opt(name, NULL);
    double x = v ? atof(v) : def;
    return x < lo ? lo : (x > hi ? hi : x);
}
static void point(const char *name, double *lat, double *lon) {
    const char *v = opt(name, NULL);
    if (v && sscanf(v, "%lf,%lf", lat, lon) != 2) die("konum enlem,boylam biciminde olmali");
}

int main(int argc, char **argv) {
    g_argc = argc;
    g_argv = argv;
    const char *cmd = argc > 1 ? argv[1] : "";
    Net g;
    PlanArgs a;
    plan_args_default(&a);
    double la1 = a.lat, lo1 = a.lon;
    point("--from", &a.lat, &a.lon);
    point("--to", &la1, &lo1);
    a.n = (int)num("--n", a.n, 1, 50000);
    a.seed = (unsigned long long)num("--seed", 42, 0, 1e9);
    a.B = (int)num("--batteries", a.B, 1, 60);
    a.shift = num("--shift", a.shift, 10, 720);
    a.swap = num("--swap", a.swap, 0, 60);
    a.C = (int)num("--capacity", a.C, 0, 20);
    a.load = num("--load", a.load, 0, 60);
    a.collect = (int)num("--collect", a.collect, 0, 100);
    a.threshold = (int)num("--threshold", a.threshold, 1, 101);
    a.max_k = (int)num("--max-k", a.max_k, 1, 400);
    for (const char *v = opt("--ids", ""); *v && a.n_ids < PICK_MAX;) {
        char *end;
        long id = strtol(v, &end, 10);
        if (end == v) die("--ids virgulle ayrilmis scooter kimlikleri olmali");
        a.ids[a.n_ids++] = (int)id;
        v = *end == ',' ? end + 1 : end;
    }
    net_load(&g);
    int rc = 2;
    if (!strcmp(cmd, "route")) rc = cmd_route(&g, a.lat, a.lon, la1, lo1, strcmp(opt("--algo", "astar"), "dijkstra") != 0);
    else if (!strcmp(cmd, "fleet")) rc = cmd_fleet(&g, a.n, a.seed, a.lat, a.lon);
    else if (!strcmp(cmd, "plan")) rc = cmd_plan(&g, &a);
    else if (!strcmp(cmd, "test")) rc = cmd_test(&g);
    else if (!strcmp(cmd, "bench")) rc = cmd_bench(&g, opt("--suite", ""));
    else fprintf(stderr, "Kullanim: scooter route|fleet|plan|test|bench (ayrinti: main.c)\n");
    net_free(&g);
    return rc;
}
