// tests/mock_stubs.c — simulation du materiel + des modules non testes (HOST uniquement).
//
// But : compiler les VRAIS sources (src/net.c, src/motors.c) sur gcc mingw pour
// tester le protocole et le dead-man sans Pico. Ne JAMAIS inclure ce fichier
// dans le build firmware (CMakeLists.txt ne reference pas tests/).
//
// Regle : on ne stubbe QUE ce qui n'est pas sous test.
//   - src/motors.c est LINKÉ (set_cons/get_cons/moteurs_stop/move_set reels)
//     -> les tests net.c voient la vraie consigne moteur.
//   - I2C, temps, flash, WiFi, capteurs, macro, blackbox... sont simules ici.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#include "config.h"
#include "ble.h"        // ROVER_BLE=0 -> header vide (stubs BLE compiles sans)
#include "alerts.h"
#include "blackbox.h"
#include "clock.h"
#include "macro.h"
#include "odo.h"
#include "sensors.h"
#include "wifi.h"
#include "power.h"
#include "ota.h"
#include "cfgstore.h"
#include "httpd_min.h"
#include "led.h"
#include "motors.h"
#include "pico/mutex.h"
#include "hardware/structs/io_qspi.h"
#include "lwip/tcp.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"

// ============================ temps SIMULE ==================================
// Temps deterministe, avance UNIQUEMENT par sleep_ms/sleep_us ou par le test
// (mock_time_advance_us). Aucune dependance a l'horloge de la machine.
uint32_t mock_now_us = 1000000u;      // 1 s apres boot

uint32_t time_us_32(void) { return mock_now_us; }
uint64_t time_us_64(void) { return (uint64_t)mock_now_us; }
void sleep_ms(uint32_t ms) { mock_now_us += ms * 1000u; }
void sleep_us(uint64_t us) { mock_now_us += (uint32_t)us; }
void busy_wait_us_32(uint32_t us) { mock_now_us += us; }
void busy_wait_us(uint32_t us) { mock_now_us += us; }
void mock_time_advance_us(uint32_t us) { mock_now_us += us; }
void mock_time_set_us(uint32_t t) { mock_now_us = t; }

void panic(const char *fmt, ...) { (void)fmt; }

// ============================ I2C simule ====================================
i2c_inst_t mock_i2c0 = {0}, mock_i2c1 = {1};

// Registre 0x07 (consigne) : on memorise la derniere trame ecrite par core1/stop.
int16_t mock_last_pwm[4] = {0, 0, 0, 0};
int mock_i2c_write_count = 0;

unsigned i2c_init(i2c_inst_t *i2c, unsigned baudrate) { (void)i2c; (void)baudrate; return 0; }

int i2c_write_timeout_us(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src,
                         size_t len, bool nostop, uint32_t timeout_us) {
    (void)i2c; (void)nostop; (void)timeout_us;
    if (addr != ADR_MOT) return -1;
    if (len == 9 && src[0] == REG_PWM) {
        for (int i = 0; i < 4; i++)
            mock_last_pwm[i] = (int16_t)((src[1 + 2 * i] << 8) | src[2 + 2 * i]);
        mock_i2c_write_count++;
    }
    return (int)len;
}

int i2c_read_timeout_us(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst,
                        size_t len, bool nostop, uint32_t timeout_us) {
    (void)i2c; (void)nostop; (void)timeout_us;
    if (addr != ADR_MOT) return -1;
    for (size_t i = 0; i < len; i++) dst[i] = 0;
    return (int)len;
}

// ============================ BOOTSEL / flash / watchdog =====================
io_qspi_hw_t mock_io_qspi_hw;
void reset_usb_boot(uint32_t a, uint32_t b) { (void)a; (void)b; }
void gpio_set_function(unsigned g, enum gpio_function f) { (void)g; (void)f; }
void gpio_pull_up(unsigned g) { (void)g; }
void gpio_init(unsigned g) { (void)g; }
void gpio_put(unsigned g, int v) { (void)g; (void)v; }
int mock_watchdog_updates = 0;
void watchdog_update(void) { mock_watchdog_updates++; }
void watchdog_enable(uint32_t d, bool p) { (void)d; (void)p; }
void watchdog_reboot(uint32_t pc, uint32_t sp, uint32_t d) { (void)pc; (void)sp; (void)d; }
void watchdog_hw_clear(void) {}
void flash_range_erase(uint32_t o, size_t c) { (void)o; (void)c; }
void flash_range_program(uint32_t o, const uint8_t *d, size_t c) { (void)o; (void)d; (void)c; }
void flash_get_unique_id(uint8_t *id) { memset(id, 0, 8); }
int getchar_timeout_us(uint32_t t) { (void)t; return PICO_ERROR_TIMEOUT; }
int putchar_raw(int c) { return c; }
int puts_raw(const char *s) { (void)s; return 0; }

// ============================ mutex / multicore =============================
void mutex_init(mutex_t *m) { (void)m; }
void mutex_enter_blocking(mutex_t *m) { (void)m; }
void mutex_exit(mutex_t *m) { (void)m; }
bool mutex_try_enter(mutex_t *m, uint32_t *o) { (void)m; if (o) *o = 0; return true; }
void multicore_launch_core1(void (*e)(void)) { (void)e; }
void multicore_reset_core1(void) {}

// ============================ CYW43 / reseau ================================
struct netif *netif_default = NULL;
struct tcp_pcb *tcp_new(void) { return NULL; }
err_t tcp_bind(struct tcp_pcb *p, const struct ip4_addr *a, uint16_t port) { (void)p; (void)a; (void)port; return ERR_OK; }
struct tcp_pcb *tcp_listen(struct tcp_pcb *p) { return p; }
err_t tcp_close(struct tcp_pcb *p) { (void)p; return ERR_OK; }
void tcp_abort(struct tcp_pcb *p) { (void)p; }
void tcp_arg(struct tcp_pcb *p, void *a) { (void)p; (void)a; }
void tcp_recv(struct tcp_pcb *p, tcp_recv_fn f) { (void)p; (void)f; }
void tcp_err(struct tcp_pcb *p, tcp_err_fn f) { (void)p; (void)f; }
void tcp_poll(struct tcp_pcb *p, tcp_poll_fn f, uint8_t i) { (void)p; (void)f; (void)i; }
void tcp_accept(struct tcp_pcb *p, tcp_accept_fn f) { (void)p; (void)f; }
void tcp_nagle_disable(struct tcp_pcb *p) { (void)p; }
void tcp_recved(struct tcp_pcb *p, uint16_t len) { (void)p; (void)len; }
uint16_t tcp_sndbuf(struct tcp_pcb *p) { (void)p; return 4096; }
err_t tcp_write(struct tcp_pcb *p, const void *d, uint16_t l, uint8_t f) { (void)p; (void)d; (void)l; (void)f; return ERR_OK; }
err_t tcp_output(struct tcp_pcb *p) { (void)p; return ERR_OK; }
uint16_t pbuf_copy_partial(const struct pbuf *p, void *d, uint16_t l, uint16_t o) { (void)p; (void)d; (void)l; (void)o; return 0; }
void pbuf_free(struct pbuf *p) { (void)p; }
char *ip4addr_ntoa_r(const ip4_addr_t *a, char *b, int n) { (void)a; (void)n; if (b) b[0] = 0; return b; }
int cyw43_arch_init(void) { return 0; }
void cyw43_arch_poll(void) {}
void cyw43_arch_deinit(void) {}
volatile bool cyw43_pio_fatal = false;
volatile uint32_t cyw43_bus_error_count = 0;
bool cyw43_up = true;

// ============================ config persistee ==============================
cfg_store_t cfg;
void cfg_defaults(void) {}
void cfg_boot(void) {}
bool cfg_flash_valid(void) { return false; }
int cfg_save(void) { return 0; }
void cfg_sync_wifi_from_wifi(void) {}

// ============================ alertes / capteurs ============================
volatile int req_status = 0;
volatile int req_bias_cal = 0;
void alerts_init(void) {}
void alerts_poll(void) {}
int alerts_lockout(void) { return 0; }          // pas de lockout dans les tests
int alerts_tilt_active(void) { return 0; }
float alerts_bat_v(void) { return 7.4f; }
float alerts_temp_c(void) { return 20.0f; }
void alerts_status_line(char *buf, size_t n) { if (n) buf[0] = 0; }

float mock_obstacle_cm = 1000.0f;               // pas d'obstacle par defaut
float obstacle_cm(void) { return mock_obstacle_cm; }
int collision_gate_move(int *vx, int *vy, int *w) { (void)vx; (void)vy; (void)w; return 1; }
void anti_collision_poll(void) {}
float lire_distance_cm(void) { return 1000.0f; }
int lire_imu(int16_t v[7]) { memset(v, 0, 7 * sizeof(int16_t)); return 0; }
int lire_imu_corrige(int16_t v[7]) { memset(v, 0, 7 * sizeof(int16_t)); return 0; }
int imu_init(void) { return 0; }
float imu_temp_c(int16_t t) { (void)t; return 20.0f; }
int imu_bias_is_calibrated(void) { return 0; }
void imu_get_bias(int16_t b[7], float s[7]) { memset(b, 0, 7 * sizeof(int16_t)); memset(s, 0, 7 * sizeof(float)); }
int imu_bias_calibrate(char *out, size_t n) { if (n) out[0] = 0; return 0; }
void servo_angle(float a) { (void)a; }
void scan_start_oneshot(void) {}
void scan_start_continu(void) {}
void scan_stop_all(void) {}
void scan_stop_all_silent(void) {}
void scan_step(void) {}
void sensors_pinscan(void) {}
void sensors_hw_init(void) {}
void anti_collision_set_cm(float d) { mock_obstacle_cm = d; }

// ============================ odometrie (non testee ici) ====================
volatile int odo_stall_count = 0;
volatile int odo_abort = 0;
volatile int odo_bus_err = 0;
void odo_init(void) {}
int odo_read(int32_t raw[4]) { (void)raw; return -1; }
void odo_update(void) {}
void odo_get(int32_t c[4]) { c[0] = c[1] = c[2] = c[3] = 0; }
void odo_reset(void) {}
double odo_moy_imp(void) { return 0.0; }
double odo_dist_m(void) { return 0.0; }
void odo_do_go(double m) { (void)m; }
void odo_do_turn(double d) { (void)d; }
void odo_stall_check(void) {}

// ============================ LED / alim ====================================
volatile int led_state = 0;
volatile uint32_t led_flash_until = 0;
volatile int led_alert = 0;
void led_hw(bool on) { (void)on; }
void led_update(void) {}
int power_vbus(void) { return 1; }
int power_pm_mode(void) { return 0; }
int power_auto_active(void) { return 0; }
const char *power_pm_str(void) { return "off"; }
const char *ps_mode_str(int m) { (void)m; return "off"; }
void power_set_mode(int m) { (void)m; }
void power_invalidate(void) {}
void power_touch(void) {}
uint32_t power_last_activity(void) { return mock_now_us; }
void power_poll(void) {}
int power_do_sleep(uint32_t s) { (void)s; return 0; }
int power_sleeping(void) { return 0; }
uint32_t power_sleep_remaining(void) { return 0; }
void power_init(void) {}

// ============================ WiFi ==========================================
bool wifi_mode_sta = true;
bool wifi_ap_force = false;
uint32_t wifi_down_since = 0;
int wifi_rssi_dbm(void) { return -50; }
bool wifi_init(void) { return true; }
int wifi_sta_try(void) { return 0; }
void wifi_ap_start(void) {}
void wifi_print_ip(void) {}
const char *wifi_ssid_courant(void) { return "test"; }
void wifi_ip_str(char *buf, size_t n) { if (n) { buf[0] = 0; } }
void wifi_cfg_defaults(void) {}
void wifi_cfg_set(int i, const char *s, const char *p) { (void)i; (void)s; (void)p; }
void wifi_cfg_clear(int i) { (void)i; }
int wifi_cfg_add(const char *s, const char *p) { (void)s; (void)p; return 0; }
int wifi_cfg_del(const char *s) { (void)s; return -1; }
const char *wifi_cfg_ssid(int i) { (void)i; return NULL; }
const char *wifi_cfg_pass(int i) { (void)i; return NULL; }
void wifi_keepalive(void) {}
void wifi_touch_last_check(void) {}
bool wifi_hard_recover(void) { return true; }

// ============================ OTA / horloge =================================
volatile int ota_mode = 0;
volatile int ota_hash_mode = 0;
volatile int ota_hash_done = 0;
void ota_boot_check(void) {}
int ota_rx_begin(uint32_t len) { (void)len; return 0; }
void ota_rx_pump(void) {}
void ota_abort(void) {}
int ota_erasing_now(void) { return 0; }
int ota_feed(const uint8_t *d, size_t n) { (void)d; (void)n; return 0; }
void ota_diag_line(char *buf, size_t n) { if (n) buf[0] = 0; }
int ota_sig_enabled(void) { return 0; }
int ota_rx_begin_sig(uint32_t len, const uint8_t sig[64]) { (void)len; (void)sig; return 0; }
int ota_feed_hash(const uint8_t *d, size_t n) { (void)d; (void)n; return 0; }
int ota_verify_sig(void) { return 0; }
uint32_t ota_sig_pending_len(void) { return 0; }

void clock_init(void) {}
void clock_sntp_start(void) {}
void clock_poll(void) {}
int clock_is_synced(void) { return 0; }
int64_t clock_ts_ms(void) { return (int64_t)mock_now_us / 1000; }
void clock_format(char *buf, size_t n) { if (n) buf[0] = 0; }
void clock_sntp_cb(unsigned long sec, unsigned long us) { (void)sec; (void)us; }
volatile int req_clock_set = 0;

// ============================ black box / macros ============================
volatile int req_log_erase = 0;
volatile int req_log_dump = 0;
volatile int req_macro_save = 0;
volatile int req_macro_erase = 0;
int mock_bb_active = 0;
void bb_init(void) {}
void bb_tick(void) {}
int bb_start(void) { mock_bb_active = 1; return 0; }
int bb_stop(void) { mock_bb_active = 0; return 0; }
void bb_status_line(char *buf, size_t n) { if (n) buf[0] = 0; }
int bb_erase_all(void) { return 0; }
void bb_dump_start(void) {}
void bb_dump_tick(void) {}
void bb_dump_stop(void) {}
int bb_is_active(void) { return mock_bb_active; }
int bb_is_dumping(void) { return 0; }
int bb_flash_lock(void) { return 0; }
void bb_flash_unlock(void) {}

void macro_init(void) {}
int macro_rec_start(const char *n) { (void)n; return 0; }
int macro_rec_stop(void) { return 0; }
int mock_macro_hooks = 0;
void macro_rec_hook(const char *line) { (void)line; mock_macro_hooks++; }
int macro_play_start(const char *n) { (void)n; return 0; }
void macro_play_tick(void) {}
void macro_play_stop_silent(void) {}
void macro_rec_stop_silent(void) {}
void macro_list_send(void) {}
int macro_del(const char *n) { (void)n; return -1; }
int macro_flash_save(int *nm, int *nc) { (void)nm; (void)nc; return 0; }
int macro_flash_load(int *nm, int *nc) { (void)nm; (void)nc; return -1; }
int macro_flash_erase(void) { return 0; }

// ============================ HTTP ==========================================
void httpd_min_init(void) {}
void httpd_min_pump(void) {}
void httpd_min_reset(void) {}

// ============================ canal BLE (variante firmware_c_ble) ===========
// Compile uniquement avec -DROVER_BLE=1 (tests/test_ble_channel.c). src/ble.c
// n'est PAS compile en host (il depend de btstack) : on simule ici le central
// BLE (connecte ou non) et la characteristic TX, exactement comme le fait
// ble_send_line() sur la cible (une ligne = un notify, cf ble_frag.c).
#if ROVER_BLE
int mock_ble_connected = 0;
#define MOCK_BLE_TX_MAX 128
static char mock_ble_tx[MOCK_BLE_TX_MAX][BLE_TX_LINE_MAX];
static int mock_ble_tx_n = 0;        // nb de lignes poussees (peut depasser MAX)

int ble_is_connected(void) { return mock_ble_connected; }
void mock_ble_set_connected(int on) { mock_ble_connected = on; }

void ble_send_line(const char *s) {
    if (mock_ble_tx_n < MOCK_BLE_TX_MAX) {
        strncpy(mock_ble_tx[mock_ble_tx_n], s, BLE_TX_LINE_MAX - 1);
        mock_ble_tx[mock_ble_tx_n][BLE_TX_LINE_MAX - 1] = 0;
    }
    mock_ble_tx_n++;
}
int mock_ble_tx_count(void) { return mock_ble_tx_n; }
const char *mock_ble_tx_get(int i) {
    if (i < 0 || i >= MOCK_BLE_TX_MAX || i >= mock_ble_tx_n) return NULL;
    return mock_ble_tx[i];
}
void mock_ble_tx_clear(void) { mock_ble_tx_n = 0; }

// Appeles par la boucle principale de net.c (serveur_tcp) : sans effet ici
// (ble.c n'est pas compile en host ; les tests pilotent net_tl_tick()).
int mock_ble_poll_count = 0;
void ble_init(void) {}
void ble_poll(void) { mock_ble_poll_count++; }
#endif
