<<<<<<< HEAD
# ðŸ›°ï¸ SCHEMA_INTERFACE.md â€” Interface finale Â« Astra-Rover Command Deck Â»

> Conception from scratch (feuille blanche) de l'interface de commande du projet Astra-Rover.
> Couvre la roadmap Phases 1â€“4 + idÃ©es originales. Aucun code existant n'a Ã©tÃ© repris comme base.
> Maquette interactive associÃ©e : [`mockup_interface.html`](mockup_interface.html) (ouvrir dans un navigateur).
>
> MatÃ©riel cible : Raspberry Pi Pico W + roues mecanum + IMU MPU-6050 + ultrason SRF05 sur servo +
> camÃ©ra (tÃ©lÃ©phone embarquÃ©, flux MJPEG push/pull). Canaux : TCP 4242 / TLS 4243 / HTTP 8080 / BLE NUS / USB CDC.
> Pilotable depuis **PC (desktop)**, **mobile (Android, aussi Â« tÃªte du robot Â»)** et **web (navigateur)**.

---

## 0. ðŸ“Œ Changements v2 â€” intÃ©gration roadmap objectifs #12â€“#19

| Ajout (roadmap) | OÃ¹ dans ce schÃ©ma |
|---|---|
| â­ **#13 Jumeau numÃ©rique 3D temps rÃ©el** (objectif principal, supersede #6) | Nouvel Ã©cran **PC-7 Â« ðŸ¥½ Jumeau 3D Â»** : viewer Three.js avec environnement reconstruit en live (nuage de points > 10 000 pts, latence < 500 ms) + **modÃ¨le 3D du rover animÃ©** (position/orientation, tourelle, roues qui tournent) + bascule 2D/3D dans PC-2 |
| #14 **Commande vocale** (micro tÃ©lÃ©phone) | Bouton ðŸŽ™ï¸ + affichage de la commande reconnue dans **M-5 (mobile)** et mode Â« Vocal Â» de PC-1 |
| #15 **Ã‰vitement d'obstacle prÃ©dictif** | **Trajectoire prÃ©vue + zone de freinage anticipÃ©e** dessinÃ©es sur la mini-carte/radar de PC-1, la carte PC-2 et le jumeau 3D (arrÃªt Ã  > 40 cm au lieu de 25 cm, KPI) |
| #16 **Manette Bluetooth** (PS4/Xbox) | **Indicateur manette** (icÃ´ne ðŸŽ® + axes sticks live) dans PC-1 ; mode Â« Manette Â» du sÃ©lecteur (dÃ©jÃ  prÃ©vu) |
| #17 **Multirover via BLE** | Nouvel Ã©cran **PC-8 Â« ðŸ‘¥ Flotte Â»** : liste des rovers voisins (nom, distance BLE, batterie, mission en cours), positions sur une carte flotte, alertes Ã©changÃ©es roverâ†”rover |
| #18 **Geste de la main** (MediaPipe) | Nouvel onglet **M-5 Â« âœ‹ Gestes Â»** (mobile) : vue camÃ©ra + squelette de la main (21 landmarks) + geste reconnu affichÃ© ; overlay aussi dispo en mode spectateur sur PC-1 |
| #19 **Patrouille / tour de garde** | Type de mission **Patrouille** dans l'Ã©diteur PC-3 + tuile M-3 : circuit de waypoints en boucle, scan radar Ã  chaque arrÃªt, **alerte mouvement** (diffÃ©rence d'images) â†’ notification opÃ©rateur |
| #12 Radar Â« radar-like Â» + alerte sonore | Module RADAR dÃ©jÃ  intÃ©grÃ© en v1.1 (Â§3.1b) : balayage 180Â° avec traÃ®nÃ©e (afterglow), seuil 25 cm ; l'alerte sonore Â« ronronnement Â» buzzer est pilotÃ©e par le firmware (`alerts.c`, tÃ¢che 3.6) |

---

## 1. ðŸŽ¨ Philosophie de design â€” 5 principes directeurs

| # | Principe | Ce que Ã§a veut dire concrÃ¨tement |
|---|---|---|
| P1 | **Â« Safety glanceable Â»** (DJI / cockpit avion) | Le bouton **STOP** est toujours visible, toujours Ã  la mÃªme place, assez grand pour un pouce ou un clic approximatif. Les Ã©tats critiques (LOCKOUT, obstacle, batterie critique) sont lisibles en un coup d'Å“il : codes couleur + bandeau, jamais uniquement du texte. |
| P2 | **Â« Un Ã©cran = un job Â»** (Tesla OS) | Pas de modales qui cachent la vidÃ©o. Navigation par onglets persistants : **Cockpit / Carte / Missions / DonnÃ©es / Robot / RÃ©glages**. On ne change jamais de Â« piÃ¨ce Â», on change d'Ã©cran. |
| P3 | **Â« La vidÃ©o FPV est le hÃ©ros Â»** | Sur PC, le flux camÃ©ra occupe le centre de l'Ã©cran en permanence ; toute la tÃ©lÃ©mÃ©trie (jauges, carte, console) flotte **autour** en panneaux, jamais Ã  la place. HUD incrustÃ© dans la vidÃ©o (rÃ©ticule, vitesse, distance obstacle). |
| P4 | **Â« Autonomie avec une laisse Â»** (NASA JPL / rovers martiens) | Les modes autonomes (exploration, retour base, suivi) affichent toujours ce que le rover Â« voit et dÃ©cide Â» (carte, plan, prochaine action) + un bouton **Â« Reprendre en manuel Â»** instantanÃ©. L'opÃ©rateur n'est jamais aveugle. |
| P5 | **Â« MÃªme langage sur toutes les surfaces Â»** | PC = cockpit de supervision complet ; Mobile = tÃªte rÃ©active + tÃ©lÃ©commande ; Web = accÃ¨s rapide invitÃ©. MÃªme vocabulaire, mÃªmes couleurs, mÃªmes gestes (STOP rouge en bas, jauges identiques), adaptÃ©s Ã  la taille de l'Ã©cran. |

### ðŸŽ¨ Design tokens (communs PC / Mobile / Web)

| Token | Valeur | Usage |
|---|---|---|
| Fond principal | `#0B0F14` (ardoise trÃ¨s sombre) | toutes les surfaces |
| Fond panneau | `#121822` + bordure `#1F2937` | cartes, panneaux |
| Accent / OK | `#4ADE80` (vert) | connectÃ©, nominal, mode actif |
| Info | `#38BDF8` (bleu) | donnÃ©es neutres, liens, vidÃ©o |
| Warning | `#FACC15` (ambre) | batterie < 6,8 V, RSSI faible, obstacle proche |
| Danger / STOP | `#F87171` (rouge) | lockout, e-stop, batterie critique, perte lien |
| Texte | `#E5E7EB` / secondaire `#9CA3AF` | â€” |
| Police donnÃ©es | monospace (chiffres stables, ex: `JetBrains Mono`, `Consolas`) | tÃ©lÃ©mÃ©trie, console |
| Police UI | sans-serif systÃ¨me (`Segoe UI`, `Roboto`, `SF Pro`) | titres, boutons |
| Rayon coins | 10 px panneaux, 999 px pilules/boutons | â€” |
| Grille | espacement 8 px, padding panneaux 12â€“16 px | â€” |

**RÃ¨gles d'interaction globales**
- Toute action Ã  risque (OTA, reboot, bootloader, effacer macros/blackbox) = **double confirmation** + champ Ã  cocher Â« je comprends Â» (rÃ¨gle de sÃ©curitÃ© projet Â§3).
- **Aucune consigne moteur n'est jamais rejouÃ©e automatiquement** aprÃ¨s reconnexion (comportement volontaire du firmware) : l'UI affiche Â« Lien rÃ©tabli â€” reprise manuelle requise Â».
- Raccourci universel **ESPACE = STOP** (PC), bouton STOP fixe (toutes surfaces), **BOOTSEL > 2 s = e-stop** cÃ´tÃ© rover (inchangÃ©).
- Dead-man : l'UI envoie `stop` au relÃ¢chÃ© des touches/joystick, Ã  la perte de focus de la fenÃªtre, et Ã  la dÃ©connexion.

---

## 2. ðŸ§­ Architecture de navigation complÃ¨te

### 2.1 PC â€” Desktop Â« Command Deck Â» (fenÃªtre plein Ã©cran, 6 Ã©crans + Ã©cran de connexion)

```
â”Œâ”€ Astra-Rover Command Deck â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ [Connexion PC-0]  [ðŸ–¥ï¸ Cockpit PC-1] [ðŸ—ºï¸ Carte PC-2] [ðŸš€ Missions PC-3]â”‚
â”‚                  [ðŸ“Š DonnÃ©es PC-4] [ðŸ¤– Robot PC-5] [âš™ï¸ RÃ©glages PC-6]â”‚
â”‚                  [ðŸ¥½ Jumeau 3D PC-7] [ðŸ‘¥ Flotte PC-8]                 â”‚
â”‚  barre d'Ã©tat : â— connectÃ© 10.194.178.52 Â· RTT 23 ms Â· canal TCP 4242 Â· [STOP â– ]
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

| Ã‰cran | RÃ´le |
|---|---|
| **PC-0 Connexion** | Profils (local / Tailscale / relais VPS frp), token, test de lien (RTT, gigue), preflight automatique, dÃ©couverte `astra-rover.local` (mDNS), QR-code pour appairer le mobile. |
| **PC-1 Cockpit** | Conduite manuelle FPV + supervision temps rÃ©el (Ã©cran principal, voir Â§3.1). |
| **PC-2 Carte & Navigation** | Carte 2D (odomÃ©trie + scan) plein Ã©cran, radar polar, couche 3D, waypoints, base, gÃ©o-fence, traces. |
| **PC-3 Missions** | BibliothÃ¨que de missions, Ã©diteur de mission, supervision live d'une mission en cours, **replay** de mission. |
| **PC-4 DonnÃ©es & TÃ©lÃ©mÃ©trie** | Graphiques temps rÃ©el (vitesse, conso, RSSI, tilt, tempÃ©rature), historique de session, blackbox, export CSV. |
| **PC-5 Robot, Firmware & SystÃ¨me** | Visage du robot (aperÃ§u + personnalisation), macros, OTA signÃ©e, config firmware (`set`/`get`), canaux actifs, console texte brute, logs. |
| **PC-6 RÃ©glages** | ThÃ¨me, raccourcis clavier, manette, commande vocale, unitÃ©s, langue, profils sonores du visage, mode nuit, partage spectateur. |
| **PC-7 ðŸ¥½ Jumeau 3D** | Viewer 3D temps rÃ©el (Three.js) : environnement reconstruit live + rover 3D animÃ©. **Objectif principal #13.** |
| **PC-8 ðŸ‘¥ Flotte** | Multirover BLE (#17) : rovers voisins, carte flotte, alertes roverâ†”rover, prise de contrÃ´le Ã  distance. |

### 2.2 Mobile â€” App Android (5 onglets, barre du bas)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚  ðŸ¤– Visage M-0           â”‚  â† plein Ã©cran paysage, tÃªte rÃ©active
â”‚  ðŸŽ® Conduite M-1         â”‚  â† joysticks + mini vidÃ©o + STOP
â”‚  ðŸ—ºï¸ Carte M-2            â”‚  â† mini-carte + actions rapides
â”‚  ðŸš€ Missions M-3         â”‚  â† 4 gros boutons : Explorer / Retour base / Suivre / Patrouiller
â”‚  âš™ï¸ RÃ©glages M-4         â”‚  â† connexion (IP+token), push vidÃ©o, rÃ©glages visage
â”‚  âœ‹ Gestes/Vocal M-5      â”‚  â† camÃ©ra + squelette main (MediaPipe) + ðŸŽ™ï¸ vocal
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

### 2.3 Web â€” Webapp navigateur (GitHub Pages, 3 vues, aucune installation)

```
Nav: [ðŸŽ® Pilotage W-1] [ðŸ—ºï¸ Carte W-2] [ðŸ“œ Historique W-3]
```

- **W-1 Pilotage** : joystick virtuel + STOP + slider vitesse + vidÃ©o MJPEG + bandeau tÃ©lÃ©mÃ©trie (bat/RSSI/lockout) â€” accessible invitÃ©, token en `localStorage`.
- **W-2 Carte** : mini-carte 2D + pose + scan radar + bouton Â« DÃ©finir base ici Â».
- **W-3 Historique** : historique de la session courante (commandes envoyÃ©es, alertes, durÃ©e) + lien Â« copier le lien spectateur Â».
- **Non disponibles sur Web** (rÃ©servÃ© PC natif) : OTA, flash, blackbox, macros flash, configuration WiFi â€” pour des raisons de sÃ©curitÃ©.

### 2.4 Correspondance surfaces

| CapacitÃ© | PC | Mobile | Web |
|---|---|---|---|
| Conduite manuelle (clavier / joystick / manette) | âœ… | âœ… | âœ… |
| VidÃ©o FPV | âœ… hÃ©ros | âœ… mini | âœ… |
| Carte 2D/3D, waypoints | âœ… | âœ… (2D) | âœ… (2D mini) |
| Missions autonome (explore/home/track/patrol) | âœ… crÃ©ation + supervision | âœ… lancement rapide | âœ… lancement rapide (boutons) |
| DonnÃ©es graphiques, export CSV, blackbox | âœ… | âŒ (rÃ©sumÃ©) | âŒ (session courante) |
| Macros, OTA, config firmware, console | âœ… | âš ï¸ macros only | âŒ |
| Visage robot plein Ã©cran | âœ… aperÃ§u | âœ… hÃ©ros | âŒ |
| Commande vocale | âœ… | âœ… | âŒ |
| Manette (gamepad) | âœ… (+ indicateur axes) | âŒ | âŒ |
| Jumeau 3D / viewer Three.js | âœ… PC-7 | aperÃ§u | 3D light | âœ… via flux SLAM |
| Flotte multirover BLE | âœ… PC-8 | liste compacte | lecture | âœ… BLE mesh |
| Gestes main / vocal | overlay spectateur | âœ… M-5 | âŒ | â€” |

---

## 3. ðŸ–¥ï¸ Ã‰crans dÃ©taillÃ©s â€” PC Desktop

### 3.1 PC-1 â€” COCKPIT (Ã©cran principal, conduite manuelle FPV)

Wireframe :

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ â— CONNECTÃ‰ 10.194.178.52 Â· tailnet Â· RTT 23 ms Â· canal TCP 4242          â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚
â”‚ â”‚ JAUGES   â”‚ â”‚                                      â”‚ â”‚ MINI-CARTE    â”‚  â”‚
â”‚ â”‚ â—‰ Bat    â”‚ â”‚        FLUX VIDÃ‰O FPV (MJPEG)       â”‚ â”‚  â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚  â”‚
â”‚ â”‚ ðŸ“¶ RSSI  â”‚ â”‚   â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”   â”‚ â”‚  â”‚rover â–²  â”‚  â”‚  â”‚
â”‚ â”‚ â± RTT    â”‚ â”‚   â”‚  âœ› rÃ©ticule   REC â— 15 fps      â”‚   â”‚ â”‚  â”‚  Â· Â· â”‚  â”‚  â”‚
â”‚ â”‚ ðŸŒ¡ Temp   â”‚ â”‚   â”‚  v=0,42 m/s  dist=38 cm  cap 127Â°â”‚   â”‚ â”‚  â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚  â”‚
â”‚ â”‚ ðŸ“ Tilt   â”‚ â”‚   â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜   â”‚ â”‚  BASE â˜…       â”‚  â”‚
â”‚ â”‚ ðŸ”‹ conso  â”‚ â”‚                                      â”‚ â”‚               â”‚  â”‚
â”‚ â”‚ â³ ETA 1h24â”‚ â”‚  [ZQSD] hint clavier + manette     â”‚ â”‚ RADAR â—       â”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚  â—‹25cm Â·Â· 38cmâ”‚  â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”‚ CONSOLE       â”‚  â”‚
â”‚ â”‚ [Manuel ZQSD] [Manette] [Vocal]   vitesse â–“â–“â–“â–‘ 28%  â”‚ â”‚ > tl â€¦        â”‚  â”‚
â”‚ â”‚                                    [â–  STOP â– ]  â£    â”‚ â”‚ > err obstacleâ”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚ > warn batâ€¦   â”‚  â”‚
â”‚                                                          â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets :

| # | Widget | Fonction | DonnÃ©e affichÃ©e | Source |
|---|---|---|---|---|
| 1 | Flux vidÃ©o FPV (centre) | Pilotage immersif | MJPEG push `:9090` ou pull `:8081` | camÃ©ra tÃ©lÃ©phone |
| 2 | HUD incrustÃ© sur vidÃ©o | Infos de conduite sans quitter la vidÃ©o | rÃ©ticule, vitesse estimÃ©e, distance ultrason, cap, fps, REC | `telemetry` + `dist` + `odo` |
| 3 | Jauge batterie (anneau) | Surveiller l'autonomie | `bat` V + % estimÃ© 2S (6,0â€“8,4 V) + conso W | `status`/`tl vbat` |
| 4 | Jauge RSSI | QualitÃ© lien WiFi/4G | dBm + barre + type de lien (direct/DERP) | `status rssi` |
| 5 | Jauge RTT / latence | SensibilitÃ© des commandes | ms + gigue | ping keepalive 10 s |
| 6 | TempÃ©rature | SantÃ© du Pico W | Â°C | `status temp_c` |
| 7 | Jauge tilt (inclinomÃ¨tre) | DÃ©tection renversement | Â° + pictogramme | `status tilt` / IMU |
| 8 | SÃ©lecteur de mode | Choisir le mode de pilotage | Manuel ZQSD / Manette / Vocal / Autonome | UI interne |
| 9 | Slider vitesse | Limiter la vitesse max | 15â€“40 % | `speed` |
| 10 | Mini-carte | Orientation spatiale | pose (x,y,cap) + base â˜… + obstacles rÃ©cents | `odo` + `scan` |
| 11 | Console Ã©vÃ©nements | Voir ce que dit le rover | lignes `tl`, `warn`, `err`, horodatÃ©es | flux tÃ©lÃ©mÃ©trie + rÃ©ponses |
| 12 | Bouton STOP gÃ©ant + ESPACE | ArrÃªt d'urgence immÃ©diat | envoie `stop` + coupe envoi `move` | `stop` |
| 13 | Bandeau LOCKOUT / obstacle | Alerte critique plein Ã©cran | Â« LOCKOUT â€” batterie critique Â» / Â« OBSTACLE < 25 cm Â» | `status lockout`, `err obstacle` |
| 14 | Indicateur dead-man | Voir que le rover nous Ã©coute | point vert Â« live Â» qui pulse Ã  chaque `pong` | keepalive |
| 15 | Indicateur canal actif | Savoir par quel canal on pilote | TCP / TLS / BLE / HTTP | config connexion |
| 16 | **Module RADAR** (panneau dÃ©diÃ© entre mini-carte et console) | Visualiser l'environnement proche en polaire, connectÃ© au capteur ultrason | balayage 180Â° du servo, 19 points `pt <angle> <cm>`, cercle seuil 25 cm, distance mini en gros | `scan` / `scan_start` (SRF05 + SG90) |
| 17 | **Module AUTONOMIE (ETA)** | Estimer le temps restant avant batterie vide | `ETA = Ã©nergie restante 2S / conso moyenne glissante` â†’ Â« 1 h 24 min Â», barre %, code couleur (vert > 45 %, ambre > 25 %, rouge sinon) + alerte Â« retour base conseillÃ© Â» | `tl vbat` + conso estimÃ©e (encodeurs/vitesse) |
| 18 | **Indicateur manette (#16)** | Voir la manette BT connectÃ©e et ses axes en live | icÃ´ne ðŸŽ® + nom (PS4/Xbox) + sticks LX/LY/RX + gÃ¢chette = vitesse | Gamepad API / `app/gamepad.py` â†’ `move` |
| 19 | **Trajectoire prÃ©vue + zone de freinage (#15)** | Ã‰vitement d'obstacle prÃ©dictif visuel | sur mini-carte + radar : vecteur vitesse du rover + cÃ´ne/zone de freinage anticipÃ©e (arrÃªt > 40 cm) | fusion `scan` continu + vision + vitesse â†’ `evite` |

### 3.1b ðŸ”Œ Module RADAR (connectÃ© Ã  l'ultrason) et ðŸ”‹ Module AUTONOMIE

**Module RADAR** â€” panneau dÃ©diÃ© du cockpit (colonne de droite, **entre la mini-carte et la console**) :
- Affichage **polaire 180Â°** (servo SG90 balaie le SRF05) : chaque point = `pt <angle> <cm>` reÃ§u de `scan` (19 points) ou `scan_start` en continu.
- Anneaux de portÃ©e 25 / 50 / 100 / 200 cm ; l'anneau **25 cm est rouge** (seuil anti-collision firmware : `err obstacle` si < 25 cm).
- Balayage animÃ© faÃ§on radar + **distance mini en lecture gÃ©ante** + point le plus proche clignotant si < 40 cm.
- Boutons : `scan` (one-shot) / `scan_start` / `scan_stop` ; la derniÃ¨re mesure alimente aussi le HUD vidÃ©o (`dist=38 cm`).
- Sur mobile (M-2) et web (W-2) : version compacte du mÃªme radar sous la mini-carte.

**Module AUTONOMIE (ETA batterie)** â€” jauge dans le cockpit (colonne jauges + pastille dans la barre du haut) :
- Calcul : `Ã©nergie restante = (Vbat âˆ’ 6,0 V) / (8,4 âˆ’ 6,0 V) Ã— capacitÃ© 2S` ; `ETA = Ã©nergie restante / conso moyenne glissante` (conso mesurÃ©e via `tl vbat` + vitesse/encodeurs, moyenne sur 60 s).
- Affichage : Â« â³ 1 h 24 min Â» + barre de pourcentage + couleur (vert/ambre/rouge) ; seuils d'alerte calÃ©s sur `bat_warn_v=6,8` / `bat_crit_v=6,4`.
- Alerte proactive (idÃ©e I4) : Â« âš  retour base conseillÃ© dans ~X min Â» quand l'ETA descend sous la durÃ©e estimÃ©e de la mission en cours (visible aussi dans PC-3 Missions : Â« batterie prÃ©vue fin 7,1 V Â»).
- Mobile M-0 : ETA dans le bandeau d'Ã©tat du visage ; Web W-1 : dans le bandeau tÃ©lÃ©mÃ©trie.

### 3.2 PC-2 â€” CARTE & NAVIGATION (2D plein Ã©cran + couche 3D)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ—ºï¸ Carte   [2D | 3D | Scan brut]   Ã©chelle â–“â–‘ 1 px = 5 cm      â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”‚
â”‚ â”‚                                      â”‚ â”‚ Waypoints          â”‚ â”‚
â”‚ â”‚   grille SLAM/odomÃ©trie             â”‚ â”‚  â˜… BASE (0,0)      â”‚ â”‚
â”‚ â”‚        â–² rover (pose odo)           â”‚ â”‚  â‘  (1,2 m) â‘¡ (3,0) â”‚ â”‚
â”‚ â”‚   Â· Â· scan ultrason 19 pts (radar)  â”‚ â”‚  [ï¼‹ Ajouter]       â”‚ â”‚
â”‚ â”‚   â–‘ zone explorÃ©e (exploration)     â”‚ â”‚  ðŸš§ gÃ©o-fence      â”‚ â”‚
â”‚ â”‚   â”€â”€ trajectoire mission en cours   â”‚ â”‚                    â”‚ â”‚
â”‚ â”‚                                      â”‚ â”‚ [DÃ©finir base ici]â”‚ â”‚
â”‚ â”‚                                      â”‚ â”‚ [Tracer zone interdite]â”‚ â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚ [Envoyer waypoints]â”‚ â”‚
â”‚  couches: â˜‘ obstacles â˜‘ scan â˜‘ trace â˜‘  â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚
â”‚  [Centrer sur rover] [Exporter PNG/GeoJSON]                        â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : carte 2D canvas (pose `odo`, scan `pt <angle> <cm>` en radar polar autour du rover, grille occupancy SLAM lÃ©ger Phase 3) Â· **vue 3D** (point cloud / voxels Phase 3.1, camÃ©ra orbitale) Â· panneau waypoints (clic carte = ajout, drag = dÃ©placer, envoi au rover) Â· bouton Â« DÃ©finir base Â» (mÃ©morise la pose courante pour `home`) Â· gÃ©o-fence (polygone interdit, le rover ralentit/contourne) Â· export PNG/GeoJSON Â· couches commutables Â· zoom/Ã©chelle Â· Â« centrer sur rover Â».

### 3.3 PC-3 â€” MISSIONS (bibliothÃ¨que + Ã©diteur + supervision + replay)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸš€ Missions   [BibliothÃ¨que] [Ã‰diteur] [En cours] [Replay]    â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚
â”‚ â”‚ ðŸ“‹ BibliothÃ¨queâ”‚â”‚  MISSION EN COURS        â”‚ â”‚ Prochaine   â”‚  â”‚
â”‚ â”‚ â€¢ Exploration â”‚â”‚  EXPLORATION â€” Zone salon â”‚ â”‚ action      â”‚  â”‚
â”‚ â”‚ â€¢ Patrouille  â”‚â”‚  â–“â–“â–“â–“â–“â–“â–‘â–‘â–‘â–‘ 62 %         â”‚ â”‚ Â« tourner   â”‚  â”‚
â”‚ â”‚ â€¢ Retour base â”‚â”‚  surface: 7,3 mÂ² Â· durÃ©e â”‚ â”‚  Ã  droite   â”‚  â”‚
â”‚ â”‚ â€¢ Suivi pers. â”‚â”‚  04:12 Â· obstacles: 0    â”‚ â”‚  90Â° Â»      â”‚  â”‚
â”‚ â”‚ â€¢ Waypoints   â”‚â”‚  batterie prÃ©vue fin:    â”‚ â”‚             â”‚  â”‚
â”‚ â”‚ [+ Nouvelle]  â”‚â”‚  7,1 V â†’ âš  retour conseillÃ©â”‚â”‚ Carte live â”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜â”‚  [â¸ Pause] [â–¶ Reprendre]  â”‚ â”‚ mini + log  â”‚  â”‚
â”‚                  â”‚  [âŒ‚ Retour base] [â–  STOP] â”‚ â”‚             â”‚  â”‚
â”‚                  â”‚  [ðŸ‘ Reprendre en manuel] â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚
â”‚                  â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜                  â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : bibliothÃ¨que de missions (prÃ©dÃ©finies + personnalisÃ©es, sauvegardÃ©es) Â· Ã©diteur (type : exploration boustrophedon / **patrouille = tour de garde (#19) : waypoints en boucle, scan radar Ã  chaque arrÃªt, alerte mouvement par diffÃ©rence d'images vidÃ©o â†’ notification opÃ©rateur** / suivi de personne / waypoints / retour base ; paramÃ¨tres : vitesse, rayon de sÃ©curitÃ© obstacle, durÃ©e max, zone, dÃ©clencheur horaire, nombre de tours) Â· panneau Â« en cours Â» (progression %, surface couverte, durÃ©e, obstacles Ã©vitÃ©s, **estimation batterie restante**, prochaine action prÃ©vue lisible, log de dÃ©cision) Â· boutons Pause / Reprendre / Retour base / **Reprendre en manuel** (takeover instantanÃ©, principe P4) / STOP Â· **replay** : rejouer une mission enregistrÃ©e (blackbox + odomÃ©trie + scan) sur la carte, avec timeline scrubber, vitesse de replay, vue 3D.

### 3.4 PC-4 â€” DONNÃ‰ES & TÃ‰LÃ‰MÃ‰TRIE

Widgets : graphiques temps rÃ©el scrollants (vitesse 4 roues, vx/vy/w consigne, batterie V + conso, RSSI, RTT, tempÃ©rature, tilt, distance ultrason) Â· plage temporelle (live / 1 min / session) Â· curseur de lecture sur l'historique Â· **export CSV** (comme `client_pc.py --csv`) Â· **blackbox** (liste des enregistrements flash, `log dump`, lecture, effacement avec double confirmation) Â· statistiques de session (distance parcourue, vitesse max/moyenne, Ã©vÃ©nements obstacle, uptime) Â· alertes reÃ§ues (`warn bat_low`, `warn tilt`, `warn stall`).

### 3.5 PC-5 â€” ROBOT, FIRMWARE & SYSTÃˆME

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ¤– Robot   [Visage] [Macros] [Firmware OTA] [Canaux] [Console] â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚
â”‚ â”‚ aperÃ§u  â”‚ â”‚  Onglet actif selon sous-menu :              â”‚  â”‚
â”‚ â”‚ visage  â”‚ â”‚  â€¢ Visage : aperÃ§u FaceView + thÃ¨mes + Ã©tats â”‚  â”‚
â”‚ â”‚ (mini)  â”‚ â”‚  â€¢ Macros : liste, rec/play, save/load flash â”‚  â”‚
â”‚ â”‚ Ã©tat:   â”‚ â”‚  â€¢ OTA : build courant (diag), envoyer UF2   â”‚  â”‚
â”‚ â”‚ HAPPY ðŸ˜Šâ”‚ â”‚    signÃ© (flashs), barre progression,       â”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚    double confirmation + avertissement bat   â”‚  â”‚
â”‚             â”‚  â€¢ Canaux : TCP/TLS/BLE/HTTP/USB actifs, clientsâ”‚  â”‚
â”‚             â”‚  â€¢ Console : terminal texte brut (auth, commandes)â”‚ â”‚
â”‚             â”‚  â€¢ Config : set/get, conf save, wifi list, token â”‚  â”‚
â”‚             â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

### 3.6 PC-0 â€” CONNEXION & PREFLIGHT

Profils de connexion (local `10.194.178.52`, tailnet `100.x`, relais VPS frp) Ã©ditables + test Â« Tester le lien Â» (`relay_check` : auth + RTT + gigue + verdict) Â· champ token (masquÃ©, env `ROVER_TOKEN` possible) Â· dÃ©couverte mDNS `astra-rover.local` Â· **preflight automatique** avant conduite : batterie > 6,8 V, lockout=0, vidÃ©o OK, ultrason OK, WiFi RSSI > -70, OTA slot OK (`diag`) â†’ checklist verte ou bloque le dÃ©part avec les points rouges Â· QR code Ã  scanner depuis le mobile pour appairer (IP + token) Â· historique des connexions.

### 3.7 PC-6 â€” RÃ‰GLAGES

ThÃ¨me (sombre/clair/haute visibilitÃ©) Â· raccourcis clavier personnalisables (ZQSD, Q/E, ESPACE, macros) Â· calibration manette (axes, deadzone, courbes) Â· commande vocale (liste des commandes reconnues, micro, test) Â· unitÃ©s (m/cm, Â°, km/h) Â· langue FR/EN Â· mode nuit automatique Â· profil sonore du visage (sons on/off) Â· lien spectateur (partage read-only) Â· Ã  propos / version app + firmware.

---

### 3.7 PC-7 â€” ðŸ¥½ JUMEAU NUMÃ‰RIQUE 3D temps rÃ©el (â­ objectif principal #13, supersede #6)

Wireframe :

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ¥½ Jumeau 3D   [Live | Replay]   camÃ©ra: [ðŸŒ Orbite|ðŸŽ¥ FPV|â¬†ï¸ Dessus]â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”   â”‚
â”‚ â”‚                                â”‚ â”‚ nuage live : 12 480 ptsâ”‚   â”‚
â”‚ â”‚   SCÃˆNE 3D (Three.js)          â”‚ â”‚ latence : 180 ms âœ…    â”‚   â”‚
â”‚ â”‚   Â· nuage de points/voxels     â”‚ â”‚ (< 500 ms, KPI #13)    â”‚   â”‚
â”‚ â”‚     environnement reconstruit  â”‚ â”‚ rover : x,y,cap        â”‚   â”‚
â”‚ â”‚   Â· rover 3D animÃ© : pose odo  â”‚ â”‚ roues c0..c3 (qui     â”‚   â”‚
â”‚ â”‚     + IMU, tourelle orientÃ©e,  â”‚ â”‚ tournent), tourelle    â”‚   â”‚
â”‚ â”‚     4 roues qui tournent       â”‚ â”‚ batterie, Ã©tat mission â”‚   â”‚
â”‚ â”‚   Â· base â˜…, waypoints, traj.   â”‚ â”‚ [Exporter frame GLB]   â”‚   â”‚
â”‚ â”‚   Â· zone de freinage (#15)     â”‚ â”‚ [Plein Ã©cran]          â”‚   â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜   â”‚
â”‚ glisser = orbite Â· molette = zoom Â· [Centrer sur le rover]      â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : viewer **Three.js** (point cloud/voxels live depuis camÃ©ra tÃ©lÃ©phone ou lidar 2D â€” module Open3D/viser, tÃ¢che 3.7) Â· **modÃ¨le 3D du rover animÃ©** : position/orientation depuis `odo` + IMU, tourelle selon `track`, roues selon vitesses encodeurs `tl c0..c3` Â· couches commutables (environnement, base â˜…, waypoints, trajectoire de mission, zone de freinage prÃ©dictive #15) Â· camÃ©ras Orbite / FPV (1Ê³áµ‰ personne derriÃ¨re le rover) / Dessus Â· mode **Live / Replay** (rejoue une mission depuis la blackbox en 3D, idÃ©e I3) Â· export de frame (GLB/PNG) Â· panneau stats (nb points, latence d'affichage, FPS du viewer).

### 3.8 PC-8 â€” ðŸ‘¥ FLOTTE MULTIROVER (BLE mesh, #17)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ‘¥ Flotte â€” 3 rovers dÃ©tectÃ©s en BLE        [ðŸ”„ Actualiser scan] â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”‚
â”‚ â”‚ ðŸ¤– ASTRA-1   â”‚ â”‚ ðŸ¤– ASTRA-2   â”‚ â”‚ ðŸ¤– ASTRA-3   â”‚ â”‚ ðŸ—ºï¸ Carte â”‚ â”‚
â”‚ â”‚ ðŸ“¶ 12 m      â”‚ â”‚ ðŸ“¶ 8 m       â”‚ â”‚ ðŸ“¶ 25 m      â”‚ â”‚ flotte   â”‚ â”‚
â”‚ â”‚ ðŸ”‹ 7,62 V    â”‚ â”‚ ðŸ”‹ 6,92 V âš   â”‚ â”‚ ðŸ”‹ 7,95 V    â”‚ â”‚ 3 rovers â”‚ â”‚
â”‚ â”‚ ðŸ›¡ï¸ patrouilleâ”‚ â”‚ â–  STOP       â”‚ â”‚ ðŸ§­ explorationâ”‚ â”‚ + base â˜… â”‚ â”‚
â”‚ â”‚ [ContrÃ´ler]  â”‚ â”‚ [ContrÃ´ler]  â”‚ â”‚ [ContrÃ´ler]  â”‚ â”‚          â”‚ â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚
â”‚ alertes reÃ§ues : ASTRA-2 Â« warn bat_low Â» Â· ASTRA-3 Â« evt mouvement Â»â”‚
â”‚ [ðŸ“¤ Diffuser ma carte Ã  la flotte] [ðŸš¨ Diffuser une alerte]        â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : liste des rovers voisins dÃ©tectÃ©s en BLE (nom, distance via RSSI BLE, batterie, Ã©tat/mission en cours, derniÃ¨re position reÃ§ue) Â· carte flotte (positions de tous les rovers + base â˜…, carte partagÃ©e) Â· **Ã©change roverâ†”rover** : positions, carte, alertes (protocole BLE mesh lÃ©ger, tÃ¢che 3.10 â€” le rover Ã©met ET reÃ§oit) Â· alertes reÃ§ues avec horodatage Â· actions : diffuser sa carte, diffuser une alerte, **prendre le contrÃ´le d'un rover** (ouvre un cockpit PC-1 connectÃ© Ã  ce rover) Â· KPI : â‰¥ 3 rovers, portÃ©e > 10 m.

---

## 4. ðŸ“± Ã‰crans dÃ©taillÃ©s â€” Mobile (Android)

### 4.1 M-0 â€” VISAGE (tÃªte du robot, plein Ã©cran paysage)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚  â”Œâ”€â”€â”€â”€â”€â”        â”Œâ”€â”€â”€â”€â”€â”      â”‚
â”‚  â”‚ â— â— â”‚  â† yeuxâ”‚qui suiventâ”‚ â”‚  Ã©tat : MOVING   ðŸš—
â”‚  â”‚  â—â— â”‚  le joystick +     â”‚  ðŸ”‹ 7,6 V  ðŸ“¶ -52   â”‚
â”‚  â””â”€â”€â”€â”€â”€â”˜  clignement       â”‚  [ðŸ˜Š Heureux] [ðŸ˜´ Veille]
â”‚     â—¡  â† bouche selon Ã©tat  â”‚  thÃ¨me: [NÃ©on] [RÃ©tro] [Minimal]
â”‚  (IDLE/HAPPY/MOVING/OBSTACLE/â”‚  [ðŸ”Š sons ON]       â”‚
â”‚   LOWBAT/ERROR/SLEEP/SCAN)   â”‚  [PUSH vidÃ©o â–¶]     â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : `FaceView` gÃ©ant (yeux qui suivent le joystick de conduite, clignement alÃ©atoire, bouche animÃ©e par Ã©tat â€” Phase 2.5 ajoute SLEEP/SCAN/MACRO) Â· bandeau d'Ã©tat (Ã©tat courant + batterie + RSSI) Â· boutons rapides : Ã©tat manuel, thÃ¨me du visage, sons, **PUSH vidÃ©o vers PC** Â· le visage rÃ©agit aussi aux alertes rover (OBSTACLE si `err obstacle`, LOWBAT si `warn bat_low`, ERROR si perte lien).

### 4.2 M-1 â€” CONDUITE

Deux joysticks (gauche = vx/vy dÃ©placement mecanum, droit = w rotation) envoyant `move` Ã  20 Hz + `stop` au relÃ¢chÃ© Â· mini fenÃªtre vidÃ©o MJPEG Â· **STOP gÃ©ant fixe** Â· slider vitesse 15â€“40 % Â· mode : Manuel / Autonome (boutons Exploration, Retour base, Suivre, Patrouiller en raccourci) Â· boussole cap.

### 4.3 M-2 â€” CARTE

Mini-carte 2D plein Ã©cran (pose, base â˜…, scan radar, trajectoire) Â· boutons : centrer, dÃ©finir base, lancer mission depuis la carte (toucher une zone = Â« explorer ici Â»).

### 4.4 M-3 â€” MISSIONS RAPIDES

4 grandes tuiles : **ðŸ§­ Exploration** Â· **âŒ‚ Retour base** Â· **ðŸ‘¤ Suivi de personne** Â· **ðŸ›¡ï¸ Patrouille** + Ã©tat de la mission en cours (progression, pause/reprendre, STOP). Un appui = confirmation puis lancement (principe P4 : supervision visible ensuite dans M-1/M-2).

### 4.5 M-4 â€” RÃ‰GLAGES & CONNEXION

IP rover + token + profil (local/tailnet) + test connexion Â· PUSH vidÃ©o (IP du PC :9090) Â· rÃ©glages visage (thÃ¨mes, sons, vitesse de clignement) Â· luminositÃ©, mode nuit Â· Ã  propos.

---

### 4.6 M-5 â€” âœ‹ GESTES (MediaPipe, #18) & ðŸŽ™ï¸ COMMANDE VOCALE (#14)

- **Vue gestes** : camÃ©ra du tÃ©lÃ©phone en plein Ã©cran + **overlay MediaPipe Hands** : squelette de la main (21 landmarks) dessinÃ© par-dessus la vidÃ©o + **geste reconnu affichÃ© en gros** (ðŸ‘† AVANCE â†’ `move 50 0 0`, âœ‹ STOP, ðŸ‘‰ DROITE, ðŸ¤™ SCAN) + banniÃ¨re de la commande envoyÃ©e au rover. Le visage (M-0) rÃ©agit (Ã©tat SCAN, HAPPYâ€¦).
- **Vocal** : bouton ðŸŽ™ï¸ (SpeechRecognizer hors-ligne Android, tÃ¢che 2.9) â†’ affichage de la **phrase reconnue** (Â« avance Â», Â« stop Â», Â« scan Â»â€¦) â†’ commande envoyÃ©e â†’ feedback visuel + TTS optionnel. KPI : > 90 % de reconnaissance, < 1 s voixâ†’commande.
- Sur PC : le mÃªme overlay gestes est disponible en mode spectateur sur la vidÃ©o de PC-1.

---

## 5. ðŸŒ Ã‰crans Web (navigateur)

- **W-1 Pilotage** : joystick unique (drag) â†’ `/move` 20 Hz, STOP gÃ©ant, slider vitesse `/speed`, vidÃ©o MJPEG `<img>`, bandeau `/status.json` Ã  2 Hz (bat < 6,4 V en rouge, RSSI, LOCKOUT avec auto-stop visuel).
- **W-2 Carte** : mini-carte canvas (pose + scan via `scan`), Â« DÃ©finir base ici Â».
- **W-3 Historique** : session courante (commandes, alertes, durÃ©e, distance) + bouton Â« Copier le lien spectateur Â» (URL read-only, sans token d'Ã©criture).

---

## 6. ðŸ” Flux utilisateur clÃ©s (step by step)

### F1 â€” Connexion & dÃ©part (PC)
1. Ouvrir Command Deck â†’ PC-0 â†’ choisir profil Â« tailnet Â» â†’ token â†’ **Tester le lien** (RTT/gigue OK).
2. Preflight auto : batterie, lockout, vidÃ©o, ultrason, RSSI â†’ checklist verte.
3. Bascule auto sur **PC-1 Cockpit** ; vidÃ©o FPV dÃ©marre (push :9090 ou pull :8081).
4. Choisir mode Â« Manuel ZQSD Â», rÃ©gler vitesse, conduire. ESPACE = STOP Ã  tout moment.

### F2 â€” Lancer une mission d'exploration autonome
1. PC-2 Carte â†’ tracer la zone Ã  explorer (polygone) ou choisir Â« piÃ¨ce entiÃ¨re Â».
2. PC-3 Missions â†’ Nouvelle mission â†’ type **Exploration** â†’ paramÃ¨tres (vitesse 20 %, marge obstacle 30 cm, durÃ©e max 10 min).
3. **Lancer** â†’ confirmation â†’ le rover passe en mode autonome, PC-1 Cockpit affiche la carte live + Â« prochaine action : avancer 1,2 m Â».
4. Supervision : progression %, surface couverte, alerte Â« retour base conseillÃ© Â» si batterie prÃ©vue < 6,8 V.
5. **Reprendre en manuel** Ã  tout moment (ZQSD) ou **STOP** ; fin de mission â†’ bilan + **replay** disponible dans PC-3.

### F3 â€” Retour Ã  la base
1. La base a Ã©tÃ© dÃ©finie au dÃ©part (PC-2 Â« DÃ©finir base ici Â» ou pose au boot).
2. Depuis n'importe quel Ã©cran : bouton **âŒ‚ Retour base** (PC-1 raccourci clavier, M-3 tuile, W-1 bouton) â†’ confirmation.
3. Le rover navigue vers â˜… avec Ã©vitement d'obstacles (scan ultrason) ; carte live montre le cap vers la base ; arrivÃ©e â†’ Â« Base atteinte Â» + rover Ã  l'arrÃªt.

### F4 â€” Suivi de personne
1. PC-1 ou M-3 : activer **ðŸ‘¤ Suivi** â†’ la dÃ©tection (YOLOv8-nano sur le tÃ©lÃ©phone, Phase 3.2) envoie les coordonnÃ©es de la cible.
2. Le rover oriente la camÃ©ra/tourelle (`track <x,y>`) et maintient la distance 1â€“3 m.
3. Indicateur de lock (vert/rouge) + compteur de pertes ; Â« Perdre la cible 5 s Â» â†’ rover s'arrÃªte et scanne.

### F5 â€” ArrÃªt d'urgence / incident
- **Manuel** : ESPACE / STOP / BOOTSEL > 2 s cÃ´tÃ© rover.
- **Auto** : obstacle < 25 cm â†’ `err obstacle` + arrÃªt ; batterie < 6,4 V â†’ `warn bat_crit` + stop + lockout ; tilt > seuil â†’ `warn tilt`.
- L'UI : bandeau rouge + visage ERROR + **clip incident auto** (30 s de vidÃ©o + blackbox marquÃ©es, idÃ©e I8) + le rover reste verrouillÃ© tant que lockout=1.

### F6 â€” Mise Ã  jour firmware (OTA signÃ©e)
1. PC-5 â†’ Firmware â†’ vÃ©rifier `diag` (slot B libre, ota_code=0).
2. Choisir UF2 signÃ© â†’ avertissement batterie > 6,4 V obligatoire â†’ **double confirmation** â†’ `flashs <len> <sig>`.
3. Barre de progression (hash SHA-512 pass 1, puis Ã©criture slot B, vÃ©rif CRC avant erase) â†’ `reboot` (double confirmation) â†’ reconnexion auto â†’ PC-0 preflight re-vÃ©rifie.

### F7 â€” Macro
1. PC-5 â†’ Macros â†’ **â— Rec** (nom) â†’ conduire la sÃ©quence (`go 1`, `turn 90`, `scan`â€¦) â†’ **â–  Stop rec**.
2. Tester avec **â–¶ Play** ; sauvegarder en flash (`macro save`) ; rejouer depuis PC-1 (raccourci clavier) ou M-3.

---

## 7. ðŸ§© Tableau rÃ©capitulatif â€” fonctionnalitÃ© â†’ Ã©cran â†’ plateforme

| FonctionnalitÃ© (roadmap) | Ã‰cran PC | Mobile | Web | Source firmware |
|---|---|---|---|---|
| Connexion 4G / Tailscale / relais VPS, reconnexion auto (Ph.1) | PC-0 | M-4 | W-1 (config) | profils connexion + keepalive 10 s |
| Preflight automatique | PC-0 | M-4 | â€” | `status`, `diag`, `dist` |
| VidÃ©o FPV MJPEG push/pull (Ph.1) | PC-1 (hÃ©ros), PC-3 (mini) | M-1 (mini), M-0 (push) | W-1 | :9090 push / :8081 pull |
| Conduite mecanum ZQSD / joystick / manette (Ph.1) | PC-1 | M-1 | W-1 | `move` 20 Hz + `stop` |
| Slider vitesse 15â€“40 % | PC-1 | M-1 | W-1 | `speed` |
| ArrÃªt d'urgence (ESPACE, STOP, BOOTSEL, dead-man) | PC-1 (partout via barre) | M-1, M-0 | W-1 | `stop`, e-stop HW |
| Anti-collision ultrason < 25 cm (Ph.1) | PC-1 (bandeau + HUD distance) | M-1 | W-1 | `err obstacle` |
| TÃ©lÃ©mÃ©trie 50 ms (IMU, encodeurs, bat, temp) | PC-1 jauges, PC-4 graphes | M-0 bandeau | W-1 bandeau | `telemetry 1` |
| Jauge batterie + seuils warn/crit 2S (Ph.1, 4.5) | PC-1, PC-0 preflight | M-0, M-1 | W-1 | `status bat`, `warn bat_*` |
| RSSI / RTT / canal actif | PC-1, PC-0 | M-0, M-4 | W-1 | `status rssi` + ping |
| OdomÃ©trie + `go`/`turn` boucle fermÃ©e (Ph.1) | PC-2 (pose), PC-4 | M-2 | W-2 | `odo`, `go`, `turn` |
| Scan ultrason 19 points â†’ radar polar (Ph.2) | PC-2, PC-1 mini-carte | M-2 | W-2 | `scan` â†’ `pt` |
| **Module RADAR dÃ©diÃ©** (entre console et carte, cockpit) | PC-1 panneau radar | M-2 (compact) | W-2 (compact) | `scan` / `scan_start`, seuil 25 cm |
| **Module AUTONOMIE** : ETA batterie (conso glissante) + alerte retour base | PC-1 jauge + pastille, PC-3 mission | M-0 bandeau, M-1 | W-1 bandeau | `tl vbat` + `bat_warn_v`/`bat_crit_v` |
| Carte 2D SLAM (Ph.2/3) | PC-2 | M-2 | W-2 | odo + scan |
| Carte / monde 3D (Ph.3.1) | PC-2 vue 3D, PC-3 replay 3D | â€” | â€” | SLAM camÃ©ra (Ã  implÃ©menter) |
| Exploration autonome (Ph.3.3) | PC-3, PC-2 | M-3, M-2 | W-1 (bouton) | `explore` (Ã  implÃ©menter) |
| Retour Ã  la base (Ph.3.4) | PC-1 âŒ‚, PC-2 â˜…, PC-3 | M-3 | W-1 | `home` (Ã  implÃ©menter) |
| Suivi de personne (Ph.3.2) | PC-3, PC-1 (HUD lock) | M-3 | â€” | `track x y` (Ã  implÃ©menter) |
| Patrouille (idÃ©e, Ph.3) | PC-3 Ã©diteur | M-3 | â€” | boucle waypoints (Ã  implÃ©menter) |
| Waypoints / gÃ©o-fence / dÃ©finir base | PC-2 | M-2 | W-2 (base) | odo pose (Ã  implÃ©menter cÃ´tÃ© UI) |
| Modes auto segmentÃ©s (Manuel/Exploration/Retour/Suivi) (Ph.3.5) | PC-1 sÃ©lecteur + PC-3 | M-1/M-3 | W-1 | UI + commandes firmware |
| Macros rec/play/save (Ph.1) | PC-5, PC-1 (raccourcis) | M-3 | â€” | `rec`, `play`, `macro` |
| Blackbox + export CSV + graphes (Ph.2.4) | PC-4 | â€” | W-3 (session) | `log dump`, `telemetry` |
| OTA signÃ©e + rollback + bootloader (Ph.1/4) | PC-5 | â€” | â€” | `flashs`, `diag`, `bootloader` |
| Config firmware (token, wifi, seuils, powersave) (Ph.1) | PC-5 | M-4 (lecture) | â€” | `set/get`, `conf save`, `wifi`, `settoken` |
| Multi-canaux TCP/TLS/BLE/HTTP/USB (Ph.1) | PC-0, PC-5 (canaux actifs) | M-4 | W-1 (HTTP) | 4 canaux natifs |
| Visage robot rÃ©actif (Ph.2.5) | PC-5 aperÃ§u | M-0 (hÃ©ros) | â€” | Ã©tats FaceView + `status` |
| Multi-contrÃ´le PC/mobile/web simultanÃ© (Ph.1) | PC-0 (profils) | M-4 | W-1 | canaux parallÃ¨les |
| Commande vocale (idÃ©e I9) | PC-1, PC-6 | M-1 | â€” | reconnaissance locale â†’ commandes texte |
| Manette (gamepad) (Ph.1) | PC-1, PC-6 | â€” | â€” | Gamepad API â†’ `move` |
| Partage lien spectateur read-only (idÃ©e I10) | PC-6 | M-4 | W-3 | HTTP read-only |
| â­ Jumeau numÃ©rique 3D live + rover 3D animÃ© (#13) | **PC-7** (bascule 3D aussi dans PC-2) | aperÃ§u dans M-2 | W-2 (3D light) | SLAM camÃ©ra/lidar + `odo`/`tl`, viewer Three.js |
| Commande vocale micro tÃ©lÃ©phone (#14) | PC-1 (mode Vocal) | **M-5** bouton ðŸŽ™ï¸ | â€” | SpeechRecognizer â†’ commandes texte TCP |
| Ã‰vitement d'obstacle prÃ©dictif (#15) | PC-1 (mini-carte + radar), PC-2, PC-7 | M-2 | W-2 | fusion scan continu + vision + vitesse â†’ `evite` |
| Manette Bluetooth PS4/Xbox (#16) | PC-1 (indicateur ðŸŽ® + axes), PC-6 calibrage | â€” | â€” | Gamepad API â†’ `move`, KPI < 30 ms stickâ†’moteurs |
| Multirover BLE â€” flotte (#17) | **PC-8** | M-3 (liste compacte) | W-3 (lecture seule) | BLE mesh roverâ†”rover (Ã©met + reÃ§oit) |
| Geste de la main MediaPipe (#18) | PC-1 (overlay spectateur) | **M-5** (hÃ©ros) | â€” | MediaPipe Hands â†’ commandes rover |
| Patrouille / tour de garde (#19) | PC-3 (Ã©diteur + supervision + alerte mouvement) | M-3 (tuile ðŸ›¡ï¸) | W-1 (bouton) | `patrol <waypoints>` + diff d'images vidÃ©o |

---

## 8. ðŸ’¡ IdÃ©es originales Ã  ajouter (10 propositions inÃ©dites)

| # | IdÃ©e | Description | FaisabilitÃ© matÃ©rielle |
|---|---|---|---|
| I1 | **ðŸŒ™ Mode nuit automatique** | Selon l'heure ou un capteur de luminositÃ© du PC/tÃ©lÃ©phone, bascule en thÃ¨me Â« haute visibilitÃ© Â» (fond noir pur, STOP encore plus gros, jauges en couleurs vives) et baisse la luminositÃ© de l'Ã©cran du tÃ©lÃ©phone-tÃªte pour rouler de nuit. | 100 % logiciel (UI). |
| I2 | **ðŸ¤– Astra Copilot â€” assistant IA intÃ©grÃ©** | Panneau latÃ©ral qui rÃ©sume les alertes en langage clair (Â« Batterie Ã  6,5 V : branche le chargeur ou lance Retour base Â»), explique chaque `err â€¦`, propose la prochaine action, et rÃ©pond Ã  des questions vocales/texte sur l'Ã©tat du rover. | LLM lÃ©ger embarquÃ© ou API distante cÃ´tÃ© PC ; donnÃ©es = flux tÃ©lÃ©mÃ©trie. |
| I3 | **ðŸŽ¬ Replay 3D de mission** | Chaque mission enregistre blackbox + odomÃ©trie + scans ; on rejoue la mission dans la vue 3D avec une timeline (scrubber, vitesse Ã—0,5â€“Ã—8), comme un Â« flight replay Â» de drone. Parfait pour la dÃ©mo/compÃ©ition (Ph.4). | PC + donnÃ©es existantes (`log`, `odo`, `scan`). |
| I4 | **ðŸ”® Alertes proactives prÃ©dictives** | Â« Retour base conseillÃ© dans 3 min 40 s Â» (calcul conso moyenne vs capacitÃ© 2S), Â« Lien 4G dÃ©gradÃ©, DERP actif : latence +120 ms Â», Â« Obstacle frÃ©quent dans cette direction Â». | Algorithme simple sur historique tÃ©lÃ©mÃ©trie (moyennes glissantes). |
| I5 | **ðŸŽ¨ Personnalisation du visage du robot** | Boutique de thÃ¨mes de visage (yeux, bouche, couleurs, animations), voix/sons custom, et **expressions dÃ©clenchÃ©es par Ã©vÃ©nements** (ex: grand sourire quand la mission rÃ©ussit, sourcil froncÃ© en exploration). Le visage devient la Â« jauge Ã©motionnelle Â» du rover. | `FaceView.kt` Phase 2.5, ressources embarquÃ©es dans l'APK. |
| I6 | **ðŸŽ¯ Stand d'entraÃ®nement Â« PrÃ©cision 5 cm Â»** | Mini-jeu intÃ©grÃ© : parcours chronomÃ©trÃ© (`go 1 m` + `turn 90Â°` Ã—4), score = erreur de position/angle (KPI roadmap < 5 cm / < 3Â°), classement local, calibration de dÃ©rive guidÃ©e Ã©tape par Ã©tape. EntraÃ®ne le pilote avant une dÃ©mo. | Firmware existant (`go`/`turn`/`odo`), UI seule. |
| I7 | **ðŸ›¡ï¸ Patrouille intelligente avec points photo** | Mission patrouille : boucle de waypoints + Ã  chaque point, le rover s'arrÃªte, fait un `scan` + une photo (frame MJPEG sauvegardÃ©e), et signale toute anomalie (obstacle nouveau vs carte mÃ©morisÃ©e). Mini Â« security robot Â». | `scan` + camÃ©ra tÃ©lÃ©phone + stockage PC. |
| I8 | **ðŸ“¼ Clip d'incident automatique** | Sur e-stop / `err obstacle` / `warn bat_crit` / perte de lien : l'UI marque les 30 derniÃ¨res secondes de vidÃ©o + la blackbox, les exporte en un clic (Â« clip_incident_14h32.mp4 Â») pour le diagnostic ou la dÃ©mo. | Buffer circulaire cÃ´tÃ© PC + `log` flash. |
| I9 | **ðŸ—£ï¸ Commande vocale hors-ligne** | Reconnaissance vocale locale (pas de cloud) : Â« stop Â», Â« avance Â», Â« tourne Ã  gauche Â», Â« retour base Â», Â« explore Â», Â« scan Â», Â« batterie Â». Grand bouton micro avec retour visuel de la commande comprise. | Module de reco locale (ex: Vosk) sur PC/Android. |
| I10 | **ðŸ‘¥ Mode spectateur + convoy multi-rovers** | Lien web read-only pour montrer le rover en live Ã  un public (dÃ©mo) ; et Ã©cran Â« convoy Â» PC qui supervise plusieurs Astra-Rover (cartes cÃ´te Ã  cÃ´te, alertes agrÃ©gÃ©es) pour une flotte. | HTTP read-only + liste de profils cÃ´tÃ© PC. |

---

## 9. ðŸ› ï¸ Notes d'implÃ©mentation (mapping commandes firmware build 1415 + Ph.3)

- Toute l'UI parle au firmware via le **protocole texte existant** (`move`, `stop`, `speed`, `telemetry 1`, `scan`, `odo`, `go`, `turn`, `status`, `rec`/`play`, `macro`, `log`, `set`/`get`, `flashs`, `diag`, `wifi`, `reboot`â€¦) â€” aucun changement de protocole requis pour les Phases 1â€“2.
- Commandes **Ã  ajouter cÃ´tÃ© firmware** pour la Phase 3 : `explore <zone|all>`, `home`, `track <x> <y>`, `patrol <waypoints>` (#19), `evite` (Ã©vitement prÃ©dictif #15), `scan_cont` (scan continu pendant mouvement, alimente radar + carte + zone de freinage), protocole **BLE mesh roverâ†”rover** (#17 : Ã©mettre/recevoir position, carte, alertes), plus Ã©vÃ©nements push (`evt obstacle`, `evt lock`, `evt mouvement`, `evt mission_done`) pour les alertes proactives. Le jumeau 3D (#13) consomme le flux SLAM (point cloud) + `odo`/`tl`.
- La vidÃ©o reste **MJPEG** (push tÃ©lÃ©phoneâ†’PC :9090 retenu, pull :8081 en fallback) â€” l'UI s'adapte aux deux.
- Persistance UI : profils connexion, missions, thÃ¨mes de visage, raccourcis â†’ JSON local (comme `rover_conn.json` / `rover_calib.json` existants).

*Voir la maquette interactive : [`mockup_interface.html`](mockup_interface.html)*
=======
# ðŸ›°ï¸ SCHEMA_INTERFACE.md â€” Interface finale Â« Astra-Rover Command Deck Â»

> Conception from scratch (feuille blanche) de l'interface de commande du projet Astra-Rover.
> Couvre la roadmap Phases 1â€“4 + idÃ©es originales. Aucun code existant n'a Ã©tÃ© repris comme base.
> Maquette interactive associÃ©e : [`mockup_interface.html`](mockup_interface.html) (ouvrir dans un navigateur).
>
> MatÃ©riel cible : Raspberry Pi Pico W + roues mecanum + IMU MPU-6050 + ultrason SRF05 sur servo +
> camÃ©ra (tÃ©lÃ©phone embarquÃ©, flux MJPEG push/pull). Canaux : TCP 4242 / TLS 4243 / HTTP 8080 / BLE NUS / USB CDC.
> Pilotable depuis **PC (desktop)**, **mobile (Android, aussi Â« tÃªte du robot Â»)** et **web (navigateur)**.

---

## 0. ðŸ“Œ Changements v2 â€” intÃ©gration roadmap objectifs #12â€“#19

| Ajout (roadmap) | OÃ¹ dans ce schÃ©ma |
|---|---|
| â­ **#13 Jumeau numÃ©rique 3D temps rÃ©el** (objectif principal, supersede #6) | Nouvel Ã©cran **PC-7 Â« ðŸ¥½ Jumeau 3D Â»** : viewer Three.js avec environnement reconstruit en live (nuage de points > 10 000 pts, latence < 500 ms) + **modÃ¨le 3D du rover animÃ©** (position/orientation, tourelle, roues qui tournent) + bascule 2D/3D dans PC-2 |
| #14 **Commande vocale** (micro tÃ©lÃ©phone) | Bouton ðŸŽ™ï¸ + affichage de la commande reconnue dans **M-5 (mobile)** et mode Â« Vocal Â» de PC-1 |
| #15 **Ã‰vitement d'obstacle prÃ©dictif** | **Trajectoire prÃ©vue + zone de freinage anticipÃ©e** dessinÃ©es sur la mini-carte/radar de PC-1, la carte PC-2 et le jumeau 3D (arrÃªt Ã  > 40 cm au lieu de 25 cm, KPI) |
| #16 **Manette Bluetooth** (PS4/Xbox) | **Indicateur manette** (icÃ´ne ðŸŽ® + axes sticks live) dans PC-1 ; mode Â« Manette Â» du sÃ©lecteur (dÃ©jÃ  prÃ©vu) |
| #17 **Multirover via BLE** | Nouvel Ã©cran **PC-8 Â« ðŸ‘¥ Flotte Â»** : liste des rovers voisins (nom, distance BLE, batterie, mission en cours), positions sur une carte flotte, alertes Ã©changÃ©es roverâ†”rover |
| #18 **Geste de la main** (MediaPipe) | Nouvel onglet **M-5 Â« âœ‹ Gestes Â»** (mobile) : vue camÃ©ra + squelette de la main (21 landmarks) + geste reconnu affichÃ© ; overlay aussi dispo en mode spectateur sur PC-1 |
| #19 **Patrouille / tour de garde** | Type de mission **Patrouille** dans l'Ã©diteur PC-3 + tuile M-3 : circuit de waypoints en boucle, scan radar Ã  chaque arrÃªt, **alerte mouvement** (diffÃ©rence d'images) â†’ notification opÃ©rateur |
| #12 Radar Â« radar-like Â» + alerte sonore | Module RADAR dÃ©jÃ  intÃ©grÃ© en v1.1 (Â§3.1b) : balayage 180Â° avec traÃ®nÃ©e (afterglow), seuil 25 cm ; l'alerte sonore Â« ronronnement Â» buzzer est pilotÃ©e par le firmware (`alerts.c`, tÃ¢che 3.6) |

---

## 1. ðŸŽ¨ Philosophie de design â€” 5 principes directeurs

| # | Principe | Ce que Ã§a veut dire concrÃ¨tement |
|---|---|---|
| P1 | **Â« Safety glanceable Â»** (DJI / cockpit avion) | Le bouton **STOP** est toujours visible, toujours Ã  la mÃªme place, assez grand pour un pouce ou un clic approximatif. Les Ã©tats critiques (LOCKOUT, obstacle, batterie critique) sont lisibles en un coup d'Å“il : codes couleur + bandeau, jamais uniquement du texte. |
| P2 | **Â« Un Ã©cran = un job Â»** (Tesla OS) | Pas de modales qui cachent la vidÃ©o. Navigation par onglets persistants : **Cockpit / Carte / Missions / DonnÃ©es / Robot / RÃ©glages**. On ne change jamais de Â« piÃ¨ce Â», on change d'Ã©cran. |
| P3 | **Â« La vidÃ©o FPV est le hÃ©ros Â»** | Sur PC, le flux camÃ©ra occupe le centre de l'Ã©cran en permanence ; toute la tÃ©lÃ©mÃ©trie (jauges, carte, console) flotte **autour** en panneaux, jamais Ã  la place. HUD incrustÃ© dans la vidÃ©o (rÃ©ticule, vitesse, distance obstacle). |
| P4 | **Â« Autonomie avec une laisse Â»** (NASA JPL / rovers martiens) | Les modes autonomes (exploration, retour base, suivi) affichent toujours ce que le rover Â« voit et dÃ©cide Â» (carte, plan, prochaine action) + un bouton **Â« Reprendre en manuel Â»** instantanÃ©. L'opÃ©rateur n'est jamais aveugle. |
| P5 | **Â« MÃªme langage sur toutes les surfaces Â»** | PC = cockpit de supervision complet ; Mobile = tÃªte rÃ©active + tÃ©lÃ©commande ; Web = accÃ¨s rapide invitÃ©. MÃªme vocabulaire, mÃªmes couleurs, mÃªmes gestes (STOP rouge en bas, jauges identiques), adaptÃ©s Ã  la taille de l'Ã©cran. |

### ðŸŽ¨ Design tokens (communs PC / Mobile / Web)

| Token | Valeur | Usage |
|---|---|---|
| Fond principal | `#0B0F14` (ardoise trÃ¨s sombre) | toutes les surfaces |
| Fond panneau | `#121822` + bordure `#1F2937` | cartes, panneaux |
| Accent / OK | `#4ADE80` (vert) | connectÃ©, nominal, mode actif |
| Info | `#38BDF8` (bleu) | donnÃ©es neutres, liens, vidÃ©o |
| Warning | `#FACC15` (ambre) | batterie < 6,8 V, RSSI faible, obstacle proche |
| Danger / STOP | `#F87171` (rouge) | lockout, e-stop, batterie critique, perte lien |
| Texte | `#E5E7EB` / secondaire `#9CA3AF` | â€” |
| Police donnÃ©es | monospace (chiffres stables, ex: `JetBrains Mono`, `Consolas`) | tÃ©lÃ©mÃ©trie, console |
| Police UI | sans-serif systÃ¨me (`Segoe UI`, `Roboto`, `SF Pro`) | titres, boutons |
| Rayon coins | 10 px panneaux, 999 px pilules/boutons | â€” |
| Grille | espacement 8 px, padding panneaux 12â€“16 px | â€” |

**RÃ¨gles d'interaction globales**
- Toute action Ã  risque (OTA, reboot, bootloader, effacer macros/blackbox) = **double confirmation** + champ Ã  cocher Â« je comprends Â» (rÃ¨gle de sÃ©curitÃ© projet Â§3).
- **Aucune consigne moteur n'est jamais rejouÃ©e automatiquement** aprÃ¨s reconnexion (comportement volontaire du firmware) : l'UI affiche Â« Lien rÃ©tabli â€” reprise manuelle requise Â».
- Raccourci universel **ESPACE = STOP** (PC), bouton STOP fixe (toutes surfaces), **BOOTSEL > 2 s = e-stop** cÃ´tÃ© rover (inchangÃ©).
- Dead-man : l'UI envoie `stop` au relÃ¢chÃ© des touches/joystick, Ã  la perte de focus de la fenÃªtre, et Ã  la dÃ©connexion.

---

## 2. ðŸ§­ Architecture de navigation complÃ¨te

### 2.1 PC â€” Desktop Â« Command Deck Â» (fenÃªtre plein Ã©cran, 6 Ã©crans + Ã©cran de connexion)

```
â”Œâ”€ Astra-Rover Command Deck â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ [Connexion PC-0]  [ðŸ–¥ï¸ Cockpit PC-1] [ðŸ—ºï¸ Carte PC-2] [ðŸš€ Missions PC-3]â”‚
â”‚                  [ðŸ“Š DonnÃ©es PC-4] [ðŸ¤– Robot PC-5] [âš™ï¸ RÃ©glages PC-6]â”‚
â”‚                  [ðŸ¥½ Jumeau 3D PC-7] [ðŸ‘¥ Flotte PC-8]                 â”‚
â”‚  barre d'Ã©tat : â— connectÃ© 10.194.178.52 Â· RTT 23 ms Â· canal TCP 4242 Â· [STOP â– ]
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

| Ã‰cran | RÃ´le |
|---|---|
| **PC-0 Connexion** | Profils (local / Tailscale / relais VPS frp), token, test de lien (RTT, gigue), preflight automatique, dÃ©couverte `astra-rover.local` (mDNS), QR-code pour appairer le mobile. |
| **PC-1 Cockpit** | Conduite manuelle FPV + supervision temps rÃ©el (Ã©cran principal, voir Â§3.1). |
| **PC-2 Carte & Navigation** | Carte 2D (odomÃ©trie + scan) plein Ã©cran, radar polar, couche 3D, waypoints, base, gÃ©o-fence, traces. |
| **PC-3 Missions** | BibliothÃ¨que de missions, Ã©diteur de mission, supervision live d'une mission en cours, **replay** de mission. |
| **PC-4 DonnÃ©es & TÃ©lÃ©mÃ©trie** | Graphiques temps rÃ©el (vitesse, conso, RSSI, tilt, tempÃ©rature), historique de session, blackbox, export CSV. |
| **PC-5 Robot, Firmware & SystÃ¨me** | Visage du robot (aperÃ§u + personnalisation), macros, OTA signÃ©e, config firmware (`set`/`get`), canaux actifs, console texte brute, logs. |
| **PC-6 RÃ©glages** | ThÃ¨me, raccourcis clavier, manette, commande vocale, unitÃ©s, langue, profils sonores du visage, mode nuit, partage spectateur. |
| **PC-7 ðŸ¥½ Jumeau 3D** | Viewer 3D temps rÃ©el (Three.js) : environnement reconstruit live + rover 3D animÃ©. **Objectif principal #13.** |
| **PC-8 ðŸ‘¥ Flotte** | Multirover BLE (#17) : rovers voisins, carte flotte, alertes roverâ†”rover, prise de contrÃ´le Ã  distance. |

### 2.2 Mobile â€” App Android (5 onglets, barre du bas)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚  ðŸ¤– Visage M-0           â”‚  â† plein Ã©cran paysage, tÃªte rÃ©active
â”‚  ðŸŽ® Conduite M-1         â”‚  â† joysticks + mini vidÃ©o + STOP
â”‚  ðŸ—ºï¸ Carte M-2            â”‚  â† mini-carte + actions rapides
â”‚  ðŸš€ Missions M-3         â”‚  â† 4 gros boutons : Explorer / Retour base / Suivre / Patrouiller
â”‚  âš™ï¸ RÃ©glages M-4         â”‚  â† connexion (IP+token), push vidÃ©o, rÃ©glages visage
â”‚  âœ‹ Gestes/Vocal M-5      â”‚  â† camÃ©ra + squelette main (MediaPipe) + ðŸŽ™ï¸ vocal
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

### 2.3 Web â€” Webapp navigateur (GitHub Pages, 3 vues, aucune installation)

```
Nav: [ðŸŽ® Pilotage W-1] [ðŸ—ºï¸ Carte W-2] [ðŸ“œ Historique W-3]
```

- **W-1 Pilotage** : joystick virtuel + STOP + slider vitesse + vidÃ©o MJPEG + bandeau tÃ©lÃ©mÃ©trie (bat/RSSI/lockout) â€” accessible invitÃ©, token en `localStorage`.
- **W-2 Carte** : mini-carte 2D + pose + scan radar + bouton Â« DÃ©finir base ici Â».
- **W-3 Historique** : historique de la session courante (commandes envoyÃ©es, alertes, durÃ©e) + lien Â« copier le lien spectateur Â».
- **Non disponibles sur Web** (rÃ©servÃ© PC natif) : OTA, flash, blackbox, macros flash, configuration WiFi â€” pour des raisons de sÃ©curitÃ©.

### 2.4 Correspondance surfaces

| CapacitÃ© | PC | Mobile | Web |
|---|---|---|---|
| Conduite manuelle (clavier / joystick / manette) | âœ… | âœ… | âœ… |
| VidÃ©o FPV | âœ… hÃ©ros | âœ… mini | âœ… |
| Carte 2D/3D, waypoints | âœ… | âœ… (2D) | âœ… (2D mini) |
| Missions autonome (explore/home/track/patrol) | âœ… crÃ©ation + supervision | âœ… lancement rapide | âœ… lancement rapide (boutons) |
| DonnÃ©es graphiques, export CSV, blackbox | âœ… | âŒ (rÃ©sumÃ©) | âŒ (session courante) |
| Macros, OTA, config firmware, console | âœ… | âš ï¸ macros only | âŒ |
| Visage robot plein Ã©cran | âœ… aperÃ§u | âœ… hÃ©ros | âŒ |
| Commande vocale | âœ… | âœ… | âŒ |
| Manette (gamepad) | âœ… (+ indicateur axes) | âŒ | âŒ |
| Jumeau 3D / viewer Three.js | âœ… PC-7 | aperÃ§u | 3D light | âœ… via flux SLAM |
| Flotte multirover BLE | âœ… PC-8 | liste compacte | lecture | âœ… BLE mesh |
| Gestes main / vocal | overlay spectateur | âœ… M-5 | âŒ | â€” |

---

## 3. ðŸ–¥ï¸ Ã‰crans dÃ©taillÃ©s â€” PC Desktop

### 3.1 PC-1 â€” COCKPIT (Ã©cran principal, conduite manuelle FPV)

Wireframe :

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ â— CONNECTÃ‰ 10.194.178.52 Â· tailnet Â· RTT 23 ms Â· canal TCP 4242          â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚
â”‚ â”‚ JAUGES   â”‚ â”‚                                      â”‚ â”‚ MINI-CARTE    â”‚  â”‚
â”‚ â”‚ â—‰ Bat    â”‚ â”‚        FLUX VIDÃ‰O FPV (MJPEG)       â”‚ â”‚  â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚  â”‚
â”‚ â”‚ ðŸ“¶ RSSI  â”‚ â”‚   â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”   â”‚ â”‚  â”‚rover â–²  â”‚  â”‚  â”‚
â”‚ â”‚ â± RTT    â”‚ â”‚   â”‚  âœ› rÃ©ticule   REC â— 15 fps      â”‚   â”‚ â”‚  â”‚  Â· Â· â”‚  â”‚  â”‚
â”‚ â”‚ ðŸŒ¡ Temp   â”‚ â”‚   â”‚  v=0,42 m/s  dist=38 cm  cap 127Â°â”‚   â”‚ â”‚  â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚  â”‚
â”‚ â”‚ ðŸ“ Tilt   â”‚ â”‚   â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜   â”‚ â”‚  BASE â˜…       â”‚  â”‚
â”‚ â”‚ ðŸ”‹ conso  â”‚ â”‚                                      â”‚ â”‚               â”‚  â”‚
â”‚ â”‚ â³ ETA 1h24â”‚ â”‚  [ZQSD] hint clavier + manette     â”‚ â”‚ RADAR â—       â”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚  â—‹25cm Â·Â· 38cmâ”‚  â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”‚ CONSOLE       â”‚  â”‚
â”‚ â”‚ [Manuel ZQSD] [Manette] [Vocal]   vitesse â–“â–“â–“â–‘ 28%  â”‚ â”‚ > tl â€¦        â”‚  â”‚
â”‚ â”‚                                    [â–  STOP â– ]  â£    â”‚ â”‚ > err obstacleâ”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚ > warn batâ€¦   â”‚  â”‚
â”‚                                                          â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets :

| # | Widget | Fonction | DonnÃ©e affichÃ©e | Source |
|---|---|---|---|---|
| 1 | Flux vidÃ©o FPV (centre) | Pilotage immersif | MJPEG push `:9090` ou pull `:8081` | camÃ©ra tÃ©lÃ©phone |
| 2 | HUD incrustÃ© sur vidÃ©o | Infos de conduite sans quitter la vidÃ©o | rÃ©ticule, vitesse estimÃ©e, distance ultrason, cap, fps, REC | `telemetry` + `dist` + `odo` |
| 3 | Jauge batterie (anneau) | Surveiller l'autonomie | `bat` V + % estimÃ© 2S (6,0â€“8,4 V) + conso W | `status`/`tl vbat` |
| 4 | Jauge RSSI | QualitÃ© lien WiFi/4G | dBm + barre + type de lien (direct/DERP) | `status rssi` |
| 5 | Jauge RTT / latence | SensibilitÃ© des commandes | ms + gigue | ping keepalive 10 s |
| 6 | TempÃ©rature | SantÃ© du Pico W | Â°C | `status temp_c` |
| 7 | Jauge tilt (inclinomÃ¨tre) | DÃ©tection renversement | Â° + pictogramme | `status tilt` / IMU |
| 8 | SÃ©lecteur de mode | Choisir le mode de pilotage | Manuel ZQSD / Manette / Vocal / Autonome | UI interne |
| 9 | Slider vitesse | Limiter la vitesse max | 15â€“40 % | `speed` |
| 10 | Mini-carte | Orientation spatiale | pose (x,y,cap) + base â˜… + obstacles rÃ©cents | `odo` + `scan` |
| 11 | Console Ã©vÃ©nements | Voir ce que dit le rover | lignes `tl`, `warn`, `err`, horodatÃ©es | flux tÃ©lÃ©mÃ©trie + rÃ©ponses |
| 12 | Bouton STOP gÃ©ant + ESPACE | ArrÃªt d'urgence immÃ©diat | envoie `stop` + coupe envoi `move` | `stop` |
| 13 | Bandeau LOCKOUT / obstacle | Alerte critique plein Ã©cran | Â« LOCKOUT â€” batterie critique Â» / Â« OBSTACLE < 25 cm Â» | `status lockout`, `err obstacle` |
| 14 | Indicateur dead-man | Voir que le rover nous Ã©coute | point vert Â« live Â» qui pulse Ã  chaque `pong` | keepalive |
| 15 | Indicateur canal actif | Savoir par quel canal on pilote | TCP / TLS / BLE / HTTP | config connexion |
| 16 | **Module RADAR** (panneau dÃ©diÃ© entre mini-carte et console) | Visualiser l'environnement proche en polaire, connectÃ© au capteur ultrason | balayage 180Â° du servo, 19 points `pt <angle> <cm>`, cercle seuil 25 cm, distance mini en gros | `scan` / `scan_start` (SRF05 + SG90) |
| 17 | **Module AUTONOMIE (ETA)** | Estimer le temps restant avant batterie vide | `ETA = Ã©nergie restante 2S / conso moyenne glissante` â†’ Â« 1 h 24 min Â», barre %, code couleur (vert > 45 %, ambre > 25 %, rouge sinon) + alerte Â« retour base conseillÃ© Â» | `tl vbat` + conso estimÃ©e (encodeurs/vitesse) |
| 18 | **Indicateur manette (#16)** | Voir la manette BT connectÃ©e et ses axes en live | icÃ´ne ðŸŽ® + nom (PS4/Xbox) + sticks LX/LY/RX + gÃ¢chette = vitesse | Gamepad API / `app/gamepad.py` â†’ `move` |
| 19 | **Trajectoire prÃ©vue + zone de freinage (#15)** | Ã‰vitement d'obstacle prÃ©dictif visuel | sur mini-carte + radar : vecteur vitesse du rover + cÃ´ne/zone de freinage anticipÃ©e (arrÃªt > 40 cm) | fusion `scan` continu + vision + vitesse â†’ `evite` |

### 3.1b ðŸ”Œ Module RADAR (connectÃ© Ã  l'ultrason) et ðŸ”‹ Module AUTONOMIE

**Module RADAR** â€” panneau dÃ©diÃ© du cockpit (colonne de droite, **entre la mini-carte et la console**) :
- Affichage **polaire 180Â°** (servo SG90 balaie le SRF05) : chaque point = `pt <angle> <cm>` reÃ§u de `scan` (19 points) ou `scan_start` en continu.
- Anneaux de portÃ©e 25 / 50 / 100 / 200 cm ; l'anneau **25 cm est rouge** (seuil anti-collision firmware : `err obstacle` si < 25 cm).
- Balayage animÃ© faÃ§on radar + **distance mini en lecture gÃ©ante** + point le plus proche clignotant si < 40 cm.
- Boutons : `scan` (one-shot) / `scan_start` / `scan_stop` ; la derniÃ¨re mesure alimente aussi le HUD vidÃ©o (`dist=38 cm`).
- Sur mobile (M-2) et web (W-2) : version compacte du mÃªme radar sous la mini-carte.

**Module AUTONOMIE (ETA batterie)** â€” jauge dans le cockpit (colonne jauges + pastille dans la barre du haut) :
- Calcul : `Ã©nergie restante = (Vbat âˆ’ 6,0 V) / (8,4 âˆ’ 6,0 V) Ã— capacitÃ© 2S` ; `ETA = Ã©nergie restante / conso moyenne glissante` (conso mesurÃ©e via `tl vbat` + vitesse/encodeurs, moyenne sur 60 s).
- Affichage : Â« â³ 1 h 24 min Â» + barre de pourcentage + couleur (vert/ambre/rouge) ; seuils d'alerte calÃ©s sur `bat_warn_v=6,8` / `bat_crit_v=6,4`.
- Alerte proactive (idÃ©e I4) : Â« âš  retour base conseillÃ© dans ~X min Â» quand l'ETA descend sous la durÃ©e estimÃ©e de la mission en cours (visible aussi dans PC-3 Missions : Â« batterie prÃ©vue fin 7,1 V Â»).
- Mobile M-0 : ETA dans le bandeau d'Ã©tat du visage ; Web W-1 : dans le bandeau tÃ©lÃ©mÃ©trie.

### 3.2 PC-2 â€” CARTE & NAVIGATION (2D plein Ã©cran + couche 3D)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ—ºï¸ Carte   [2D | 3D | Scan brut]   Ã©chelle â–“â–‘ 1 px = 5 cm      â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”‚
â”‚ â”‚                                      â”‚ â”‚ Waypoints          â”‚ â”‚
â”‚ â”‚   grille SLAM/odomÃ©trie             â”‚ â”‚  â˜… BASE (0,0)      â”‚ â”‚
â”‚ â”‚        â–² rover (pose odo)           â”‚ â”‚  â‘  (1,2 m) â‘¡ (3,0) â”‚ â”‚
â”‚ â”‚   Â· Â· scan ultrason 19 pts (radar)  â”‚ â”‚  [ï¼‹ Ajouter]       â”‚ â”‚
â”‚ â”‚   â–‘ zone explorÃ©e (exploration)     â”‚ â”‚  ðŸš§ gÃ©o-fence      â”‚ â”‚
â”‚ â”‚   â”€â”€ trajectoire mission en cours   â”‚ â”‚                    â”‚ â”‚
â”‚ â”‚                                      â”‚ â”‚ [DÃ©finir base ici]â”‚ â”‚
â”‚ â”‚                                      â”‚ â”‚ [Tracer zone interdite]â”‚ â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚ [Envoyer waypoints]â”‚ â”‚
â”‚  couches: â˜‘ obstacles â˜‘ scan â˜‘ trace â˜‘  â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚
â”‚  [Centrer sur rover] [Exporter PNG/GeoJSON]                        â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : carte 2D canvas (pose `odo`, scan `pt <angle> <cm>` en radar polar autour du rover, grille occupancy SLAM lÃ©ger Phase 3) Â· **vue 3D** (point cloud / voxels Phase 3.1, camÃ©ra orbitale) Â· panneau waypoints (clic carte = ajout, drag = dÃ©placer, envoi au rover) Â· bouton Â« DÃ©finir base Â» (mÃ©morise la pose courante pour `home`) Â· gÃ©o-fence (polygone interdit, le rover ralentit/contourne) Â· export PNG/GeoJSON Â· couches commutables Â· zoom/Ã©chelle Â· Â« centrer sur rover Â».

### 3.3 PC-3 â€” MISSIONS (bibliothÃ¨que + Ã©diteur + supervision + replay)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸš€ Missions   [BibliothÃ¨que] [Ã‰diteur] [En cours] [Replay]    â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚
â”‚ â”‚ ðŸ“‹ BibliothÃ¨queâ”‚â”‚  MISSION EN COURS        â”‚ â”‚ Prochaine   â”‚  â”‚
â”‚ â”‚ â€¢ Exploration â”‚â”‚  EXPLORATION â€” Zone salon â”‚ â”‚ action      â”‚  â”‚
â”‚ â”‚ â€¢ Patrouille  â”‚â”‚  â–“â–“â–“â–“â–“â–“â–‘â–‘â–‘â–‘ 62 %         â”‚ â”‚ Â« tourner   â”‚  â”‚
â”‚ â”‚ â€¢ Retour base â”‚â”‚  surface: 7,3 mÂ² Â· durÃ©e â”‚ â”‚  Ã  droite   â”‚  â”‚
â”‚ â”‚ â€¢ Suivi pers. â”‚â”‚  04:12 Â· obstacles: 0    â”‚ â”‚  90Â° Â»      â”‚  â”‚
â”‚ â”‚ â€¢ Waypoints   â”‚â”‚  batterie prÃ©vue fin:    â”‚ â”‚             â”‚  â”‚
â”‚ â”‚ [+ Nouvelle]  â”‚â”‚  7,1 V â†’ âš  retour conseillÃ©â”‚â”‚ Carte live â”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜â”‚  [â¸ Pause] [â–¶ Reprendre]  â”‚ â”‚ mini + log  â”‚  â”‚
â”‚                  â”‚  [âŒ‚ Retour base] [â–  STOP] â”‚ â”‚             â”‚  â”‚
â”‚                  â”‚  [ðŸ‘ Reprendre en manuel] â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚
â”‚                  â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜                  â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : bibliothÃ¨que de missions (prÃ©dÃ©finies + personnalisÃ©es, sauvegardÃ©es) Â· Ã©diteur (type : exploration boustrophedon / **patrouille = tour de garde (#19) : waypoints en boucle, scan radar Ã  chaque arrÃªt, alerte mouvement par diffÃ©rence d'images vidÃ©o â†’ notification opÃ©rateur** / suivi de personne / waypoints / retour base ; paramÃ¨tres : vitesse, rayon de sÃ©curitÃ© obstacle, durÃ©e max, zone, dÃ©clencheur horaire, nombre de tours) Â· panneau Â« en cours Â» (progression %, surface couverte, durÃ©e, obstacles Ã©vitÃ©s, **estimation batterie restante**, prochaine action prÃ©vue lisible, log de dÃ©cision) Â· boutons Pause / Reprendre / Retour base / **Reprendre en manuel** (takeover instantanÃ©, principe P4) / STOP Â· **replay** : rejouer une mission enregistrÃ©e (blackbox + odomÃ©trie + scan) sur la carte, avec timeline scrubber, vitesse de replay, vue 3D.

### 3.4 PC-4 â€” DONNÃ‰ES & TÃ‰LÃ‰MÃ‰TRIE

Widgets : graphiques temps rÃ©el scrollants (vitesse 4 roues, vx/vy/w consigne, batterie V + conso, RSSI, RTT, tempÃ©rature, tilt, distance ultrason) Â· plage temporelle (live / 1 min / session) Â· curseur de lecture sur l'historique Â· **export CSV** (comme `client_pc.py --csv`) Â· **blackbox** (liste des enregistrements flash, `log dump`, lecture, effacement avec double confirmation) Â· statistiques de session (distance parcourue, vitesse max/moyenne, Ã©vÃ©nements obstacle, uptime) Â· alertes reÃ§ues (`warn bat_low`, `warn tilt`, `warn stall`).

### 3.5 PC-5 â€” ROBOT, FIRMWARE & SYSTÃˆME

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ¤– Robot   [Visage] [Macros] [Firmware OTA] [Canaux] [Console] â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  â”‚
â”‚ â”‚ aperÃ§u  â”‚ â”‚  Onglet actif selon sous-menu :              â”‚  â”‚
â”‚ â”‚ visage  â”‚ â”‚  â€¢ Visage : aperÃ§u FaceView + thÃ¨mes + Ã©tats â”‚  â”‚
â”‚ â”‚ (mini)  â”‚ â”‚  â€¢ Macros : liste, rec/play, save/load flash â”‚  â”‚
â”‚ â”‚ Ã©tat:   â”‚ â”‚  â€¢ OTA : build courant (diag), envoyer UF2   â”‚  â”‚
â”‚ â”‚ HAPPY ðŸ˜Šâ”‚ â”‚    signÃ© (flashs), barre progression,       â”‚  â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚    double confirmation + avertissement bat   â”‚  â”‚
â”‚             â”‚  â€¢ Canaux : TCP/TLS/BLE/HTTP/USB actifs, clientsâ”‚  â”‚
â”‚             â”‚  â€¢ Console : terminal texte brut (auth, commandes)â”‚ â”‚
â”‚             â”‚  â€¢ Config : set/get, conf save, wifi list, token â”‚  â”‚
â”‚             â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

### 3.6 PC-0 â€” CONNEXION & PREFLIGHT

Profils de connexion (local `10.194.178.52`, tailnet `100.x`, relais VPS frp) Ã©ditables + test Â« Tester le lien Â» (`relay_check` : auth + RTT + gigue + verdict) Â· champ token (masquÃ©, env `ROVER_TOKEN` possible) Â· dÃ©couverte mDNS `astra-rover.local` Â· **preflight automatique** avant conduite : batterie > 6,8 V, lockout=0, vidÃ©o OK, ultrason OK, WiFi RSSI > -70, OTA slot OK (`diag`) â†’ checklist verte ou bloque le dÃ©part avec les points rouges Â· QR code Ã  scanner depuis le mobile pour appairer (IP + token) Â· historique des connexions.

### 3.7 PC-6 â€” RÃ‰GLAGES

ThÃ¨me (sombre/clair/haute visibilitÃ©) Â· raccourcis clavier personnalisables (ZQSD, Q/E, ESPACE, macros) Â· calibration manette (axes, deadzone, courbes) Â· commande vocale (liste des commandes reconnues, micro, test) Â· unitÃ©s (m/cm, Â°, km/h) Â· langue FR/EN Â· mode nuit automatique Â· profil sonore du visage (sons on/off) Â· lien spectateur (partage read-only) Â· Ã  propos / version app + firmware.

---

### 3.7 PC-7 â€” ðŸ¥½ JUMEAU NUMÃ‰RIQUE 3D temps rÃ©el (â­ objectif principal #13, supersede #6)

Wireframe :

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ¥½ Jumeau 3D   [Live | Replay]   camÃ©ra: [ðŸŒ Orbite|ðŸŽ¥ FPV|â¬†ï¸ Dessus]â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”   â”‚
â”‚ â”‚                                â”‚ â”‚ nuage live : 12 480 ptsâ”‚   â”‚
â”‚ â”‚   SCÃˆNE 3D (Three.js)          â”‚ â”‚ latence : 180 ms âœ…    â”‚   â”‚
â”‚ â”‚   Â· nuage de points/voxels     â”‚ â”‚ (< 500 ms, KPI #13)    â”‚   â”‚
â”‚ â”‚     environnement reconstruit  â”‚ â”‚ rover : x,y,cap        â”‚   â”‚
â”‚ â”‚   Â· rover 3D animÃ© : pose odo  â”‚ â”‚ roues c0..c3 (qui     â”‚   â”‚
â”‚ â”‚     + IMU, tourelle orientÃ©e,  â”‚ â”‚ tournent), tourelle    â”‚   â”‚
â”‚ â”‚     4 roues qui tournent       â”‚ â”‚ batterie, Ã©tat mission â”‚   â”‚
â”‚ â”‚   Â· base â˜…, waypoints, traj.   â”‚ â”‚ [Exporter frame GLB]   â”‚   â”‚
â”‚ â”‚   Â· zone de freinage (#15)     â”‚ â”‚ [Plein Ã©cran]          â”‚   â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜   â”‚
â”‚ glisser = orbite Â· molette = zoom Â· [Centrer sur le rover]      â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : viewer **Three.js** (point cloud/voxels live depuis camÃ©ra tÃ©lÃ©phone ou lidar 2D â€” module Open3D/viser, tÃ¢che 3.7) Â· **modÃ¨le 3D du rover animÃ©** : position/orientation depuis `odo` + IMU, tourelle selon `track`, roues selon vitesses encodeurs `tl c0..c3` Â· couches commutables (environnement, base â˜…, waypoints, trajectoire de mission, zone de freinage prÃ©dictive #15) Â· camÃ©ras Orbite / FPV (1Ê³áµ‰ personne derriÃ¨re le rover) / Dessus Â· mode **Live / Replay** (rejoue une mission depuis la blackbox en 3D, idÃ©e I3) Â· export de frame (GLB/PNG) Â· panneau stats (nb points, latence d'affichage, FPS du viewer).

### 3.8 PC-8 â€” ðŸ‘¥ FLOTTE MULTIROVER (BLE mesh, #17)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚ ðŸ‘¥ Flotte â€” 3 rovers dÃ©tectÃ©s en BLE        [ðŸ”„ Actualiser scan] â”‚
â”‚ â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â” â”‚
â”‚ â”‚ ðŸ¤– ASTRA-1   â”‚ â”‚ ðŸ¤– ASTRA-2   â”‚ â”‚ ðŸ¤– ASTRA-3   â”‚ â”‚ ðŸ—ºï¸ Carte â”‚ â”‚
â”‚ â”‚ ðŸ“¶ 12 m      â”‚ â”‚ ðŸ“¶ 8 m       â”‚ â”‚ ðŸ“¶ 25 m      â”‚ â”‚ flotte   â”‚ â”‚
â”‚ â”‚ ðŸ”‹ 7,62 V    â”‚ â”‚ ðŸ”‹ 6,92 V âš   â”‚ â”‚ ðŸ”‹ 7,95 V    â”‚ â”‚ 3 rovers â”‚ â”‚
â”‚ â”‚ ðŸ›¡ï¸ patrouilleâ”‚ â”‚ â–  STOP       â”‚ â”‚ ðŸ§­ explorationâ”‚ â”‚ + base â˜… â”‚ â”‚
â”‚ â”‚ [ContrÃ´ler]  â”‚ â”‚ [ContrÃ´ler]  â”‚ â”‚ [ContrÃ´ler]  â”‚ â”‚          â”‚ â”‚
â”‚ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜ â”‚
â”‚ alertes reÃ§ues : ASTRA-2 Â« warn bat_low Â» Â· ASTRA-3 Â« evt mouvement Â»â”‚
â”‚ [ðŸ“¤ Diffuser ma carte Ã  la flotte] [ðŸš¨ Diffuser une alerte]        â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : liste des rovers voisins dÃ©tectÃ©s en BLE (nom, distance via RSSI BLE, batterie, Ã©tat/mission en cours, derniÃ¨re position reÃ§ue) Â· carte flotte (positions de tous les rovers + base â˜…, carte partagÃ©e) Â· **Ã©change roverâ†”rover** : positions, carte, alertes (protocole BLE mesh lÃ©ger, tÃ¢che 3.10 â€” le rover Ã©met ET reÃ§oit) Â· alertes reÃ§ues avec horodatage Â· actions : diffuser sa carte, diffuser une alerte, **prendre le contrÃ´le d'un rover** (ouvre un cockpit PC-1 connectÃ© Ã  ce rover) Â· KPI : â‰¥ 3 rovers, portÃ©e > 10 m.

---

## 4. ðŸ“± Ã‰crans dÃ©taillÃ©s â€” Mobile (Android)

### 4.1 M-0 â€” VISAGE (tÃªte du robot, plein Ã©cran paysage)

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚  â”Œâ”€â”€â”€â”€â”€â”        â”Œâ”€â”€â”€â”€â”€â”      â”‚
â”‚  â”‚ â— â— â”‚  â† yeuxâ”‚qui suiventâ”‚ â”‚  Ã©tat : MOVING   ðŸš—
â”‚  â”‚  â—â— â”‚  le joystick +     â”‚  ðŸ”‹ 7,6 V  ðŸ“¶ -52   â”‚
â”‚  â””â”€â”€â”€â”€â”€â”˜  clignement       â”‚  [ðŸ˜Š Heureux] [ðŸ˜´ Veille]
â”‚     â—¡  â† bouche selon Ã©tat  â”‚  thÃ¨me: [NÃ©on] [RÃ©tro] [Minimal]
â”‚  (IDLE/HAPPY/MOVING/OBSTACLE/â”‚  [ðŸ”Š sons ON]       â”‚
â”‚   LOWBAT/ERROR/SLEEP/SCAN)   â”‚  [PUSH vidÃ©o â–¶]     â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

Widgets : `FaceView` gÃ©ant (yeux qui suivent le joystick de conduite, clignement alÃ©atoire, bouche animÃ©e par Ã©tat â€” Phase 2.5 ajoute SLEEP/SCAN/MACRO) Â· bandeau d'Ã©tat (Ã©tat courant + batterie + RSSI) Â· boutons rapides : Ã©tat manuel, thÃ¨me du visage, sons, **PUSH vidÃ©o vers PC** Â· le visage rÃ©agit aussi aux alertes rover (OBSTACLE si `err obstacle`, LOWBAT si `warn bat_low`, ERROR si perte lien).

### 4.2 M-1 â€” CONDUITE

Deux joysticks (gauche = vx/vy dÃ©placement mecanum, droit = w rotation) envoyant `move` Ã  20 Hz + `stop` au relÃ¢chÃ© Â· mini fenÃªtre vidÃ©o MJPEG Â· **STOP gÃ©ant fixe** Â· slider vitesse 15â€“40 % Â· mode : Manuel / Autonome (boutons Exploration, Retour base, Suivre, Patrouiller en raccourci) Â· boussole cap.

### 4.3 M-2 â€” CARTE

Mini-carte 2D plein Ã©cran (pose, base â˜…, scan radar, trajectoire) Â· boutons : centrer, dÃ©finir base, lancer mission depuis la carte (toucher une zone = Â« explorer ici Â»).

### 4.4 M-3 â€” MISSIONS RAPIDES

4 grandes tuiles : **ðŸ§­ Exploration** Â· **âŒ‚ Retour base** Â· **ðŸ‘¤ Suivi de personne** Â· **ðŸ›¡ï¸ Patrouille** + Ã©tat de la mission en cours (progression, pause/reprendre, STOP). Un appui = confirmation puis lancement (principe P4 : supervision visible ensuite dans M-1/M-2).

### 4.5 M-4 â€” RÃ‰GLAGES & CONNEXION

IP rover + token + profil (local/tailnet) + test connexion Â· PUSH vidÃ©o (IP du PC :9090) Â· rÃ©glages visage (thÃ¨mes, sons, vitesse de clignement) Â· luminositÃ©, mode nuit Â· Ã  propos.

---

### 4.6 M-5 â€” âœ‹ GESTES (MediaPipe, #18) & ðŸŽ™ï¸ COMMANDE VOCALE (#14)

- **Vue gestes** : camÃ©ra du tÃ©lÃ©phone en plein Ã©cran + **overlay MediaPipe Hands** : squelette de la main (21 landmarks) dessinÃ© par-dessus la vidÃ©o + **geste reconnu affichÃ© en gros** (ðŸ‘† AVANCE â†’ `move 50 0 0`, âœ‹ STOP, ðŸ‘‰ DROITE, ðŸ¤™ SCAN) + banniÃ¨re de la commande envoyÃ©e au rover. Le visage (M-0) rÃ©agit (Ã©tat SCAN, HAPPYâ€¦).
- **Vocal** : bouton ðŸŽ™ï¸ (SpeechRecognizer hors-ligne Android, tÃ¢che 2.9) â†’ affichage de la **phrase reconnue** (Â« avance Â», Â« stop Â», Â« scan Â»â€¦) â†’ commande envoyÃ©e â†’ feedback visuel + TTS optionnel. KPI : > 90 % de reconnaissance, < 1 s voixâ†’commande.
- Sur PC : le mÃªme overlay gestes est disponible en mode spectateur sur la vidÃ©o de PC-1.

---

## 5. ðŸŒ Ã‰crans Web (navigateur)

- **W-1 Pilotage** : joystick unique (drag) â†’ `/move` 20 Hz, STOP gÃ©ant, slider vitesse `/speed`, vidÃ©o MJPEG `<img>`, bandeau `/status.json` Ã  2 Hz (bat < 6,4 V en rouge, RSSI, LOCKOUT avec auto-stop visuel).
- **W-2 Carte** : mini-carte canvas (pose + scan via `scan`), Â« DÃ©finir base ici Â».
- **W-3 Historique** : session courante (commandes, alertes, durÃ©e, distance) + bouton Â« Copier le lien spectateur Â» (URL read-only, sans token d'Ã©criture).

---

## 6. ðŸ” Flux utilisateur clÃ©s (step by step)

### F1 â€” Connexion & dÃ©part (PC)
1. Ouvrir Command Deck â†’ PC-0 â†’ choisir profil Â« tailnet Â» â†’ token â†’ **Tester le lien** (RTT/gigue OK).
2. Preflight auto : batterie, lockout, vidÃ©o, ultrason, RSSI â†’ checklist verte.
3. Bascule auto sur **PC-1 Cockpit** ; vidÃ©o FPV dÃ©marre (push :9090 ou pull :8081).
4. Choisir mode Â« Manuel ZQSD Â», rÃ©gler vitesse, conduire. ESPACE = STOP Ã  tout moment.

### F2 â€” Lancer une mission d'exploration autonome
1. PC-2 Carte â†’ tracer la zone Ã  explorer (polygone) ou choisir Â« piÃ¨ce entiÃ¨re Â».
2. PC-3 Missions â†’ Nouvelle mission â†’ type **Exploration** â†’ paramÃ¨tres (vitesse 20 %, marge obstacle 30 cm, durÃ©e max 10 min).
3. **Lancer** â†’ confirmation â†’ le rover passe en mode autonome, PC-1 Cockpit affiche la carte live + Â« prochaine action : avancer 1,2 m Â».
4. Supervision : progression %, surface couverte, alerte Â« retour base conseillÃ© Â» si batterie prÃ©vue < 6,8 V.
5. **Reprendre en manuel** Ã  tout moment (ZQSD) ou **STOP** ; fin de mission â†’ bilan + **replay** disponible dans PC-3.

### F3 â€” Retour Ã  la base
1. La base a Ã©tÃ© dÃ©finie au dÃ©part (PC-2 Â« DÃ©finir base ici Â» ou pose au boot).
2. Depuis n'importe quel Ã©cran : bouton **âŒ‚ Retour base** (PC-1 raccourci clavier, M-3 tuile, W-1 bouton) â†’ confirmation.
3. Le rover navigue vers â˜… avec Ã©vitement d'obstacles (scan ultrason) ; carte live montre le cap vers la base ; arrivÃ©e â†’ Â« Base atteinte Â» + rover Ã  l'arrÃªt.

### F4 â€” Suivi de personne
1. PC-1 ou M-3 : activer **ðŸ‘¤ Suivi** â†’ la dÃ©tection (YOLOv8-nano sur le tÃ©lÃ©phone, Phase 3.2) envoie les coordonnÃ©es de la cible.
2. Le rover oriente la camÃ©ra/tourelle (`track <x,y>`) et maintient la distance 1â€“3 m.
3. Indicateur de lock (vert/rouge) + compteur de pertes ; Â« Perdre la cible 5 s Â» â†’ rover s'arrÃªte et scanne.

### F5 â€” ArrÃªt d'urgence / incident
- **Manuel** : ESPACE / STOP / BOOTSEL > 2 s cÃ´tÃ© rover.
- **Auto** : obstacle < 25 cm â†’ `err obstacle` + arrÃªt ; batterie < 6,4 V â†’ `warn bat_crit` + stop + lockout ; tilt > seuil â†’ `warn tilt`.
- L'UI : bandeau rouge + visage ERROR + **clip incident auto** (30 s de vidÃ©o + blackbox marquÃ©es, idÃ©e I8) + le rover reste verrouillÃ© tant que lockout=1.

### F6 â€” Mise Ã  jour firmware (OTA signÃ©e)
1. PC-5 â†’ Firmware â†’ vÃ©rifier `diag` (slot B libre, ota_code=0).
2. Choisir UF2 signÃ© â†’ avertissement batterie > 6,4 V obligatoire â†’ **double confirmation** â†’ `flashs <len> <sig>`.
3. Barre de progression (hash SHA-512 pass 1, puis Ã©criture slot B, vÃ©rif CRC avant erase) â†’ `reboot` (double confirmation) â†’ reconnexion auto â†’ PC-0 preflight re-vÃ©rifie.

### F7 â€” Macro
1. PC-5 â†’ Macros â†’ **â— Rec** (nom) â†’ conduire la sÃ©quence (`go 1`, `turn 90`, `scan`â€¦) â†’ **â–  Stop rec**.
2. Tester avec **â–¶ Play** ; sauvegarder en flash (`macro save`) ; rejouer depuis PC-1 (raccourci clavier) ou M-3.

---

## 7. ðŸ§© Tableau rÃ©capitulatif â€” fonctionnalitÃ© â†’ Ã©cran â†’ plateforme

| FonctionnalitÃ© (roadmap) | Ã‰cran PC | Mobile | Web | Source firmware |
|---|---|---|---|---|
| Connexion 4G / Tailscale / relais VPS, reconnexion auto (Ph.1) | PC-0 | M-4 | W-1 (config) | profils connexion + keepalive 10 s |
| Preflight automatique | PC-0 | M-4 | â€” | `status`, `diag`, `dist` |
| VidÃ©o FPV MJPEG push/pull (Ph.1) | PC-1 (hÃ©ros), PC-3 (mini) | M-1 (mini), M-0 (push) | W-1 | :9090 push / :8081 pull |
| Conduite mecanum ZQSD / joystick / manette (Ph.1) | PC-1 | M-1 | W-1 | `move` 20 Hz + `stop` |
| Slider vitesse 15â€“40 % | PC-1 | M-1 | W-1 | `speed` |
| ArrÃªt d'urgence (ESPACE, STOP, BOOTSEL, dead-man) | PC-1 (partout via barre) | M-1, M-0 | W-1 | `stop`, e-stop HW |
| Anti-collision ultrason < 25 cm (Ph.1) | PC-1 (bandeau + HUD distance) | M-1 | W-1 | `err obstacle` |
| TÃ©lÃ©mÃ©trie 50 ms (IMU, encodeurs, bat, temp) | PC-1 jauges, PC-4 graphes | M-0 bandeau | W-1 bandeau | `telemetry 1` |
| Jauge batterie + seuils warn/crit 2S (Ph.1, 4.5) | PC-1, PC-0 preflight | M-0, M-1 | W-1 | `status bat`, `warn bat_*` |
| RSSI / RTT / canal actif | PC-1, PC-0 | M-0, M-4 | W-1 | `status rssi` + ping |
| OdomÃ©trie + `go`/`turn` boucle fermÃ©e (Ph.1) | PC-2 (pose), PC-4 | M-2 | W-2 | `odo`, `go`, `turn` |
| Scan ultrason 19 points â†’ radar polar (Ph.2) | PC-2, PC-1 mini-carte | M-2 | W-2 | `scan` â†’ `pt` |
| **Module RADAR dÃ©diÃ©** (entre console et carte, cockpit) | PC-1 panneau radar | M-2 (compact) | W-2 (compact) | `scan` / `scan_start`, seuil 25 cm |
| **Module AUTONOMIE** : ETA batterie (conso glissante) + alerte retour base | PC-1 jauge + pastille, PC-3 mission | M-0 bandeau, M-1 | W-1 bandeau | `tl vbat` + `bat_warn_v`/`bat_crit_v` |
| Carte 2D SLAM (Ph.2/3) | PC-2 | M-2 | W-2 | odo + scan |
| Carte / monde 3D (Ph.3.1) | PC-2 vue 3D, PC-3 replay 3D | â€” | â€” | SLAM camÃ©ra (Ã  implÃ©menter) |
| Exploration autonome (Ph.3.3) | PC-3, PC-2 | M-3, M-2 | W-1 (bouton) | `explore` (Ã  implÃ©menter) |
| Retour Ã  la base (Ph.3.4) | PC-1 âŒ‚, PC-2 â˜…, PC-3 | M-3 | W-1 | `home` (Ã  implÃ©menter) |
| Suivi de personne (Ph.3.2) | PC-3, PC-1 (HUD lock) | M-3 | â€” | `track x y` (Ã  implÃ©menter) |
| Patrouille (idÃ©e, Ph.3) | PC-3 Ã©diteur | M-3 | â€” | boucle waypoints (Ã  implÃ©menter) |
| Waypoints / gÃ©o-fence / dÃ©finir base | PC-2 | M-2 | W-2 (base) | odo pose (Ã  implÃ©menter cÃ´tÃ© UI) |
| Modes auto segmentÃ©s (Manuel/Exploration/Retour/Suivi) (Ph.3.5) | PC-1 sÃ©lecteur + PC-3 | M-1/M-3 | W-1 | UI + commandes firmware |
| Macros rec/play/save (Ph.1) | PC-5, PC-1 (raccourcis) | M-3 | â€” | `rec`, `play`, `macro` |
| Blackbox + export CSV + graphes (Ph.2.4) | PC-4 | â€” | W-3 (session) | `log dump`, `telemetry` |
| OTA signÃ©e + rollback + bootloader (Ph.1/4) | PC-5 | â€” | â€” | `flashs`, `diag`, `bootloader` |
| Config firmware (token, wifi, seuils, powersave) (Ph.1) | PC-5 | M-4 (lecture) | â€” | `set/get`, `conf save`, `wifi`, `settoken` |
| Multi-canaux TCP/TLS/BLE/HTTP/USB (Ph.1) | PC-0, PC-5 (canaux actifs) | M-4 | W-1 (HTTP) | 4 canaux natifs |
| Visage robot rÃ©actif (Ph.2.5) | PC-5 aperÃ§u | M-0 (hÃ©ros) | â€” | Ã©tats FaceView + `status` |
| Multi-contrÃ´le PC/mobile/web simultanÃ© (Ph.1) | PC-0 (profils) | M-4 | W-1 | canaux parallÃ¨les |
| Commande vocale (idÃ©e I9) | PC-1, PC-6 | M-1 | â€” | reconnaissance locale â†’ commandes texte |
| Manette (gamepad) (Ph.1) | PC-1, PC-6 | â€” | â€” | Gamepad API â†’ `move` |
| Partage lien spectateur read-only (idÃ©e I10) | PC-6 | M-4 | W-3 | HTTP read-only |
| â­ Jumeau numÃ©rique 3D live + rover 3D animÃ© (#13) | **PC-7** (bascule 3D aussi dans PC-2) | aperÃ§u dans M-2 | W-2 (3D light) | SLAM camÃ©ra/lidar + `odo`/`tl`, viewer Three.js |
| Commande vocale micro tÃ©lÃ©phone (#14) | PC-1 (mode Vocal) | **M-5** bouton ðŸŽ™ï¸ | â€” | SpeechRecognizer â†’ commandes texte TCP |
| Ã‰vitement d'obstacle prÃ©dictif (#15) | PC-1 (mini-carte + radar), PC-2, PC-7 | M-2 | W-2 | fusion scan continu + vision + vitesse â†’ `evite` |
| Manette Bluetooth PS4/Xbox (#16) | PC-1 (indicateur ðŸŽ® + axes), PC-6 calibrage | â€” | â€” | Gamepad API â†’ `move`, KPI < 30 ms stickâ†’moteurs |
| Multirover BLE â€” flotte (#17) | **PC-8** | M-3 (liste compacte) | W-3 (lecture seule) | BLE mesh roverâ†”rover (Ã©met + reÃ§oit) |
| Geste de la main MediaPipe (#18) | PC-1 (overlay spectateur) | **M-5** (hÃ©ros) | â€” | MediaPipe Hands â†’ commandes rover |
| Patrouille / tour de garde (#19) | PC-3 (Ã©diteur + supervision + alerte mouvement) | M-3 (tuile ðŸ›¡ï¸) | W-1 (bouton) | `patrol <waypoints>` + diff d'images vidÃ©o |

---

## 8. ðŸ’¡ IdÃ©es originales Ã  ajouter (10 propositions inÃ©dites)

| # | IdÃ©e | Description | FaisabilitÃ© matÃ©rielle |
|---|---|---|---|
| I1 | **ðŸŒ™ Mode nuit automatique** | Selon l'heure ou un capteur de luminositÃ© du PC/tÃ©lÃ©phone, bascule en thÃ¨me Â« haute visibilitÃ© Â» (fond noir pur, STOP encore plus gros, jauges en couleurs vives) et baisse la luminositÃ© de l'Ã©cran du tÃ©lÃ©phone-tÃªte pour rouler de nuit. | 100 % logiciel (UI). |
| I2 | **ðŸ¤– Astra Copilot â€” assistant IA intÃ©grÃ©** | Panneau latÃ©ral qui rÃ©sume les alertes en langage clair (Â« Batterie Ã  6,5 V : branche le chargeur ou lance Retour base Â»), explique chaque `err â€¦`, propose la prochaine action, et rÃ©pond Ã  des questions vocales/texte sur l'Ã©tat du rover. | LLM lÃ©ger embarquÃ© ou API distante cÃ´tÃ© PC ; donnÃ©es = flux tÃ©lÃ©mÃ©trie. |
| I3 | **ðŸŽ¬ Replay 3D de mission** | Chaque mission enregistre blackbox + odomÃ©trie + scans ; on rejoue la mission dans la vue 3D avec une timeline (scrubber, vitesse Ã—0,5â€“Ã—8), comme un Â« flight replay Â» de drone. Parfait pour la dÃ©mo/compÃ©ition (Ph.4). | PC + donnÃ©es existantes (`log`, `odo`, `scan`). |
| I4 | **ðŸ”® Alertes proactives prÃ©dictives** | Â« Retour base conseillÃ© dans 3 min 40 s Â» (calcul conso moyenne vs capacitÃ© 2S), Â« Lien 4G dÃ©gradÃ©, DERP actif : latence +120 ms Â», Â« Obstacle frÃ©quent dans cette direction Â». | Algorithme simple sur historique tÃ©lÃ©mÃ©trie (moyennes glissantes). |
| I5 | **ðŸŽ¨ Personnalisation du visage du robot** | Boutique de thÃ¨mes de visage (yeux, bouche, couleurs, animations), voix/sons custom, et **expressions dÃ©clenchÃ©es par Ã©vÃ©nements** (ex: grand sourire quand la mission rÃ©ussit, sourcil froncÃ© en exploration). Le visage devient la Â« jauge Ã©motionnelle Â» du rover. | `FaceView.kt` Phase 2.5, ressources embarquÃ©es dans l'APK. |
| I6 | **ðŸŽ¯ Stand d'entraÃ®nement Â« PrÃ©cision 5 cm Â»** | Mini-jeu intÃ©grÃ© : parcours chronomÃ©trÃ© (`go 1 m` + `turn 90Â°` Ã—4), score = erreur de position/angle (KPI roadmap < 5 cm / < 3Â°), classement local, calibration de dÃ©rive guidÃ©e Ã©tape par Ã©tape. EntraÃ®ne le pilote avant une dÃ©mo. | Firmware existant (`go`/`turn`/`odo`), UI seule. |
| I7 | **ðŸ›¡ï¸ Patrouille intelligente avec points photo** | Mission patrouille : boucle de waypoints + Ã  chaque point, le rover s'arrÃªte, fait un `scan` + une photo (frame MJPEG sauvegardÃ©e), et signale toute anomalie (obstacle nouveau vs carte mÃ©morisÃ©e). Mini Â« security robot Â». | `scan` + camÃ©ra tÃ©lÃ©phone + stockage PC. |
| I8 | **ðŸ“¼ Clip d'incident automatique** | Sur e-stop / `err obstacle` / `warn bat_crit` / perte de lien : l'UI marque les 30 derniÃ¨res secondes de vidÃ©o + la blackbox, les exporte en un clic (Â« clip_incident_14h32.mp4 Â») pour le diagnostic ou la dÃ©mo. | Buffer circulaire cÃ´tÃ© PC + `log` flash. |
| I9 | **ðŸ—£ï¸ Commande vocale hors-ligne** | Reconnaissance vocale locale (pas de cloud) : Â« stop Â», Â« avance Â», Â« tourne Ã  gauche Â», Â« retour base Â», Â« explore Â», Â« scan Â», Â« batterie Â». Grand bouton micro avec retour visuel de la commande comprise. | Module de reco locale (ex: Vosk) sur PC/Android. |
| I10 | **ðŸ‘¥ Mode spectateur + convoy multi-rovers** | Lien web read-only pour montrer le rover en live Ã  un public (dÃ©mo) ; et Ã©cran Â« convoy Â» PC qui supervise plusieurs Astra-Rover (cartes cÃ´te Ã  cÃ´te, alertes agrÃ©gÃ©es) pour une flotte. | HTTP read-only + liste de profils cÃ´tÃ© PC. |

---

## 9. ðŸ› ï¸ Notes d'implÃ©mentation (mapping commandes firmware build 1415 + Ph.3)

- Toute l'UI parle au firmware via le **protocole texte existant** (`move`, `stop`, `speed`, `telemetry 1`, `scan`, `odo`, `go`, `turn`, `status`, `rec`/`play`, `macro`, `log`, `set`/`get`, `flashs`, `diag`, `wifi`, `reboot`â€¦) â€” aucun changement de protocole requis pour les Phases 1â€“2.
- Commandes **Ã  ajouter cÃ´tÃ© firmware** pour la Phase 3 : `explore <zone|all>`, `home`, `track <x> <y>`, `patrol <waypoints>` (#19), `evite` (Ã©vitement prÃ©dictif #15), `scan_cont` (scan continu pendant mouvement, alimente radar + carte + zone de freinage), protocole **BLE mesh roverâ†”rover** (#17 : Ã©mettre/recevoir position, carte, alertes), plus Ã©vÃ©nements push (`evt obstacle`, `evt lock`, `evt mouvement`, `evt mission_done`) pour les alertes proactives. Le jumeau 3D (#13) consomme le flux SLAM (point cloud) + `odo`/`tl`.
- La vidÃ©o reste **MJPEG** (push tÃ©lÃ©phoneâ†’PC :9090 retenu, pull :8081 en fallback) â€” l'UI s'adapte aux deux.
- Persistance UI : profils connexion, missions, thÃ¨mes de visage, raccourcis â†’ JSON local (comme `rover_conn.json` / `rover_calib.json` existants).

*Voir la maquette interactive : [`mockup_interface.html`](mockup_interface.html)*
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
