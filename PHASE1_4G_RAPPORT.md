# PHASE1 [1.1] — Rapport comparatif : connexion « infinie » du rover

**Date** : sprint Phase 1 · **Base** : build 1415 (GUIDE.md §4, §8) · **Périmètre** : tâche 1.1 de la ROADMAP.

Contexte : le Pico W n'a **pas de modem cellulaire**. La chaîne actuelle est
`PC ──WireGuard(Tailscale)──► téléphone ──hotspot RoverPC 10.194.178.0/24──► rover 10.194.178.52`
(plan B : `PC ──VPS:4242──► frps ══ frpc (téléphone) ──► rover`). Le téléphone est en CGNAT 4G :
l'entrée PC→téléphone est filtrée, d'où la vidéo en PUSH et le relais obligatoire pour l'entrée de commande.

Deux options évaluées :

---

## Option A — module 4G dédié sur le Pico W (SIM7600 / A7670)

### Câblage (UART obligatoire)
Le RP2040 est **USB device uniquement** : il ne peut PAS héberger le modem en USB.
Le modem se branche en **UART TTL** (le port USB du modem ne sert qu'au debug depuis un PC).

| Signal modem | Pico W | Commentaire |
|---|---|---|
| VBAT (3,7–4,4 V, typ 4,0 V) | **buck dédié 4,0 V / 3 A** alimenté par la 2S (6,4–8,4 V) | la LiPo 2S est TROP haute pour VBAT directement ; condo 1000 µF au plus près des broches VBAT |
| GND | GND | masse commune indispensable |
| TXD (modem) | **GP1** (UART0 RX) | |
| RXD (modem) | **GP0** (UART0 TX) | libre car `PICO_STDIO_USB=ON` (stdio USB, pas UART) |
| PWRKEY | GPIO (ex. GP14) | pulse 1 s pour power on/off ; évite les statoches |
| STATUS / PSM | GPIO ou LED | optionnel |
| Antenne | connecteur u.FL/IPEX | antenne 4G multibande obligatoire |

Alternative : UART1 sur GP8/GP9 si GP0/GP1 deviennent nécessaires. A7670E : même câblage
(LTE-M/NB-IoT + GNSS en option, footprint compatible famille A7).

### Consommation (batterie 2S du rover)
| Mode | SIM7600E-H | A7670E |
|---|---|---|
| veille PSM/eDRX | ~0,8–3 mA | ~0,5–1 mA |
| idle connecté | ~10–20 mA | ~5–10 mA |
| TX données | 150–400 mA | 100–300 mA |
| **pic burst** | **~2 A** | ~0,5–1 A |

→ alim modem **3 A min recommandé** (SIM7600) + 1000 µF ; sur la 2S du rover, l'autonomie
en 4G actif est divisée par ~3 à 5. Le A7670 est nettement plus sobre.

### Intégration logicielle (le vrai coût)
Deux voies :

1. **Pile TCP interne du modem** (`AT+NETOPEN` / `AT+CIPOPEN` / `AT+CIPSEND`) :
   - ✅ pas de lwIP PPP, flash préservée, modem gère le CGNAT/routeur.
   - ❌ le protocole binaire OTA (`flashs <len> <sig>`), TLS 4243, et l'uniformité
     TCP 4242/BLE/HTTP sont à réimplémenter sur ce canal ; mbedTLS/Ed25519 déjà embarqués
     restent utilisables côté Pico si le modem ne fait que transporter.
2. **PPP vers lwIP** (`AT+CGDCONT` + `CGPADDR`, lwIP `pppapi`) :
   - ✅ pile réseau unique, tout le protocole (auth, OTA signée, HTTP) inchangé.
   - ❌ lwIP PPP + driver ≈ **+30–60 Ko de flash** : build actuel 493 704 o pour une limite
     `SLOT_B_MAX` = 520 192 o → **marge ~26 Ko, INSUFFISANTE** en build A (BLE ON).
     En build B (`ROVER_BLE=OFF`, 434 224 o) la marge passe à ~86 Ko → faisable.

### CGNAT 4G
En 4G "classique", l'IP est privée opérateur : **les connexions entrantes sont bloquées**.
→ Il faut QUAND MÊME un relais (client frp en C sur le modem, ou WireGuard minimal ;
Tailscale est impossible sur Pico — c'est un binaire Linux), **sauf** avec une
**SIM à IP publique** (option opérateur, coût récurrent ~5–20 €/mois selon le FAI).

### Coût total A
Module 15–40 € + antenne + buck 3 A + SIM data 2–10 €/mois (+ IP publique si on veut
se passer du relais) + développement/tests (UART, PPP ou AT-TCP, alim, robustesse).

### Risques A
- Flash `SLOT_B_MAX` (voie PPP impossible en build BLE) · pins UART · alim (pics 2 A =
  brownout si buck sous-dimensionné) · nouveau point de panne matériel (PWRKEY, connectique,
  antenne) · CGNAT non résolu sans option coûteuse · tests matériels longs.

---

## Option B — fiabiliser le relais actuel (Tailscale / frp) ✅ RECOMMANDÉE

### Ce qui existe déjà (build 1415)
- Côté **rover** : reconnexion WiFi auto avec scan/join BSSID, fallback AP `RoverAP`,
  hard reset CYW43 (pulse WL_REG_ON) sans reboot, reboot si 60 s sans lien, stop à la perte
  du client, un seul client TCP, watchdog 8 s (`wifi.c`, `net.c`).
- Côté **PC/app** : reconnexion auto 1→5 s, keepalive ping 10 s, **aucune consigne moteur
  rejouée après reconnexion** (règle volontaire), profils `local`/`tailnet`/`relais`.
- Double relais : Tailscale (10–40 ms direct, 60–150 ms via DERP) + frp VPS (35–70 ms,
  déterministe, plan B).

### Ce que la Phase 1 ajoute (le « infinie » manquant)
- **Watchdog PC** `infra/pc/conn_watchdog.py` (PoC livré) : heartbeat `ping` toutes les
  10 s, déclaration de lien mort au-delà d'un timeout, **reconnexion agressive** backoff
  1 s → 30 s, infini (`--max-retry 0`), **file d'attente de commandes offline** (les
  commandes non dangereuses sont rejouées proprement à la reco ; les consignes moteur
  `move/mot/go/turn/play` sont **refusées** hors ligne et un `stop` est émis à chaque
  reconnexion — jamais de consigne rejouée), stats de dispo (uptime %).
- **Suite de tests** `tests_robustesse/test_robustesse.py` : perte WiFi, reconnexion auto,
  commandes pendant la perte (file ou échec propre), CGNAT/latence, mauvais token
  (pas de bruteforce), 3 cycles de perte, lockout batterie — 7/7 OK en simulation.
- Durcissements firmware de la même phase : bug N1 (garde `cyw43_up`), `bat_crit_v=6.4`,
  token par défaut placeholder.

### Points faibles B et mitigations
| Point faible | Mitigation |
|---|---|
| Dépendance au téléphone embarqué (batterie, hotspot) | téléphone en charge USB sur le rover ; frp VPS si téléphone HS ; watchdog PC + reco auto rover |
| DERP (relais Tailscale) si pair-à-pair échoue | latence 60–150 ms, toujours fonctionnel ; frp en plan B |
| Coupure WiFi rover | reco auto + hard reset CYW43 + reboot 60 s (déjà en firmware) |

### Coût B : 0 € matériel (VPS frp déjà en place, ~3–5 €/mois).

---

## Tableau comparatif

| Critère | A — 4G SIM7600/A7670 | B — relais fiabilisé (recommandé) |
|---|---|---|
| Coût matériel | 15–40 € + alim 3 A + antenne | 0 € |
| Coût récurrent | 2–10 €/mois (+ IP publique si on veut supprimer le relais) | VPS frp existant |
| Latence | 30–80 ms (4G) | 10–40 ms direct, 60–150 ms DERP, 35–70 ms frp |
| CGNAT / entrée bloquée | ❌ résolu seulement avec SIM IP publique (payant) | ✅ résolu par le relais (Tailscale/frp) |
| Disponibilité visée | bonne, mais nouveau point de panne HW | > 99 %/h avec watchdog + double relais + reco auto |
| Conso batterie rover | ÷3 à ÷5 en 4G actif | inchangée |
| Risque build (flash) | ❌ PPP +30–60 Ko > marge SLOT_B_MAX (build BLE) | ✅ aucun (493 704 o < 520 192 o) |
| Délai | semaines (hard + soft + tests) | jours (déjà livré dans cette phase) |
| Complexité | haute (UART, alim, PPP/AT, relais quand même) | faible (logiciel PC existant) |

## ✅ Recommandation

**Option B maintenant (Phase 1).** Elle atteint le critère de sortie « rover joignable H24
sans intervention manuelle » avec 0 € de matériel et **zéro risque sur le build** (marge flash
conservée), grâce au watchdog PC (heartbeat + reconnexion agressive + file offline sûre),
à la double voie Tailscale/frp, et aux durcissements firmware de la phase (N1, batterie, token).

**Option A en piste Phase 4+**, uniquement si le téléphone-relais devient le maillon faible :
- préférer une **SIM à IP publique** (supprime le relais, pas de client VPN embarqué), ou
- à défaut, modem en **voie AT-TCP** (pas PPP) pour rester sous `SLOT_B_MAX`, ou build
  `ROVER_BLE=OFF` pour gagner ~86 Ko et tenter PPP.
À chiffrer (conso 2 A, coût SIM) avant toute décision matérielle.

## PoC livré
- `infra/pc/conn_watchdog.py` — démo hors ligne : `py infra\pc\conn_watchdog.py --simulate --sim-drop 2:5 --cmd "status" --cmd-delay 4 --cmd "move 30 0 0" --cmd-delay 5 --duration 20`
- `tests_robustesse/test_robustesse.py` — 7/7 tests OK en simulation (voir PHASE1_RAPPORT.md).
