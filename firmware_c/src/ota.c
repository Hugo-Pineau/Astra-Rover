<<<<<<< HEAD
// ota.c â€” OTA WiFi : reception en slot B + meta, application au boot (A <- B, backup BK).
//
// REGLES DE SECURITE (causes des bricks passes) :
//  - flash_copy_run / ota_apply_run / ota_restore_bk_run / crc32_* sont
//    __no_inline_not_in_flash_func : RAM 0x2000xxxx ET jamais inlinees en flash
//    (verifie au link : arm-none-eabi-nm -n build/rover_fw.elf).
//  - on ne retourne JAMAIS en flash apres une erase du slot A.
//  - meta OTA effacee EN PREMIER (anti-boucle si crash), meta BK ecrite AVANT
//    la copie B->A, chaque meta = page 256 o paddee 0xFF, watchdog nourri
//    entre chaque secteur, source des programmes toujours en RAM (jamais XIP).
#include "config.h"
#include "ota.h"
#include "ed25519.h"  // SHA-512 streaming + ed25519_verify (q-otasign)
#include "net.h"      // send_line
#include "led.h"
#include "wifi.h"     // wifi_mode_sta (restauration LED)
#include "sensors.h"  // scan_stop_all_silent
#include "motors.h"   // core1_pause / __sev (unpark a la fin de l'OTA)

extern uint8_t __flash_binary_end[];   // symbole linker SDK : fin du binaire en flash

// ----------------------------- CRC32 (RAM, noinline) ---------------------------
static uint32_t __no_inline_not_in_flash_func(crc32_update)(uint32_t c, const uint8_t *d, size_t n) {
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    }
    return c;
}
static uint32_t __no_inline_not_in_flash_func(crc32_calc)(const uint8_t *d, size_t n) {
    return ~crc32_update(0xFFFFFFFFu, d, n);
}

// Buffer secteur en RAM : flash_range_program exige une source en RAM
// (le XIP est coupe pendant la programmation).
static uint8_t flash_sect_buf[FLASH_SECTOR_SIZE];

// Stub en RAM : copie n_sect secteurs flash de src_off vers dst_off.
// A APPELER AVEC LES IRQ DESACTIVEES.
void __no_inline_not_in_flash_func(flash_copy_run)(uint32_t dst_off, uint32_t src_off, uint32_t n_sect) {
    for (uint32_t s = 0; s < n_sect; s++) {
        watchdog_update();
        memcpy(flash_sect_buf, (const uint8_t *)(XIPB + src_off + s * FLASH_SECTOR_SIZE),
               FLASH_SECTOR_SIZE);   // XIP encore actif ici
        flash_range_erase(dst_off + s * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
        flash_range_program(dst_off + s * FLASH_SECTOR_SIZE, flash_sect_buf,
                            FLASH_SECTOR_SIZE);   // source en RAM : OK
    }
}

// Sequence OTA complete en RAM : ne retourne JAMAIS en flash (le slot A est efface
// pendant la copie B->A). A appeler avec IRQ off, depuis ota_boot_check.
static void __no_inline_not_in_flash_func(ota_apply_run)(uint32_t a_len, uint32_t b_len) {
    uint32_t ints = save_and_disable_interrupts();
    // 1. effacer la meta OTA AVANT tout (anti-boucle si crash)
    flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    // 2. backup A -> BK. Meta BK effacee AVANT la copie (crash ici = "pas de
    // backup valide" explicite) et on ne tronque JAMAIS le backup (defense).
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    if (a_len > SLOT_BK_MAX) {
        watchdog_reboot(0, 0, 0);   // (le guard amont a deja refuse normalement)
        while (1) { watchdog_update(); }
    }
    flash_copy_run(SLOT_BK_OFF, 0, a_len / FLASH_SECTOR_SIZE);
    watchdog_update();
    // 3. meta BK (page 256 o, source en RAM)
    ota_meta_t mb = { OTA_MAGIC_BK, a_len,
                      crc32_calc((const uint8_t *)(XIPB + SLOT_BK_OFF), a_len), 0 };
    uint8_t mpb[FLASH_PAGE_SIZE]; memset(mpb, 0xFF, sizeof mpb);
    memcpy(mpb, &mb, sizeof mb);
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    flash_range_program(META_BK_OFF, mpb, FLASH_PAGE_SIZE);
    watchdog_update();
    // 4. copie B -> A  (efface le secteur 0 de A : on est en RAM, on ne revient pas)
    uint32_t n = (b_len + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE;
    flash_copy_run(0, SLOT_B_OFF, n);
    watchdog_update();
    // 5. menage : efface BK meta et slot B
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    flash_range_erase(SLOT_B_OFF, n * FLASH_SECTOR_SIZE);
    watchdog_update();
    restore_interrupts(ints);
    // 6. reboot : le bootrom demarre le nouveau firmware en A
    watchdog_reboot(0, 0, 0);
    while (1) { watchdog_update(); }
}

// Restauration du backup BK -> A, entierement en RAM (efface le slot A).
static void __no_inline_not_in_flash_func(ota_restore_bk_run)(uint32_t bk_len) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);   // d'abord : pas de boucle
    watchdog_update();
    flash_copy_run(0, SLOT_BK_OFF, (bk_len + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
    watchdog_reboot(0, 0, 0);
    while (1) { watchdog_update(); }
}

static bool vec_ok(void) {
    // La table de vecteurs est APRES le boot2 (256 octets) : XIPB + 0x100
    const uint32_t *v = (const uint32_t *)(XIPB + 0x100u);
    uint32_t sp = v[0], rst = v[1];
    return sp >= 0x20000000u && sp <= 0x20042000u && (rst & 1u) &&
           rst >= XIPB + 0x100u && rst < XIPB + SLOT_BK_OFF;
}

void ota_boot_check(void) {
    const ota_meta_t *m = (const ota_meta_t *)(XIPB + META_OFF);
    watchdog_hw->scratch[1] = 0;   // 0=rien 1=appliquee 2=crcKO 3=Acorrompu 4=BKrestore 5=BKbad 6=refusee
    if (m->magic == OTA_MAGIC && m->len > 0 && m->len <= SLOT_B_MAX) {
        watchdog_update();
        if (crc32_calc((const uint8_t *)(XIPB + SLOT_B_OFF), m->len) == m->crc) {
            watchdog_hw->scratch[1] = 1;
            uint32_t a_len = ((uint32_t)__flash_binary_end - XIPB + FLASH_SECTOR_SIZE - 1)
                             & ~(uint32_t)(FLASH_SECTOR_SIZE - 1);
            if (a_len > SLOT_BK_MAX) {
                // Firmware actif trop gros pour le slot BK : un backup tronque
                // brickerait au restore -> on REFUSE l'OTA (A intact).
                uint32_t ints0 = save_and_disable_interrupts();
                flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);
                restore_interrupts(ints0);
                watchdog_hw->scratch[1] = 6;
                printf("OTA refusee: A=%lu > BK max %lu\n",
                       (unsigned long)a_len, (unsigned long)SLOT_BK_MAX);
                return;
            }
            ota_apply_run(a_len, m->len);   // ne retourne JAMAIS en flash
            while (1) { watchdog_update(); }
        }
        uint32_t ints = save_and_disable_interrupts();
        flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);   // crc KO -> on jette, A intact
        restore_interrupts(ints);
        watchdog_hw->scratch[1] = 2;   // AVANT le printf (sinon diag perdu si WDT reset)
        printf("OTA crc KO -> ignoree\n");
        return;
    }
    if (!vec_ok()) {
        watchdog_hw->scratch[1] = 3;
        const ota_meta_t *mb = (const ota_meta_t *)(XIPB + META_BK_OFF);
        if (mb->magic == OTA_MAGIC_BK && mb->len > 0 && mb->len <= SLOT_BK_MAX &&
            crc32_calc((const uint8_t *)(XIPB + SLOT_BK_OFF), mb->len) == mb->crc) {
            watchdog_hw->scratch[1] = 4;
            ota_restore_bk_run(mb->len);   // ne retourne pas en flash
            while (1) { watchdog_update(); }
        }
        watchdog_hw->scratch[1] = 5;
        printf("A corrompu et backup invalide -> BOOTSEL\n");
    }
}

// ----------------------------- reception OTA -----------------------------------
volatile int ota_mode = 0;
static uint32_t ota_len = 0, ota_recu = 0, ota_off = 0, ota_crc = 0;
static uint8_t ota_buf[FLASH_SECTOR_SIZE];

// Reveille core1 (parque en RAM pendant l'OTA) : a appeler a chaque sortie d'OTA,
// JAMAIS avant la fin des operations flash (restore_interrupts) : core1 ne doit
// pas reexÃ©cuter de code flash pendant une erase/program.
static void ota_unpark(void) {
    core1_pause = 0;
    __compiler_memory_barrier();
    __sev();
}



// effacement du slot B en tache de fond (1 secteur par appel de ota_rx_pump)
static int      ota_erasing = 0;
static uint32_t ota_pending_len = 0;
static uint32_t ota_erase_sec = 0;
static uint32_t ota_erase_nsect = 0;

void ota_abort(void) {
    ota_erasing = 0;   // arrete l'erase du slot B en tache de fond
    ota_mode = 0;
    ota_hash_mode = 0; // arrete aussi la pass 1 "flashs" (hash seul, pas de flash)
    ota_hash_done = 0;
}

// ------------------------- OTA signÃ©e (Ed25519, q-otasign) --------------------
// Pass 1 de "flashs <len> <sig>" : on recoit l'image et on la HACHE (SHA-512)
// sans AUCUNE erase/ecriture flash (slot B inchange si la signature est KO).
// La verification Ed25519 (pure CPU, ~10-30 ms) est faite par ota_verify_sig
// dans la boucle principale, JAMAIS dans un callback lwIP.

volatile int ota_hash_mode = 0;
volatile int ota_hash_done = 0;
static uint8_t    ota_sig[64];        // signature recue (R||S)
static uint32_t   ota_sig_len = 0;    // len de la pass 1
static sha512_ctx ota_sha;

static uint8_t ota_pub[32];           // cle publique parsee (OTA_ED25519_PUB)
static int     ota_pub_state = 0;     // 0 = pas parse, 1 = ok, -1 = desactive/invalide

static int hexval1(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int ota_sig_enabled(void) {
    if (!ota_pub_state) {
        if (!OTA_SIG_ENABLED) { ota_pub_state = -1; return 0; }
        const char *h = OTA_ED25519_PUB;
        int ok = 1;
        for (int i = 0; i < 32; i++) {
            int hi = hexval1(h[2 * i]), lo = hexval1(h[2 * i + 1]);
            if (hi < 0 || lo < 0) { ok = 0; break; }
            ota_pub[i] = (uint8_t)((hi << 4) | lo);
        }
        ota_pub_state = ok ? 1 : -1;
    }
    return ota_pub_state == 1;
}

// Arme la pass 1 (hash seul). AUCUNE operation flash ici.
int ota_rx_begin_sig(uint32_t len, const uint8_t sig[64]) {
    if (len == 0 || len > SLOT_B_MAX) return -1;
    if (!ota_sig_enabled()) return -2;
    scan_stop_all_silent();   // pas de lignes "pt" interfollees dans le flux OTA
    memcpy(ota_sig, sig, 64);
    ota_sig_len = len;
    ota_recu = 0;
    sha512_init(&ota_sha);
    ota_hash_done = 0;
    ota_hash_mode = 1;
    return 0;
}

// Hashe n octets du flux (pass 1). Retourne 1 quand les len octets sont recus.
int ota_feed_hash(const uint8_t *d, size_t n) {
    while (n > 0) {
        watchdog_update();                       // reception lente : nourrir le WDT
        if (ota_recu >= ota_sig_len) return 0;
        size_t chunk = ota_sig_len - ota_recu;
        if (chunk > n) chunk = n;
        sha512_update(&ota_sha, d, chunk);
        ota_recu += (uint32_t)chunk;
        d += chunk;
        n -= chunk;
    }
    if (ota_recu >= ota_sig_len) {
        ota_hash_mode = 0;
        ota_hash_done = 1;    // la boucle principale verifie (pas de flash ici)
        return 1;
    }
    return 0;
}

uint32_t ota_sig_pending_len(void) { return ota_sig_len; }

// A appeler UNIQUEMENT dans la boucle principale (pure CPU, ~10-30 ms) :
// verifie Ed25519 de SHA-512(image) avec la cle publique embarquee.
int ota_verify_sig(void) {
    ota_hash_done = 0;
    if (!OTA_SIG_ENABLED) return 0;
    uint8_t h[64];
    sha512_final(&ota_sha, h);
    watchdog_update();
    int ok = ed25519_verify(ota_pub, h, 64, ota_sig);
    watchdog_update();
    return ok;
}

int ota_erasing_now(void) { return ota_erasing; }

int ota_rx_begin(uint32_t len) {
    if (len == 0 || len > SLOT_B_MAX) return -1;
    scan_stop_all_silent();   // pas de lignes "pt" interfollees dans le flux OTA
    ota_pending_len = len;
    ota_erase_sec = 0;
    ota_erase_nsect = (len + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE;
    ota_erasing = 1;
    return 0;
}

// A appeler a chaque tour de la boucle principale : efface UN secteur, pompe le
// poll et nourrit le watchdog entre chaque (jamais de bloc de ~4 s IRQ off).
void ota_rx_pump(void) {
    if (!ota_erasing) return;
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(SLOT_B_OFF + ota_erase_sec * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
    ota_erase_sec++;
    watchdog_update();
    cyw43_arch_poll();          // le reseau reste vivant pendant l'erase
    // ABORT possible pendant ce poll (client perdu -> ota_abort) :
    // ne JAMAIS repasser ota_mode=1 apres un abort (core1 redevenu actif,
    // flasher avec core1 en XIP = brick)
    if (!ota_erasing || !cli_pcb) {
        ota_erasing = 0;
        return;
    }
    if (ota_erase_sec < ota_erase_nsect) return;
    // erase termine : on passe en reception binaire
    ota_erasing = 0;
    ota_len = ota_pending_len; ota_recu = 0; ota_off = 0;
    ota_crc = 0xFFFFFFFFu; ota_mode = 1;
    led_state = LED_OTA;               // clignotement 20 Hz pendant la reception
    send_line("ready\n");
    printf("OTA: slot B efface, reception %lu octets...\n", (unsigned long)ota_len);
}

// Ingere n octets du flux OTA. Ne depasse JAMAIS ota_len ni ota_buf.
// Retourne 1 si l'image vient d'etre finalisee (meta ecrite + "ok <crc>"), 0 sinon.
int ota_feed(const uint8_t *d, size_t n) {
    while (n > 0) {
        watchdog_update();                       // reception lente : nourrir le WDT
        if (ota_recu >= ota_len) return 0;       // image deja complete : surplus ignore
        size_t pos = ota_recu % FLASH_SECTOR_SIZE;
        size_t chunk = FLASH_SECTOR_SIZE - pos;
        if (chunk > n) chunk = n;
        size_t reste = (size_t)(ota_len - ota_recu);
        if (chunk > reste) chunk = reste;
        memcpy(ota_buf + pos, d, chunk);
        ota_crc = crc32_update(ota_crc, d, chunk);
        ota_recu += (uint32_t)chunk;
        d += chunk;
        n -= chunk;
        if (ota_recu % FLASH_SECTOR_SIZE == 0 || ota_recu >= ota_len) {
            if ((uint32_t)ota_off + FLASH_SECTOR_SIZE > SLOT_B_MAX) {   // abort propre
                ota_mode = 0;
                ota_unpark();
                led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
                send_line("ko slot_overflow\n");
                printf("OTA: depassement slot B (off=%lu)\n", (unsigned long)ota_off);
                return 1;
            }
            size_t m = ota_recu % FLASH_SECTOR_SIZE;
            if (m == 0) m = FLASH_SECTOR_SIZE;
            for (size_t i = m; i < FLASH_SECTOR_SIZE; i++) ota_buf[i] = 0xFF;
            uint32_t ints = save_and_disable_interrupts();
            flash_range_program(SLOT_B_OFF + ota_off, ota_buf, FLASH_SECTOR_SIZE);
            restore_interrupts(ints);
            ota_off += FLASH_SECTOR_SIZE;
        }
    }
    if (ota_recu >= ota_len) {                   // image complete
        ota_mode = 0;
        led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
        uint32_t crc = ~ota_crc;
        // valider la table de vecteurs (apres boot2, offset 0x100)
        const uint32_t *v = (const uint32_t *)(XIPB + SLOT_B_OFF + 0x100u);
        if (!(v[0] >= 0x20000000u && v[0] <= 0x20042000u && (v[1] & 1u) &&
              v[1] >= XIPB + 0x100u && v[1] < XIPB + SLOT_BK_OFF)) {   // meme borne que vec_ok
            ota_unpark();   // pas d'operation flash apres ce point
            send_line("ko bad_image\n");
            printf("OTA: image invalide (vecteur), meta non ecrite\n");
            return 1;
        }
        ota_meta_t meta = { OTA_MAGIC, ota_len, crc, 0 };
        uint32_t ints = save_and_disable_interrupts();
        flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);
        watchdog_update();                 // entre erase et program de la meta
        uint8_t mp[FLASH_PAGE_SIZE];
        memset(mp, 0xFF, sizeof mp);
        memcpy(mp, &meta, sizeof meta);
        flash_range_program(META_OFF, mp, FLASH_PAGE_SIZE);
        restore_interrupts(ints);
        ota_unpark();   // core1 ne se reveille qu'APRES la fin des operations flash
        char b[48];
        snprintf(b, sizeof b, "ok %08lx\n", (unsigned long)crc);
        send_line(b);
        printf("OTA recue: %lu octets, crc=%08lx -> 'reboot' pour appliquer\n",
               (unsigned long)ota_len, (unsigned long)crc);
        return 1;
    }
    return 0;
}

void ota_diag_line(char *buf, size_t n) {
    const ota_meta_t *m = (const ota_meta_t *)(XIPB + META_OFF);
    uint32_t bcrc = 0;
    if (m->magic == OTA_MAGIC && m->len > 0 && m->len <= SLOT_B_MAX)
        bcrc = crc32_calc((const uint8_t *)(XIPB + SLOT_B_OFF), m->len);
    snprintf(buf, n,
             "diag wd=%d ota_code=%lu magic=%08lx len=%lu crc=%08lx slotB_crc=%08lx match=%d\n",
             (int)watchdog_enable_caused_reboot(), (unsigned long)watchdog_hw->scratch[1],
             (unsigned long)m->magic,
             (unsigned long)m->len, (unsigned long)m->crc, (unsigned long)bcrc,
             (m->magic == OTA_MAGIC && bcrc == m->crc));
}
=======
// ota.c â€” OTA WiFi : reception en slot B + meta, application au boot (A <- B, backup BK).
//
// REGLES DE SECURITE (causes des bricks passes) :
//  - flash_copy_run / ota_apply_run / ota_restore_bk_run / crc32_* sont
//    __no_inline_not_in_flash_func : RAM 0x2000xxxx ET jamais inlinees en flash
//    (verifie au link : arm-none-eabi-nm -n build/rover_fw.elf).
//  - on ne retourne JAMAIS en flash apres une erase du slot A.
//  - meta OTA effacee EN PREMIER (anti-boucle si crash), meta BK ecrite AVANT
//    la copie B->A, chaque meta = page 256 o paddee 0xFF, watchdog nourri
//    entre chaque secteur, source des programmes toujours en RAM (jamais XIP).
#include "config.h"
#include "ota.h"
#include "ed25519.h"  // SHA-512 streaming + ed25519_verify (q-otasign)
#include "net.h"      // send_line
#include "led.h"
#include "wifi.h"     // wifi_mode_sta (restauration LED)
#include "sensors.h"  // scan_stop_all_silent
#include "motors.h"   // core1_pause / __sev (unpark a la fin de l'OTA)

extern uint8_t __flash_binary_end[];   // symbole linker SDK : fin du binaire en flash

// ----------------------------- CRC32 (RAM, noinline) ---------------------------
static uint32_t __no_inline_not_in_flash_func(crc32_update)(uint32_t c, const uint8_t *d, size_t n) {
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    }
    return c;
}
static uint32_t __no_inline_not_in_flash_func(crc32_calc)(const uint8_t *d, size_t n) {
    return ~crc32_update(0xFFFFFFFFu, d, n);
}

// Buffer secteur en RAM : flash_range_program exige une source en RAM
// (le XIP est coupe pendant la programmation).
static uint8_t flash_sect_buf[FLASH_SECTOR_SIZE];

// Stub en RAM : copie n_sect secteurs flash de src_off vers dst_off.
// A APPELER AVEC LES IRQ DESACTIVEES.
void __no_inline_not_in_flash_func(flash_copy_run)(uint32_t dst_off, uint32_t src_off, uint32_t n_sect) {
    for (uint32_t s = 0; s < n_sect; s++) {
        watchdog_update();
        memcpy(flash_sect_buf, (const uint8_t *)(XIPB + src_off + s * FLASH_SECTOR_SIZE),
               FLASH_SECTOR_SIZE);   // XIP encore actif ici
        flash_range_erase(dst_off + s * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
        flash_range_program(dst_off + s * FLASH_SECTOR_SIZE, flash_sect_buf,
                            FLASH_SECTOR_SIZE);   // source en RAM : OK
    }
}

// Sequence OTA complete en RAM : ne retourne JAMAIS en flash (le slot A est efface
// pendant la copie B->A). A appeler avec IRQ off, depuis ota_boot_check.
static void __no_inline_not_in_flash_func(ota_apply_run)(uint32_t a_len, uint32_t b_len) {
    uint32_t ints = save_and_disable_interrupts();
    // 1. effacer la meta OTA AVANT tout (anti-boucle si crash)
    flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    // 2. backup A -> BK. Meta BK effacee AVANT la copie (crash ici = "pas de
    // backup valide" explicite) et on ne tronque JAMAIS le backup (defense).
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    if (a_len > SLOT_BK_MAX) {
        watchdog_reboot(0, 0, 0);   // (le guard amont a deja refuse normalement)
        while (1) { watchdog_update(); }
    }
    flash_copy_run(SLOT_BK_OFF, 0, a_len / FLASH_SECTOR_SIZE);
    watchdog_update();
    // 3. meta BK (page 256 o, source en RAM)
    ota_meta_t mb = { OTA_MAGIC_BK, a_len,
                      crc32_calc((const uint8_t *)(XIPB + SLOT_BK_OFF), a_len), 0 };
    uint8_t mpb[FLASH_PAGE_SIZE]; memset(mpb, 0xFF, sizeof mpb);
    memcpy(mpb, &mb, sizeof mb);
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    flash_range_program(META_BK_OFF, mpb, FLASH_PAGE_SIZE);
    watchdog_update();
    // 4. copie B -> A  (efface le secteur 0 de A : on est en RAM, on ne revient pas)
    uint32_t n = (b_len + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE;
    flash_copy_run(0, SLOT_B_OFF, n);
    watchdog_update();
    // 5. menage : efface BK meta et slot B
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    flash_range_erase(SLOT_B_OFF, n * FLASH_SECTOR_SIZE);
    watchdog_update();
    restore_interrupts(ints);
    // 6. reboot : le bootrom demarre le nouveau firmware en A
    watchdog_reboot(0, 0, 0);
    while (1) { watchdog_update(); }
}

// Restauration du backup BK -> A, entierement en RAM (efface le slot A).
static void __no_inline_not_in_flash_func(ota_restore_bk_run)(uint32_t bk_len) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(META_BK_OFF, FLASH_SECTOR_SIZE);   // d'abord : pas de boucle
    watchdog_update();
    flash_copy_run(0, SLOT_BK_OFF, (bk_len + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
    watchdog_reboot(0, 0, 0);
    while (1) { watchdog_update(); }
}

static bool vec_ok(void) {
    // La table de vecteurs est APRES le boot2 (256 octets) : XIPB + 0x100
    const uint32_t *v = (const uint32_t *)(XIPB + 0x100u);
    uint32_t sp = v[0], rst = v[1];
    return sp >= 0x20000000u && sp <= 0x20042000u && (rst & 1u) &&
           rst >= XIPB + 0x100u && rst < XIPB + SLOT_BK_OFF;
}

void ota_boot_check(void) {
    const ota_meta_t *m = (const ota_meta_t *)(XIPB + META_OFF);
    watchdog_hw->scratch[1] = 0;   // 0=rien 1=appliquee 2=crcKO 3=Acorrompu 4=BKrestore 5=BKbad 6=refusee
    if (m->magic == OTA_MAGIC && m->len > 0 && m->len <= SLOT_B_MAX) {
        watchdog_update();
        if (crc32_calc((const uint8_t *)(XIPB + SLOT_B_OFF), m->len) == m->crc) {
            watchdog_hw->scratch[1] = 1;
            uint32_t a_len = ((uint32_t)__flash_binary_end - XIPB + FLASH_SECTOR_SIZE - 1)
                             & ~(uint32_t)(FLASH_SECTOR_SIZE - 1);
            if (a_len > SLOT_BK_MAX) {
                // Firmware actif trop gros pour le slot BK : un backup tronque
                // brickerait au restore -> on REFUSE l'OTA (A intact).
                uint32_t ints0 = save_and_disable_interrupts();
                flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);
                restore_interrupts(ints0);
                watchdog_hw->scratch[1] = 6;
                printf("OTA refusee: A=%lu > BK max %lu\n",
                       (unsigned long)a_len, (unsigned long)SLOT_BK_MAX);
                return;
            }
            ota_apply_run(a_len, m->len);   // ne retourne JAMAIS en flash
            while (1) { watchdog_update(); }
        }
        uint32_t ints = save_and_disable_interrupts();
        flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);   // crc KO -> on jette, A intact
        restore_interrupts(ints);
        watchdog_hw->scratch[1] = 2;   // AVANT le printf (sinon diag perdu si WDT reset)
        printf("OTA crc KO -> ignoree\n");
        return;
    }
    if (!vec_ok()) {
        watchdog_hw->scratch[1] = 3;
        const ota_meta_t *mb = (const ota_meta_t *)(XIPB + META_BK_OFF);
        if (mb->magic == OTA_MAGIC_BK && mb->len > 0 && mb->len <= SLOT_BK_MAX &&
            crc32_calc((const uint8_t *)(XIPB + SLOT_BK_OFF), mb->len) == mb->crc) {
            watchdog_hw->scratch[1] = 4;
            ota_restore_bk_run(mb->len);   // ne retourne pas en flash
            while (1) { watchdog_update(); }
        }
        watchdog_hw->scratch[1] = 5;
        printf("A corrompu et backup invalide -> BOOTSEL\n");
    }
}

// ----------------------------- reception OTA -----------------------------------
volatile int ota_mode = 0;
static uint32_t ota_len = 0, ota_recu = 0, ota_off = 0, ota_crc = 0;
static uint8_t ota_buf[FLASH_SECTOR_SIZE];

// Reveille core1 (parque en RAM pendant l'OTA) : a appeler a chaque sortie d'OTA,
// JAMAIS avant la fin des operations flash (restore_interrupts) : core1 ne doit
// pas reexÃ©cuter de code flash pendant une erase/program.
static void ota_unpark(void) {
    core1_pause = 0;
    __compiler_memory_barrier();
    __sev();
}



// effacement du slot B en tache de fond (1 secteur par appel de ota_rx_pump)
static int      ota_erasing = 0;
static uint32_t ota_pending_len = 0;
static uint32_t ota_erase_sec = 0;
static uint32_t ota_erase_nsect = 0;

void ota_abort(void) {
    ota_erasing = 0;   // arrete l'erase du slot B en tache de fond
    ota_mode = 0;
    ota_hash_mode = 0; // arrete aussi la pass 1 "flashs" (hash seul, pas de flash)
    ota_hash_done = 0;
}

// ------------------------- OTA signÃ©e (Ed25519, q-otasign) --------------------
// Pass 1 de "flashs <len> <sig>" : on recoit l'image et on la HACHE (SHA-512)
// sans AUCUNE erase/ecriture flash (slot B inchange si la signature est KO).
// La verification Ed25519 (pure CPU, ~10-30 ms) est faite par ota_verify_sig
// dans la boucle principale, JAMAIS dans un callback lwIP.

volatile int ota_hash_mode = 0;
volatile int ota_hash_done = 0;
static uint8_t    ota_sig[64];        // signature recue (R||S)
static uint32_t   ota_sig_len = 0;    // len de la pass 1
static sha512_ctx ota_sha;

static uint8_t ota_pub[32];           // cle publique parsee (OTA_ED25519_PUB)
static int     ota_pub_state = 0;     // 0 = pas parse, 1 = ok, -1 = desactive/invalide

static int hexval1(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int ota_sig_enabled(void) {
    if (!ota_pub_state) {
        if (!OTA_SIG_ENABLED) { ota_pub_state = -1; return 0; }
        const char *h = OTA_ED25519_PUB;
        int ok = 1;
        for (int i = 0; i < 32; i++) {
            int hi = hexval1(h[2 * i]), lo = hexval1(h[2 * i + 1]);
            if (hi < 0 || lo < 0) { ok = 0; break; }
            ota_pub[i] = (uint8_t)((hi << 4) | lo);
        }
        ota_pub_state = ok ? 1 : -1;
    }
    return ota_pub_state == 1;
}

// Arme la pass 1 (hash seul). AUCUNE operation flash ici.
int ota_rx_begin_sig(uint32_t len, const uint8_t sig[64]) {
    if (len == 0 || len > SLOT_B_MAX) return -1;
    if (!ota_sig_enabled()) return -2;
    scan_stop_all_silent();   // pas de lignes "pt" interfollees dans le flux OTA
    memcpy(ota_sig, sig, 64);
    ota_sig_len = len;
    ota_recu = 0;
    sha512_init(&ota_sha);
    ota_hash_done = 0;
    ota_hash_mode = 1;
    return 0;
}

// Hashe n octets du flux (pass 1). Retourne 1 quand les len octets sont recus.
int ota_feed_hash(const uint8_t *d, size_t n) {
    while (n > 0) {
        watchdog_update();                       // reception lente : nourrir le WDT
        if (ota_recu >= ota_sig_len) return 0;
        size_t chunk = ota_sig_len - ota_recu;
        if (chunk > n) chunk = n;
        sha512_update(&ota_sha, d, chunk);
        ota_recu += (uint32_t)chunk;
        d += chunk;
        n -= chunk;
    }
    if (ota_recu >= ota_sig_len) {
        ota_hash_mode = 0;
        ota_hash_done = 1;    // la boucle principale verifie (pas de flash ici)
        return 1;
    }
    return 0;
}

uint32_t ota_sig_pending_len(void) { return ota_sig_len; }

// A appeler UNIQUEMENT dans la boucle principale (pure CPU, ~10-30 ms) :
// verifie Ed25519 de SHA-512(image) avec la cle publique embarquee.
int ota_verify_sig(void) {
    ota_hash_done = 0;
    if (!OTA_SIG_ENABLED) return 0;
    uint8_t h[64];
    sha512_final(&ota_sha, h);
    watchdog_update();
    int ok = ed25519_verify(ota_pub, h, 64, ota_sig);
    watchdog_update();
    return ok;
}

int ota_erasing_now(void) { return ota_erasing; }

int ota_rx_begin(uint32_t len) {
    if (len == 0 || len > SLOT_B_MAX) return -1;
    scan_stop_all_silent();   // pas de lignes "pt" interfollees dans le flux OTA
    ota_pending_len = len;
    ota_erase_sec = 0;
    ota_erase_nsect = (len + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE;
    ota_erasing = 1;
    return 0;
}

// A appeler a chaque tour de la boucle principale : efface UN secteur, pompe le
// poll et nourrit le watchdog entre chaque (jamais de bloc de ~4 s IRQ off).
void ota_rx_pump(void) {
    if (!ota_erasing) return;
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(SLOT_B_OFF + ota_erase_sec * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
    ota_erase_sec++;
    watchdog_update();
    cyw43_arch_poll();          // le reseau reste vivant pendant l'erase
    // ABORT possible pendant ce poll (client perdu -> ota_abort) :
    // ne JAMAIS repasser ota_mode=1 apres un abort (core1 redevenu actif,
    // flasher avec core1 en XIP = brick)
    if (!ota_erasing || !cli_pcb) {
        ota_erasing = 0;
        return;
    }
    if (ota_erase_sec < ota_erase_nsect) return;
    // erase termine : on passe en reception binaire
    ota_erasing = 0;
    ota_len = ota_pending_len; ota_recu = 0; ota_off = 0;
    ota_crc = 0xFFFFFFFFu; ota_mode = 1;
    led_state = LED_OTA;               // clignotement 20 Hz pendant la reception
    send_line("ready\n");
    printf("OTA: slot B efface, reception %lu octets...\n", (unsigned long)ota_len);
}

// Ingere n octets du flux OTA. Ne depasse JAMAIS ota_len ni ota_buf.
// Retourne 1 si l'image vient d'etre finalisee (meta ecrite + "ok <crc>"), 0 sinon.
int ota_feed(const uint8_t *d, size_t n) {
    while (n > 0) {
        watchdog_update();                       // reception lente : nourrir le WDT
        if (ota_recu >= ota_len) return 0;       // image deja complete : surplus ignore
        size_t pos = ota_recu % FLASH_SECTOR_SIZE;
        size_t chunk = FLASH_SECTOR_SIZE - pos;
        if (chunk > n) chunk = n;
        size_t reste = (size_t)(ota_len - ota_recu);
        if (chunk > reste) chunk = reste;
        memcpy(ota_buf + pos, d, chunk);
        ota_crc = crc32_update(ota_crc, d, chunk);
        ota_recu += (uint32_t)chunk;
        d += chunk;
        n -= chunk;
        if (ota_recu % FLASH_SECTOR_SIZE == 0 || ota_recu >= ota_len) {
            if ((uint32_t)ota_off + FLASH_SECTOR_SIZE > SLOT_B_MAX) {   // abort propre
                ota_mode = 0;
                ota_unpark();
                led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
                send_line("ko slot_overflow\n");
                printf("OTA: depassement slot B (off=%lu)\n", (unsigned long)ota_off);
                return 1;
            }
            size_t m = ota_recu % FLASH_SECTOR_SIZE;
            if (m == 0) m = FLASH_SECTOR_SIZE;
            for (size_t i = m; i < FLASH_SECTOR_SIZE; i++) ota_buf[i] = 0xFF;
            uint32_t ints = save_and_disable_interrupts();
            flash_range_program(SLOT_B_OFF + ota_off, ota_buf, FLASH_SECTOR_SIZE);
            restore_interrupts(ints);
            ota_off += FLASH_SECTOR_SIZE;
        }
    }
    if (ota_recu >= ota_len) {                   // image complete
        ota_mode = 0;
        led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
        uint32_t crc = ~ota_crc;
        // valider la table de vecteurs (apres boot2, offset 0x100)
        const uint32_t *v = (const uint32_t *)(XIPB + SLOT_B_OFF + 0x100u);
        if (!(v[0] >= 0x20000000u && v[0] <= 0x20042000u && (v[1] & 1u) &&
              v[1] >= XIPB + 0x100u && v[1] < XIPB + SLOT_BK_OFF)) {   // meme borne que vec_ok
            ota_unpark();   // pas d'operation flash apres ce point
            send_line("ko bad_image\n");
            printf("OTA: image invalide (vecteur), meta non ecrite\n");
            return 1;
        }
        ota_meta_t meta = { OTA_MAGIC, ota_len, crc, 0 };
        uint32_t ints = save_and_disable_interrupts();
        flash_range_erase(META_OFF, FLASH_SECTOR_SIZE);
        watchdog_update();                 // entre erase et program de la meta
        uint8_t mp[FLASH_PAGE_SIZE];
        memset(mp, 0xFF, sizeof mp);
        memcpy(mp, &meta, sizeof meta);
        flash_range_program(META_OFF, mp, FLASH_PAGE_SIZE);
        restore_interrupts(ints);
        ota_unpark();   // core1 ne se reveille qu'APRES la fin des operations flash
        char b[48];
        snprintf(b, sizeof b, "ok %08lx\n", (unsigned long)crc);
        send_line(b);
        printf("OTA recue: %lu octets, crc=%08lx -> 'reboot' pour appliquer\n",
               (unsigned long)ota_len, (unsigned long)crc);
        return 1;
    }
    return 0;
}

void ota_diag_line(char *buf, size_t n) {
    const ota_meta_t *m = (const ota_meta_t *)(XIPB + META_OFF);
    uint32_t bcrc = 0;
    if (m->magic == OTA_MAGIC && m->len > 0 && m->len <= SLOT_B_MAX)
        bcrc = crc32_calc((const uint8_t *)(XIPB + SLOT_B_OFF), m->len);
    snprintf(buf, n,
             "diag wd=%d ota_code=%lu magic=%08lx len=%lu crc=%08lx slotB_crc=%08lx match=%d\n",
             (int)watchdog_enable_caused_reboot(), (unsigned long)watchdog_hw->scratch[1],
             (unsigned long)m->magic,
             (unsigned long)m->len, (unsigned long)m->crc, (unsigned long)bcrc,
             (m->magic == OTA_MAGIC && bcrc == m->crc));
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
