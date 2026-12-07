<<<<<<< HEAD
// blackbox.c â€” black box flash (ring 0x1E0000..0x1EEFFF, secteur macros 0x1EF000).
//
// SECURITE FLASH (meme pattern que ota.c) :
//  - toute erase/program est faite depuis la boucle principale (bb_tick / req_*
//    de serveur_tcp), JAMAIS depuis un callback lwIP ;
//  - core1 est parque EN RAM pendant l'operation (bb_flash_lock -> core1_spin),
//    avec cyw43_arch_poll() + watchdog_update() pendant l'attente du park ;
//  - IRQ off autour de chaque flash_range_erase/program (elles-memes en RAM
//    dans le SDK : __no_inline_not_in_flash_func), source des donnees en RAM,
//    watchdog nourri + poll pompe entre chaque secteur ;
//  - park_zero_motors=0 pendant les operations black box : core1 garde la consigne
//    (pas de coupure moteur pendant une page de 256 o) ; l'OTA remet le flag a 1.
//
// Record 64 o : ts_ms(i64) c0..c3(i32x4) enc0..3(i16x4) ax ay az gx gy gz(i16x6)
//               vbat(f32) temp(i16) crc16(u16) magic(u32) seq(u32) flags(u32)
#include "config.h"
#include "blackbox.h"
#include "clock.h"
#include "motors.h"    // get_cons, core1_pause/parked, park_zero_motors, lire_batterie_v
#include "sensors.h"   // lire_imu_corrige
#include "net.h"       // send_line
#include "ota.h"       // ota_mode / ota_erasing_now : JAMAIS d'op flash BB pendant l'OTA

#define BB_SECT        FLASH_SECTOR_SIZE          // 4096
#define BB_PAGE        FLASH_PAGE_SIZE            // 256
#define BB_REC_SIZE    64u
#define BB_RPS         (BB_PAGE / BB_REC_SIZE)    // 4 records / page
#define BB_PPS         (BB_SECT / BB_PAGE)        // 16 pages / secteur
#define BB_HDR_MAGIC   0x42424831u                // 'BBH1'
#define BB_REC_MAGIC   0x52454331u                // 'REC1'

typedef struct {                // page 0 de chaque secteur (256 o)
    uint32_t magic;             // BB_HDR_MAGIC
    uint32_t seq;               // sequence monotone du secteur
    uint16_t crc;               // crc16 sur [10..256) de la page
    uint8_t  pad[BB_PAGE - 10];
} bb_hdr_t;

typedef struct {                // 64 o
    int64_t  ts_ms;             // 0  : ms unix si synced, sinon uptime ms
    int32_t  c[4];              // 8  : consignes moteurs c0..c3
    int16_t  enc[4];            // 24 : encodeurs (0 : non lus sur carte Yahboom 4CH)
    int16_t  imu[6];            // 32 : ax ay az gx gy gz (0 si IMU KO, flags bit1)
    float    vbat;              // 44 : volts batterie (-1 si KO)
    int16_t  temp;              // 48 : temperature MPU brute (LSB)
    uint16_t crc;               // 50 : crc16 sur [0..50)
    uint32_t magic;             // 52 : BB_REC_MAGIC
    uint32_t seq;               // 56 : numero global du record
    uint32_t flags;             // 60 : bit0 = ts est unix (synced), bit1 = IMU KO
} bb_rec_t;

static volatile int bb_active = 0;
static uint32_t bb_sector = 0, bb_page = 1, bb_fill = 0;
static uint32_t bb_seq = 0, bb_rec_seq = 0, bb_total = 0;
static int      bb_need_new_sector = 1;
static uint8_t  bb_pgbuf[BB_PAGE];
static uint32_t bb_last = 0;

volatile int req_log_erase = 0;
volatile int req_log_dump = 0;

// ---- dump ----
static volatile int dump_active = 0;
static int dump_order[BB_NSECT];   // secteurs tries par seq croissant (oldest first)
static int dump_ns = 0;
static int dump_i = 0;
static uint32_t dump_page = 1, dump_rec = 0;

// ------------------------- park core1 (partage macro.c) -----------------------
// Retourne 1 si core1 est bien parque (core1_parked), 0 sur timeout :
// l'appelant NE DOIT PAS toucher a la flash si 0 (core1 tournerait en flash
// pendant l'operation -> crash).
int bb_flash_lock(void) {
    park_zero_motors = 0;          // black box : garder la consigne (program court)
    core1_pause = 1;
    __compiler_memory_barrier();
    uint32_t t = time_us_32();
    while (!core1_parked && (int32_t)(time_us_32() - t) < 200000) {
        cyw43_arch_poll();         // le reseau reste vivant pendant l'attente du park
        watchdog_update();
        sleep_us(200);
    }
    if (!core1_parked) {
        core1_pause = 0;
        __compiler_memory_barrier();
        __sev();
        park_zero_motors = 1;
        return 0;
    }
    return 1;
}

void bb_flash_unlock(void) {
    core1_pause = 0;
    __compiler_memory_barrier();
    __sev();
    park_zero_motors = 1;          // retour au comportement OTA (securite)
}

// ------------------------- operations flash unitaires ---------------------------
static void bb_erase_sect(uint32_t off) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(off, BB_SECT);
    restore_interrupts(ints);
    watchdog_update();
    cyw43_arch_poll();
}

static void bb_prog_page(uint32_t off, const uint8_t *buf) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_program(off, buf, BB_PAGE);   // source en RAM (buf statique)
    restore_interrupts(ints);
    watchdog_update();
    cyw43_arch_poll();
}

// Efface le secteur s et ecrit sa page header (seq). core1 doit etre parque.
static void bb_new_sector(uint32_t s, uint32_t seq) {
    bb_erase_sect(BB_BASE + s * BB_SECT);
    uint8_t hdr[BB_PAGE];
    memset(hdr, 0xFF, sizeof hdr);
    uint32_t magic = BB_HDR_MAGIC;
    memcpy(hdr + 0, &magic, 4);
    memcpy(hdr + 4, &seq, 4);
    uint16_t crc = bb_crc16(hdr + 10, BB_PAGE - 10);
    memcpy(hdr + 8, &crc, 2);
    bb_prog_page(BB_BASE + s * BB_SECT, hdr);
}

// ------------------------- init (boot, lecture XIP) ----------------------------
static int bb_hdr_valid(const uint8_t *p) {
    const bb_hdr_t *h = (const bb_hdr_t *)p;
    return h->magic == BB_HDR_MAGIC && bb_crc16(p + 10, BB_PAGE - 10) == h->crc;
}

static int bb_rec_valid(const uint8_t *p) {
    const bb_rec_t *r = (const bb_rec_t *)p;
    return r->magic == BB_REC_MAGIC && bb_crc16(p, 50) == r->crc;
}

void bb_init(void) {
    // secteur courant = celui de seq max parmi les headers valides
    int best = -1;
    uint32_t bestseq = 0;
    for (uint32_t s = 0; s < BB_NSECT; s++) {
        const uint8_t *h = (const uint8_t *)(XIPB + BB_BASE + s * BB_SECT);
        if (bb_hdr_valid(h)) {
            uint32_t seq; memcpy(&seq, h + 4, 4);
            if (best < 0 || (int32_t)(seq - bestseq) > 0) { best = (int)s; bestseq = seq; }
        }
    }
    if (best < 0) {
        // flash vierge : 1er secteur a effacer/ecrire
        bb_sector = 0; bb_seq = 0; bb_page = 1; bb_fill = 0;
        bb_rec_seq = 0; bb_need_new_sector = 1;
        printf("BB: flash vierge, ring sur secteur 0\n");
        return;
    }
    bb_sector = (uint32_t)best; bb_seq = bestseq; bb_need_new_sector = 0;
    // scan des records du secteur courant -> position d'ecriture suivante
    int pg = 1, rc = 0, found = 0;
    uint32_t last_seq = 0;
    for (uint32_t p = 1; p < BB_PPS; p++) {
        for (uint32_t r = 0; r < BB_RPS; r++) {
            const uint8_t *rec = (const uint8_t *)(XIPB + BB_BASE + bb_sector * BB_SECT +
                                                   p * BB_PAGE + r * BB_REC_SIZE);
            if (!bb_rec_valid(rec)) goto scan_done;
            found = 1; last_seq = ((const bb_rec_t *)rec)->seq; pg = (int)p; rc = (int)r;
        }
    }
scan_done:
    bb_rec_seq = found ? last_seq + 1 : 0;
    if (!found) { bb_page = 1; bb_fill = 0; return; }
    rc++;
    if (rc >= (int)BB_RPS) { rc = 0; pg++; }
    if (pg >= (int)BB_PPS) {
        // secteur plein -> le prochain ira dans le secteur suivant (a effacer) ;
        // bb_seq sera incremente au moment de l'ecriture du header (bb_seq+1)
        bb_sector = (bb_sector + 1) % BB_NSECT;
        bb_need_new_sector = 1;
        bb_page = 1; bb_fill = 0;
    } else {
        bb_page = (uint32_t)pg; bb_fill = (uint32_t)rc;
    }
    printf("BB: ring repris secteur=%lu seq=%lu page=%lu fill=%lu rec_seq=%lu\n",
           (unsigned long)bb_sector, (unsigned long)bb_seq,
           (unsigned long)bb_page, (unsigned long)bb_fill, (unsigned long)bb_rec_seq);
}

// ------------------------- start / stop / status -------------------------------
int bb_start(void) {
    if (bb_active) return -1;
    bb_active = 1;
    bb_last = 0;        // force un 1er record immediat
    bb_total = 0;
    return 0;
}

int bb_stop(void) {
    int t = (int)bb_total;
    bb_active = 0;
    return t;
}

int bb_is_active(void) { return bb_active; }
int bb_is_dumping(void) { return dump_active; }

void bb_status_line(char *buf, size_t n) {
    snprintf(buf, n,
             "log status %s recs=%lu sector=%lu/%d page=%lu/%d fill=%lu/%d rec_seq=%lu synced=%d ts=%lld\n",
             bb_active ? "on" : "off",
             (unsigned long)bb_total, (unsigned long)bb_sector, BB_NSECT,
             (unsigned long)bb_page, (int)BB_PPS, (unsigned long)bb_fill, (int)BB_RPS,
             (unsigned long)bb_rec_seq, clock_is_synced(), (long long)clock_ts_ms());
}

// ------------------------- enregistrement (boucle principale) ------------------
void bb_tick(void) {
    if (!bb_active || dump_active) return;
    // pendant une OTA (erase/program slot B, core1 parque par l'OTA) : on ne
    // touche PAS a la flash et on ne deparque pas core1 -> on gele le log.
    if (ota_mode || ota_erasing_now()) return;
    uint32_t now = time_us_32();
    if ((int32_t)(now - bb_last) < (int32_t)BB_PERIOD_US) return;
    bb_last = now;

    if (bb_need_new_sector) {
        if (!bb_flash_lock()) return;   // core1 non parque -> on saute ce tick (retry au prochain)
        bb_new_sector(bb_sector, bb_seq + 1);
        bb_flash_unlock();
        bb_seq = bb_seq + 1;
        bb_page = 1; bb_fill = 0;
        bb_need_new_sector = 0;
    }

    // construit le record
    bb_rec_t r;
    memset(&r, 0, sizeof r);
    r.ts_ms = clock_ts_ms();
    int32_t c[4];
    get_cons(c);
    for (int i = 0; i < 4; i++) r.c[i] = c[i];
    // enc[] = 0 : pas de lecture encodeur sur la carte Yahboom 4CH (champ reserve)
    int16_t im[7];
    if (lire_imu_corrige(im) == 0) {
        r.imu[0] = im[0]; r.imu[1] = im[1]; r.imu[2] = im[2];   // ax ay az
        r.imu[3] = im[4]; r.imu[4] = im[5]; r.imu[5] = im[6];   // gx gy gz
        r.temp = im[3];
    } else {
        r.flags |= 2u;    // IMU KO
        r.temp = -999;
    }
    r.vbat = lire_batterie_v();       // -1 si bus KO
    if (clock_is_synced()) r.flags |= 1u;
    r.magic = BB_REC_MAGIC;
    r.seq = bb_rec_seq;
    r.crc = bb_crc16((const uint8_t *)&r, 50);

    memcpy(bb_pgbuf + bb_fill * BB_REC_SIZE, &r, BB_REC_SIZE);
    bb_fill++;
    bb_rec_seq++;
    bb_total++;

    if (bb_fill >= BB_RPS) {
        // page pleine -> program (core1 parque, ~1 ms) ; si park KO, on perd
        // cette page (fill remis a 0) mais on ne touche PAS a la flash
        if (bb_flash_lock()) {
            bb_prog_page(BB_BASE + bb_sector * BB_SECT + bb_page * BB_PAGE, bb_pgbuf);
            bb_flash_unlock();
        }
        bb_fill = 0;
        bb_page++;
        if (bb_page >= BB_PPS) {
            // secteur plein -> wrap sur le suivant (sera efface au prochain record)
            bb_sector = (bb_sector + 1) % BB_NSECT;
            bb_need_new_sector = 1;
            bb_page = 1;
        }
    }
}

// ------------------------- erase complet (boucle principale) -------------------
int bb_erase_all(void) {
    int was = bb_active;
    bb_active = 0;
    if (dump_active) { bb_dump_stop(); }
    if (ota_mode || ota_erasing_now()) {   // ne jamais deparker core1 pendant l'OTA
        bb_active = was;
        return -1;
    }
    if (!bb_flash_lock()) {           // core1 non parque -> on n'efface RIEN
        bb_active = was;
        return 0;
    }
    for (uint32_t s = 0; s < BB_NSECT; s++)
        bb_erase_sect(BB_BASE + s * BB_SECT);   // poll + watchdog entre chaque
    bb_flash_unlock();
    bb_sector = 0; bb_seq = 0; bb_page = 1; bb_fill = 0;
    bb_rec_seq = 0; bb_total = 0; bb_need_new_sector = 1;
    bb_active = was;
    return BB_NSECT;
}

// ------------------------- dump (boucle principale) ----------------------------
void bb_dump_start(void) {
    if (dump_active) return;
    dump_active = 1;                 // bloque bb_tick pendant le dump
    // ordre des secteurs : seq croissant (le plus vieux d'abord)
    dump_ns = 0;
    for (uint32_t s = 0; s < BB_NSECT; s++) {
        const uint8_t *h = (const uint8_t *)(XIPB + BB_BASE + s * BB_SECT);
        if (bb_hdr_valid(h)) dump_order[dump_ns++] = (int)s;
    }
    // tri insertion par seq
    for (int i = 1; i < dump_ns; i++) {
        int s = dump_order[i];
        uint32_t seq; memcpy(&seq, (const uint8_t *)(XIPB + BB_BASE + (uint32_t)s * BB_SECT) + 4, 4);
        int j = i - 1;
        while (j >= 0) {
            uint32_t sj; memcpy(&sj, (const uint8_t *)(XIPB + BB_BASE + (uint32_t)dump_order[j] * BB_SECT) + 4, 4);
            if ((int32_t)(sj - seq) <= 0) break;
            dump_order[j + 1] = dump_order[j];
            j--;
        }
        dump_order[j + 1] = s;
    }
    dump_i = 0; dump_page = 1; dump_rec = 0;
}

void bb_dump_stop(void) {
    dump_active = 0;
}

void bb_dump_tick(void) {
    if (!dump_active) return;
    char b[160];
    int sent = 0;
    while (dump_active && sent < 8) {   // 8 = profondeur fifo TX ; tx_flush vide a chaque tour
        if (dump_i >= dump_ns) {
            send_line("log_end\n");
            dump_active = 0;
            break;
        }
        if (dump_page >= BB_PPS) { dump_i++; dump_page = 1; dump_rec = 0; continue; }
        int s = dump_order[dump_i];
        const bb_rec_t *r = (const bb_rec_t *)(XIPB + BB_BASE + (uint32_t)s * BB_SECT +
                                                dump_page * BB_PAGE + dump_rec * BB_REC_SIZE);
        if (bb_rec_valid((const uint8_t *)r)) {
            char vb[12], tp[8];
            if (r->vbat < 0.0f) strcpy(vb, "-");
            else snprintf(vb, sizeof vb, "%.2f", (double)r->vbat);
            if (r->flags & 2u) strcpy(tp, "-");
            else snprintf(tp, sizeof tp, "%d", (int)r->temp);
            if (r->flags & 2u)
                snprintf(b, sizeof b,
                         "log %lld %ld %ld %ld %ld %d %d %d %d - - - - - - %s %s\n",
                         (long long)r->ts_ms,
                         (long)r->c[0], (long)r->c[1], (long)r->c[2], (long)r->c[3],
                         (int)r->enc[0], (int)r->enc[1], (int)r->enc[2], (int)r->enc[3],
                         vb, tp);
            else
                snprintf(b, sizeof b,
                         "log %lld %ld %ld %ld %ld %d %d %d %d %d %d %d %d %d %d %s %s\n",
                         (long long)r->ts_ms,
                         (long)r->c[0], (long)r->c[1], (long)r->c[2], (long)r->c[3],
                         (int)r->enc[0], (int)r->enc[1], (int)r->enc[2], (int)r->enc[3],
                         (int)r->imu[0], (int)r->imu[1], (int)r->imu[2],
                         (int)r->imu[3], (int)r->imu[4], (int)r->imu[5],
                         vb, tp);
            send_line(b);
            sent++;
        }
        dump_rec++;
        if (dump_rec >= BB_RPS) { dump_rec = 0; dump_page++; }
    }
}
=======
// blackbox.c â€” black box flash (ring 0x1E0000..0x1EEFFF, secteur macros 0x1EF000).
//
// SECURITE FLASH (meme pattern que ota.c) :
//  - toute erase/program est faite depuis la boucle principale (bb_tick / req_*
//    de serveur_tcp), JAMAIS depuis un callback lwIP ;
//  - core1 est parque EN RAM pendant l'operation (bb_flash_lock -> core1_spin),
//    avec cyw43_arch_poll() + watchdog_update() pendant l'attente du park ;
//  - IRQ off autour de chaque flash_range_erase/program (elles-memes en RAM
//    dans le SDK : __no_inline_not_in_flash_func), source des donnees en RAM,
//    watchdog nourri + poll pompe entre chaque secteur ;
//  - park_zero_motors=0 pendant les operations black box : core1 garde la consigne
//    (pas de coupure moteur pendant une page de 256 o) ; l'OTA remet le flag a 1.
//
// Record 64 o : ts_ms(i64) c0..c3(i32x4) enc0..3(i16x4) ax ay az gx gy gz(i16x6)
//               vbat(f32) temp(i16) crc16(u16) magic(u32) seq(u32) flags(u32)
#include "config.h"
#include "blackbox.h"
#include "clock.h"
#include "motors.h"    // get_cons, core1_pause/parked, park_zero_motors, lire_batterie_v
#include "sensors.h"   // lire_imu_corrige
#include "net.h"       // send_line
#include "ota.h"       // ota_mode / ota_erasing_now : JAMAIS d'op flash BB pendant l'OTA

#define BB_SECT        FLASH_SECTOR_SIZE          // 4096
#define BB_PAGE        FLASH_PAGE_SIZE            // 256
#define BB_REC_SIZE    64u
#define BB_RPS         (BB_PAGE / BB_REC_SIZE)    // 4 records / page
#define BB_PPS         (BB_SECT / BB_PAGE)        // 16 pages / secteur
#define BB_HDR_MAGIC   0x42424831u                // 'BBH1'
#define BB_REC_MAGIC   0x52454331u                // 'REC1'

typedef struct {                // page 0 de chaque secteur (256 o)
    uint32_t magic;             // BB_HDR_MAGIC
    uint32_t seq;               // sequence monotone du secteur
    uint16_t crc;               // crc16 sur [10..256) de la page
    uint8_t  pad[BB_PAGE - 10];
} bb_hdr_t;

typedef struct {                // 64 o
    int64_t  ts_ms;             // 0  : ms unix si synced, sinon uptime ms
    int32_t  c[4];              // 8  : consignes moteurs c0..c3
    int16_t  enc[4];            // 24 : encodeurs (0 : non lus sur carte Yahboom 4CH)
    int16_t  imu[6];            // 32 : ax ay az gx gy gz (0 si IMU KO, flags bit1)
    float    vbat;              // 44 : volts batterie (-1 si KO)
    int16_t  temp;              // 48 : temperature MPU brute (LSB)
    uint16_t crc;               // 50 : crc16 sur [0..50)
    uint32_t magic;             // 52 : BB_REC_MAGIC
    uint32_t seq;               // 56 : numero global du record
    uint32_t flags;             // 60 : bit0 = ts est unix (synced), bit1 = IMU KO
} bb_rec_t;

static volatile int bb_active = 0;
static uint32_t bb_sector = 0, bb_page = 1, bb_fill = 0;
static uint32_t bb_seq = 0, bb_rec_seq = 0, bb_total = 0;
static int      bb_need_new_sector = 1;
static uint8_t  bb_pgbuf[BB_PAGE];
static uint32_t bb_last = 0;

volatile int req_log_erase = 0;
volatile int req_log_dump = 0;

// ---- dump ----
static volatile int dump_active = 0;
static int dump_order[BB_NSECT];   // secteurs tries par seq croissant (oldest first)
static int dump_ns = 0;
static int dump_i = 0;
static uint32_t dump_page = 1, dump_rec = 0;

// ------------------------- park core1 (partage macro.c) -----------------------
// Retourne 1 si core1 est bien parque (core1_parked), 0 sur timeout :
// l'appelant NE DOIT PAS toucher a la flash si 0 (core1 tournerait en flash
// pendant l'operation -> crash).
int bb_flash_lock(void) {
    park_zero_motors = 0;          // black box : garder la consigne (program court)
    core1_pause = 1;
    __compiler_memory_barrier();
    uint32_t t = time_us_32();
    while (!core1_parked && (int32_t)(time_us_32() - t) < 200000) {
        cyw43_arch_poll();         // le reseau reste vivant pendant l'attente du park
        watchdog_update();
        sleep_us(200);
    }
    if (!core1_parked) {
        core1_pause = 0;
        __compiler_memory_barrier();
        __sev();
        park_zero_motors = 1;
        return 0;
    }
    return 1;
}

void bb_flash_unlock(void) {
    core1_pause = 0;
    __compiler_memory_barrier();
    __sev();
    park_zero_motors = 1;          // retour au comportement OTA (securite)
}

// ------------------------- operations flash unitaires ---------------------------
static void bb_erase_sect(uint32_t off) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(off, BB_SECT);
    restore_interrupts(ints);
    watchdog_update();
    cyw43_arch_poll();
}

static void bb_prog_page(uint32_t off, const uint8_t *buf) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_program(off, buf, BB_PAGE);   // source en RAM (buf statique)
    restore_interrupts(ints);
    watchdog_update();
    cyw43_arch_poll();
}

// Efface le secteur s et ecrit sa page header (seq). core1 doit etre parque.
static void bb_new_sector(uint32_t s, uint32_t seq) {
    bb_erase_sect(BB_BASE + s * BB_SECT);
    uint8_t hdr[BB_PAGE];
    memset(hdr, 0xFF, sizeof hdr);
    uint32_t magic = BB_HDR_MAGIC;
    memcpy(hdr + 0, &magic, 4);
    memcpy(hdr + 4, &seq, 4);
    uint16_t crc = bb_crc16(hdr + 10, BB_PAGE - 10);
    memcpy(hdr + 8, &crc, 2);
    bb_prog_page(BB_BASE + s * BB_SECT, hdr);
}

// ------------------------- init (boot, lecture XIP) ----------------------------
static int bb_hdr_valid(const uint8_t *p) {
    const bb_hdr_t *h = (const bb_hdr_t *)p;
    return h->magic == BB_HDR_MAGIC && bb_crc16(p + 10, BB_PAGE - 10) == h->crc;
}

static int bb_rec_valid(const uint8_t *p) {
    const bb_rec_t *r = (const bb_rec_t *)p;
    return r->magic == BB_REC_MAGIC && bb_crc16(p, 50) == r->crc;
}

void bb_init(void) {
    // secteur courant = celui de seq max parmi les headers valides
    int best = -1;
    uint32_t bestseq = 0;
    for (uint32_t s = 0; s < BB_NSECT; s++) {
        const uint8_t *h = (const uint8_t *)(XIPB + BB_BASE + s * BB_SECT);
        if (bb_hdr_valid(h)) {
            uint32_t seq; memcpy(&seq, h + 4, 4);
            if (best < 0 || (int32_t)(seq - bestseq) > 0) { best = (int)s; bestseq = seq; }
        }
    }
    if (best < 0) {
        // flash vierge : 1er secteur a effacer/ecrire
        bb_sector = 0; bb_seq = 0; bb_page = 1; bb_fill = 0;
        bb_rec_seq = 0; bb_need_new_sector = 1;
        printf("BB: flash vierge, ring sur secteur 0\n");
        return;
    }
    bb_sector = (uint32_t)best; bb_seq = bestseq; bb_need_new_sector = 0;
    // scan des records du secteur courant -> position d'ecriture suivante
    int pg = 1, rc = 0, found = 0;
    uint32_t last_seq = 0;
    for (uint32_t p = 1; p < BB_PPS; p++) {
        for (uint32_t r = 0; r < BB_RPS; r++) {
            const uint8_t *rec = (const uint8_t *)(XIPB + BB_BASE + bb_sector * BB_SECT +
                                                   p * BB_PAGE + r * BB_REC_SIZE);
            if (!bb_rec_valid(rec)) goto scan_done;
            found = 1; last_seq = ((const bb_rec_t *)rec)->seq; pg = (int)p; rc = (int)r;
        }
    }
scan_done:
    bb_rec_seq = found ? last_seq + 1 : 0;
    if (!found) { bb_page = 1; bb_fill = 0; return; }
    rc++;
    if (rc >= (int)BB_RPS) { rc = 0; pg++; }
    if (pg >= (int)BB_PPS) {
        // secteur plein -> le prochain ira dans le secteur suivant (a effacer) ;
        // bb_seq sera incremente au moment de l'ecriture du header (bb_seq+1)
        bb_sector = (bb_sector + 1) % BB_NSECT;
        bb_need_new_sector = 1;
        bb_page = 1; bb_fill = 0;
    } else {
        bb_page = (uint32_t)pg; bb_fill = (uint32_t)rc;
    }
    printf("BB: ring repris secteur=%lu seq=%lu page=%lu fill=%lu rec_seq=%lu\n",
           (unsigned long)bb_sector, (unsigned long)bb_seq,
           (unsigned long)bb_page, (unsigned long)bb_fill, (unsigned long)bb_rec_seq);
}

// ------------------------- start / stop / status -------------------------------
int bb_start(void) {
    if (bb_active) return -1;
    bb_active = 1;
    bb_last = 0;        // force un 1er record immediat
    bb_total = 0;
    return 0;
}

int bb_stop(void) {
    int t = (int)bb_total;
    bb_active = 0;
    return t;
}

int bb_is_active(void) { return bb_active; }
int bb_is_dumping(void) { return dump_active; }

void bb_status_line(char *buf, size_t n) {
    snprintf(buf, n,
             "log status %s recs=%lu sector=%lu/%d page=%lu/%d fill=%lu/%d rec_seq=%lu synced=%d ts=%lld\n",
             bb_active ? "on" : "off",
             (unsigned long)bb_total, (unsigned long)bb_sector, BB_NSECT,
             (unsigned long)bb_page, (int)BB_PPS, (unsigned long)bb_fill, (int)BB_RPS,
             (unsigned long)bb_rec_seq, clock_is_synced(), (long long)clock_ts_ms());
}

// ------------------------- enregistrement (boucle principale) ------------------
void bb_tick(void) {
    if (!bb_active || dump_active) return;
    // pendant une OTA (erase/program slot B, core1 parque par l'OTA) : on ne
    // touche PAS a la flash et on ne deparque pas core1 -> on gele le log.
    if (ota_mode || ota_erasing_now()) return;
    uint32_t now = time_us_32();
    if ((int32_t)(now - bb_last) < (int32_t)BB_PERIOD_US) return;
    bb_last = now;

    if (bb_need_new_sector) {
        if (!bb_flash_lock()) return;   // core1 non parque -> on saute ce tick (retry au prochain)
        bb_new_sector(bb_sector, bb_seq + 1);
        bb_flash_unlock();
        bb_seq = bb_seq + 1;
        bb_page = 1; bb_fill = 0;
        bb_need_new_sector = 0;
    }

    // construit le record
    bb_rec_t r;
    memset(&r, 0, sizeof r);
    r.ts_ms = clock_ts_ms();
    int32_t c[4];
    get_cons(c);
    for (int i = 0; i < 4; i++) r.c[i] = c[i];
    // enc[] = 0 : pas de lecture encodeur sur la carte Yahboom 4CH (champ reserve)
    int16_t im[7];
    if (lire_imu_corrige(im) == 0) {
        r.imu[0] = im[0]; r.imu[1] = im[1]; r.imu[2] = im[2];   // ax ay az
        r.imu[3] = im[4]; r.imu[4] = im[5]; r.imu[5] = im[6];   // gx gy gz
        r.temp = im[3];
    } else {
        r.flags |= 2u;    // IMU KO
        r.temp = -999;
    }
    r.vbat = lire_batterie_v();       // -1 si bus KO
    if (clock_is_synced()) r.flags |= 1u;
    r.magic = BB_REC_MAGIC;
    r.seq = bb_rec_seq;
    r.crc = bb_crc16((const uint8_t *)&r, 50);

    memcpy(bb_pgbuf + bb_fill * BB_REC_SIZE, &r, BB_REC_SIZE);
    bb_fill++;
    bb_rec_seq++;
    bb_total++;

    if (bb_fill >= BB_RPS) {
        // page pleine -> program (core1 parque, ~1 ms) ; si park KO, on perd
        // cette page (fill remis a 0) mais on ne touche PAS a la flash
        if (bb_flash_lock()) {
            bb_prog_page(BB_BASE + bb_sector * BB_SECT + bb_page * BB_PAGE, bb_pgbuf);
            bb_flash_unlock();
        }
        bb_fill = 0;
        bb_page++;
        if (bb_page >= BB_PPS) {
            // secteur plein -> wrap sur le suivant (sera efface au prochain record)
            bb_sector = (bb_sector + 1) % BB_NSECT;
            bb_need_new_sector = 1;
            bb_page = 1;
        }
    }
}

// ------------------------- erase complet (boucle principale) -------------------
int bb_erase_all(void) {
    int was = bb_active;
    bb_active = 0;
    if (dump_active) { bb_dump_stop(); }
    if (ota_mode || ota_erasing_now()) {   // ne jamais deparker core1 pendant l'OTA
        bb_active = was;
        return -1;
    }
    if (!bb_flash_lock()) {           // core1 non parque -> on n'efface RIEN
        bb_active = was;
        return 0;
    }
    for (uint32_t s = 0; s < BB_NSECT; s++)
        bb_erase_sect(BB_BASE + s * BB_SECT);   // poll + watchdog entre chaque
    bb_flash_unlock();
    bb_sector = 0; bb_seq = 0; bb_page = 1; bb_fill = 0;
    bb_rec_seq = 0; bb_total = 0; bb_need_new_sector = 1;
    bb_active = was;
    return BB_NSECT;
}

// ------------------------- dump (boucle principale) ----------------------------
void bb_dump_start(void) {
    if (dump_active) return;
    dump_active = 1;                 // bloque bb_tick pendant le dump
    // ordre des secteurs : seq croissant (le plus vieux d'abord)
    dump_ns = 0;
    for (uint32_t s = 0; s < BB_NSECT; s++) {
        const uint8_t *h = (const uint8_t *)(XIPB + BB_BASE + s * BB_SECT);
        if (bb_hdr_valid(h)) dump_order[dump_ns++] = (int)s;
    }
    // tri insertion par seq
    for (int i = 1; i < dump_ns; i++) {
        int s = dump_order[i];
        uint32_t seq; memcpy(&seq, (const uint8_t *)(XIPB + BB_BASE + (uint32_t)s * BB_SECT) + 4, 4);
        int j = i - 1;
        while (j >= 0) {
            uint32_t sj; memcpy(&sj, (const uint8_t *)(XIPB + BB_BASE + (uint32_t)dump_order[j] * BB_SECT) + 4, 4);
            if ((int32_t)(sj - seq) <= 0) break;
            dump_order[j + 1] = dump_order[j];
            j--;
        }
        dump_order[j + 1] = s;
    }
    dump_i = 0; dump_page = 1; dump_rec = 0;
}

void bb_dump_stop(void) {
    dump_active = 0;
}

void bb_dump_tick(void) {
    if (!dump_active) return;
    char b[160];
    int sent = 0;
    while (dump_active && sent < 8) {   // 8 = profondeur fifo TX ; tx_flush vide a chaque tour
        if (dump_i >= dump_ns) {
            send_line("log_end\n");
            dump_active = 0;
            break;
        }
        if (dump_page >= BB_PPS) { dump_i++; dump_page = 1; dump_rec = 0; continue; }
        int s = dump_order[dump_i];
        const bb_rec_t *r = (const bb_rec_t *)(XIPB + BB_BASE + (uint32_t)s * BB_SECT +
                                                dump_page * BB_PAGE + dump_rec * BB_REC_SIZE);
        if (bb_rec_valid((const uint8_t *)r)) {
            char vb[12], tp[8];
            if (r->vbat < 0.0f) strcpy(vb, "-");
            else snprintf(vb, sizeof vb, "%.2f", (double)r->vbat);
            if (r->flags & 2u) strcpy(tp, "-");
            else snprintf(tp, sizeof tp, "%d", (int)r->temp);
            if (r->flags & 2u)
                snprintf(b, sizeof b,
                         "log %lld %ld %ld %ld %ld %d %d %d %d - - - - - - %s %s\n",
                         (long long)r->ts_ms,
                         (long)r->c[0], (long)r->c[1], (long)r->c[2], (long)r->c[3],
                         (int)r->enc[0], (int)r->enc[1], (int)r->enc[2], (int)r->enc[3],
                         vb, tp);
            else
                snprintf(b, sizeof b,
                         "log %lld %ld %ld %ld %ld %d %d %d %d %d %d %d %d %d %d %s %s\n",
                         (long long)r->ts_ms,
                         (long)r->c[0], (long)r->c[1], (long)r->c[2], (long)r->c[3],
                         (int)r->enc[0], (int)r->enc[1], (int)r->enc[2], (int)r->enc[3],
                         (int)r->imu[0], (int)r->imu[1], (int)r->imu[2],
                         (int)r->imu[3], (int)r->imu[4], (int)r->imu[5],
                         vb, tp);
            send_line(b);
            sent++;
        }
        dump_rec++;
        if (dump_rec >= BB_RPS) { dump_rec = 0; dump_page++; }
    }
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
