<<<<<<< Updated upstream
# ðŸ”­ VISION_ETUDE.md â€” FaisabilitÃ© & limites du traitement d'image/vidÃ©o (Astra-Rover)

> Ã‰tude de faisabilitÃ© des objectifs vision de la roadmap : **#13 â­ jumeau numÃ©rique 3D temps rÃ©el**,
> **#9 suivi de personne**, **#18 gestes de la main**, **#6/#15 carte 3D & Ã©vitement via vidÃ©o**,
> positionnement sur carte via le flux vidÃ©o.
> Contexte lu : `ROADMAP.md`, `GUIDE.md` (build 1415), `SCHEMA_INTERFACE.md`.
> RÃ¨gle : ce document est une Ã©tude â€” **aucun code n'est modifiÃ©**, rien n'est poussÃ© sur GitHub.

---

## 0. Contexte matÃ©riel et rÃ©seau â€” chiffres clÃ©s

| Ã‰lÃ©ment | RÃ©alitÃ© | ConsÃ©quence pour la vision |
|---|---|---|
| Rover = Pico W (RP2040) | 2Ã— Cortex-M0+ @ 133 MHz, **264 Ko SRAM, pas de FPU**, WiFi CYW43439, **USB *device* uniquement** (pas d'hÃ´te USB) | **Aucun traitement d'image possible embarquÃ©.** DÃ©coder un seul JPEG 640Ã—480 = ~300 Ko RGB > RAM totale. Le Pico exÃ©cute des commandes et remonte des capteurs bruts. Aucun pÃ©riphÃ©rique USB (camÃ©ra, lidar USB, RealSense) ne peut se brancher dessus â€” un lidar ne peut passer que par **UART**. |
| CamÃ©ra = tÃ©lÃ©phone Android embarquÃ© | Flux **MJPEG 640Ã—480 ~15 fps**, push TCP `:9090` vers le PC, pull `:8081` en secours | Capteur correct, mais compression JPEG + 15 fps + rÃ©seau 4G = source principale de dÃ©gradation (voir Â§1.3). |
| RÃ©seau | 4G via hotspot tÃ©lÃ©phone + Tailscale (WireGuard). Latence mesurÃ©e **10â€“150 ms**, dÃ©bit variable (DERP si pas de lien direct) | Toute la chaÃ®ne bout-en-bout a une latence plancher de 10â€“150 ms. Le "temps rÃ©el" vise < 500 ms (KPI #13), pas < 100 ms. |
| Calcul disponible | **TÃ©lÃ©phone Android** (GPU mobile, NPU sur certains modÃ¨les) ou **PC** (GPU Ã©ventuel) | Toute l'infÃ©rence lourde tourne sur tÃ©lÃ©phone ou PC, jamais sur le Pico. |
| Capteurs existants | Encodeurs Yahboom 45Ã—13 imp/tour, roue Ã˜ 68 mm â†’ **1 impulsion = 0,365 mm** ; IMU MPU-6050 (gyro seul, ODR 20 Hz dans le firmware, `bias` calibrate ~10 s) ; SRF05 sur servo SG90 (2 cmâ€“4 m, ~1 cm, scan 19 pts/180Â°) | L'odomÃ©trie roues + le gyro Z sont des **rÃ©fÃ©rentiels de secours excellents et gratuits** pour la vision (Ã©chelle, cap, ZUPT Ã  l'arrÃªt). |
| TÃ©lÃ©mÃ©trie | `telemetry 1` â†’ ligne `tl` 15 champs toutes les **50 ms** (~250 B â†’ ~5 Ko/s) | Flux dÃ©jÃ  en place pour alimenter un SLAM visuel-inertial ou un filtre de fusion. |
| Budget accessoires | < 150 â‚¬ | Ã‰limine les lidars 3D (â‰¥ 300 â‚¬) et l'Azure Kinect (~250 â‚¬). |
| Bande passante vidÃ©o mesurÃ©e (ordre de grandeur) | MJPEG 640Ã—480@15 fps, qualitÃ© ~75 : **25â€“60 Ko/image â†’ 0,4â€“0,9 Mo/s (3â€“7 Mbit/s)**. 720p@15 MJPEG : 1,2â€“2,2 Mo/s (trop pour la 4G). H.264 640Ã—480@15 : **0,3â€“0,8 Mbit/s** (Ã·5â€“10 vs MJPEG) | La 4G tient le MJPEG 640Ã—480, mais en DERP dÃ©gradÃ© prÃ©voir un fallback 480p@10 fps ou un passage H.264/WebRTC. |

---

## 1. Limites physiques et pratiques par fonctionnalitÃ©

### 1.1 Jumeau numÃ©rique 3D temps rÃ©el depuis une seule camÃ©ra 2D (#13)

- **AmbiguÃ¯tÃ© d'Ã©chelle fondamentale** : une camÃ©ra 2D seule ne fournit aucune profondeur mÃ©trique absolue. La profondeur monoculaire n'est observable que **Ã  un facteur d'Ã©chelle prÃ¨s** (inconnu). Sans rÃ©fÃ©rentiel, un rover de 30 cm peut Ãªtre reconstruit comme faisant 3 m. C'est la limite nÂ°1, incontournable en monoculaire pur.
  - Contournements possibles et leurs prÃ©cisions : (a) **IMU** (ORB-SLAM3 mono-inertial) : la gravitÃ© donne l'Ã©chelle mÃ©trique, erreur typ. **1â€“5 %** ; (b) **odomÃ©trie roues** : Ã©chelle directe, le facteur est connu (0,365 mm/imp) ; (c) **hauteur camÃ©ra connue + plan sol** : Ã©chelle via homographie du sol, valable seulement sur sol plat.
- **DÃ©rive (drift)** : SLAM monoculaire pur : dÃ©rive typique **1â€“5 % de la distance parcourue**, Ã©chelle fausse ; avec loop closure sur trajectoire fermÃ©e : < 0,5 %. SLAM mono-inertial : dÃ©rive **0,1â€“1 %**, Ã©chelle mÃ©trique. La dÃ©rive croÃ®t avec la distance et explose en l'absence de texture.
- **Cas dÃ©gÃ©nÃ©rÃ©s** : rotation pure (pas de parallaxe â†’ aucune triangulation possible), surfaces sans texture (murs blancs, sol uni), textures rÃ©pÃ©titives (carrelage), flou de mouvement.
- **Flou de mouvement Ã  15 fps** : Ã  640 px / FOV ~60Â°, 1 px â‰ˆ 3,3 mm Ã  2 m. Un rover Ã  0,5 m/s avec une exposition de 1/60 s produit un flou de ~8 mm â‰ˆ **2,5 px** : significatif pour le matching de features proches. Recommandation : verrouiller l'exposition â‰¥ 1/120 s cÃ´tÃ© tÃ©lÃ©phone.
- **Artefacts JPEG** : blocs DCT 8Ã—8, ringing autour des contours â†’ bruit sur les keypoints ORB. ORB-SLAM reste robuste (RANSAC), mais la prÃ©cision des features baisse d'environ 10â€“30 % vs flux non compressÃ©.
- **Latence** : trame 66 ms (15 fps) + tracking 20â€“40 ms + rÃ©seau 10â€“150 ms + rendu 16 ms â†’ **pose affichÃ©e Ã  10â€“15 Hz avec 100â€“250 ms de latence** : compatible du KPI #13 (< 500 ms, > 10 000 points) **si le SLAM tourne sur le PC**. Sur tÃ©lÃ©phone seul en CPU : ~8â€“12 fps, jouable mais moins fluide.
- **Nuage de points** : un SLAM monoculaire classique ne produit qu'un nuage **sparse** (5 000â€“20 000 points). Pour un vrai jumeau 3D dense, il faut ajouter une **estimation de profondeur dense par rÃ©seau de neurones** (MiDaS / Depth Anything V2, voir Â§2) par frame, unprojectÃ©e avec la pose SLAM.

### 1.2 Suivi de personne (#9)

- **Distance max de dÃ©tection** : rÃ©solution angulaire 640 px / 60Â° â‰ˆ 0,094Â°/px â†’ 1 px â‰ˆ 1,64 mm Ã— d. Une personne de 1,75 m occupe ~1070/d px. Seuil de dÃ©tection fiable ~24 px â†’ **d_max thÃ©orique ~44 m, pratique 8â€“15 m avec le MJPEG** (Ã  2 m : ~535 px, trÃ¨s confortable ; Ã  5 m : ~214 px ; Ã  10 m : ~107 px).
- **Occlusion** : dÃ©tection partielle OK jusqu'Ã  ~30â€“40 % d'occlusion. Occlusion totale â†’ perte de piste. La **rÃ©-identification aprÃ¨s occlusion longue est non fiable sans modÃ¨le d'apparence** (DeepSORT ajoute un embedding 128-d, lourd sur tÃ©lÃ©phone) ; avec ByteTrack (IoU seul), les changements d'ID sont frÃ©quents en foule.
- **Foule** : multi-personnes dÃ©tectable, mais ID switches frÃ©quents au-delÃ  de ~3 personnes proches. Le KPI roadmap (1â€“3 m, < 10 % de perte de lock) est atteignable en intÃ©rieur Ã©clairÃ© avec une seule cible.
- **LumiÃ¨re** : les dÃ©tecteurs modernes tiennent jusqu'Ã  ~10â€“20 lux ; en dessous (nuit sans IR), Ã©chec. Contre-jour fort â†’ baisses de score, prÃ©voir un seuil de confiance ~0,5 et une hystÃ©rÃ©sis de lock.
- **Latence** : infÃ©rence on-device 15â€“40 ms + envoi coordonnÃ©es 5 ms + rÃ©seau 10â€“150 ms + commande rover 10 ms â†’ **bout-en-bout 50â€“250 ms** : suffisant pour orienter une tourelle (`track <x,y>`).

### 1.3 Positionnement sur carte â€” SLAM visuel via flux MJPEG 15 fps (#6/#15)

- **15 fps est suffisant pour du SLAM** (ORB-SLAM3 tourne Ã  30 fps en tracking ; Ã  15 fps la baseline inter-frame est plus grande, ce qui aide la triangulation, mais augmente le risque de perte de tracking en rotation rapide > ~10Â°/image).
- **MJPEG 640Ã—480** : la compression dÃ©grade les features fines, mais ORB-SLAM3/OpenVSLAM restent robustes (RANSAC). Baisser Ã  480p ou 10 fps dÃ©graderait plus la prÃ©cision que la compression elle-mÃªme.
- **PrÃ©cision atteignable** : mono pur : dÃ©rive 1â€“5 % + Ã©chelle inconnue (inutilisable seul pour de la navigation mÃ©trique). Mono-inertial (IMU du rover streamÃ© Ã  100â€“200 Hz â€” Ã  augmenter, le firmware est Ã  20 Hz) : Ã©chelle mÃ©trique, dÃ©rive 0,1â€“1 %. **Fusion odomÃ©trie + IMU + visuel (EKF) : 0,5â€“2 %**, la plus robuste.
- **Recalage sur une carte prÃ©existante** : possible par reconnaissance de lieu (NetVLAD, lourd) ou rechargement de carte ORB-SLAM3 + relocalisation (lÃ©ger) â€” faisable offline/cÃ´tÃ© PC.
- **Carte 2D vs 3D** : projeter les points SLAM sur le plan sol (hauteur camÃ©ra connue) donne une **occupancy grid 2D fiable** pour la navigation ; la 3D reste sparse sans depth-NN.

### 1.4 Gestes de la main (#18)

- **MediaPipe Hands** (21 landmarks) tourne Ã  **30+ fps sur GPU mobile**, latence d'infÃ©rence ~20â€“40 ms. La main doit occuper **â‰¥ ~60â€“80 px** : Ã  640Ã—480, une main de 20 cm fait ~122 px Ã  1 m, 61 px Ã  2 m, 41 px Ã  3 m â†’ **portÃ©e pratique 0,5â€“2 m devant la camÃ©ra** (le tÃ©lÃ©phone filme vers l'avant : la personne fait les gestes devant le rover). Bien Ã©clairÃ© requis.
- **Reconnaissance** : 4â€“6 gestes bien distincts (ðŸ‘† avance, âœ‹ stop, ðŸ‘‰ droite, ðŸ‘ˆ gauche, ðŸ¤™ scan) par rÃ¨gles sur les landmarks (doigts levÃ©s) : taux > 95 % en conditions nominales, KPI > 85 % rÃ©aliste.
- **Latence acceptable** : capture+encodage 40â€“70 ms + infÃ©rence 20â€“40 ms + TCP local 5 ms + firmware 10 ms + moteurs 10 ms â†’ **~100â€“150 ms bout-en-bout** : imperceptible pour un humain (rÃ©action ~200 ms). Le MJPEG dÃ©grade peu MediaPipe (conÃ§u pour la vidÃ©o compressÃ©e).

### 1.5 Ce qui est IMPOSSIBLE ou non fiable avec ce matÃ©riel (honnÃªtetÃ©)

| Limite | Pourquoi | ConsÃ©quence |
|---|---|---|
| **Vraie profondeur mÃ©trique avec une seule camÃ©ra 2D sans rÃ©fÃ©rentiel** | AmbiguÃ¯tÃ© d'Ã©chelle fondamentale de la vision monoculaire | Impossible en absolu. Toujours ancrer l'Ã©chelle (IMU, odomÃ©trie, hauteur camÃ©ra). La profondeur "relative" (MiDaS) ne donne que des rapports de distance. |
| **Tout traitement d'image sur le Pico W** | 264 Ko SRAM, pas de FPU, 133 MHz ; un JPEG 640Ã—480 = 300 Ko en RGB | Le Pico ne fait que commander et remonter des capteurs. Aucun dÃ©codage vidÃ©o embarquÃ©. |
| **PÃ©riphÃ©riques USB sur le rover** | Pico W = USB device only | Pas de RealSense/lidar USB sur le rover. Lidar 2D uniquement en UART, camÃ©ra uniquement via le tÃ©lÃ©phone. |
| **SLAM fiable en rotation pure, sans texture, dans le noir, ou flou > ~5 px/image** | Pas de parallaxe / pas de features / pas de photons / features Ã©talÃ©es | Le SLAM visuel tombe en panne dans ces cas ; c'est pourquoi la fusion odomÃ©trie+IMU est le socle. |
| **Depth-from-stereo avec 2Ã— ESP32-CAM (base ~8 cm)** | Ïƒ_z â‰ˆ zÂ²Â·Ïƒ_d/(fÂ·B) ; fâ‰ˆ554 px (640 px, FOV 60Â°), B=8 cm, Ïƒ_d=0,5 px â†’ **Â±1 cm Ã  1 m, Â±4,5 cm Ã  2 m, Â±10 cm Ã  3 m**, sans compter le dÃ©faut de synchro des deux camÃ©ras | Insuffisant pour la navigation ; acceptable seulement pour de la dÃ©tection d'obstacle grossiÃ¨re. |
| **CamÃ©ra RGB-D Ã  IR (D435) en plein soleil** | L'IR actif est saturÃ© par le soleil | PortÃ©e utile 0,3â€“3 m **en intÃ©rieur uniquement**. |
| **RÃ©-identification de personne aprÃ¨s longue occlusion** | Sans embedding d'apparence (coÃ»teux), l'IoT seul ne retrouve pas la bonne identitÃ© | PrÃ©voir "perte de cible > 5 s â†’ arrÃªt + scan" (dÃ©jÃ  prÃ©vu dans `SCHEMA_INTERFACE.md` F4). |
| **Temps rÃ©el < 100 ms de bout en bout sur 4G** | Latence rÃ©seau seule 10â€“150 ms (DERP) | Viser < 500 ms pour le jumeau 3D (KPI), < 300 ms pour gestes/suivi. |
| **NeRF / Gaussian Splatting temps rÃ©el sur tÃ©lÃ©phone** | Plusieurs minutes/image mÃªme sur GPU PC | Uniquement offline sur PC GPU pour un rendu "dÃ©mo", jamais live. |
| **SLAM Ã  720p MJPEG sur 4G** | 10â€“18 Mbit/s montant, dÃ©bit 4G variable | Rester en 640Ã—480@15 MJPEG, ou passer en H.264/WebRTC (0,3â€“0,8 Mbit/s). |

---

## 2. Approches possibles â€” tableau comparatif

Licences indiquÃ©es d'aprÃ¨s les dÃ©pÃ´ts officiels (open-source ; Ã  re-vÃ©rifier avant un usage commercial, ex. YOLOv8 = AGPL).

### 2.1 Perception 3D & positionnement

| Approche | Principe | PrÃ©cision attendue | Latence | Compute | CoÃ»t | IntÃ©gration | MaturitÃ© / librairies |
|---|---|---|---|---|---|---|---|
| **SLAM visuel monoculaire** (ORB-SLAM3 mono, OpenVSLAM) | Features ORB + tracking frame-Ã -frame + bundle adjustment + loop closure | DÃ©rive 1â€“5 % du trajet, **Ã©chelle inconnue** (non mÃ©trique) | Tracking 20â€“40 ms/image Ã  640Ã—480 â†’ pose 15 Hz | 1â€“2 cÅ“urs CPU PC | 0 â‚¬ | C++ + wrapper Python/ROS ; calibration camÃ©ra requise (chessboard) | ORB-SLAM3 (GPLv3), OpenVSLAM (BSD-2), trÃ¨s mÃ»rs |
| **SLAM mono-inertial** (ORB-SLAM3 VI) | Idem + IMU (gravitÃ© â†’ Ã©chelle mÃ©trique + robustesse en rotation rapide) | Ã‰chelle mÃ©trique 1â€“5 %, dÃ©rive **0,1â€“1 %** | ~idem + IMU Ã  100â€“200 Hz | 2â€“3 cÅ“urs CPU | 0 â‚¬ | IMU du rover streamÃ© via `tl` (Ã  passer de 20 Ã  100â€“200 Hz) | ORB-SLAM3 VI (GPLv3), mÃ»r |
| **SLAM RGB-D** (RealSense D435 ~80 â‚¬, ou depth ARCore du tÃ©lÃ©phone) | Point cloud direct par frame (IR stereo ou ToF) + ICP | Â±1â€“2 % (Â±2â€“4 cm Ã  2 m), nuage dense 640Ã—480@30 | ~30 ms | GPU/CPU PC, ou NPU tÃ©lÃ©phone (ARCore Depth) | 0 â‚¬ si tÃ©lÃ©phone ToF/ARCore, sinon 80 â‚¬ | D435 = USB â†’ sur PC ou tÃ©lÃ©phone USB-C OTG (pas sur le Pico !) ; ARCore Depth API = 0 â‚¬ sur Android compatible | librealsense2, RTAB-Map (LGPL), ARCore Depth API â€” mÃ»rs |
| **Lidar 2D** (RPLIDAR A1M8 ~80 â‚¬, ou LD19 ~60 â‚¬) | Balayage laser 360Â°, scan matching (ICP 2D) â†’ carte 2D + odomÃ©trie | Â±3 cm, dÃ©rive < 1 % sur une piÃ¨ce ; carte 2D 5 cm/px | Scan 5,5â€“10 Hz â†’ pose 5â€“10 Hz | LÃ©ger : parsing UART sur Pico possible, SLAM sur PC | **~60â€“90 â‚¬** | UART 115200 bps â†’ Pico â†’ WiFi â†’ PC ; `hector_slam` (BSD) / Cartographer (Apache-2.0) | Protocole LD/A1 documentÃ©, drivers ouverts (MIT) â€” trÃ¨s mÃ»rs |
| **Lidar 3D** (RPLIDAR S3, Unitree L1) | Nuage 3D complet | cm | 10 Hz | PC | **300â€“500 â‚¬** âŒ hors budget | â€” | mÃ»rs mais hors budget |
| **PhotogrammÃ©trie / SfM offline** (COLMAP, OpenMVG) | Milliers d'images fixes â†’ reconstruction dense offline | mmâ€“cm (avec mire de scale) | Minutesâ€“heures | GPU PC | 0 â‚¬ | Pipeline offline, export mesh/point cloud â†’ Three.js | COLMAP (BSD), OpenMVG, OpenMVS â€” mÃ»rs, **offline uniquement** |
| **Depth-from-stereo 2Ã— ESP32-CAM (~10 â‚¬ piÃ¨ce)** | 2 camÃ©ras, baseline B, disparitÃ© | Ïƒ_z = zÂ²Ïƒ_d/(fB) : Â±10 cm Ã  3 m (B=8 cm) | 2â€“5 fps (SGM 320Ã—240 sur ESP32) | ESP32 (240 MHz, 8 Mo PSRAM) | ~20 â‚¬ | Synchro matÃ©rielle absente â†’ appariement instable ; WiFi double flux | Possible mais **fragile et lent** â€” dÃ©conseillÃ© sauf expÃ©rience |
| **Depth monoculaire par NN** (MiDaS, Depth Anything V2) | RÃ©seau estimant la profondeur dense d'une image | Relative : AbsRel ~0,10â€“0,20 ; **mÃ©trique indoor (DA-V2 metric) : ~5â€“10 %** (Â±15â€“25 cm Ã  3 m) | MiDaS small 256Ã—256 : 30â€“60 ms CPU tel, ~10 ms GPU ; DA-V2 small 518Ã—518 : 10â€“20 fps RTX, 2â€“5 fps CPU | NPU/GPU tel ou GPU PC | 0 â‚¬ | TFLite/HuggingFace prÃªts ; Ã  combiner avec la pose SLAM pour un nuage mÃ©trique colorÃ© | MiDaS (MIT), Depth Anything V2 (Apache-2.0) â€” trÃ¨s mÃ»rs |
| **Fusion capteurs EKF** (odomÃ©trie roues + IMU + visuel) | Filtre d'Ã©tat 3â€“6 ddl : encodeurs (0,365 mm/imp) + gyro Z + pose visuelle | **0,5â€“2 %** de la distance, cap < 1Â°/10 m (gyro calibrÃ©) | < 10 ms | NÃ©gligeable (PC) | 0 â‚¬ (capteurs dÃ©jÃ  lÃ ) | `Mapper` existe dÃ©jÃ  cÃ´tÃ© PC (`rover_app.py`) â†’ Ã  Ã©tendre en EKF 6 ddl | Filtre complÃ©mentaire/EKF standard, `robot_localization` (ROS2) en option â€” trÃ¨s mÃ»r |

### 2.2 DÃ©tection / suivi de personne & gestes

| Approche | Principe | PrÃ©cision | Latence | Compute | CoÃ»t | IntÃ©gration | MaturitÃ© / librairies |
|---|---|---|---|---|---|---|---|
| **MediaPipe Tasks (EfficientDet-Lite) sur tÃ©lÃ©phone** | DÃ©tection d'objets TFLite, delegate GPU/NNAPI | mAP COCO ~25 (person AP ~45) ; fiable Ã  1â€“10 m | 10â€“25 ms/image | NPU/GPU tel | 0 â‚¬ | Kotlin + `tasks-vision` ; envoi des coordonnÃ©es en JSON sur `:9091` | MediaPipe (Apache-2.0) â€” trÃ¨s mÃ»r, recommandÃ© |
| **YOLOv8-nano** (Ultralytics) | DÃ©tecteur one-stage, 3,2 M params, 8,7 GFLOPs | mAP 37,3 (person AP ~59) â€” meilleur qu'EfficientDet-Lite0 | 15â€“30 ms tel (NNAPI), 25 ms CPU PC | NPU tel ou CPU PC | 0 â‚¬ | Export TFLite int8 â†’ Android, ou ONNX â†’ PC | Ultralytics (âš ï¸ **AGPL-3.0** â€” OK projet Ã©tudiant, licence entreprise si commercial) |
| **MediaPipe Pose** (33 landmarks) | DÃ©tection + squelette + tracking intÃ©grÃ©s, mono/multi personne | Bonne Ã  1â€“5 m, 30+ fps tel | 20â€“40 ms tel | GPU tel | 0 â‚¬ | Kotlin `tasks-vision` PoseLandmarker | Apache-2.0 â€” trÃ¨s mÃ»r |
| **ByteTrack** | Association IoU multi-objets (pas d'apparence) | Bonne Ã  15 fps ; ID switches en occlusion | ~5â€“10 ms | CPU PC | 0 â‚¬ | Python, plug sur YOLO/EfficientDet | Open-source (licence du dÃ©pÃ´t Ã  vÃ©rifier) â€” mÃ»r |
| **DeepSORT** | ByteTrack + embedding d'apparence 128-d (rÃ©-identification) | Meilleure en occlusion longue | 20â€“50 ms (embedding) | CPU/GPU PC | 0 â‚¬ | Python | DeepSORT (GPLv3) â€” mÃ»r |
| **MediaPipe Hands** (gestes #18) | 21 landmarks main, gestes par rÃ¨gles sur doigts levÃ©s | > 95 % sur 4â€“6 gestes distincts, main Ã  0,5â€“2 m | 20â€“40 ms tel | GPU tel | 0 â‚¬ | Kotlin, commande rover directe (tel dÃ©jÃ  connectÃ© TCP 4242) | Apache-2.0 â€” trÃ¨s mÃ»r, **recommandÃ© pour #18** |

### 2.3 Jumeau numÃ©rique (rendu #13)

| Approche | Principe | QualitÃ© | Latence | Compute | CoÃ»t | IntÃ©gration | MaturitÃ© |
|---|---|---|---|---|---|---|---|
| **Three.js + GLB du rover (depuis CATIA) + nuage SLAM/depth** | Viewer web (dÃ©jÃ  prÃ©vu PC-7), modÃ¨le animÃ© par la pose estimÃ©e, environnement = point cloud | Nuage sparse (SLAM) ou dense (depth-NN) ; rover fidÃ¨le au modÃ¨le CAO | < 500 ms (KPI) | GPU navigateur (WebGL) | 0 â‚¬ | Export CATIA â†’ STEP AP242 â†’ GLB (FreeCAD/Blender, dÃ©cimer < 100k tris, < 5 Mo) ; pose via WebSocket JSON ; points via WebSocket binaire | Three.js (MIT), GLTFLoader â€” mÃ»rs |
| **Open3D / viser cÃ´tÃ© PC** | Visualisation point cloud native Python | TrÃ¨s bonne (filtres, voxels, ICP) | ~30â€“60 ms | CPU/GPU PC | 0 â‚¬ | Open3D (MIT) en fenÃªtre sÃ©parÃ©e ou streaming vers Three.js | MÃ»r |
| **ROS2 RViz2 / Foxglove** | Viewer standard robotique | Bonne | ~100 ms | PC | 0 â‚¬ | Si migration ROS2 (Phase 4) | Apache-2.0 â€” mÃ»r |

---

## 3. Classement recommandÃ© par cas d'usage (podiums)

### ðŸ“ Positionnement sur carte (#6, #15, navigation)
1. **Fusion odomÃ©trie roues + IMU (+ correction visuelle EKF)** â€” 0 â‚¬ (capteurs dÃ©jÃ  embarquÃ©s), fonctionne dans le noir et sans texture, dÃ©rive 0,5â€“2 %, cap < 1Â°/10 m. Socle indispensable. Le `Mapper` PC existe dÃ©jÃ , Ã  durcir.
2. **Lidar 2D RPLIDAR A1M8 (~80 â‚¬)** â€” carte 2D 360Â° fiable (Â±3 cm, dÃ©rive < 1 %), remplace avantageusement le balayage servo 19 pts pour l'Ã©vitement. Meilleur rapport robustesse/prix.
3. **SLAM visuel mono-inertial (ORB-SLAM3 VI, 0 â‚¬)** â€” gratuit et mÃ©trique grÃ¢ce Ã  l'IMU, mais dÃ©pend de la texture et de la lumiÃ¨re ; Ã  utiliser comme **correction** dans l'EKF, pas seul.
4. SLAM mono pur â€” Ã  Ã©viter seul (Ã©chelle fausse, dÃ©rive 1â€“5 %).

### ðŸ¥½ Jumeau numÃ©rique 3D temps rÃ©el (#13 â€” objectif principal)
1. **PC : SLAM mono-inertial (ORB-SLAM3) + depth dense par NN (Depth Anything V2 metric ou MiDaS) + GLB du rover animÃ© dans Three.js** â€” 0 â‚¬, atteint le KPI (> 10 000 pts, latence < 500 ms) : nuage colorÃ© dense unprojectÃ© frame par frame + pose + modÃ¨le CAO animÃ© (roues depuis `tl c0..c3`, tourelle depuis l'angle servo).
2. **Lidar 2D (~80 â‚¬) â†’ nuage "2.5D" + carte 2D** â€” plus fiable mais visuellement pauvre (pas de vraies hauteurs) ; excellent complÃ©ment pour la carte de navigation.
3. **RGB-D (D435 80 â‚¬ cÃ´tÃ© PC, ou ARCore Depth 0 â‚¬ si tÃ©lÃ©phone compatible)** â€” nuage dense direct de meilleure qualitÃ©, mais camÃ©ra fixe au PC ou contrainte de placement sur le tÃ©lÃ©phone.
4. **PhotogrammÃ©trie offline COLMAP** â€” qualitÃ© maximale pour un modÃ¨le statique de la piÃ¨ce (dÃ©mo/compÃ©), mais **pas temps rÃ©el**.

### ðŸ‘¤ Suivi de personne (#9)
1. **MediaPipe Tasks (EfficientDet-Lite0) ou MediaPipe Pose sur le tÃ©lÃ©phone** â€” 0 â‚¬, 10â€“40 ms, coordonnÃ©es envoyÃ©es en JSON au PC/rover (`track <x,y>`) ; latence bout-en-bout ~50â€“250 ms.
2. **YOLOv8-n + ByteTrack sur PC** (sur le flux MJPEG) â€” plus prÃ©cis (person AP ~59) mais + latence rÃ©seau ; Ã  choisir si le tÃ©lÃ©phone est limitÃ©.
3. **DeepSORT** â€” uniquement si occlusions longues frÃ©quentes (rÃ©-identification par apparence).

### âœ‹ Gestes de la main (#18)
1. **MediaPipe Hands sur le tÃ©lÃ©phone** (la camÃ©ra du rover voit la main devant lui) â€” 21 landmarks, 4â€“6 gestes par rÃ¨gles, latence bout-en-bout ~100â€“150 ms, taux > 95 %. Commandes directes vers le rover (le tÃ©lÃ©phone est dÃ©jÃ  client TCP 4242).
2. MÃªme pipeline cÃ´tÃ© PC sur le flux MJPEG â€” si besoin de plus de classes ou d'un overlay spectateur (prÃ©vu PC-1).

### ðŸ›¡ï¸ Ã‰vitement prÃ©dictif (#15)
1. **Scan SRF05 continu (dÃ©jÃ  lÃ ) + fusion vitesse â†’ zone de freinage** dessinÃ©e sur mini-carte/radar â€” 0 â‚¬, arrÃªt anticipÃ© > 40 cm.
2. **+ Lidar 2D (~80 â‚¬)** â€” remplacement 360Â°/8 Hz du balayage servo, bien meilleur en mouvement.
3. **+ depth relatif MiDaS** â€” pour les obstacles hors plan du sol (tables, chaises basses).

---

## 4. Architecture proposÃ©e â€” qui calcule quoi

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”   UART lidar (opt.)    â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚  LIDAR 2D    â”‚ â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–¶ â”‚  RASPBERRY PI PICO W  (AUCUNE vision)      â”‚
â”‚  (opt. 80â‚¬)  â”‚   scan brut WiFi â”€â”€â”€â–¶ â”‚  - exÃ©cute les commandes (move/go/turn)   â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜                      â”‚  - remonte capteurs bruts :                â”‚
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”   TCP 4242 (texte) â”€â–¶ â”‚    tl 15 champs / 50 ms (encodeurs, IMU,   â”‚
â”‚ TÃ‰LÃ‰PHONE    â”‚ â—€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ â”‚    bat, temp)  ~5 Ko/s                     â”‚
â”‚ Android      â”‚   MJPEG 640Ã—480@15 â”€â–¶ â”‚    scan 19 pts, dist                       â”‚
â”‚ (sur rover)  â”‚   push TCP :9090 â”€â”€â”€â–¶ â”‚  - PAS de dÃ©codage vidÃ©o, RAM insuffisante â”‚
â””â”€â”€â”€â”€â”€â”€â”¬â”€â”€â”€â”€â”€â”€â”€â”˜   (0,4â€“0,9 Mo/s)      â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
       â”‚ camÃ©ra locale
       â”‚  â”œâ”€ MediaPipe Hands (gestes #18) â”€â”€â–¶ commandes rover direct (TCP 4242)  ~100â€“150 ms
       â”‚  â”œâ”€ MediaPipe/EfficientDet (pers. #9) â”€â–¶ coords JSON â”€â–¶ PC :9091 et/ou rover
       â”‚  â””â”€ (opt.) ARCore Depth / MiDaS TFLite â”€â–¶ depth map downsampled â”€â–¶ PC
       â–¼
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚  PC station de commande (victus-hugo)                                        â”‚
â”‚  - PushReader :9090 (existant) â†’ OpenCV decode                               â”‚
â”‚  - SLAM ORB-SLAM3 mono-inertial (IMU rover Ã  100â€“200 Hz via tl) â†’ pose 6 ddl â”‚
â”‚  - Depth NN (Depth Anything V2 / MiDaS) â†’ nuage dense colorÃ© par frame       â”‚
â”‚  - EKF fusion odo+IMU+visuel (Mapper Ã©tendu) â†’ POSE FINALE (x,y,cap)         â”‚
â”‚  - Rendu : mini-carte 2D (tkinter) + viewer 3D Three.js (PC-1/PC-7)          â”‚
â”‚    Â· point cloud : WebSocket binaire (Float32 xyz + Uint8 rgb, 5â€“20k pts)    â”‚
â”‚    Â· pose rover + Ã©tats : WebSocket JSON (~10 Hz)                            â”‚
â”‚    Â· modÃ¨le rover : GLB (export CATIAâ†’STEPâ†’GLB), animÃ© par la pose           â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

**Flux de donnÃ©es et formats**

| Flux | Canal | Format | DÃ©bit |
|---|---|---|---|
| Commandes PC/tel â†’ rover | TCP 4242 (existant, texte) | `move vx vy w`, `track x y`â€¦ | ~0,1 kbit/s |
| TÃ©lÃ©mÃ©trie rover â†’ PC | TCP 4242, `tl` / 50 ms | texte 15 champs (Ã  monter Ã  100â€“200 Hz pour l'IMU si SLAM VI) | ~5 Ko/s |
| VidÃ©o tel â†’ PC | push TCP :9090 (existant) | MJPEG 640Ã—480@15 | **0,4â€“0,9 Mo/s (dominant)** |
| MÃ©tadonnÃ©es vision (dÃ©tection, gestes, pose SLAM) | TCP/WS JSON :9091 telâ†’PC ; WS local PCâ†’UI | JSON (x,y,w,h,score,label / geste / pose) | < 2 Ko/s |
| Point cloud live â†’ viewer 3D | WebSocket binaire local | ArrayBuffer little-endian (xyz float32 + rgb uint8), 5â€“20k pts | 0,4â€“3 Mo/s **en local** |
| Scan lidar (opt.) | UARTâ†’Picoâ†’WiFiâ†’PC | binaire ou texte `pt angle cm` | ~10â€“30 Ko/s |

**Bande passante 4G totale** : ~0,5â€“1 Mo/s montant (vidÃ©o dominante) + ~10 Ko/s mÃ©ta â†’ compatible 4G (uplink 5â€“20 Mbit/s), mais en DERP dÃ©gradÃ© : fallback 480p@10 fps (~0,2 Mo/s) ou migration **H.264/WebRTC** (0,3â€“0,8 Mbit/s, Ã·5â€“10). Ne jamais streamer le point cloud sur la 4G : le SLAM tourne sur le PC, seuls les mÃ©ta (pose, 5â€“20k pts downsample) passent en local PCâ†’UI.

**ROS2 ou pas ?** Recommandation : **non pour l'instant**. Le protocole maison TCP 4242 texte est dÃ©jÃ  en place, testÃ©, Ã  faible latence, et suffisant. PrÃ©voir dÃ¨s maintenant des **messages JSON** pour les mÃ©tadonnÃ©es vision (facilite une migration ultÃ©rieure). ROS2 (Humble/Iron, Apache-2.0, `rclpy`, Nav2, rosbag2) Ã  considÃ©rer en Phase 4 pour le **multirover (#17)** ou si le labo a dÃ©jÃ  une infra ROS2 â€” `micro-ROS` sur Pico resterait overkill.

---

## 5. Plan de PoC incrÃ©mental (valider chaque brique avant intÃ©gration)

| PoC | DurÃ©e estimÃ©e | Objectif | Comment mesurer le succÃ¨s |
|---|---|---|---|
| **PoC 0 â€” prÃ©-requis** | 1 j | (a) Calibrer la camÃ©ra du tÃ©lÃ©phone (chessboard 9Ã—6, 25 images, OpenCV â†’ `intrinsics.json`) â€” **indispensable Ã  tout SLAM** ; (b) logger fps/latence rÃ©els du flux MJPEG ; (c) exporter le rover en GLB (box + 4 roues cylindriques d'abord, modÃ¨le CATIAâ†’STEPâ†’GLB ensuite) | Erreur de reprojection calibration < 0,5 px ; GLB < 5 Mo chargeable dans Three.js |
| **PoC 1 â€” dÃ©tection personne sur tÃ©lÃ©phone** | 2 j | MediaPipe Tasks (EfficientDet-Lite0, TFLite GPU delegate) sur la camÃ©ra locale Ã  15â€“20 fps â†’ coordonnÃ©es normalisÃ©es en JSON vers le PC (:9091) â†’ overlay bounding box sur la vidÃ©o PC + log | DÃ©tection > 90 % Ã  1â€“3 m, latence dÃ©tectionâ†’affichage < 300 ms, robuste Ã  une occlusion partielle |
| **PoC 2 â€” SLAM mono sur PC** | 3 j | ORB-SLAM3 (ou OpenVSLAM) d'abord sur sÃ©quence EuRoC (offline), puis webcam live, puis **flux MJPEG rÃ©el du tÃ©lÃ©phone** via le `PushReader` existant â†’ pose 6 ddl streamÃ©e en JSON | DÃ©rive mesurÃ©e sur parcours boucle 10 m : mono pur 1â€“5 %, mono-inertial < 1 % ; latence pose < 300 ms ; dÃ©gradation JPEG quantifiÃ©e vs webcam |
| **PoC 3 â€” jumeau 3D live dans le viewer** â­ | 4 j | (a) nuage sparse ORB-SLAM3 â†’ Three.js dans `mockup_interface.html`/PC-7 ; (b) depth dense Depth Anything V2/MiDaS par frame, unprojectÃ©e avec la pose â†’ 30â€“50k pts downsample â†’ WebSocket binaire ; (c) GLB du rover animÃ© (pose fusion odo+IMU+SLAM, roues `tl c0..c3`, tourelle) | **KPI #13 : > 10 000 points live, latence affichage < 500 ms** |
| **PoC 4 â€” gestes main (#18)** | 2 j (parallÃ©lisable) | MediaPipe Hands sur le tÃ©lÃ©phone â†’ 4 gestes (ðŸ‘†âœ‹ðŸ‘‰ðŸ¤™) â†’ commandes rover directes (`move`/`stop`/`scan`) | Taux de reconnaissance > 85 %, latence gesteâ†’moteurs < 300 ms |
| **PoC 5 â€” (optionnel, 80 â‚¬) lidar 2D** | 3 j | RPLIDAR A1 â†’ UART â†’ Pico (parser simple) â†’ WiFi â†’ PC â†’ hector_slam/Cartographer â†’ carte 2D, comparaison de dÃ©rive vs SLAM visuel | Carte 2D 5 cm/px, dÃ©rive < 1 % sur la piÃ¨ce, scan 360Â° Ã  5â€“10 Hz |

Ordre conseillÃ© : PoC 0 â†’ PoC 1 + PoC 4 en parallÃ¨le (tÃ©lÃ©phone seul, sans SLAM) â†’ PoC 2 â†’ PoC 3 â†’ PoC 5 si budget.

---

## 6. RÃ©sumÃ© (15 lignes max)

- **Limites clÃ©s** : aucune profondeur mÃ©trique absolue en camÃ©ra 2D seule (Ã©chelle inconnue â€” l'ancrer via IMU/odomÃ©trie) ; aucun traitement possible sur le Pico W (264 Ko RAM, pas de FPU, USB device only) ; MJPEG 640Ã—480@15 fps + 4G (10â€“150 ms) â†’ viser < 500 ms de latence, pas du "temps rÃ©el" 100 ms ; SLAM muet en rotation pure/sans texture/dans le noir ; stereo ESP32-CAM (base 8 cm) = Â±10 cm Ã  3 m, insuffisant ; RGB-D IR aveuglÃ© par le soleil.
- **Top 3 des approches recommandÃ©es** :
  1. **Fusion odomÃ©trie roues (0,365 mm/imp) + IMU + SLAM visuel mono-inertial (ORB-SLAM3 VI) en EKF cÃ´tÃ© PC** â€” positionnement robuste 0,5â€“2 %, 0 â‚¬.
  2. **Jumeau 3D (#13) : SLAM VI + depth dense par NN (Depth Anything V2 metric / MiDaS) unprojectÃ© + GLB du rover (CATIAâ†’STEPâ†’GLB) animÃ© dans Three.js** â€” 0 â‚¬, atteint le KPI > 10 k pts / < 500 ms.
  3. **TÃ©lÃ©phone = capteur intelligent** : MediaPipe Hands (gestes #18, ~100â€“150 ms) + EfficientDet/MediaPipe Pose (suivi personne #9) en TFLite GPU, mÃ©tadonnÃ©es JSON vers PC/rover ; lidar 2D RPLIDAR A1 (~80 â‚¬) en option si budget pour une carte 2D 360Â° fiable.
- **Premier PoC Ã  lancer** : **PoC 0 + PoC 1** â€” calibrer la camÃ©ra du tÃ©lÃ©phone (chessboard, < 0,5 px) puis dÃ©tection de personne MediaPipe on-device envoyant les coordonnÃ©es au PC pour overlay sur la vidÃ©o : valide camÃ©ra, infÃ©rence embarquÃ©e et canal de mÃ©tadonnÃ©es, sans dÃ©pendre du SLAM.

*Document d'Ã©tude uniquement â€” aucune modification de code, aucun push.*
=======
# Ã°Å¸â€Â­ VISION_ETUDE.md Ã¢â‚¬â€ FaisabilitÃƒÂ© & limites du traitement d'image/vidÃƒÂ©o (Astra-Rover)

> Ãƒâ€°tude de faisabilitÃƒÂ© des objectifs vision de la roadmap : **#13 Ã¢Â­Â jumeau numÃƒÂ©rique 3D temps rÃƒÂ©el**,
> **#9 suivi de personne**, **#18 gestes de la main**, **#6/#15 carte 3D & ÃƒÂ©vitement via vidÃƒÂ©o**,
> positionnement sur carte via le flux vidÃƒÂ©o.
> Contexte lu : `ROADMAP.md`, `GUIDE.md` (build 1415), `SCHEMA_INTERFACE.md`.
> RÃƒÂ¨gle : ce document est une ÃƒÂ©tude Ã¢â‚¬â€ **aucun code n'est modifiÃƒÂ©**, rien n'est poussÃƒÂ© sur GitHub.

---

## 0. Contexte matÃƒÂ©riel et rÃƒÂ©seau Ã¢â‚¬â€ chiffres clÃƒÂ©s

| Ãƒâ€°lÃƒÂ©ment | RÃƒÂ©alitÃƒÂ© | ConsÃƒÂ©quence pour la vision |
|---|---|---|
| Rover = Pico W (RP2040) | 2Ãƒâ€” Cortex-M0+ @ 133 MHz, **264 Ko SRAM, pas de FPU**, WiFi CYW43439, **USB *device* uniquement** (pas d'hÃƒÂ´te USB) | **Aucun traitement d'image possible embarquÃƒÂ©.** DÃƒÂ©coder un seul JPEG 640Ãƒâ€”480 = ~300 Ko RGB > RAM totale. Le Pico exÃƒÂ©cute des commandes et remonte des capteurs bruts. Aucun pÃƒÂ©riphÃƒÂ©rique USB (camÃƒÂ©ra, lidar USB, RealSense) ne peut se brancher dessus Ã¢â‚¬â€ un lidar ne peut passer que par **UART**. |
| CamÃƒÂ©ra = tÃƒÂ©lÃƒÂ©phone Android embarquÃƒÂ© | Flux **MJPEG 640Ãƒâ€”480 ~15 fps**, push TCP `:9090` vers le PC, pull `:8081` en secours | Capteur correct, mais compression JPEG + 15 fps + rÃƒÂ©seau 4G = source principale de dÃƒÂ©gradation (voir Ã‚Â§1.3). |
| RÃƒÂ©seau | 4G via hotspot tÃƒÂ©lÃƒÂ©phone + Tailscale (WireGuard). Latence mesurÃƒÂ©e **10Ã¢â‚¬â€œ150 ms**, dÃƒÂ©bit variable (DERP si pas de lien direct) | Toute la chaÃƒÂ®ne bout-en-bout a une latence plancher de 10Ã¢â‚¬â€œ150 ms. Le "temps rÃƒÂ©el" vise < 500 ms (KPI #13), pas < 100 ms. |
| Calcul disponible | **TÃƒÂ©lÃƒÂ©phone Android** (GPU mobile, NPU sur certains modÃƒÂ¨les) ou **PC** (GPU ÃƒÂ©ventuel) | Toute l'infÃƒÂ©rence lourde tourne sur tÃƒÂ©lÃƒÂ©phone ou PC, jamais sur le Pico. |
| Capteurs existants | Encodeurs Yahboom 45Ãƒâ€”13 imp/tour, roue ÃƒËœ 68 mm Ã¢â€ â€™ **1 impulsion = 0,365 mm** ; IMU MPU-6050 (gyro seul, ODR 20 Hz dans le firmware, `bias` calibrate ~10 s) ; SRF05 sur servo SG90 (2 cmÃ¢â‚¬â€œ4 m, ~1 cm, scan 19 pts/180Ã‚Â°) | L'odomÃƒÂ©trie roues + le gyro Z sont des **rÃƒÂ©fÃƒÂ©rentiels de secours excellents et gratuits** pour la vision (ÃƒÂ©chelle, cap, ZUPT ÃƒÂ  l'arrÃƒÂªt). |
| TÃƒÂ©lÃƒÂ©mÃƒÂ©trie | `telemetry 1` Ã¢â€ â€™ ligne `tl` 15 champs toutes les **50 ms** (~250 B Ã¢â€ â€™ ~5 Ko/s) | Flux dÃƒÂ©jÃƒÂ  en place pour alimenter un SLAM visuel-inertial ou un filtre de fusion. |
| Budget accessoires | < 150 Ã¢â€šÂ¬ | Ãƒâ€°limine les lidars 3D (Ã¢â€°Â¥ 300 Ã¢â€šÂ¬) et l'Azure Kinect (~250 Ã¢â€šÂ¬). |
| Bande passante vidÃƒÂ©o mesurÃƒÂ©e (ordre de grandeur) | MJPEG 640Ãƒâ€”480@15 fps, qualitÃƒÂ© ~75 : **25Ã¢â‚¬â€œ60 Ko/image Ã¢â€ â€™ 0,4Ã¢â‚¬â€œ0,9 Mo/s (3Ã¢â‚¬â€œ7 Mbit/s)**. 720p@15 MJPEG : 1,2Ã¢â‚¬â€œ2,2 Mo/s (trop pour la 4G). H.264 640Ãƒâ€”480@15 : **0,3Ã¢â‚¬â€œ0,8 Mbit/s** (ÃƒÂ·5Ã¢â‚¬â€œ10 vs MJPEG) | La 4G tient le MJPEG 640Ãƒâ€”480, mais en DERP dÃƒÂ©gradÃƒÂ© prÃƒÂ©voir un fallback 480p@10 fps ou un passage H.264/WebRTC. |

---

## 1. Limites physiques et pratiques par fonctionnalitÃƒÂ©

### 1.1 Jumeau numÃƒÂ©rique 3D temps rÃƒÂ©el depuis une seule camÃƒÂ©ra 2D (#13)

- **AmbiguÃƒÂ¯tÃƒÂ© d'ÃƒÂ©chelle fondamentale** : une camÃƒÂ©ra 2D seule ne fournit aucune profondeur mÃƒÂ©trique absolue. La profondeur monoculaire n'est observable que **ÃƒÂ  un facteur d'ÃƒÂ©chelle prÃƒÂ¨s** (inconnu). Sans rÃƒÂ©fÃƒÂ©rentiel, un rover de 30 cm peut ÃƒÂªtre reconstruit comme faisant 3 m. C'est la limite nÃ‚Â°1, incontournable en monoculaire pur.
  - Contournements possibles et leurs prÃƒÂ©cisions : (a) **IMU** (ORB-SLAM3 mono-inertial) : la gravitÃƒÂ© donne l'ÃƒÂ©chelle mÃƒÂ©trique, erreur typ. **1Ã¢â‚¬â€œ5 %** ; (b) **odomÃƒÂ©trie roues** : ÃƒÂ©chelle directe, le facteur est connu (0,365 mm/imp) ; (c) **hauteur camÃƒÂ©ra connue + plan sol** : ÃƒÂ©chelle via homographie du sol, valable seulement sur sol plat.
- **DÃƒÂ©rive (drift)** : SLAM monoculaire pur : dÃƒÂ©rive typique **1Ã¢â‚¬â€œ5 % de la distance parcourue**, ÃƒÂ©chelle fausse ; avec loop closure sur trajectoire fermÃƒÂ©e : < 0,5 %. SLAM mono-inertial : dÃƒÂ©rive **0,1Ã¢â‚¬â€œ1 %**, ÃƒÂ©chelle mÃƒÂ©trique. La dÃƒÂ©rive croÃƒÂ®t avec la distance et explose en l'absence de texture.
- **Cas dÃƒÂ©gÃƒÂ©nÃƒÂ©rÃƒÂ©s** : rotation pure (pas de parallaxe Ã¢â€ â€™ aucune triangulation possible), surfaces sans texture (murs blancs, sol uni), textures rÃƒÂ©pÃƒÂ©titives (carrelage), flou de mouvement.
- **Flou de mouvement ÃƒÂ  15 fps** : ÃƒÂ  640 px / FOV ~60Ã‚Â°, 1 px Ã¢â€°Ë† 3,3 mm ÃƒÂ  2 m. Un rover ÃƒÂ  0,5 m/s avec une exposition de 1/60 s produit un flou de ~8 mm Ã¢â€°Ë† **2,5 px** : significatif pour le matching de features proches. Recommandation : verrouiller l'exposition Ã¢â€°Â¥ 1/120 s cÃƒÂ´tÃƒÂ© tÃƒÂ©lÃƒÂ©phone.
- **Artefacts JPEG** : blocs DCT 8Ãƒâ€”8, ringing autour des contours Ã¢â€ â€™ bruit sur les keypoints ORB. ORB-SLAM reste robuste (RANSAC), mais la prÃƒÂ©cision des features baisse d'environ 10Ã¢â‚¬â€œ30 % vs flux non compressÃƒÂ©.
- **Latence** : trame 66 ms (15 fps) + tracking 20Ã¢â‚¬â€œ40 ms + rÃƒÂ©seau 10Ã¢â‚¬â€œ150 ms + rendu 16 ms Ã¢â€ â€™ **pose affichÃƒÂ©e ÃƒÂ  10Ã¢â‚¬â€œ15 Hz avec 100Ã¢â‚¬â€œ250 ms de latence** : compatible du KPI #13 (< 500 ms, > 10 000 points) **si le SLAM tourne sur le PC**. Sur tÃƒÂ©lÃƒÂ©phone seul en CPU : ~8Ã¢â‚¬â€œ12 fps, jouable mais moins fluide.
- **Nuage de points** : un SLAM monoculaire classique ne produit qu'un nuage **sparse** (5 000Ã¢â‚¬â€œ20 000 points). Pour un vrai jumeau 3D dense, il faut ajouter une **estimation de profondeur dense par rÃƒÂ©seau de neurones** (MiDaS / Depth Anything V2, voir Ã‚Â§2) par frame, unprojectÃƒÂ©e avec la pose SLAM.

### 1.2 Suivi de personne (#9)

- **Distance max de dÃƒÂ©tection** : rÃƒÂ©solution angulaire 640 px / 60Ã‚Â° Ã¢â€°Ë† 0,094Ã‚Â°/px Ã¢â€ â€™ 1 px Ã¢â€°Ë† 1,64 mm Ãƒâ€” d. Une personne de 1,75 m occupe ~1070/d px. Seuil de dÃƒÂ©tection fiable ~24 px Ã¢â€ â€™ **d_max thÃƒÂ©orique ~44 m, pratique 8Ã¢â‚¬â€œ15 m avec le MJPEG** (ÃƒÂ  2 m : ~535 px, trÃƒÂ¨s confortable ; ÃƒÂ  5 m : ~214 px ; ÃƒÂ  10 m : ~107 px).
- **Occlusion** : dÃƒÂ©tection partielle OK jusqu'ÃƒÂ  ~30Ã¢â‚¬â€œ40 % d'occlusion. Occlusion totale Ã¢â€ â€™ perte de piste. La **rÃƒÂ©-identification aprÃƒÂ¨s occlusion longue est non fiable sans modÃƒÂ¨le d'apparence** (DeepSORT ajoute un embedding 128-d, lourd sur tÃƒÂ©lÃƒÂ©phone) ; avec ByteTrack (IoU seul), les changements d'ID sont frÃƒÂ©quents en foule.
- **Foule** : multi-personnes dÃƒÂ©tectable, mais ID switches frÃƒÂ©quents au-delÃƒÂ  de ~3 personnes proches. Le KPI roadmap (1Ã¢â‚¬â€œ3 m, < 10 % de perte de lock) est atteignable en intÃƒÂ©rieur ÃƒÂ©clairÃƒÂ© avec une seule cible.
- **LumiÃƒÂ¨re** : les dÃƒÂ©tecteurs modernes tiennent jusqu'ÃƒÂ  ~10Ã¢â‚¬â€œ20 lux ; en dessous (nuit sans IR), ÃƒÂ©chec. Contre-jour fort Ã¢â€ â€™ baisses de score, prÃƒÂ©voir un seuil de confiance ~0,5 et une hystÃƒÂ©rÃƒÂ©sis de lock.
- **Latence** : infÃƒÂ©rence on-device 15Ã¢â‚¬â€œ40 ms + envoi coordonnÃƒÂ©es 5 ms + rÃƒÂ©seau 10Ã¢â‚¬â€œ150 ms + commande rover 10 ms Ã¢â€ â€™ **bout-en-bout 50Ã¢â‚¬â€œ250 ms** : suffisant pour orienter une tourelle (`track <x,y>`).

### 1.3 Positionnement sur carte Ã¢â‚¬â€ SLAM visuel via flux MJPEG 15 fps (#6/#15)

- **15 fps est suffisant pour du SLAM** (ORB-SLAM3 tourne ÃƒÂ  30 fps en tracking ; ÃƒÂ  15 fps la baseline inter-frame est plus grande, ce qui aide la triangulation, mais augmente le risque de perte de tracking en rotation rapide > ~10Ã‚Â°/image).
- **MJPEG 640Ãƒâ€”480** : la compression dÃƒÂ©grade les features fines, mais ORB-SLAM3/OpenVSLAM restent robustes (RANSAC). Baisser ÃƒÂ  480p ou 10 fps dÃƒÂ©graderait plus la prÃƒÂ©cision que la compression elle-mÃƒÂªme.
- **PrÃƒÂ©cision atteignable** : mono pur : dÃƒÂ©rive 1Ã¢â‚¬â€œ5 % + ÃƒÂ©chelle inconnue (inutilisable seul pour de la navigation mÃƒÂ©trique). Mono-inertial (IMU du rover streamÃƒÂ© ÃƒÂ  100Ã¢â‚¬â€œ200 Hz Ã¢â‚¬â€ ÃƒÂ  augmenter, le firmware est ÃƒÂ  20 Hz) : ÃƒÂ©chelle mÃƒÂ©trique, dÃƒÂ©rive 0,1Ã¢â‚¬â€œ1 %. **Fusion odomÃƒÂ©trie + IMU + visuel (EKF) : 0,5Ã¢â‚¬â€œ2 %**, la plus robuste.
- **Recalage sur une carte prÃƒÂ©existante** : possible par reconnaissance de lieu (NetVLAD, lourd) ou rechargement de carte ORB-SLAM3 + relocalisation (lÃƒÂ©ger) Ã¢â‚¬â€ faisable offline/cÃƒÂ´tÃƒÂ© PC.
- **Carte 2D vs 3D** : projeter les points SLAM sur le plan sol (hauteur camÃƒÂ©ra connue) donne une **occupancy grid 2D fiable** pour la navigation ; la 3D reste sparse sans depth-NN.

### 1.4 Gestes de la main (#18)

- **MediaPipe Hands** (21 landmarks) tourne ÃƒÂ  **30+ fps sur GPU mobile**, latence d'infÃƒÂ©rence ~20Ã¢â‚¬â€œ40 ms. La main doit occuper **Ã¢â€°Â¥ ~60Ã¢â‚¬â€œ80 px** : ÃƒÂ  640Ãƒâ€”480, une main de 20 cm fait ~122 px ÃƒÂ  1 m, 61 px ÃƒÂ  2 m, 41 px ÃƒÂ  3 m Ã¢â€ â€™ **portÃƒÂ©e pratique 0,5Ã¢â‚¬â€œ2 m devant la camÃƒÂ©ra** (le tÃƒÂ©lÃƒÂ©phone filme vers l'avant : la personne fait les gestes devant le rover). Bien ÃƒÂ©clairÃƒÂ© requis.
- **Reconnaissance** : 4Ã¢â‚¬â€œ6 gestes bien distincts (Ã°Å¸â€˜â€  avance, Ã¢Å“â€¹ stop, Ã°Å¸â€˜â€° droite, Ã°Å¸â€˜Ë† gauche, Ã°Å¸Â¤â„¢ scan) par rÃƒÂ¨gles sur les landmarks (doigts levÃƒÂ©s) : taux > 95 % en conditions nominales, KPI > 85 % rÃƒÂ©aliste.
- **Latence acceptable** : capture+encodage 40Ã¢â‚¬â€œ70 ms + infÃƒÂ©rence 20Ã¢â‚¬â€œ40 ms + TCP local 5 ms + firmware 10 ms + moteurs 10 ms Ã¢â€ â€™ **~100Ã¢â‚¬â€œ150 ms bout-en-bout** : imperceptible pour un humain (rÃƒÂ©action ~200 ms). Le MJPEG dÃƒÂ©grade peu MediaPipe (conÃƒÂ§u pour la vidÃƒÂ©o compressÃƒÂ©e).

### 1.5 Ce qui est IMPOSSIBLE ou non fiable avec ce matÃƒÂ©riel (honnÃƒÂªtetÃƒÂ©)

| Limite | Pourquoi | ConsÃƒÂ©quence |
|---|---|---|
| **Vraie profondeur mÃƒÂ©trique avec une seule camÃƒÂ©ra 2D sans rÃƒÂ©fÃƒÂ©rentiel** | AmbiguÃƒÂ¯tÃƒÂ© d'ÃƒÂ©chelle fondamentale de la vision monoculaire | Impossible en absolu. Toujours ancrer l'ÃƒÂ©chelle (IMU, odomÃƒÂ©trie, hauteur camÃƒÂ©ra). La profondeur "relative" (MiDaS) ne donne que des rapports de distance. |
| **Tout traitement d'image sur le Pico W** | 264 Ko SRAM, pas de FPU, 133 MHz ; un JPEG 640Ãƒâ€”480 = 300 Ko en RGB | Le Pico ne fait que commander et remonter des capteurs. Aucun dÃƒÂ©codage vidÃƒÂ©o embarquÃƒÂ©. |
| **PÃƒÂ©riphÃƒÂ©riques USB sur le rover** | Pico W = USB device only | Pas de RealSense/lidar USB sur le rover. Lidar 2D uniquement en UART, camÃƒÂ©ra uniquement via le tÃƒÂ©lÃƒÂ©phone. |
| **SLAM fiable en rotation pure, sans texture, dans le noir, ou flou > ~5 px/image** | Pas de parallaxe / pas de features / pas de photons / features ÃƒÂ©talÃƒÂ©es | Le SLAM visuel tombe en panne dans ces cas ; c'est pourquoi la fusion odomÃƒÂ©trie+IMU est le socle. |
| **Depth-from-stereo avec 2Ãƒâ€” ESP32-CAM (base ~8 cm)** | ÃÆ’_z Ã¢â€°Ë† zÃ‚Â²Ã‚Â·ÃÆ’_d/(fÃ‚Â·B) ; fÃ¢â€°Ë†554 px (640 px, FOV 60Ã‚Â°), B=8 cm, ÃÆ’_d=0,5 px Ã¢â€ â€™ **Ã‚Â±1 cm ÃƒÂ  1 m, Ã‚Â±4,5 cm ÃƒÂ  2 m, Ã‚Â±10 cm ÃƒÂ  3 m**, sans compter le dÃƒÂ©faut de synchro des deux camÃƒÂ©ras | Insuffisant pour la navigation ; acceptable seulement pour de la dÃƒÂ©tection d'obstacle grossiÃƒÂ¨re. |
| **CamÃƒÂ©ra RGB-D ÃƒÂ  IR (D435) en plein soleil** | L'IR actif est saturÃƒÂ© par le soleil | PortÃƒÂ©e utile 0,3Ã¢â‚¬â€œ3 m **en intÃƒÂ©rieur uniquement**. |
| **RÃƒÂ©-identification de personne aprÃƒÂ¨s longue occlusion** | Sans embedding d'apparence (coÃƒÂ»teux), l'IoT seul ne retrouve pas la bonne identitÃƒÂ© | PrÃƒÂ©voir "perte de cible > 5 s Ã¢â€ â€™ arrÃƒÂªt + scan" (dÃƒÂ©jÃƒÂ  prÃƒÂ©vu dans `SCHEMA_INTERFACE.md` F4). |
| **Temps rÃƒÂ©el < 100 ms de bout en bout sur 4G** | Latence rÃƒÂ©seau seule 10Ã¢â‚¬â€œ150 ms (DERP) | Viser < 500 ms pour le jumeau 3D (KPI), < 300 ms pour gestes/suivi. |
| **NeRF / Gaussian Splatting temps rÃƒÂ©el sur tÃƒÂ©lÃƒÂ©phone** | Plusieurs minutes/image mÃƒÂªme sur GPU PC | Uniquement offline sur PC GPU pour un rendu "dÃƒÂ©mo", jamais live. |
| **SLAM ÃƒÂ  720p MJPEG sur 4G** | 10Ã¢â‚¬â€œ18 Mbit/s montant, dÃƒÂ©bit 4G variable | Rester en 640Ãƒâ€”480@15 MJPEG, ou passer en H.264/WebRTC (0,3Ã¢â‚¬â€œ0,8 Mbit/s). |

---

## 2. Approches possibles Ã¢â‚¬â€ tableau comparatif

Licences indiquÃƒÂ©es d'aprÃƒÂ¨s les dÃƒÂ©pÃƒÂ´ts officiels (open-source ; ÃƒÂ  re-vÃƒÂ©rifier avant un usage commercial, ex. YOLOv8 = AGPL).

### 2.1 Perception 3D & positionnement

| Approche | Principe | PrÃƒÂ©cision attendue | Latence | Compute | CoÃƒÂ»t | IntÃƒÂ©gration | MaturitÃƒÂ© / librairies |
|---|---|---|---|---|---|---|---|
| **SLAM visuel monoculaire** (ORB-SLAM3 mono, OpenVSLAM) | Features ORB + tracking frame-ÃƒÂ -frame + bundle adjustment + loop closure | DÃƒÂ©rive 1Ã¢â‚¬â€œ5 % du trajet, **ÃƒÂ©chelle inconnue** (non mÃƒÂ©trique) | Tracking 20Ã¢â‚¬â€œ40 ms/image ÃƒÂ  640Ãƒâ€”480 Ã¢â€ â€™ pose 15 Hz | 1Ã¢â‚¬â€œ2 cÃ…â€œurs CPU PC | 0 Ã¢â€šÂ¬ | C++ + wrapper Python/ROS ; calibration camÃƒÂ©ra requise (chessboard) | ORB-SLAM3 (GPLv3), OpenVSLAM (BSD-2), trÃƒÂ¨s mÃƒÂ»rs |
| **SLAM mono-inertial** (ORB-SLAM3 VI) | Idem + IMU (gravitÃƒÂ© Ã¢â€ â€™ ÃƒÂ©chelle mÃƒÂ©trique + robustesse en rotation rapide) | Ãƒâ€°chelle mÃƒÂ©trique 1Ã¢â‚¬â€œ5 %, dÃƒÂ©rive **0,1Ã¢â‚¬â€œ1 %** | ~idem + IMU ÃƒÂ  100Ã¢â‚¬â€œ200 Hz | 2Ã¢â‚¬â€œ3 cÃ…â€œurs CPU | 0 Ã¢â€šÂ¬ | IMU du rover streamÃƒÂ© via `tl` (ÃƒÂ  passer de 20 ÃƒÂ  100Ã¢â‚¬â€œ200 Hz) | ORB-SLAM3 VI (GPLv3), mÃƒÂ»r |
| **SLAM RGB-D** (RealSense D435 ~80 Ã¢â€šÂ¬, ou depth ARCore du tÃƒÂ©lÃƒÂ©phone) | Point cloud direct par frame (IR stereo ou ToF) + ICP | Ã‚Â±1Ã¢â‚¬â€œ2 % (Ã‚Â±2Ã¢â‚¬â€œ4 cm ÃƒÂ  2 m), nuage dense 640Ãƒâ€”480@30 | ~30 ms | GPU/CPU PC, ou NPU tÃƒÂ©lÃƒÂ©phone (ARCore Depth) | 0 Ã¢â€šÂ¬ si tÃƒÂ©lÃƒÂ©phone ToF/ARCore, sinon 80 Ã¢â€šÂ¬ | D435 = USB Ã¢â€ â€™ sur PC ou tÃƒÂ©lÃƒÂ©phone USB-C OTG (pas sur le Pico !) ; ARCore Depth API = 0 Ã¢â€šÂ¬ sur Android compatible | librealsense2, RTAB-Map (LGPL), ARCore Depth API Ã¢â‚¬â€ mÃƒÂ»rs |
| **Lidar 2D** (RPLIDAR A1M8 ~80 Ã¢â€šÂ¬, ou LD19 ~60 Ã¢â€šÂ¬) | Balayage laser 360Ã‚Â°, scan matching (ICP 2D) Ã¢â€ â€™ carte 2D + odomÃƒÂ©trie | Ã‚Â±3 cm, dÃƒÂ©rive < 1 % sur une piÃƒÂ¨ce ; carte 2D 5 cm/px | Scan 5,5Ã¢â‚¬â€œ10 Hz Ã¢â€ â€™ pose 5Ã¢â‚¬â€œ10 Hz | LÃƒÂ©ger : parsing UART sur Pico possible, SLAM sur PC | **~60Ã¢â‚¬â€œ90 Ã¢â€šÂ¬** | UART 115200 bps Ã¢â€ â€™ Pico Ã¢â€ â€™ WiFi Ã¢â€ â€™ PC ; `hector_slam` (BSD) / Cartographer (Apache-2.0) | Protocole LD/A1 documentÃƒÂ©, drivers ouverts (MIT) Ã¢â‚¬â€ trÃƒÂ¨s mÃƒÂ»rs |
| **Lidar 3D** (RPLIDAR S3, Unitree L1) | Nuage 3D complet | cm | 10 Hz | PC | **300Ã¢â‚¬â€œ500 Ã¢â€šÂ¬** Ã¢ÂÅ’ hors budget | Ã¢â‚¬â€ | mÃƒÂ»rs mais hors budget |
| **PhotogrammÃƒÂ©trie / SfM offline** (COLMAP, OpenMVG) | Milliers d'images fixes Ã¢â€ â€™ reconstruction dense offline | mmÃ¢â‚¬â€œcm (avec mire de scale) | MinutesÃ¢â‚¬â€œheures | GPU PC | 0 Ã¢â€šÂ¬ | Pipeline offline, export mesh/point cloud Ã¢â€ â€™ Three.js | COLMAP (BSD), OpenMVG, OpenMVS Ã¢â‚¬â€ mÃƒÂ»rs, **offline uniquement** |
| **Depth-from-stereo 2Ãƒâ€” ESP32-CAM (~10 Ã¢â€šÂ¬ piÃƒÂ¨ce)** | 2 camÃƒÂ©ras, baseline B, disparitÃƒÂ© | ÃÆ’_z = zÃ‚Â²ÃÆ’_d/(fB) : Ã‚Â±10 cm ÃƒÂ  3 m (B=8 cm) | 2Ã¢â‚¬â€œ5 fps (SGM 320Ãƒâ€”240 sur ESP32) | ESP32 (240 MHz, 8 Mo PSRAM) | ~20 Ã¢â€šÂ¬ | Synchro matÃƒÂ©rielle absente Ã¢â€ â€™ appariement instable ; WiFi double flux | Possible mais **fragile et lent** Ã¢â‚¬â€ dÃƒÂ©conseillÃƒÂ© sauf expÃƒÂ©rience |
| **Depth monoculaire par NN** (MiDaS, Depth Anything V2) | RÃƒÂ©seau estimant la profondeur dense d'une image | Relative : AbsRel ~0,10Ã¢â‚¬â€œ0,20 ; **mÃƒÂ©trique indoor (DA-V2 metric) : ~5Ã¢â‚¬â€œ10 %** (Ã‚Â±15Ã¢â‚¬â€œ25 cm ÃƒÂ  3 m) | MiDaS small 256Ãƒâ€”256 : 30Ã¢â‚¬â€œ60 ms CPU tel, ~10 ms GPU ; DA-V2 small 518Ãƒâ€”518 : 10Ã¢â‚¬â€œ20 fps RTX, 2Ã¢â‚¬â€œ5 fps CPU | NPU/GPU tel ou GPU PC | 0 Ã¢â€šÂ¬ | TFLite/HuggingFace prÃƒÂªts ; ÃƒÂ  combiner avec la pose SLAM pour un nuage mÃƒÂ©trique colorÃƒÂ© | MiDaS (MIT), Depth Anything V2 (Apache-2.0) Ã¢â‚¬â€ trÃƒÂ¨s mÃƒÂ»rs |
| **Fusion capteurs EKF** (odomÃƒÂ©trie roues + IMU + visuel) | Filtre d'ÃƒÂ©tat 3Ã¢â‚¬â€œ6 ddl : encodeurs (0,365 mm/imp) + gyro Z + pose visuelle | **0,5Ã¢â‚¬â€œ2 %** de la distance, cap < 1Ã‚Â°/10 m (gyro calibrÃƒÂ©) | < 10 ms | NÃƒÂ©gligeable (PC) | 0 Ã¢â€šÂ¬ (capteurs dÃƒÂ©jÃƒÂ  lÃƒÂ ) | `Mapper` existe dÃƒÂ©jÃƒÂ  cÃƒÂ´tÃƒÂ© PC (`rover_app.py`) Ã¢â€ â€™ ÃƒÂ  ÃƒÂ©tendre en EKF 6 ddl | Filtre complÃƒÂ©mentaire/EKF standard, `robot_localization` (ROS2) en option Ã¢â‚¬â€ trÃƒÂ¨s mÃƒÂ»r |

### 2.2 DÃƒÂ©tection / suivi de personne & gestes

| Approche | Principe | PrÃƒÂ©cision | Latence | Compute | CoÃƒÂ»t | IntÃƒÂ©gration | MaturitÃƒÂ© / librairies |
|---|---|---|---|---|---|---|---|
| **MediaPipe Tasks (EfficientDet-Lite) sur tÃƒÂ©lÃƒÂ©phone** | DÃƒÂ©tection d'objets TFLite, delegate GPU/NNAPI | mAP COCO ~25 (person AP ~45) ; fiable ÃƒÂ  1Ã¢â‚¬â€œ10 m | 10Ã¢â‚¬â€œ25 ms/image | NPU/GPU tel | 0 Ã¢â€šÂ¬ | Kotlin + `tasks-vision` ; envoi des coordonnÃƒÂ©es en JSON sur `:9091` | MediaPipe (Apache-2.0) Ã¢â‚¬â€ trÃƒÂ¨s mÃƒÂ»r, recommandÃƒÂ© |
| **YOLOv8-nano** (Ultralytics) | DÃƒÂ©tecteur one-stage, 3,2 M params, 8,7 GFLOPs | mAP 37,3 (person AP ~59) Ã¢â‚¬â€ meilleur qu'EfficientDet-Lite0 | 15Ã¢â‚¬â€œ30 ms tel (NNAPI), 25 ms CPU PC | NPU tel ou CPU PC | 0 Ã¢â€šÂ¬ | Export TFLite int8 Ã¢â€ â€™ Android, ou ONNX Ã¢â€ â€™ PC | Ultralytics (Ã¢Å¡Â Ã¯Â¸Â **AGPL-3.0** Ã¢â‚¬â€ OK projet ÃƒÂ©tudiant, licence entreprise si commercial) |
| **MediaPipe Pose** (33 landmarks) | DÃƒÂ©tection + squelette + tracking intÃƒÂ©grÃƒÂ©s, mono/multi personne | Bonne ÃƒÂ  1Ã¢â‚¬â€œ5 m, 30+ fps tel | 20Ã¢â‚¬â€œ40 ms tel | GPU tel | 0 Ã¢â€šÂ¬ | Kotlin `tasks-vision` PoseLandmarker | Apache-2.0 Ã¢â‚¬â€ trÃƒÂ¨s mÃƒÂ»r |
| **ByteTrack** | Association IoU multi-objets (pas d'apparence) | Bonne ÃƒÂ  15 fps ; ID switches en occlusion | ~5Ã¢â‚¬â€œ10 ms | CPU PC | 0 Ã¢â€šÂ¬ | Python, plug sur YOLO/EfficientDet | Open-source (licence du dÃƒÂ©pÃƒÂ´t ÃƒÂ  vÃƒÂ©rifier) Ã¢â‚¬â€ mÃƒÂ»r |
| **DeepSORT** | ByteTrack + embedding d'apparence 128-d (rÃƒÂ©-identification) | Meilleure en occlusion longue | 20Ã¢â‚¬â€œ50 ms (embedding) | CPU/GPU PC | 0 Ã¢â€šÂ¬ | Python | DeepSORT (GPLv3) Ã¢â‚¬â€ mÃƒÂ»r |
| **MediaPipe Hands** (gestes #18) | 21 landmarks main, gestes par rÃƒÂ¨gles sur doigts levÃƒÂ©s | > 95 % sur 4Ã¢â‚¬â€œ6 gestes distincts, main ÃƒÂ  0,5Ã¢â‚¬â€œ2 m | 20Ã¢â‚¬â€œ40 ms tel | GPU tel | 0 Ã¢â€šÂ¬ | Kotlin, commande rover directe (tel dÃƒÂ©jÃƒÂ  connectÃƒÂ© TCP 4242) | Apache-2.0 Ã¢â‚¬â€ trÃƒÂ¨s mÃƒÂ»r, **recommandÃƒÂ© pour #18** |

### 2.3 Jumeau numÃƒÂ©rique (rendu #13)

| Approche | Principe | QualitÃƒÂ© | Latence | Compute | CoÃƒÂ»t | IntÃƒÂ©gration | MaturitÃƒÂ© |
|---|---|---|---|---|---|---|---|
| **Three.js + GLB du rover (depuis CATIA) + nuage SLAM/depth** | Viewer web (dÃƒÂ©jÃƒÂ  prÃƒÂ©vu PC-7), modÃƒÂ¨le animÃƒÂ© par la pose estimÃƒÂ©e, environnement = point cloud | Nuage sparse (SLAM) ou dense (depth-NN) ; rover fidÃƒÂ¨le au modÃƒÂ¨le CAO | < 500 ms (KPI) | GPU navigateur (WebGL) | 0 Ã¢â€šÂ¬ | Export CATIA Ã¢â€ â€™ STEP AP242 Ã¢â€ â€™ GLB (FreeCAD/Blender, dÃƒÂ©cimer < 100k tris, < 5 Mo) ; pose via WebSocket JSON ; points via WebSocket binaire | Three.js (MIT), GLTFLoader Ã¢â‚¬â€ mÃƒÂ»rs |
| **Open3D / viser cÃƒÂ´tÃƒÂ© PC** | Visualisation point cloud native Python | TrÃƒÂ¨s bonne (filtres, voxels, ICP) | ~30Ã¢â‚¬â€œ60 ms | CPU/GPU PC | 0 Ã¢â€šÂ¬ | Open3D (MIT) en fenÃƒÂªtre sÃƒÂ©parÃƒÂ©e ou streaming vers Three.js | MÃƒÂ»r |
| **ROS2 RViz2 / Foxglove** | Viewer standard robotique | Bonne | ~100 ms | PC | 0 Ã¢â€šÂ¬ | Si migration ROS2 (Phase 4) | Apache-2.0 Ã¢â‚¬â€ mÃƒÂ»r |

---

## 3. Classement recommandÃƒÂ© par cas d'usage (podiums)

### Ã°Å¸â€œÂ Positionnement sur carte (#6, #15, navigation)
1. **Fusion odomÃƒÂ©trie roues + IMU (+ correction visuelle EKF)** Ã¢â‚¬â€ 0 Ã¢â€šÂ¬ (capteurs dÃƒÂ©jÃƒÂ  embarquÃƒÂ©s), fonctionne dans le noir et sans texture, dÃƒÂ©rive 0,5Ã¢â‚¬â€œ2 %, cap < 1Ã‚Â°/10 m. Socle indispensable. Le `Mapper` PC existe dÃƒÂ©jÃƒÂ , ÃƒÂ  durcir.
2. **Lidar 2D RPLIDAR A1M8 (~80 Ã¢â€šÂ¬)** Ã¢â‚¬â€ carte 2D 360Ã‚Â° fiable (Ã‚Â±3 cm, dÃƒÂ©rive < 1 %), remplace avantageusement le balayage servo 19 pts pour l'ÃƒÂ©vitement. Meilleur rapport robustesse/prix.
3. **SLAM visuel mono-inertial (ORB-SLAM3 VI, 0 Ã¢â€šÂ¬)** Ã¢â‚¬â€ gratuit et mÃƒÂ©trique grÃƒÂ¢ce ÃƒÂ  l'IMU, mais dÃƒÂ©pend de la texture et de la lumiÃƒÂ¨re ; ÃƒÂ  utiliser comme **correction** dans l'EKF, pas seul.
4. SLAM mono pur Ã¢â‚¬â€ ÃƒÂ  ÃƒÂ©viter seul (ÃƒÂ©chelle fausse, dÃƒÂ©rive 1Ã¢â‚¬â€œ5 %).

### Ã°Å¸Â¥Â½ Jumeau numÃƒÂ©rique 3D temps rÃƒÂ©el (#13 Ã¢â‚¬â€ objectif principal)
1. **PC : SLAM mono-inertial (ORB-SLAM3) + depth dense par NN (Depth Anything V2 metric ou MiDaS) + GLB du rover animÃƒÂ© dans Three.js** Ã¢â‚¬â€ 0 Ã¢â€šÂ¬, atteint le KPI (> 10 000 pts, latence < 500 ms) : nuage colorÃƒÂ© dense unprojectÃƒÂ© frame par frame + pose + modÃƒÂ¨le CAO animÃƒÂ© (roues depuis `tl c0..c3`, tourelle depuis l'angle servo).
2. **Lidar 2D (~80 Ã¢â€šÂ¬) Ã¢â€ â€™ nuage "2.5D" + carte 2D** Ã¢â‚¬â€ plus fiable mais visuellement pauvre (pas de vraies hauteurs) ; excellent complÃƒÂ©ment pour la carte de navigation.
3. **RGB-D (D435 80 Ã¢â€šÂ¬ cÃƒÂ´tÃƒÂ© PC, ou ARCore Depth 0 Ã¢â€šÂ¬ si tÃƒÂ©lÃƒÂ©phone compatible)** Ã¢â‚¬â€ nuage dense direct de meilleure qualitÃƒÂ©, mais camÃƒÂ©ra fixe au PC ou contrainte de placement sur le tÃƒÂ©lÃƒÂ©phone.
4. **PhotogrammÃƒÂ©trie offline COLMAP** Ã¢â‚¬â€ qualitÃƒÂ© maximale pour un modÃƒÂ¨le statique de la piÃƒÂ¨ce (dÃƒÂ©mo/compÃƒÂ©), mais **pas temps rÃƒÂ©el**.

### Ã°Å¸â€˜Â¤ Suivi de personne (#9)
1. **MediaPipe Tasks (EfficientDet-Lite0) ou MediaPipe Pose sur le tÃƒÂ©lÃƒÂ©phone** Ã¢â‚¬â€ 0 Ã¢â€šÂ¬, 10Ã¢â‚¬â€œ40 ms, coordonnÃƒÂ©es envoyÃƒÂ©es en JSON au PC/rover (`track <x,y>`) ; latence bout-en-bout ~50Ã¢â‚¬â€œ250 ms.
2. **YOLOv8-n + ByteTrack sur PC** (sur le flux MJPEG) Ã¢â‚¬â€ plus prÃƒÂ©cis (person AP ~59) mais + latence rÃƒÂ©seau ; ÃƒÂ  choisir si le tÃƒÂ©lÃƒÂ©phone est limitÃƒÂ©.
3. **DeepSORT** Ã¢â‚¬â€ uniquement si occlusions longues frÃƒÂ©quentes (rÃƒÂ©-identification par apparence).

### Ã¢Å“â€¹ Gestes de la main (#18)
1. **MediaPipe Hands sur le tÃƒÂ©lÃƒÂ©phone** (la camÃƒÂ©ra du rover voit la main devant lui) Ã¢â‚¬â€ 21 landmarks, 4Ã¢â‚¬â€œ6 gestes par rÃƒÂ¨gles, latence bout-en-bout ~100Ã¢â‚¬â€œ150 ms, taux > 95 %. Commandes directes vers le rover (le tÃƒÂ©lÃƒÂ©phone est dÃƒÂ©jÃƒÂ  client TCP 4242).
2. MÃƒÂªme pipeline cÃƒÂ´tÃƒÂ© PC sur le flux MJPEG Ã¢â‚¬â€ si besoin de plus de classes ou d'un overlay spectateur (prÃƒÂ©vu PC-1).

### Ã°Å¸â€ºÂ¡Ã¯Â¸Â Ãƒâ€°vitement prÃƒÂ©dictif (#15)
1. **Scan SRF05 continu (dÃƒÂ©jÃƒÂ  lÃƒÂ ) + fusion vitesse Ã¢â€ â€™ zone de freinage** dessinÃƒÂ©e sur mini-carte/radar Ã¢â‚¬â€ 0 Ã¢â€šÂ¬, arrÃƒÂªt anticipÃƒÂ© > 40 cm.
2. **+ Lidar 2D (~80 Ã¢â€šÂ¬)** Ã¢â‚¬â€ remplacement 360Ã‚Â°/8 Hz du balayage servo, bien meilleur en mouvement.
3. **+ depth relatif MiDaS** Ã¢â‚¬â€ pour les obstacles hors plan du sol (tables, chaises basses).

---

## 4. Architecture proposÃƒÂ©e Ã¢â‚¬â€ qui calcule quoi

```
Ã¢â€Å’Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Â   UART lidar (opt.)    Ã¢â€Å’Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Â
Ã¢â€â€š  LIDAR 2D    Ã¢â€â€š Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€“Â¶ Ã¢â€â€š  RASPBERRY PI PICO W  (AUCUNE vision)      Ã¢â€â€š
Ã¢â€â€š  (opt. 80Ã¢â€šÂ¬)  Ã¢â€â€š   scan brut WiFi Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€“Â¶ Ã¢â€â€š  - exÃƒÂ©cute les commandes (move/go/turn)   Ã¢â€â€š
Ã¢â€â€Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Ëœ                      Ã¢â€â€š  - remonte capteurs bruts :                Ã¢â€â€š
Ã¢â€Å’Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Â   TCP 4242 (texte) Ã¢â€â‚¬Ã¢â€“Â¶ Ã¢â€â€š    tl 15 champs / 50 ms (encodeurs, IMU,   Ã¢â€â€š
Ã¢â€â€š TÃƒâ€°LÃƒâ€°PHONE    Ã¢â€â€š Ã¢â€”â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ Ã¢â€â€š    bat, temp)  ~5 Ko/s                     Ã¢â€â€š
Ã¢â€â€š Android      Ã¢â€â€š   MJPEG 640Ãƒâ€”480@15 Ã¢â€â‚¬Ã¢â€“Â¶ Ã¢â€â€š    scan 19 pts, dist                       Ã¢â€â€š
Ã¢â€â€š (sur rover)  Ã¢â€â€š   push TCP :9090 Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€“Â¶ Ã¢â€â€š  - PAS de dÃƒÂ©codage vidÃƒÂ©o, RAM insuffisante Ã¢â€â€š
Ã¢â€â€Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Â¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Ëœ   (0,4Ã¢â‚¬â€œ0,9 Mo/s)      Ã¢â€â€Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Ëœ
       Ã¢â€â€š camÃƒÂ©ra locale
       Ã¢â€â€š  Ã¢â€Å“Ã¢â€â‚¬ MediaPipe Hands (gestes #18) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€“Â¶ commandes rover direct (TCP 4242)  ~100Ã¢â‚¬â€œ150 ms
       Ã¢â€â€š  Ã¢â€Å“Ã¢â€â‚¬ MediaPipe/EfficientDet (pers. #9) Ã¢â€â‚¬Ã¢â€“Â¶ coords JSON Ã¢â€â‚¬Ã¢â€“Â¶ PC :9091 et/ou rover
       Ã¢â€â€š  Ã¢â€â€Ã¢â€â‚¬ (opt.) ARCore Depth / MiDaS TFLite Ã¢â€â‚¬Ã¢â€“Â¶ depth map downsampled Ã¢â€â‚¬Ã¢â€“Â¶ PC
       Ã¢â€“Â¼
Ã¢â€Å’Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Â
Ã¢â€â€š  PC station de commande (<PC>)                                        Ã¢â€â€š
Ã¢â€â€š  - PushReader :9090 (existant) Ã¢â€ â€™ OpenCV decode                               Ã¢â€â€š
Ã¢â€â€š  - SLAM ORB-SLAM3 mono-inertial (IMU rover ÃƒÂ  100Ã¢â‚¬â€œ200 Hz via tl) Ã¢â€ â€™ pose 6 ddl Ã¢â€â€š
Ã¢â€â€š  - Depth NN (Depth Anything V2 / MiDaS) Ã¢â€ â€™ nuage dense colorÃƒÂ© par frame       Ã¢â€â€š
Ã¢â€â€š  - EKF fusion odo+IMU+visuel (Mapper ÃƒÂ©tendu) Ã¢â€ â€™ POSE FINALE (x,y,cap)         Ã¢â€â€š
Ã¢â€â€š  - Rendu : mini-carte 2D (tkinter) + viewer 3D Three.js (PC-1/PC-7)          Ã¢â€â€š
Ã¢â€â€š    Ã‚Â· point cloud : WebSocket binaire (Float32 xyz + Uint8 rgb, 5Ã¢â‚¬â€œ20k pts)    Ã¢â€â€š
Ã¢â€â€š    Ã‚Â· pose rover + ÃƒÂ©tats : WebSocket JSON (~10 Hz)                            Ã¢â€â€š
Ã¢â€â€š    Ã‚Â· modÃƒÂ¨le rover : GLB (export CATIAÃ¢â€ â€™STEPÃ¢â€ â€™GLB), animÃƒÂ© par la pose           Ã¢â€â€š
Ã¢â€â€Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€Ëœ
```

**Flux de donnÃƒÂ©es et formats**

| Flux | Canal | Format | DÃƒÂ©bit |
|---|---|---|---|
| Commandes PC/tel Ã¢â€ â€™ rover | TCP 4242 (existant, texte) | `move vx vy w`, `track x y`Ã¢â‚¬Â¦ | ~0,1 kbit/s |
| TÃƒÂ©lÃƒÂ©mÃƒÂ©trie rover Ã¢â€ â€™ PC | TCP 4242, `tl` / 50 ms | texte 15 champs (ÃƒÂ  monter ÃƒÂ  100Ã¢â‚¬â€œ200 Hz pour l'IMU si SLAM VI) | ~5 Ko/s |
| VidÃƒÂ©o tel Ã¢â€ â€™ PC | push TCP :9090 (existant) | MJPEG 640Ãƒâ€”480@15 | **0,4Ã¢â‚¬â€œ0,9 Mo/s (dominant)** |
| MÃƒÂ©tadonnÃƒÂ©es vision (dÃƒÂ©tection, gestes, pose SLAM) | TCP/WS JSON :9091 telÃ¢â€ â€™PC ; WS local PCÃ¢â€ â€™UI | JSON (x,y,w,h,score,label / geste / pose) | < 2 Ko/s |
| Point cloud live Ã¢â€ â€™ viewer 3D | WebSocket binaire local | ArrayBuffer little-endian (xyz float32 + rgb uint8), 5Ã¢â‚¬â€œ20k pts | 0,4Ã¢â‚¬â€œ3 Mo/s **en local** |
| Scan lidar (opt.) | UARTÃ¢â€ â€™PicoÃ¢â€ â€™WiFiÃ¢â€ â€™PC | binaire ou texte `pt angle cm` | ~10Ã¢â‚¬â€œ30 Ko/s |

**Bande passante 4G totale** : ~0,5Ã¢â‚¬â€œ1 Mo/s montant (vidÃƒÂ©o dominante) + ~10 Ko/s mÃƒÂ©ta Ã¢â€ â€™ compatible 4G (uplink 5Ã¢â‚¬â€œ20 Mbit/s), mais en DERP dÃƒÂ©gradÃƒÂ© : fallback 480p@10 fps (~0,2 Mo/s) ou migration **H.264/WebRTC** (0,3Ã¢â‚¬â€œ0,8 Mbit/s, ÃƒÂ·5Ã¢â‚¬â€œ10). Ne jamais streamer le point cloud sur la 4G : le SLAM tourne sur le PC, seuls les mÃƒÂ©ta (pose, 5Ã¢â‚¬â€œ20k pts downsample) passent en local PCÃ¢â€ â€™UI.

**ROS2 ou pas ?** Recommandation : **non pour l'instant**. Le protocole maison TCP 4242 texte est dÃƒÂ©jÃƒÂ  en place, testÃƒÂ©, ÃƒÂ  faible latence, et suffisant. PrÃƒÂ©voir dÃƒÂ¨s maintenant des **messages JSON** pour les mÃƒÂ©tadonnÃƒÂ©es vision (facilite une migration ultÃƒÂ©rieure). ROS2 (Humble/Iron, Apache-2.0, `rclpy`, Nav2, rosbag2) ÃƒÂ  considÃƒÂ©rer en Phase 4 pour le **multirover (#17)** ou si le labo a dÃƒÂ©jÃƒÂ  une infra ROS2 Ã¢â‚¬â€ `micro-ROS` sur Pico resterait overkill.

---

## 5. Plan de PoC incrÃƒÂ©mental (valider chaque brique avant intÃƒÂ©gration)

| PoC | DurÃƒÂ©e estimÃƒÂ©e | Objectif | Comment mesurer le succÃƒÂ¨s |
|---|---|---|---|
| **PoC 0 Ã¢â‚¬â€ prÃƒÂ©-requis** | 1 j | (a) Calibrer la camÃƒÂ©ra du tÃƒÂ©lÃƒÂ©phone (chessboard 9Ãƒâ€”6, 25 images, OpenCV Ã¢â€ â€™ `intrinsics.json`) Ã¢â‚¬â€ **indispensable ÃƒÂ  tout SLAM** ; (b) logger fps/latence rÃƒÂ©els du flux MJPEG ; (c) exporter le rover en GLB (box + 4 roues cylindriques d'abord, modÃƒÂ¨le CATIAÃ¢â€ â€™STEPÃ¢â€ â€™GLB ensuite) | Erreur de reprojection calibration < 0,5 px ; GLB < 5 Mo chargeable dans Three.js |
| **PoC 1 Ã¢â‚¬â€ dÃƒÂ©tection personne sur tÃƒÂ©lÃƒÂ©phone** | 2 j | MediaPipe Tasks (EfficientDet-Lite0, TFLite GPU delegate) sur la camÃƒÂ©ra locale ÃƒÂ  15Ã¢â‚¬â€œ20 fps Ã¢â€ â€™ coordonnÃƒÂ©es normalisÃƒÂ©es en JSON vers le PC (:9091) Ã¢â€ â€™ overlay bounding box sur la vidÃƒÂ©o PC + log | DÃƒÂ©tection > 90 % ÃƒÂ  1Ã¢â‚¬â€œ3 m, latence dÃƒÂ©tectionÃ¢â€ â€™affichage < 300 ms, robuste ÃƒÂ  une occlusion partielle |
| **PoC 2 Ã¢â‚¬â€ SLAM mono sur PC** | 3 j | ORB-SLAM3 (ou OpenVSLAM) d'abord sur sÃƒÂ©quence EuRoC (offline), puis webcam live, puis **flux MJPEG rÃƒÂ©el du tÃƒÂ©lÃƒÂ©phone** via le `PushReader` existant Ã¢â€ â€™ pose 6 ddl streamÃƒÂ©e en JSON | DÃƒÂ©rive mesurÃƒÂ©e sur parcours boucle 10 m : mono pur 1Ã¢â‚¬â€œ5 %, mono-inertial < 1 % ; latence pose < 300 ms ; dÃƒÂ©gradation JPEG quantifiÃƒÂ©e vs webcam |
| **PoC 3 Ã¢â‚¬â€ jumeau 3D live dans le viewer** Ã¢Â­Â | 4 j | (a) nuage sparse ORB-SLAM3 Ã¢â€ â€™ Three.js dans `mockup_interface.html`/PC-7 ; (b) depth dense Depth Anything V2/MiDaS par frame, unprojectÃƒÂ©e avec la pose Ã¢â€ â€™ 30Ã¢â‚¬â€œ50k pts downsample Ã¢â€ â€™ WebSocket binaire ; (c) GLB du rover animÃƒÂ© (pose fusion odo+IMU+SLAM, roues `tl c0..c3`, tourelle) | **KPI #13 : > 10 000 points live, latence affichage < 500 ms** |
| **PoC 4 Ã¢â‚¬â€ gestes main (#18)** | 2 j (parallÃƒÂ©lisable) | MediaPipe Hands sur le tÃƒÂ©lÃƒÂ©phone Ã¢â€ â€™ 4 gestes (Ã°Å¸â€˜â€ Ã¢Å“â€¹Ã°Å¸â€˜â€°Ã°Å¸Â¤â„¢) Ã¢â€ â€™ commandes rover directes (`move`/`stop`/`scan`) | Taux de reconnaissance > 85 %, latence gesteÃ¢â€ â€™moteurs < 300 ms |
| **PoC 5 Ã¢â‚¬â€ (optionnel, 80 Ã¢â€šÂ¬) lidar 2D** | 3 j | RPLIDAR A1 Ã¢â€ â€™ UART Ã¢â€ â€™ Pico (parser simple) Ã¢â€ â€™ WiFi Ã¢â€ â€™ PC Ã¢â€ â€™ hector_slam/Cartographer Ã¢â€ â€™ carte 2D, comparaison de dÃƒÂ©rive vs SLAM visuel | Carte 2D 5 cm/px, dÃƒÂ©rive < 1 % sur la piÃƒÂ¨ce, scan 360Ã‚Â° ÃƒÂ  5Ã¢â‚¬â€œ10 Hz |

Ordre conseillÃƒÂ© : PoC 0 Ã¢â€ â€™ PoC 1 + PoC 4 en parallÃƒÂ¨le (tÃƒÂ©lÃƒÂ©phone seul, sans SLAM) Ã¢â€ â€™ PoC 2 Ã¢â€ â€™ PoC 3 Ã¢â€ â€™ PoC 5 si budget.

---

## 6. RÃƒÂ©sumÃƒÂ© (15 lignes max)

- **Limites clÃƒÂ©s** : aucune profondeur mÃƒÂ©trique absolue en camÃƒÂ©ra 2D seule (ÃƒÂ©chelle inconnue Ã¢â‚¬â€ l'ancrer via IMU/odomÃƒÂ©trie) ; aucun traitement possible sur le Pico W (264 Ko RAM, pas de FPU, USB device only) ; MJPEG 640Ãƒâ€”480@15 fps + 4G (10Ã¢â‚¬â€œ150 ms) Ã¢â€ â€™ viser < 500 ms de latence, pas du "temps rÃƒÂ©el" 100 ms ; SLAM muet en rotation pure/sans texture/dans le noir ; stereo ESP32-CAM (base 8 cm) = Ã‚Â±10 cm ÃƒÂ  3 m, insuffisant ; RGB-D IR aveuglÃƒÂ© par le soleil.
- **Top 3 des approches recommandÃƒÂ©es** :
  1. **Fusion odomÃƒÂ©trie roues (0,365 mm/imp) + IMU + SLAM visuel mono-inertial (ORB-SLAM3 VI) en EKF cÃƒÂ´tÃƒÂ© PC** Ã¢â‚¬â€ positionnement robuste 0,5Ã¢â‚¬â€œ2 %, 0 Ã¢â€šÂ¬.
  2. **Jumeau 3D (#13) : SLAM VI + depth dense par NN (Depth Anything V2 metric / MiDaS) unprojectÃƒÂ© + GLB du rover (CATIAÃ¢â€ â€™STEPÃ¢â€ â€™GLB) animÃƒÂ© dans Three.js** Ã¢â‚¬â€ 0 Ã¢â€šÂ¬, atteint le KPI > 10 k pts / < 500 ms.
  3. **TÃƒÂ©lÃƒÂ©phone = capteur intelligent** : MediaPipe Hands (gestes #18, ~100Ã¢â‚¬â€œ150 ms) + EfficientDet/MediaPipe Pose (suivi personne #9) en TFLite GPU, mÃƒÂ©tadonnÃƒÂ©es JSON vers PC/rover ; lidar 2D RPLIDAR A1 (~80 Ã¢â€šÂ¬) en option si budget pour une carte 2D 360Ã‚Â° fiable.
- **Premier PoC ÃƒÂ  lancer** : **PoC 0 + PoC 1** Ã¢â‚¬â€ calibrer la camÃƒÂ©ra du tÃƒÂ©lÃƒÂ©phone (chessboard, < 0,5 px) puis dÃƒÂ©tection de personne MediaPipe on-device envoyant les coordonnÃƒÂ©es au PC pour overlay sur la vidÃƒÂ©o : valide camÃƒÂ©ra, infÃƒÂ©rence embarquÃƒÂ©e et canal de mÃƒÂ©tadonnÃƒÂ©es, sans dÃƒÂ©pendre du SLAM.

*Document d'ÃƒÂ©tude uniquement Ã¢â‚¬â€ aucune modification de code, aucun push.*
>>>>>>> Stashed changes
