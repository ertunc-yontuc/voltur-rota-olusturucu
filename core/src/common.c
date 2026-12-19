#include "common.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

/* ================= izlenen bellek ================= */
/* 16 baytlık başlık: hizalamayı korur ve blok boyutunu saklar. */
#define HDR 16
static size_t g_cur = 0, g_peak = 0;

void die(const char *msg) {
    fprintf(stderr, "HATA: %s\n", msg);
    exit(1);
}

void *tmalloc(size_t bytes) {
    unsigned char *p = (unsigned char *)malloc(bytes + HDR);
    if (!p) die("bellek yetersiz");
    *(size_t *)p = bytes;
    g_cur += bytes;
    if (g_cur > g_peak) g_peak = g_cur;
    return p + HDR;
}

void *tcalloc(size_t count, size_t size) {
    size_t bytes = count * size;
    void *p = tmalloc(bytes);
    memset(p, 0, bytes);
    return p;
}

void *trealloc(void *ptr, size_t bytes) {
    if (!ptr) return tmalloc(bytes);
    unsigned char *base = (unsigned char *)ptr - HDR;
    size_t old = *(size_t *)base;
    unsigned char *p = (unsigned char *)realloc(base, bytes + HDR);
    if (!p) die("bellek yetersiz");
    *(size_t *)p = bytes;
    g_cur = g_cur - old + bytes;
    if (g_cur > g_peak) g_peak = g_cur;
    return p + HDR;
}

void tfree(void *ptr) {
    if (!ptr) return;
    unsigned char *base = (unsigned char *)ptr - HDR;
    g_cur -= *(size_t *)base;
    free(base);
}

size_t mem_current(void) { return g_cur; }
size_t mem_peak(void) { return g_peak; }
void mem_reset_peak(void) { g_peak = g_cur; }

void measure_begin(Measure *m) {
    m->base = g_cur;
    g_peak = g_cur;
    m->t0 = now_ms();
}
double measure_ms(const Measure *m) { return now_ms() - m->t0; }
size_t measure_bytes(const Measure *m) { return g_peak > m->base ? g_peak - m->base : 0; }

/* ================= zaman ================= */
double now_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER c;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}

/* ================= RNG ================= */
void rng_seed(Rng *r, uint64_t seed) {
    /* splitmix64 ile karıştır; 0 durumundan kaçın */
    uint64_t z = seed + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    r->s = (z ^ (z >> 31)) | 1ULL;
}

uint64_t rng_u64(Rng *r) {
    uint64_t x = r->s;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    r->s = x;
    return x * 0x2545F4914F6CDD1DULL;
}

int rng_int(Rng *r, int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + (int)(rng_u64(r) % (uint64_t)(hi - lo + 1));
}

double rng_double(Rng *r) { return (rng_u64(r) >> 11) * (1.0 / 9007199254740992.0); }

double rng_normal(Rng *r) {
    double u1 = rng_double(r), u2 = rng_double(r);
    if (u1 < 1e-300) u1 = 1e-300;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);
}

/* ================= JSON ================= */
void j_init(Json *j, FILE *f) {
    j->f = f;
    j->depth = 0;
    j->first[0] = 1;
}

static void j_sep(Json *j, const char *key) {
    if (!j->first[j->depth]) fputc(',', j->f);
    j->first[j->depth] = 0;
    if (key) {
        fputc('"', j->f);
        fputs(key, j->f);
        fputs("\":", j->f);
    }
}

static void j_escape(FILE *f, const char *s) {
    fputc('"', f);
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
            case '"': fputs("\\\"", f); break;
            case '\\': fputs("\\\\", f); break;
            case '\n': fputs("\\n", f); break;
            case '\r': fputs("\\r", f); break;
            case '\t': fputs("\\t", f); break;
            default:
                if (c < 0x20) fprintf(f, "\\u%04x", c);
                else fputc(c, f);
        }
    }
    fputc('"', f);
}

void j_obj(Json *j, const char *key) {
    j_sep(j, key);
    fputc('{', j->f);
    j->first[++j->depth] = 1;
}
void j_end_obj(Json *j) {
    j->depth--;
    fputc('}', j->f);
}
void j_arr(Json *j, const char *key) {
    j_sep(j, key);
    fputc('[', j->f);
    j->first[++j->depth] = 1;
}
void j_end_arr(Json *j) {
    j->depth--;
    fputc(']', j->f);
}
void j_int(Json *j, const char *key, long long v) {
    j_sep(j, key);
    fprintf(j->f, "%lld", v);
}
void j_num(Json *j, const char *key, double v) {
    j_sep(j, key);
    if (isnan(v) || isinf(v)) fputs("null", j->f);
    else fprintf(j->f, "%.6g", v);
}
void j_geo(Json *j, double lon, double lat) {
    j_sep(j, NULL);
    fprintf(j->f, "[%.6f,%.6f]", lon, lat);
}
void j_str(Json *j, const char *key, const char *s) {
    j_sep(j, key);
    j_escape(j->f, s);
}
void j_bool(Json *j, const char *key, int v) {
    j_sep(j, key);
    fputs(v ? "true" : "false", j->f);
}
void j_null(Json *j, const char *key) {
    j_sep(j, key);
    fputs("null", j->f);
}
void j_raw(Json *j, const char *key, const char *raw) {
    j_sep(j, key);
    fputs(raw, j->f);
}
void j_done(Json *j) {
    fputc('\n', j->f);
    fflush(j->f);
}
