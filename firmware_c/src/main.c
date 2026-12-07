<<<<<<< HEAD
// ============================================================================
//  ROVER ASTRA â€” firmware C (pico-sdk 2.1.1) â€” Pico W (RP2040 + CYW43 WiFi/BLE)
//
//  Architecture (core0 = reseau + supervision ; core1 = boucle moteurs 100 Hz) :
//    - WiFi STA (scan + join BSSID, WPA2 mixed, PM off, reconnexion auto),
//      fallback AP "RoverAP" si la box est absente ;
//      BOOTSEL maintenu au boot -> mode AP FORCE "RoverAP" (mode config securise)
//    - serveur TCP 4242 (API raw lwIP, mode poll) + canal de secours BLE (NUS)
//      + console locale USB CDC : auth (lockout anti-bruteforce, rate-limit 20/s)
//      + ping/imu/dist/scan/diag/odo/go/turn/status/time/log/rec/play/macro/
//      set/get/conf/wifi/settoken/reboot/bootloader/flash (OTA WiFi)
//    - mini HTTP port 8080 (?token= obligatoire) + mDNS astra-rover.local (_rover._tcp)
//    - alertes : batterie (warn/crit + lockout), tilt IMU, LED
//    - black box flash (ring 0x1E0000) + macros (0x1EF000) + RTC/SNTP
//    - config persistÃ©e flash (0x1F0000) : token, table WiFi, seuils
//    - BOOTSEL appui > 2 s -> arret d'urgence (moteurs_stop + LED erreur)
//    - watchdog 8 s nourri a chaque tour de boucle
//    - capteurs : IMU MPU-6050 (I2C1), ultrason SRF05 (GP16/17), servo SG90 (GP22)
//    - moteurs Yahboom 4CH (I2C0 GP4/GP5 @ 0x26, reg 0x07) : core1 boucle 100 Hz,
//      rampe, dead-man 3 s, anti-patinage, park RAM pendant TOUTE ecriture flash
//
//  Modules : config.h bootsel.h led.[ch] sensors.[ch] odo.[ch] alerts.[ch]
//            cfgstore.[ch] ota.[ch] wifi.[ch] net.[ch] mdns_svc.[ch] httpd_min.[ch]
//            ble.[ch] clock.[ch] blackbox.[ch] macro.[ch] main.c
//
//  Build : voir build.ps1 / build3.ps1 (cmake + ninja + make_uf2.py --from-bin + --check).
//  Option CMake ROVER_BLE (ON par defaut) : -DROVER_BLE=OFF = build sans BLE.
// ============================================================================
#include "config.h"
#include "led.h"
#include "sensors.h"
#include "ota.h"
#include "wifi.h"
#include "net.h"
#include "ble.h"
#include "tls.h"       // canal TLS 4243 (ROVER_TLS=0 -> vide)
#include "motors.h"
#include "odo.h"
#include "alerts.h"
#include "cfgstore.h"
#include "mdns_svc.h"    // mDNS : astra-rover.local + _rover._tcp:4242
#include "httpd_min.h"   // mini HTTP port 8080
#include "clock.h"      // RTC + SNTP
#include "blackbox.h"   // black box flash
#include "macro.h"      // macros (persistance flash)
#include "bootsel.h"
#include "power.h"      // q-lowpower : vbus, power-save CYW43 (opt-in), sleep
#include "pico/multicore.h"


int main(void) {
    stdio_init_all();
    {   // attend que le PC ouvre le port COM USB (max 3 s) : le logger serie
        // capte ainsi le DEBUT du boot (reset cause, OTA appliquee...) apres un reset
        absolute_time_t t = make_timeout_time_ms(3000);
        while (!stdio_usb_connected() && !time_reached(t)) sleep_ms(50);
    }
    // cause du dernier reset (watchdog=1 -> blocage ; 0 -> coupure alim)
    printf("reset cause: wd=%d scratch=%08lx\n",
           (int)watchdog_enable_caused_reboot(),
           (unsigned long)watchdog_hw->scratch[0]);

    // Watchdog arme avant ota_boot_check (seul filet si la copie bloque) ;
    // ota_boot_check nourrit le watchdog a chaque etape.
    watchdog_enable(8388, 1);
    watchdog_update();
    ota_boot_check();
    watchdog_update();

    printf("=== BOOT rover_fw ===\n");

    // Config persistÃ©e : secteur flash 0x1F0000 si magic+crc OK, sinon dÃ©fauts
    // de config.h. Applique le token (cfg.rover_token, lu par net.c) et la table
    // des SSIDs wifi AVANT wifi_init().
    cfg_boot();

    // RTC demarre meme sans WiFi (drift acceptable, fallback uptime tant que
    // SNTP n'a pas cale) ; black box + macros relisent leur flash (XIP, safe).
    clock_init();
    bb_init();
    macro_init();

    // BOOTSEL maintenu au boot -> demarrage en mode AP force "RoverAP"
    // (mode config securise). Logique rover (CALIBRAGE.md 4b) : appuye = 1.
    // Echantillonnage ~300 ms : le bouton doit rester appuye pendant TOUT
    // l'echantillon pour eviter un faux positif.
    bool ap_force = false;
    {
        int held = 0, tot = 0;
        absolute_time_t t = make_timeout_time_ms(300);
        while (!time_reached(t)) {
            tot++;
            if (bootsel_button()) held++;
            watchdog_update();
            sleep_ms(10);
        }
        ap_force = (tot > 0 && held == tot);
    }
    if (ap_force) {
        wifi_ap_force = true;
        printf("BOOTSEL maintenu au boot -> mode AP FORCE %s (config securisee)\n", AP_SSID);
    }

    motors_hw_init();      // I2C0 100 kHz (driver Yahboom 0x26)
    odo_init();            // odometrie : raz compteurs encodeurs (reg 0x20+)
    sensors_hw_init();     // I2C1 IMU + servo + ultrason
    printf("HW init OK, CYW43 init...\n");

    if (!wifi_init()) {
        printf("CYW43 init FAILED\n");
        // PAS de led_update() ici : cyw43_arch_gpio_put sur un driver non
        // initialise = HardFault. On laisse le watchdog resetter la carte.
        while (1) { tight_loop_contents(); }
    }
    printf("CYW43 init OK\n");

    cyw43_arch_enable_sta_mode();
    bool ok = false;
    if (!ap_force) {
        for (int i = 0; i < 3 && !ok; i++) {   // 3 tentatives max, watchdog nourri
            watchdog_update();
            led_state = LED_WIFI_TRY;
            printf("WiFi tentative %d/3...\n", i + 1);
            ok = wifi_sta_try() != 0;
            watchdog_update();
            if (!ok) { led_update(); for (int k = 0; k < 100; k++) { cyw43_arch_poll(); sleep_ms(10); } }
        }
    }
    if (ok) {
        wifi_mode_sta = true;
        wifi_print_ip();
        led_state = LED_WIFI_OK;
        clock_sntp_start();   // SNTP apres WiFi up : cale le RTC (poll lwIP pompe)
    } else {
        if (ap_force) printf("AP force (BOOTSEL au boot) -> mode AP\n");
        else printf("STA fail -> mode AP\n");
        wifi_ap_start();
        wifi_mode_sta = false;
        wifi_print_ip();
        led_state = LED_AP;
    }

    printf("IMU presente: %s\n", (imu_init() == 0) ? "True" : "False");
    printf("Console USB locale active (meme parser que TCP/BLE, 'help' pour la liste)\n");

    alerts_init();   // etat des alertes (bat/tilt/lockout/LED) avant la boucle principale

    // netif up (STA ou AP) : mDNS + mini HTTP, puis le serveur TCP 4242 en boucle
    mdns_svc_start();    // astra-rover.local, service _rover._tcp port 4242
    httpd_min_init();    // mini serveur HTTP port 8080 (auth ?token= obligatoire)

#if ROVER_BLE
    // Canal de secours BLE (NUS "AstraRover") : cyw43_arch_init() a deja branche
    // btstack sur l'async_context (CYW43_ENABLE_BLUETOOTH via pico_btstack_cyw43) ;
    // cyw43_arch_poll() dans la boucle principale pompe lwIP ET btstack.
    ble_init();
#endif

#if ROVER_TLS
    // Canal de controle CHIFFRE port 4243 (altcp_tls + mbedTLS), a cote du 4242
    // plain : meme protocole + auth. Listener cree ici ; retries + flush TX +
    // zombie faits par tls_poll() dans serveur_tcp() (meme boucle core0, poll).
    tls_srv_init();
#endif

    // q-lowpower : detection alimentation (VBUS via GPIO CYW43) + applique le PM CYW43
    // persiste (cfg.powersave, defaut off = NONE_PM = comportement actuel, CALIBRAGE 5c).
    // La boucle principale re-assert ce mode 1x/s via power_poll() (repare un hard recover).
    power_init();

    // core1 lance seulement maintenant que le WiFi est up : le watchdog peut
    // ainsi detecter un blocage pendant l'init WiFi.
    core0_heartbeat = 1;
    dernier_move = time_us_32();
    multicore_launch_core1(core1_moteurs);
    printf("core1 lance, serveur TCP...\n");

    serveur_tcp();   // boucle infinie core0
    return 0;
}
=======
// ============================================================================
//  ROVER ASTRA â€” firmware C (pico-sdk 2.1.1) â€” Pico W (RP2040 + CYW43 WiFi/BLE)
//
//  Architecture (core0 = reseau + supervision ; core1 = boucle moteurs 100 Hz) :
//    - WiFi STA (scan + join BSSID, WPA2 mixed, PM off, reconnexion auto),
//      fallback AP "RoverAP" si la box est absente ;
//      BOOTSEL maintenu au boot -> mode AP FORCE "RoverAP" (mode config securise)
//    - serveur TCP 4242 (API raw lwIP, mode poll) + canal de secours BLE (NUS)
//      + console locale USB CDC : auth (lockout anti-bruteforce, rate-limit 20/s)
//      + ping/imu/dist/scan/diag/odo/go/turn/status/time/log/rec/play/macro/
//      set/get/conf/wifi/settoken/reboot/bootloader/flash (OTA WiFi)
//    - mini HTTP port 8080 (?token= obligatoire) + mDNS astra-rover.local (_rover._tcp)
//    - alertes : batterie (warn/crit + lockout), tilt IMU, LED
//    - black box flash (ring 0x1E0000) + macros (0x1EF000) + RTC/SNTP
//    - config persistÃ©e flash (0x1F0000) : token, table WiFi, seuils
//    - BOOTSEL appui > 2 s -> arret d'urgence (moteurs_stop + LED erreur)
//    - watchdog 8 s nourri a chaque tour de boucle
//    - capteurs : IMU MPU-6050 (I2C1), ultrason SRF05 (GP16/17), servo SG90 (GP22)
//    - moteurs Yahboom 4CH (I2C0 GP4/GP5 @ 0x26, reg 0x07) : core1 boucle 100 Hz,
//      rampe, dead-man 3 s, anti-patinage, park RAM pendant TOUTE ecriture flash
//
//  Modules : config.h bootsel.h led.[ch] sensors.[ch] odo.[ch] alerts.[ch]
//            cfgstore.[ch] ota.[ch] wifi.[ch] net.[ch] mdns_svc.[ch] httpd_min.[ch]
//            ble.[ch] clock.[ch] blackbox.[ch] macro.[ch] main.c
//
//  Build : voir build.ps1 / build3.ps1 (cmake + ninja + make_uf2.py --from-bin + --check).
//  Option CMake ROVER_BLE (ON par defaut) : -DROVER_BLE=OFF = build sans BLE.
// ============================================================================
#include "config.h"
#include "led.h"
#include "sensors.h"
#include "ota.h"
#include "wifi.h"
#include "net.h"
#include "ble.h"
#include "tls.h"       // canal TLS 4243 (ROVER_TLS=0 -> vide)
#include "motors.h"
#include "odo.h"
#include "alerts.h"
#include "cfgstore.h"
#include "mdns_svc.h"    // mDNS : astra-rover.local + _rover._tcp:4242
#include "httpd_min.h"   // mini HTTP port 8080
#include "clock.h"      // RTC + SNTP
#include "blackbox.h"   // black box flash
#include "macro.h"      // macros (persistance flash)
#include "bootsel.h"
#include "power.h"      // q-lowpower : vbus, power-save CYW43 (opt-in), sleep
#include "pico/multicore.h"


int main(void) {
    stdio_init_all();
    {   // attend que le PC ouvre le port COM USB (max 3 s) : le logger serie
        // capte ainsi le DEBUT du boot (reset cause, OTA appliquee...) apres un reset
        absolute_time_t t = make_timeout_time_ms(3000);
        while (!stdio_usb_connected() && !time_reached(t)) sleep_ms(50);
    }
    // cause du dernier reset (watchdog=1 -> blocage ; 0 -> coupure alim)
    printf("reset cause: wd=%d scratch=%08lx\n",
           (int)watchdog_enable_caused_reboot(),
           (unsigned long)watchdog_hw->scratch[0]);

    // Watchdog arme avant ota_boot_check (seul filet si la copie bloque) ;
    // ota_boot_check nourrit le watchdog a chaque etape.
    watchdog_enable(8388, 1);
    watchdog_update();
    ota_boot_check();
    watchdog_update();

    printf("=== BOOT rover_fw ===\n");

    // Config persistÃ©e : secteur flash 0x1F0000 si magic+crc OK, sinon dÃ©fauts
    // de config.h. Applique le token (cfg.rover_token, lu par net.c) et la table
    // des SSIDs wifi AVANT wifi_init().
    cfg_boot();

    // RTC demarre meme sans WiFi (drift acceptable, fallback uptime tant que
    // SNTP n'a pas cale) ; black box + macros relisent leur flash (XIP, safe).
    clock_init();
    bb_init();
    macro_init();

    // BOOTSEL maintenu au boot -> demarrage en mode AP force "RoverAP"
    // (mode config securise). Logique rover (CALIBRAGE.md 4b) : appuye = 1.
    // Echantillonnage ~300 ms : le bouton doit rester appuye pendant TOUT
    // l'echantillon pour eviter un faux positif.
    bool ap_force = false;
    {
        int held = 0, tot = 0;
        absolute_time_t t = make_timeout_time_ms(300);
        while (!time_reached(t)) {
            tot++;
            if (bootsel_button()) held++;
            watchdog_update();
            sleep_ms(10);
        }
        ap_force = (tot > 0 && held == tot);
    }
    if (ap_force) {
        wifi_ap_force = true;
        printf("BOOTSEL maintenu au boot -> mode AP FORCE %s (config securisee)\n", AP_SSID);
    }

    motors_hw_init();      // I2C0 100 kHz (driver Yahboom 0x26)
    odo_init();            // odometrie : raz compteurs encodeurs (reg 0x20+)
    sensors_hw_init();     // I2C1 IMU + servo + ultrason
    printf("HW init OK, CYW43 init...\n");

    if (!wifi_init()) {
        printf("CYW43 init FAILED\n");
        // PAS de led_update() ici : cyw43_arch_gpio_put sur un driver non
        // initialise = HardFault. On laisse le watchdog resetter la carte.
        while (1) { tight_loop_contents(); }
    }
    printf("CYW43 init OK\n");

    cyw43_arch_enable_sta_mode();
    bool ok = false;
    if (!ap_force) {
        for (int i = 0; i < 3 && !ok; i++) {   // 3 tentatives max, watchdog nourri
            watchdog_update();
            led_state = LED_WIFI_TRY;
            printf("WiFi tentative %d/3...\n", i + 1);
            ok = wifi_sta_try() != 0;
            watchdog_update();
            if (!ok) { led_update(); for (int k = 0; k < 100; k++) { cyw43_arch_poll(); sleep_ms(10); } }
        }
    }
    if (ok) {
        wifi_mode_sta = true;
        wifi_print_ip();
        led_state = LED_WIFI_OK;
        clock_sntp_start();   // SNTP apres WiFi up : cale le RTC (poll lwIP pompe)
    } else {
        if (ap_force) printf("AP force (BOOTSEL au boot) -> mode AP\n");
        else printf("STA fail -> mode AP\n");
        wifi_ap_start();
        wifi_mode_sta = false;
        wifi_print_ip();
        led_state = LED_AP;
    }

    printf("IMU presente: %s\n", (imu_init() == 0) ? "True" : "False");
    printf("Console USB locale active (meme parser que TCP/BLE, 'help' pour la liste)\n");

    alerts_init();   // etat des alertes (bat/tilt/lockout/LED) avant la boucle principale

    // netif up (STA ou AP) : mDNS + mini HTTP, puis le serveur TCP 4242 en boucle
    mdns_svc_start();    // astra-rover.local, service _rover._tcp port 4242
    httpd_min_init();    // mini serveur HTTP port 8080 (auth ?token= obligatoire)

#if ROVER_BLE
    // Canal de secours BLE (NUS "AstraRover") : cyw43_arch_init() a deja branche
    // btstack sur l'async_context (CYW43_ENABLE_BLUETOOTH via pico_btstack_cyw43) ;
    // cyw43_arch_poll() dans la boucle principale pompe lwIP ET btstack.
    ble_init();
#endif

#if ROVER_TLS
    // Canal de controle CHIFFRE port 4243 (altcp_tls + mbedTLS), a cote du 4242
    // plain : meme protocole + auth. Listener cree ici ; retries + flush TX +
    // zombie faits par tls_poll() dans serveur_tcp() (meme boucle core0, poll).
    tls_srv_init();
#endif

    // q-lowpower : detection alimentation (VBUS via GPIO CYW43) + applique le PM CYW43
    // persiste (cfg.powersave, defaut off = NONE_PM = comportement actuel, CALIBRAGE 5c).
    // La boucle principale re-assert ce mode 1x/s via power_poll() (repare un hard recover).
    power_init();

    // core1 lance seulement maintenant que le WiFi est up : le watchdog peut
    // ainsi detecter un blocage pendant l'init WiFi.
    core0_heartbeat = 1;
    dernier_move = time_us_32();
    multicore_launch_core1(core1_moteurs);
    printf("core1 lance, serveur TCP...\n");

    serveur_tcp();   // boucle infinie core0
    return 0;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
