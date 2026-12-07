<<<<<<< HEAD
// macro.c â€” macros de commandes (rec/play) en RAM + persistance flash optionnelle
// dans le secteur 0x1EF000 (dernier secteur du bloc black box, 64 Ko) :
//   page 0 = header (magic 'MAC1', crc16 sur [8..4096), nmacro u16 @6)
//   pages 1..15 = flux : par macro { name[16], n u32, puis n x { t_ms u32, len u8, cmd[len] } }
// Budget ~3,8 Ko -> les commandes persistees sont tronquees si ca depasse (doc).
//
// Le rejoue passe par net_exec_line() (meme interpreteur que le TCP) : les
// commandes rejouees passent donc aussi par la porte anti-collision.
// SECURITE FLASH : macro_flash_save/erase tournent dans la boucle principale,
// core1 parque via bb_flash_lock() (park_zero_motors=0), IRQ off par operation.
#include "config.h"
#include "macro.h"
#include "blackbox.h"   // BB_MACRO_OFF, bb_crc16, bb_flash_lock/unlock
#include "net.h"        // send_line, net_exec_line
#include "ota.h"        // ota_mode / ota_erasing_now : pas d'op flash macro pendant l'OTA
#include "hardware/flash.h"

#define MACRO_MAGIC  0x4D414331u   // 'MAC1'
#define M_SECT       FLASH_SECTOR_SIZE
#define M_PAGE       FLASH_PAGE_SIZE

typedef struct { uint32_t t_ms; char cmd[MACRO_CMD_LEN]; } mcmd_t;   // 44 o
typedef struct { char name[MACRO_NAME_LEN]; uint32_t n; mcmd_t cmds[MACRO_CMD_MAX]; } macro_t;

static macro_t macros[MACRO_MAX];      // ~44 Ko en BSS
static int rec_active = 0, rec_slot = -1;
static uint32_t rec_t0 = 0;
static int play_active = 0, play_slot = -1;
static uint32_t play_idx = 0, play_t0 = 0;

volatile int req_macro_save = 0;
volatile int req_macro_erase = 0;

static int macro_find(const char *name) {
    for (int i = 0; i < MACRO_MAX; i++)
        if (macros[i].name[0] && !strncmp(macros[i].name, name, MACRO_NAME_LEN)) return i;
    return -1;
}

static int macro_free_slot(void) {
    for (int i = 0; i < MACRO_MAX; i++)
        if (macros[i].name[0] == 0) return i;
    return -1;
}

void macro_init(void) {
    int m = 0, c = 0;
    if (macro_flash_load(&m, &c) == 0)
        printf("MACRO: %d macros chargees depuis flash (%d cmds)\n", m, c);
    else
        printf("MACRO: aucune macro persistee en flash\n");
}

// ----------------------------- rec ---------------------------------------------
int macro_rec_start(const char *name) {
    if (rec_active || play_active) return -1;
    if (!name || !name[0]) return -2;
    int slot = macro_find(name);
    if (slot < 0) {
        slot = macro_free_slot();
        if (slot < 0) return -2;
    }
    strncpy(macros[slot].name, name, MACRO_NAME_LEN - 1);
    macros[slot].name[MACRO_NAME_LEN - 1] = 0;
    macros[slot].n = 0;                       // rec ecrase l'ancienne macro de meme nom
    rec_slot = slot;
    rec_t0 = time_us_32();
    rec_active = 1;
    return 0;
}

int macro_rec_stop(void) {
    if (!rec_active) return -1;
    rec_active = 0;
    return (int)macros[rec_slot].n;
}

void macro_rec_stop_silent(void) { rec_active = 0; }

void macro_rec_hook(const char *line) {
    if (!rec_active || !line) return;
    macro_t *m = &macros[rec_slot];
    if (m->n >= MACRO_CMD_MAX) return;        // cap 256 commandes/macro
    uint32_t t = (time_us_32() - rec_t0) / 1000;
    m->cmds[m->n].t_ms = t;
    strncpy(m->cmds[m->n].cmd, line, MACRO_CMD_LEN - 1);
    m->cmds[m->n].cmd[MACRO_CMD_LEN - 1] = 0;
    m->n++;
}

// ----------------------------- play --------------------------------------------
int macro_play_start(const char *name) {
    if (play_active || rec_active) return -1;
    int s = macro_find(name);
    if (s < 0 || macros[s].n == 0) return -2;
    play_slot = s;
    play_idx = 0;
    play_t0 = time_us_32();
    play_active = 1;
    return (int)macros[s].n;
}

void macro_play_stop_silent(void) { play_active = 0; }

// Boucle principale : execute les commandes dont le ts relatif est atteint.
void macro_play_tick(void) {
    if (!play_active) return;
    macro_t *m = &macros[play_slot];
    uint32_t el = (time_us_32() - play_t0) / 1000;
    char buf[MACRO_CMD_LEN];
    while (play_active && play_idx < m->n && m->cmds[play_idx].t_ms <= el) {
        strncpy(buf, m->cmds[play_idx].cmd, sizeof buf - 1);
        buf[sizeof buf - 1] = 0;
        play_idx++;
        net_exec_line(buf);      // rejoue via l'interpreteur de commandes (net.c)
    }
    if (play_idx >= m->n) {
        play_active = 0;
        char b[48];
        snprintf(b, sizeof b, "play_end %.15s\n", m->name);
        send_line(b);
    }
}

// ----------------------------- list / del ---------------------------------------
void macro_list_send(void) {
    char b[48];
    for (int i = 0; i < MACRO_MAX; i++) {
        if (macros[i].name[0] && macros[i].n > 0) {
            snprintf(b, sizeof b, "macro %.15s n=%lu\n", macros[i].name, (unsigned long)macros[i].n);
            send_line(b);
        }
    }
    send_line("macro_end\n");
}

int macro_del(const char *name) {
    int s = macro_find(name);
    if (s < 0) return -1;
    if (rec_active && rec_slot == s) return -1;   // ne pas supprimer la macro en cours de rec
    macros[s].name[0] = 0;
    macros[s].n = 0;
    return 0;
}

// ------------------------- persistance flash (secteur 0x1EF000) -----------------
// Boucle principale ONLY : park core1 + erase + program page par page.
int macro_flash_save(int *nm, int *nc) {
    static uint8_t buf[M_SECT];               // 4 Ko en RAM (source program)
    memset(buf, 0xFF, sizeof buf);
    uint8_t *p = buf + M_PAGE;                // page 0 = header
    uint8_t *end = buf + M_SECT;
    int mcount = 0, ccount = 0;
    for (int i = 0; i < MACRO_MAX; i++) {
        if (macros[i].name[0] == 0 || macros[i].n == 0) continue;
        if (p + MACRO_NAME_LEN + 4 > end) goto full;
        memcpy(p, macros[i].name, MACRO_NAME_LEN); p += MACRO_NAME_LEN;
        uint32_t n = macros[i].n;
        memcpy(p, &n, 4); p += 4;
        for (uint32_t k = 0; k < n; k++) {
            size_t len = strnlen(macros[i].cmds[k].cmd, MACRO_CMD_LEN - 1);
            if (p + 4 + 1 + len > end) goto full;
            memcpy(p, &macros[i].cmds[k].t_ms, 4); p += 4;
            *p++ = (uint8_t)len;
            memcpy(p, macros[i].cmds[k].cmd, len); p += len;
            ccount++;
        }
        mcount++;
    }
full:
    {
        uint32_t magic = MACRO_MAGIC;
        memcpy(buf + 0, &magic, 4);
        uint16_t nm16 = (uint16_t)mcount;
        memcpy(buf + 6, &nm16, 2);
        uint16_t crc = bb_crc16(buf + 8, M_SECT - 8);
        memcpy(buf + 4, &crc, 2);
    }
    if (ota_mode || ota_erasing_now()) {   // ne jamais deparker core1 pendant l'OTA
        *nm = 0; *nc = 0;
        return -1;
    }
    if (!bb_flash_lock()) {           // core1 non parque -> on n'ecrit RIEN en flash
        *nm = 0; *nc = 0;
        return -1;
    }
    {
        uint32_t ints = save_and_disable_interrupts();
        flash_range_erase(BB_MACRO_OFF, M_SECT);
        restore_interrupts(ints);
        watchdog_update();
        cyw43_arch_poll();
    }
    for (uint32_t pg = 0; pg < M_SECT / M_PAGE; pg++) {
        uint32_t ints = save_and_disable_interrupts();
        flash_range_program(BB_MACRO_OFF + pg * M_PAGE, buf + pg * M_PAGE, M_PAGE);
        restore_interrupts(ints);
        watchdog_update();
        cyw43_arch_poll();
    }
    bb_flash_unlock();
    *nm = mcount;
    *nc = ccount;
    printf("MACRO: save flash macros=%d cmds=%d (tronque si plein)\n", mcount, ccount);
    return 0;
}

// Lecture XIP (pas d'erase) : safe au boot comme dans un callback.
int macro_flash_load(int *nm, int *nc) {
    const uint8_t *base = (const uint8_t *)(XIPB + BB_MACRO_OFF);
    uint32_t magic;
    memcpy(&magic, base, 4);
    if (magic != MACRO_MAGIC) return -1;
    uint16_t crc;
    memcpy(&crc, base + 4, 2);
    if (bb_crc16(base + 8, M_SECT - 8) != crc) return -2;
    for (int i = 0; i < MACRO_MAX; i++) { macros[i].name[0] = 0; macros[i].n = 0; }
    const uint8_t *p = base + M_PAGE;
    const uint8_t *end = base + M_SECT;
    int mi = 0, cc = 0;
    while (p + MACRO_NAME_LEN + 4 <= end && mi < MACRO_MAX) {
        char name[MACRO_NAME_LEN + 1];
        memcpy(name, p, MACRO_NAME_LEN);
        name[MACRO_NAME_LEN] = 0;
        p += MACRO_NAME_LEN;
        if (name[0] == 0 || (uint8_t)name[0] == 0xFF) break;
        uint32_t n;
        memcpy(&n, p, 4); p += 4;
        if (n == 0 || n > MACRO_CMD_MAX) break;
        memcpy(macros[mi].name, name, MACRO_NAME_LEN);   // name[16] est NUL-termine
        macros[mi].n = 0;
        for (uint32_t k = 0; k < n; k++) {
            if (p + 5 > end) break;
            uint32_t t;
            memcpy(&t, p, 4); p += 4;
            uint8_t len = *p++;
            if (len >= MACRO_CMD_LEN || p + len > end) break;
            macros[mi].cmds[macros[mi].n].t_ms = t;
            memcpy(macros[mi].cmds[macros[mi].n].cmd, p, len);
            macros[mi].cmds[macros[mi].n].cmd[len] = 0;
            p += len;
            macros[mi].n++;
            cc++;
        }
        mi++;
    }
    *nm = mi;
    *nc = cc;
    return 0;
}

// Boucle principale ONLY.
int macro_flash_erase(void) {
    if (ota_mode || ota_erasing_now()) return -1;   // OTA en cours
    if (!bb_flash_lock()) return -1;   // core1 non parque -> on n'efface RIEN
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(BB_MACRO_OFF, M_SECT);
    restore_interrupts(ints);
    watchdog_update();
    cyw43_arch_poll();
    bb_flash_unlock();
    for (int i = 0; i < MACRO_MAX; i++) { macros[i].name[0] = 0; macros[i].n = 0; }
    printf("MACRO: secteur flash 0x1EF000 efface\n");
    return 0;
}
=======
// macro.c â€” macros de commandes (rec/play) en RAM + persistance flash optionnelle
// dans le secteur 0x1EF000 (dernier secteur du bloc black box, 64 Ko) :
//   page 0 = header (magic 'MAC1', crc16 sur [8..4096), nmacro u16 @6)
//   pages 1..15 = flux : par macro { name[16], n u32, puis n x { t_ms u32, len u8, cmd[len] } }
// Budget ~3,8 Ko -> les commandes persistees sont tronquees si ca depasse (doc).
//
// Le rejoue passe par net_exec_line() (meme interpreteur que le TCP) : les
// commandes rejouees passent donc aussi par la porte anti-collision.
// SECURITE FLASH : macro_flash_save/erase tournent dans la boucle principale,
// core1 parque via bb_flash_lock() (park_zero_motors=0), IRQ off par operation.
#include "config.h"
#include "macro.h"
#include "blackbox.h"   // BB_MACRO_OFF, bb_crc16, bb_flash_lock/unlock
#include "net.h"        // send_line, net_exec_line
#include "ota.h"        // ota_mode / ota_erasing_now : pas d'op flash macro pendant l'OTA
#include "hardware/flash.h"

#define MACRO_MAGIC  0x4D414331u   // 'MAC1'
#define M_SECT       FLASH_SECTOR_SIZE
#define M_PAGE       FLASH_PAGE_SIZE

typedef struct { uint32_t t_ms; char cmd[MACRO_CMD_LEN]; } mcmd_t;   // 44 o
typedef struct { char name[MACRO_NAME_LEN]; uint32_t n; mcmd_t cmds[MACRO_CMD_MAX]; } macro_t;

static macro_t macros[MACRO_MAX];      // ~44 Ko en BSS
static int rec_active = 0, rec_slot = -1;
static uint32_t rec_t0 = 0;
static int play_active = 0, play_slot = -1;
static uint32_t play_idx = 0, play_t0 = 0;

volatile int req_macro_save = 0;
volatile int req_macro_erase = 0;

static int macro_find(const char *name) {
    for (int i = 0; i < MACRO_MAX; i++)
        if (macros[i].name[0] && !strncmp(macros[i].name, name, MACRO_NAME_LEN)) return i;
    return -1;
}

static int macro_free_slot(void) {
    for (int i = 0; i < MACRO_MAX; i++)
        if (macros[i].name[0] == 0) return i;
    return -1;
}

void macro_init(void) {
    int m = 0, c = 0;
    if (macro_flash_load(&m, &c) == 0)
        printf("MACRO: %d macros chargees depuis flash (%d cmds)\n", m, c);
    else
        printf("MACRO: aucune macro persistee en flash\n");
}

// ----------------------------- rec ---------------------------------------------
int macro_rec_start(const char *name) {
    if (rec_active || play_active) return -1;
    if (!name || !name[0]) return -2;
    int slot = macro_find(name);
    if (slot < 0) {
        slot = macro_free_slot();
        if (slot < 0) return -2;
    }
    strncpy(macros[slot].name, name, MACRO_NAME_LEN - 1);
    macros[slot].name[MACRO_NAME_LEN - 1] = 0;
    macros[slot].n = 0;                       // rec ecrase l'ancienne macro de meme nom
    rec_slot = slot;
    rec_t0 = time_us_32();
    rec_active = 1;
    return 0;
}

int macro_rec_stop(void) {
    if (!rec_active) return -1;
    rec_active = 0;
    return (int)macros[rec_slot].n;
}

void macro_rec_stop_silent(void) { rec_active = 0; }

void macro_rec_hook(const char *line) {
    if (!rec_active || !line) return;
    macro_t *m = &macros[rec_slot];
    if (m->n >= MACRO_CMD_MAX) return;        // cap 256 commandes/macro
    uint32_t t = (time_us_32() - rec_t0) / 1000;
    m->cmds[m->n].t_ms = t;
    strncpy(m->cmds[m->n].cmd, line, MACRO_CMD_LEN - 1);
    m->cmds[m->n].cmd[MACRO_CMD_LEN - 1] = 0;
    m->n++;
}

// ----------------------------- play --------------------------------------------
int macro_play_start(const char *name) {
    if (play_active || rec_active) return -1;
    int s = macro_find(name);
    if (s < 0 || macros[s].n == 0) return -2;
    play_slot = s;
    play_idx = 0;
    play_t0 = time_us_32();
    play_active = 1;
    return (int)macros[s].n;
}

void macro_play_stop_silent(void) { play_active = 0; }

// Boucle principale : execute les commandes dont le ts relatif est atteint.
void macro_play_tick(void) {
    if (!play_active) return;
    macro_t *m = &macros[play_slot];
    uint32_t el = (time_us_32() - play_t0) / 1000;
    char buf[MACRO_CMD_LEN];
    while (play_active && play_idx < m->n && m->cmds[play_idx].t_ms <= el) {
        strncpy(buf, m->cmds[play_idx].cmd, sizeof buf - 1);
        buf[sizeof buf - 1] = 0;
        play_idx++;
        net_exec_line(buf);      // rejoue via l'interpreteur de commandes (net.c)
    }
    if (play_idx >= m->n) {
        play_active = 0;
        char b[48];
        snprintf(b, sizeof b, "play_end %.15s\n", m->name);
        send_line(b);
    }
}

// ----------------------------- list / del ---------------------------------------
void macro_list_send(void) {
    char b[48];
    for (int i = 0; i < MACRO_MAX; i++) {
        if (macros[i].name[0] && macros[i].n > 0) {
            snprintf(b, sizeof b, "macro %.15s n=%lu\n", macros[i].name, (unsigned long)macros[i].n);
            send_line(b);
        }
    }
    send_line("macro_end\n");
}

int macro_del(const char *name) {
    int s = macro_find(name);
    if (s < 0) return -1;
    if (rec_active && rec_slot == s) return -1;   // ne pas supprimer la macro en cours de rec
    macros[s].name[0] = 0;
    macros[s].n = 0;
    return 0;
}

// ------------------------- persistance flash (secteur 0x1EF000) -----------------
// Boucle principale ONLY : park core1 + erase + program page par page.
int macro_flash_save(int *nm, int *nc) {
    static uint8_t buf[M_SECT];               // 4 Ko en RAM (source program)
    memset(buf, 0xFF, sizeof buf);
    uint8_t *p = buf + M_PAGE;                // page 0 = header
    uint8_t *end = buf + M_SECT;
    int mcount = 0, ccount = 0;
    for (int i = 0; i < MACRO_MAX; i++) {
        if (macros[i].name[0] == 0 || macros[i].n == 0) continue;
        if (p + MACRO_NAME_LEN + 4 > end) goto full;
        memcpy(p, macros[i].name, MACRO_NAME_LEN); p += MACRO_NAME_LEN;
        uint32_t n = macros[i].n;
        memcpy(p, &n, 4); p += 4;
        for (uint32_t k = 0; k < n; k++) {
            size_t len = strnlen(macros[i].cmds[k].cmd, MACRO_CMD_LEN - 1);
            if (p + 4 + 1 + len > end) goto full;
            memcpy(p, &macros[i].cmds[k].t_ms, 4); p += 4;
            *p++ = (uint8_t)len;
            memcpy(p, macros[i].cmds[k].cmd, len); p += len;
            ccount++;
        }
        mcount++;
    }
full:
    {
        uint32_t magic = MACRO_MAGIC;
        memcpy(buf + 0, &magic, 4);
        uint16_t nm16 = (uint16_t)mcount;
        memcpy(buf + 6, &nm16, 2);
        uint16_t crc = bb_crc16(buf + 8, M_SECT - 8);
        memcpy(buf + 4, &crc, 2);
    }
    if (ota_mode || ota_erasing_now()) {   // ne jamais deparker core1 pendant l'OTA
        *nm = 0; *nc = 0;
        return -1;
    }
    if (!bb_flash_lock()) {           // core1 non parque -> on n'ecrit RIEN en flash
        *nm = 0; *nc = 0;
        return -1;
    }
    {
        uint32_t ints = save_and_disable_interrupts();
        flash_range_erase(BB_MACRO_OFF, M_SECT);
        restore_interrupts(ints);
        watchdog_update();
        cyw43_arch_poll();
    }
    for (uint32_t pg = 0; pg < M_SECT / M_PAGE; pg++) {
        uint32_t ints = save_and_disable_interrupts();
        flash_range_program(BB_MACRO_OFF + pg * M_PAGE, buf + pg * M_PAGE, M_PAGE);
        restore_interrupts(ints);
        watchdog_update();
        cyw43_arch_poll();
    }
    bb_flash_unlock();
    *nm = mcount;
    *nc = ccount;
    printf("MACRO: save flash macros=%d cmds=%d (tronque si plein)\n", mcount, ccount);
    return 0;
}

// Lecture XIP (pas d'erase) : safe au boot comme dans un callback.
int macro_flash_load(int *nm, int *nc) {
    const uint8_t *base = (const uint8_t *)(XIPB + BB_MACRO_OFF);
    uint32_t magic;
    memcpy(&magic, base, 4);
    if (magic != MACRO_MAGIC) return -1;
    uint16_t crc;
    memcpy(&crc, base + 4, 2);
    if (bb_crc16(base + 8, M_SECT - 8) != crc) return -2;
    for (int i = 0; i < MACRO_MAX; i++) { macros[i].name[0] = 0; macros[i].n = 0; }
    const uint8_t *p = base + M_PAGE;
    const uint8_t *end = base + M_SECT;
    int mi = 0, cc = 0;
    while (p + MACRO_NAME_LEN + 4 <= end && mi < MACRO_MAX) {
        char name[MACRO_NAME_LEN + 1];
        memcpy(name, p, MACRO_NAME_LEN);
        name[MACRO_NAME_LEN] = 0;
        p += MACRO_NAME_LEN;
        if (name[0] == 0 || (uint8_t)name[0] == 0xFF) break;
        uint32_t n;
        memcpy(&n, p, 4); p += 4;
        if (n == 0 || n > MACRO_CMD_MAX) break;
        memcpy(macros[mi].name, name, MACRO_NAME_LEN);   // name[16] est NUL-termine
        macros[mi].n = 0;
        for (uint32_t k = 0; k < n; k++) {
            if (p + 5 > end) break;
            uint32_t t;
            memcpy(&t, p, 4); p += 4;
            uint8_t len = *p++;
            if (len >= MACRO_CMD_LEN || p + len > end) break;
            macros[mi].cmds[macros[mi].n].t_ms = t;
            memcpy(macros[mi].cmds[macros[mi].n].cmd, p, len);
            macros[mi].cmds[macros[mi].n].cmd[len] = 0;
            p += len;
            macros[mi].n++;
            cc++;
        }
        mi++;
    }
    *nm = mi;
    *nc = cc;
    return 0;
}

// Boucle principale ONLY.
int macro_flash_erase(void) {
    if (ota_mode || ota_erasing_now()) return -1;   // OTA en cours
    if (!bb_flash_lock()) return -1;   // core1 non parque -> on n'efface RIEN
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(BB_MACRO_OFF, M_SECT);
    restore_interrupts(ints);
    watchdog_update();
    cyw43_arch_poll();
    bb_flash_unlock();
    for (int i = 0; i < MACRO_MAX; i++) { macros[i].name[0] = 0; macros[i].n = 0; }
    printf("MACRO: secteur flash 0x1EF000 efface\n");
    return 0;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
