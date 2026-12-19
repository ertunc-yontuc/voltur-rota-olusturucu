/*
 * model.h - Sentetik şehir (Ankara, Gazi Üniversitesi Beşevler kampüsü çevresi) ve scooter filosu üretimi.
 * Aynı tohum (seed) => aynı şehir ve filo (deneyler tekrarlanabilir).
 */
#ifndef MODEL_H
#define MODEL_H

#include "graph.h"

typedef struct {
    int    id, node, battery, demand, zone;
    double lat, lon;
    float  off;   /* düğüme olan sürüş payı (m) */
} Scooter;

typedef struct {
    int n_scooters;
    unsigned long long seed;
    int rows, cols;       /* yol ağı ızgarası */
    int zr, zc;           /* bölge ızgarası */
} CitySpec;

typedef struct {
    Graph    g;
    int      depot;
    int      ns;
    Scooter *sc;
    int      zr, zc;
    double   lat0, lon0, lat1, lon1;
} City;

void city_default_spec(CitySpec *s);
void city_build(City *c, const CitySpec *s);
void city_free(City *c);

#endif
