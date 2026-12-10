// ble_frag.c — fragmentation des notifications BLE (logique pure, testable en host).
//
// Voir ble_frag.h. Utilise par ble.c (ble_tx_pump) et par tests/test_ble_frag.c.
// Aucun appel btstack ici : on ne fait que calculer des bornes.
#include "ble_frag.h"

size_t ble_frag_chunk(size_t mtu) {
    if (mtu <= BLE_ATT_HEADER_SIZE) return 0;            // MTU absurde : rien a envoyer
    if (mtu >= (size_t)BLE_ATT_MTU_MAX) return BLE_NOTIFY_PAYLOAD_MAX;   // 244
    return mtu - BLE_ATT_HEADER_SIZE;                    // 20 a MTU 23, mtu-3 au-dela
}

void ble_frag_begin(ble_frag_t *f, const char *s, size_t len, size_t mtu) {
    if (!f) return;
    f->s = s;
    f->len = s ? len : 0;
    f->off = 0;
    f->chunk = ble_frag_chunk(mtu);
}

int ble_frag_next(ble_frag_t *f, const char **out, size_t *n) {
    if (!f || !out || !n || !f->s || f->chunk == 0) return 0;
    if (f->off >= f->len) return 0;                      // termine
    size_t k = f->len - f->off;
    if (k > f->chunk) k = f->chunk;                      // jamais plus que le MTU - 3
    *out = f->s + f->off;
    *n = k;
    f->off += k;
    return 1;
}

size_t ble_frag_count(size_t len, size_t mtu) {
    size_t chunk = ble_frag_chunk(mtu);
    if (chunk == 0 || len == 0) return 0;
    return (len + chunk - 1) / chunk;
}
