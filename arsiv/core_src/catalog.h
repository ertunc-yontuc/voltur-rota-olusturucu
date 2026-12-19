/*
 * catalog.h - Projede kullanılan TÜM algoritmaların tek kaynaklı kataloğu:
 * yönergedeki kategori(ler), yaklaşım, zaman/bellek karmaşıklığı ve scooter problemindeki rolü.
 * Arayüzdeki "Karmaşıklık" sekmesi ve rapor bu tablodan üretilir.
 */
#ifndef CATALOG_H
#define CATALOG_H

typedef struct {
    const char *id;
    const char *name;
    const char *cats;     /* yönerge bölümleri: "A".."G", virgülle */
    const char *time;     /* zaman karmaşıklığı */
    const char *space;    /* ek bellek */
    const char *role;     /* scooter problemindeki kullanımı */
    const char *where;    /* kaynak dosya */
} CatalogEntry;

extern const CatalogEntry CATALOG[];
extern const int CATALOG_COUNT;

int cmd_catalog(void);

#endif
