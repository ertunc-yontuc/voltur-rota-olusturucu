#include "model.h"

#include <math.h>
#include <string.h>

/* Talep sıcak noktaları (bölge içi göreli konum x = boylam, y = enlem ∈ [0,1], yarıçap, ağırlık).
 * Örnek şehir Ankara, Gazi Üniversitesi (Beşevler) kampüsünü ortalar. */
static const double HOT[][4] = {
    {0.50, 0.50, 0.10, 1.0},  /* Gazi Üniversitesi kampüsü */
    {0.73, 0.34, 0.08, 0.9},  /* Beşevler / Ankaray istasyonu */
    {0.75, 0.18, 0.09, 0.7},  /* Ankara Üniversitesi Tandoğan */
    {0.38, 0.10, 0.10, 0.6},  /* Emek / Bahçelievler tarafı */
    {0.62, 0.90, 0.08, 0.6},  /* Akköprü / Emniyet */
};
#define NHOT 5

void city_default_spec(CitySpec *s) {
    s->n_scooters = 400;
    s->seed = 42;
    s->rows = 28;
    s->cols = 42;
    s->zr = 3;
    s->zc = 4;
}

static double hotness(double x, double y) {
    double h = 0;
    for (int k = 0; k < NHOT; k++) {
        double dx = x - HOT[k][0], dy = y - HOT[k][1];
        h += HOT[k][3] * exp(-(dx * dx + dy * dy) / (2 * HOT[k][2] * HOT[k][2]));
    }
    return h > 1 ? 1 : h;
}

void city_build(City *c, const CitySpec *s) {
    memset(c, 0, sizeof(*c));
    /* sol-alt köşe: 28x42 kavşaklık (~2,7 x 4,1 km) ızgaranın merkezi = kampüs (39.9395, 32.8205) */
    GridSpec gs = {s->rows, s->cols, 39.9274, 32.7965, 100.0, 0.07, 0.06, s->seed};
    graph_build_grid(&c->g, &gs);
    Graph *g = &c->g;
    c->lat0 = c->lon0 = 1e9;
    c->lat1 = c->lon1 = -1e9;
    for (int i = 0; i < g->n; i++) {
        c->lat0 = MIN(c->lat0, g->lat[i]);
        c->lat1 = MAX(c->lat1, g->lat[i]);
        c->lon0 = MIN(c->lon0, g->lon[i]);
        c->lon1 = MAX(c->lon1, g->lon[i]);
    }
    c->zr = s->zr;
    c->zc = s->zc;

    Rng rng;
    rng_seed(&rng, s->seed * 7919ULL + 17);
    /* depo: bölgenin batısında bir lojistik noktası */
    {
        int r = (int)(0.45 * (g->rows - 1)), col = (int)(0.10 * (g->cols - 1));
        c->depot = r * g->cols + col;
    }
    c->ns = s->n_scooters;
    c->sc = (Scooter *)tmalloc((size_t)c->ns * sizeof(Scooter));
    for (int i = 0; i < c->ns; i++) {
        double x, y;
        if (rng_double(&rng) < 0.65) { /* sıcak nokta çevresi */
            int k = rng_int(&rng, 0, NHOT - 1);
            x = HOT[k][0] + rng_normal(&rng) * HOT[k][2];
            y = HOT[k][1] + rng_normal(&rng) * HOT[k][2];
        } else {
            x = rng_double(&rng);
            y = rng_double(&rng);
        }
        x = x < 0 ? 0 : (x > 1 ? 1 : x);
        y = y < 0 ? 0 : (y > 1 ? 1 : y);
        Scooter *sc = &c->sc[i];
        sc->id = i;
        sc->lat = c->lat0 + y * (c->lat1 - c->lat0);
        sc->lon = c->lon0 + x * (c->lon1 - c->lon0);
        /* en yakın kavşak: ızgara tahmini + 3x3 komşuluk */
        int r0 = (int)lround(y * (g->rows - 1)), c0 = (int)lround(x * (g->cols - 1));
        double bd = INF_D;
        int bn = r0 * g->cols + c0;
        for (int dr = -1; dr <= 1; dr++)
            for (int dc = -1; dc <= 1; dc++) {
                int rr = r0 + dr, cc = c0 + dc;
                if (rr < 0 || cc < 0 || rr >= g->rows || cc >= g->cols) continue;
                int nd = rr * g->cols + cc;
                double d = haversine_m(sc->lat, sc->lon, g->lat[nd], g->lon[nd]);
                if (d < bd) { bd = d; bn = nd; }
            }
        sc->node = bn;
        sc->off = (float)(bd * 1.2);
        /* batarya: ~%34'ü %25'in altında */
        sc->battery = (int)(100.0 * pow(rng_double(&rng), 1.3));
        if (sc->battery > 100) sc->battery = 100;
        double h = hotness(x, y);
        int dm = (int)lround(10.0 * h + rng_normal(&rng));
        sc->demand = dm < 0 ? 0 : (dm > 10 ? 10 : dm);
        int zr = (int)(y * c->zr), zc = (int)(x * c->zc);
        if (zr >= c->zr) zr = c->zr - 1;
        if (zc >= c->zc) zc = c->zc - 1;
        sc->zone = zr * c->zc + zc;
    }
}

void city_free(City *c) {
    graph_free(&c->g);
    tfree(c->sc);
    memset(c, 0, sizeof(*c));
}
