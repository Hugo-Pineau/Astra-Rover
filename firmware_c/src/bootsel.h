<<<<<<< HEAD
// bootsel.h â€” lecture du bouton BOOTSEL de la Pico W (RP2040).
//
// Le bouton BOOTSEL est cable sur la pad QSPI_SS (CS de la flash) : on ne peut
// PAS utiliser gpio_get() dessus (ce n'est pas un GPIO SIO). L'etat du pad se
// lit dans IO_QSPI_GPIO_QSPI_SS_STATUS, bit INFROMPAD (bit 17).
//
// Equivalent C de rp2.bootsel_button() (MicroPython) : renvoie 1 si APPUYE,
// 0 si relache. Sur ce rover la logique est INVERSEE par rapport au pad brut
// (CALIBRAGE.md 4b) : relache = 0, appuye = 1 -> on teste == 1 pour l'appui.
// Ne JAMAIS utiliser GP3/GP15 pour un bouton : bloquees a 0 sur ce rover.
#pragma once
#include <stdbool.h>
#include "hardware/regs/io_qspi.h"
#include "hardware/structs/io_qspi.h"

static inline bool bootsel_button(void) {
    // pad actif a l'etat BAS quand le bouton est appuye -> INFROMPAD = 0
    return (io_qspi_hw->io[1].status & IO_QSPI_GPIO_QSPI_SS_STATUS_INFROMPAD_BITS) == 0;
}
=======
// bootsel.h â€” lecture du bouton BOOTSEL de la Pico W (RP2040).
//
// Le bouton BOOTSEL est cable sur la pad QSPI_SS (CS de la flash) : on ne peut
// PAS utiliser gpio_get() dessus (ce n'est pas un GPIO SIO). L'etat du pad se
// lit dans IO_QSPI_GPIO_QSPI_SS_STATUS, bit INFROMPAD (bit 17).
//
// Equivalent C de rp2.bootsel_button() (MicroPython) : renvoie 1 si APPUYE,
// 0 si relache. Sur ce rover la logique est INVERSEE par rapport au pad brut
// (CALIBRAGE.md 4b) : relache = 0, appuye = 1 -> on teste == 1 pour l'appui.
// Ne JAMAIS utiliser GP3/GP15 pour un bouton : bloquees a 0 sur ce rover.
#pragma once
#include <stdbool.h>
#include "hardware/regs/io_qspi.h"
#include "hardware/structs/io_qspi.h"

static inline bool bootsel_button(void) {
    // pad actif a l'etat BAS quand le bouton est appuye -> INFROMPAD = 0
    return (io_qspi_hw->io[1].status & IO_QSPI_GPIO_QSPI_SS_STATUS_INFROMPAD_BITS) == 0;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
