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
