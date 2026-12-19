/*
 * common.h - Ortak altyapı: izlenen bellek ayırıcı, yüksek çözünürlüklü zamanlayıcı,
 * tekrarlanabilir rastgele sayı üreteci ve bağımlılıksız JSON yazıcı.
 *
 * Bellek ölçümü: Tüm algoritmalar tmalloc/tcalloc/tfree kullanır. Her bloğun başına
 * boyut bilgisi yazılır; böylece "anlık" ve "tepe" (peak) yığın kullanımı bayt
 * düzeyinde ölçülür. Özyineleme yığını (stack) bu ölçüme dahil değildir; raporda
 * teorik olarak belirtilir.
 */
#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* ---------- izlenen bellek ---------- */
void  *tmalloc(size_t bytes);
void  *tcalloc(size_t count, size_t size);
void  *trealloc(void *p, size_t bytes);
void   tfree(void *p);
size_t mem_current(void);
size_t mem_peak(void);
void   mem_reset_peak(void);          /* tepe değeri anlık değere eşitler */

/* Bir ölçüm penceresi: başlangıçtaki kullanım + o andan itibaren tepe artış */
typedef struct { size_t base; double t0; } Measure;
void   measure_begin(Measure *m);
double measure_ms(const Measure *m);       /* geçen süre (ms) */
size_t measure_bytes(const Measure *m);    /* pencere içindeki ek tepe bellek */

/* ---------- zaman ---------- */
double now_ms(void);

/* ---------- RNG (xorshift64*) ---------- */
typedef struct { uint64_t s; } Rng;
void     rng_seed(Rng *r, uint64_t seed);
uint64_t rng_u64(Rng *r);
int      rng_int(Rng *r, int lo, int hi);    /* [lo, hi] kapalı aralık */
double   rng_double(Rng *r);                 /* [0, 1) */
double   rng_normal(Rng *r);                 /* N(0,1) Box-Muller */

/* ---------- JSON yazıcı ---------- */
typedef struct {
    FILE *f;
    int   depth;
    int   first[128];
} Json;

void j_init(Json *j, FILE *f);
void j_obj(Json *j, const char *key);   /* key NULL ise dizi elemanı / kök */
void j_end_obj(Json *j);
void j_arr(Json *j, const char *key);
void j_end_arr(Json *j);
void j_int(Json *j, const char *key, long long v);
void j_num(Json *j, const char *key, double v);
void j_geo(Json *j, double lon, double lat);   /* [lon,lat], 6 ondalik (~0,1 m) */
void j_str(Json *j, const char *key, const char *s);
void j_bool(Json *j, const char *key, int v);
void j_null(Json *j, const char *key);
void j_raw(Json *j, const char *key, const char *raw);
void j_done(Json *j);

/* ---------- yardımcılar ---------- */
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define INF_F 1e30f
#define INF_D 1e300

void die(const char *msg);

#endif
