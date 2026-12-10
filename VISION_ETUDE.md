# 🔭 VISION_ETUDE.md — Faisabilité & limites du traitement d'image/vidéo (Astra-Rover)

> Étude de faisabilité des objectifs vision de la roadmap : **#13 ⭐ jumeau numérique 3D temps réel**,
> **#9 suivi de personne**, **#18 gestes de la main**, **#6/#15 carte 3D & évitement via vidéo**,
> positionnement sur carte via le flux vidéo.
> Contexte lu : `ROADMAP.md`, `GUIDE.md` (build 1415), `SCHEMA_INTERFACE.md`.
> Règle : ce document est une étude — **aucun code n'est modifié**, rien n'est poussé sur GitHub.

---

## 0. Contexte matériel et réseau — chiffres clés

| Élément | Réalité | Conséquence pour la vision |
|---|---|---|
| Rover = Pico W (RP2040) | 2× Cortex-M0+ @ 133 MHz, **264 Ko SRAM, pas de FPU**, WiFi CYW43439, **USB *device* uniquement** (pas d'hôte USB) | **Aucun traitement d'image possible embarqué.** Décoder un seul JPEG 640×480 = ~300 Ko RGB > RAM totale. Le Pico exécute des commandes et remonte des capteurs bruts. Aucun périphérique USB (caméra, lidar USB, RealSense) ne peut se brancher dessus — un lidar ne peut passer que par **UART**. |
| Caméra = téléphone Android embarqué | Flux **MJPEG 640×480 ~15 fps**, push TCP `:9090` vers le PC, pull `:8081` en secours | Capteur correct, mais compression JPEG + 15 fps + réseau 4G = source principale de dégradation (voir §1.3). |
| Réseau | 4G via hotspot téléphone + Tailscale (WireGuard). Latence mesurée **10–150 ms**, débit variable (DERP si pas de lien direct) | Toute la chaîne bout-en-bout a une latence plancher de 10–150 ms. Le "temps réel" vise < 500 ms (KPI #13), pas < 100 ms. |
| Calcul disponible | **Téléphone Android** (GPU mobile, NPU sur certains modèles) ou **PC** (GPU éventuel) | Toute l'inférence lourde tourne sur téléphone ou PC, jamais sur le Pico. |
| Capteurs existants | Encodeurs Yahboom 45×13 imp/tour, roue Ø 68 mm → **1 impulsion = 0,365 mm** ; IMU MPU-6050 (gyro seul, ODR 20 Hz dans le firmware, `bias` calibrate ~10 s) ; SRF05 sur servo SG90 (2 cm–4 m, ~1 cm, scan 19 pts/180°) | L'odométrie roues + le gyro Z sont des **référentiels de secours excellents et gratuits** pour la vision (échelle, cap, ZUPT à l'arrêt). |
| Télémétrie | `telemetry 1` → ligne `tl` 15 champs toutes les **50 ms** (~250 B → ~5 Ko/s) | Flux déjà en place pour alimenter un SLAM visuel-inertial ou un filtre de fusion. |
| Budget accessoires | < 150 € | Élimine les lidars 3D (≥ 300 €) et l'Azure Kinect (~250 €). |
| Bande passante vidéo mesurée (ordre de grandeur) | MJPEG 640×480@15 fps, qualité ~75 : **25–60 Ko/image → 0,4–0,9 Mo/s (3–7 Mbit/s)**. 720p@15 MJPEG : 1,2–2,2 Mo/s (trop pour la 4G). H.264 640×480@15 : **0,3–0,8 Mbit/s** (÷5–10 vs MJPEG) | La 4G tient le MJPEG 640×480, mais en DERP dégradé prévoir un fallback 480p@10 fps ou un passage H.264/WebRTC. |

---

## 1. Limites physiques et pratiques par fonctionnalité

### 1.1 Jumeau numérique 3D temps réel depuis une seule caméra 2D (#13)

- **Ambiguïté d'échelle fondamentale** : une caméra 2D seule ne fournit aucune profondeur métrique absolue. La profondeur monoculaire n'est observable que **à un facteur d'échelle près** (inconnu). Sans référentiel, un rover de 30 cm peut être reconstruit comme faisant 3 m. C'est la limite n°1, incontournable en monoculaire pur.
  - Contournements possibles et leurs précisions : (a) **IMU** (ORB-SLAM3 mono-inertial) : la gravité donne l'échelle métrique, erreur typ. **1–5 %** ; (b) **odométrie roues** : échelle directe, le facteur est connu (0,365 mm/imp) ; (c) **hauteur caméra connue + plan sol** : échelle via homographie du sol, valable seulement sur sol plat.
- **Dérive (drift)** : SLAM monoculaire pur : dérive typique **1–5 % de la distance parcourue**, échelle fausse ; avec loop closure sur trajectoire fermée : < 0,5 %. SLAM mono-inertial : dérive **0,1–1 %**, échelle métrique. La dérive croît avec la distance et explose en l'absence de texture.
- **Cas dégénérés** : rotation pure (pas de parallaxe → aucune triangulation possible), surfaces sans texture (murs blancs, sol uni), textures répétitives (carrelage), flou de mouvement.
- **Flou de mouvement à 15 fps** : à 640 px / FOV ~60°, 1 px ≈ 3,3 mm à 2 m. Un rover à 0,5 m/s avec une exposition de 1/60 s produit un flou de ~8 mm ≈ **2,5 px** : significatif pour le matching de features proches. Recommandation : verrouiller l'exposition ≥ 1/120 s côté téléphone.
- **Artefacts JPEG** : blocs DCT 8×8, ringing autour des contours → bruit sur les keypoints ORB. ORB-SLAM reste robuste (RANSAC), mais la précision des features baisse d'environ 10–30 % vs flux non compressé.
- **Latence** : trame 66 ms (15 fps) + tracking 20–40 ms + réseau 10–150 ms + rendu 16 ms → **pose affichée à 10–15 Hz avec 100–250 ms de latence** : compatible du KPI #13 (< 500 ms, > 10 000 points) **si le SLAM tourne sur le PC**. Sur téléphone seul en CPU : ~8–12 fps, jouable mais moins fluide.
- **Nuage de points** : un SLAM monoculaire classique ne produit qu'un nuage **sparse** (5 000–20 000 points). Pour un vrai jumeau 3D dense, il faut ajouter une **estimation de profondeur dense par réseau de neurones** (MiDaS / Depth Anything V2, voir §2) par frame, unprojectée avec la pose SLAM.

### 1.2 Suivi de personne (#9)

- **Distance max de détection** : résolution angulaire 640 px / 60° ≈ 0,094°/px → 1 px ≈ 1,64 mm × d. Une personne de 1,75 m occupe ~1070/d px. Seuil de détection fiable ~24 px → **d_max théorique ~44 m, pratique 8–15 m avec le MJPEG** (à 2 m : ~535 px, très confortable ; à 5 m : ~214 px ; à 10 m : ~107 px).
- **Occlusion** : détection partielle OK jusqu'à ~30–40 % d'occlusion. Occlusion totale → perte de piste. La **ré-identification après occlusion longue est non fiable sans modèle d'apparence** (DeepSORT ajoute un embedding 128-d, lourd sur téléphone) ; avec ByteTrack (IoU seul), les changements d'ID sont fréquents en foule.
- **Foule** : multi-personnes détectable, mais ID switches fréquents au-delà de ~3 personnes proches. Le KPI roadmap (1–3 m, < 10 % de perte de lock) est atteignable en intérieur éclairé avec une seule cible.
- **Lumière** : les détecteurs modernes tiennent jusqu'à ~10–20 lux ; en dessous (nuit sans IR), échec. Contre-jour fort → baisses de score, prévoir un seuil de confiance ~0,5 et une hystérésis de lock.
- **Latence** : inférence on-device 15–40 ms + envoi coordonnées 5 ms + réseau 10–150 ms + commande rover 10 ms → **bout-en-bout 50–250 ms** : suffisant pour orienter une tourelle (`track <x,y>`).

### 1.3 Positionnement sur carte — SLAM visuel via flux MJPEG 15 fps (#6/#15)

- **15 fps est suffisant pour du SLAM** (ORB-SLAM3 tourne à 30 fps en tracking ; à 15 fps la baseline inter-frame est plus grande, ce qui aide la triangulation, mais augmente le risque de perte de tracking en rotation rapide > ~10°/image).
- **MJPEG 640×480** : la compression dégrade les features fines, mais ORB-SLAM3/OpenVSLAM restent robustes (RANSAC). Baisser à 480p ou 10 fps dégraderait plus la précision que la compression elle-même.
- **Précision atteignable** : mono pur : dérive 1–5 % + échelle inconnue (inutilisable seul pour de la navigation métrique). Mono-inertial (IMU du rover streamé à 100–200 Hz — à augmenter, le firmware est à 20 Hz) : échelle métrique, dérive 0,1–1 %. **Fusion odométrie + IMU + visuel (EKF) : 0,5–2 %**, la plus robuste.
- **Recalage sur une carte préexistante** : possible par reconnaissance de lieu (NetVLAD, lourd) ou rechargement de carte ORB-SLAM3 + relocalisation (léger) — faisable offline/côté PC.
- **Carte 2D vs 3D** : projeter les points SLAM sur le plan sol (hauteur caméra connue) donne une **occupancy grid 2D fiable** pour la navigation ; la 3D reste sparse sans depth-NN.

### 1.4 Gestes de la main (#18)

- **MediaPipe Hands** (21 landmarks) tourne à **30+ fps sur GPU mobile**, latence d'inférence ~20–40 ms. La main doit occuper **≥ ~60–80 px** : à 640×480, une main de 20 cm fait ~122 px à 1 m, 61 px à 2 m, 41 px à 3 m → **portée pratique 0,5–2 m devant la caméra** (le téléphone filme vers l'avant : la personne fait les gestes devant le rover). Bien éclairé requis.
- **Reconnaissance** : 4–6 gestes bien distincts (👆 avance, ✋ stop, 👉 droite, 👈 gauche, 🤙 scan) par règles sur les landmarks (doigts levés) : taux > 95 % en conditions nominales, KPI > 85 % réaliste.
- **Latence acceptable** : capture+encodage 40–70 ms + inférence 20–40 ms + TCP local 5 ms + firmware 10 ms + moteurs 10 ms → **~100–150 ms bout-en-bout** : imperceptible pour un humain (réaction ~200 ms). Le MJPEG dégrade peu MediaPipe (conçu pour la vidéo compressée).

### 1.5 Ce qui est IMPOSSIBLE ou non fiable avec ce matériel (honnêteté)

| Limite | Pourquoi | Conséquence |
|---|---|---|
| **Vraie profondeur métrique avec une seule caméra 2D sans référentiel** | Ambiguïté d'échelle fondamentale de la vision monoculaire | Impossible en absolu. Toujours ancrer l'échelle (IMU, odométrie, hauteur caméra). La profondeur "relative" (MiDaS) ne donne que des rapports de distance. |
| **Tout traitement d'image sur le Pico W** | 264 Ko SRAM, pas de FPU, 133 MHz ; un JPEG 640×480 = 300 Ko en RGB | Le Pico ne fait que commander et remonter des capteurs. Aucun décodage vidéo embarqué. |
| **Périphériques USB sur le rover** | Pico W = USB device only | Pas de RealSense/lidar USB sur le rover. Lidar 2D uniquement en UART, caméra uniquement via le téléphone. |
| **SLAM fiable en rotation pure, sans texture, dans le noir, ou flou > ~5 px/image** | Pas de parallaxe / pas de features / pas de photons / features étalées | Le SLAM visuel tombe en panne dans ces cas ; c'est pourquoi la fusion odométrie+IMU est le socle. |
| **Depth-from-stereo avec 2× ESP32-CAM (base ~8 cm)** | σ_z ≈ z²·σ_d/(f·B) ; f≈554 px (640 px, FOV 60°), B=8 cm, σ_d=0,5 px → **±1 cm à 1 m, ±4,5 cm à 2 m, ±10 cm à 3 m**, sans compter le défaut de synchro des deux caméras | Insuffisant pour la navigation ; acceptable seulement pour de la détection d'obstacle grossière. |
| **Caméra RGB-D à IR (D435) en plein soleil** | L'IR actif est saturé par le soleil | Portée utile 0,3–3 m **en intérieur uniquement**. |
| **Ré-identification de personne après longue occlusion** | Sans embedding d'apparence (coûteux), l'IoT seul ne retrouve pas la bonne identité | Prévoir "perte de cible > 5 s → arrêt + scan" (déjà prévu dans `SCHEMA_INTERFACE.md` F4). |
| **Temps réel < 100 ms de bout en bout sur 4G** | Latence réseau seule 10–150 ms (DERP) | Viser < 500 ms pour le jumeau 3D (KPI), < 300 ms pour gestes/suivi. |
| **NeRF / Gaussian Splatting temps réel sur téléphone** | Plusieurs minutes/image même sur GPU PC | Uniquement offline sur PC GPU pour un rendu "démo", jamais live. |
| **SLAM à 720p MJPEG sur 4G** | 10–18 Mbit/s montant, débit 4G variable | Rester en 640×480@15 MJPEG, ou passer en H.264/WebRTC (0,3–0,8 Mbit/s). |

---

## 2. Approches possibles — tableau comparatif

Licences indiquées d'après les dépôts officiels (open-source ; à re-vérifier avant un usage commercial, ex. YOLOv8 = AGPL).

### 2.1 Perception 3D & positionnement

| Approche | Principe | Précision attendue | Latence | Compute | Coût | Intégration | Maturité / librairies |
|---|---|---|---|---|---|---|---|
| **SLAM visuel monoculaire** (ORB-SLAM3 mono, OpenVSLAM) | Features ORB + tracking frame-à-frame + bundle adjustment + loop closure | Dérive 1–5 % du trajet, **échelle inconnue** (non métrique) | Tracking 20–40 ms/image à 640×480 → pose 15 Hz | 1–2 cœurs CPU PC | 0 € | C++ + wrapper Python/ROS ; calibration caméra requise (chessboard) | ORB-SLAM3 (GPLv3), OpenVSLAM (BSD-2), très mûrs |
| **SLAM mono-inertial** (ORB-SLAM3 VI) | Idem + IMU (gravité → échelle métrique + robustesse en rotation rapide) | Échelle métrique 1–5 %, dérive **0,1–1 %** | ~idem + IMU à 100–200 Hz | 2–3 cœurs CPU | 0 € | IMU du rover streamé via `tl` (à passer de 20 à 100–200 Hz) | ORB-SLAM3 VI (GPLv3), mûr |
| **SLAM RGB-D** (RealSense D435 ~80 €, ou depth ARCore du téléphone) | Point cloud direct par frame (IR stereo ou ToF) + ICP | ±1–2 % (±2–4 cm à 2 m), nuage dense 640×480@30 | ~30 ms | GPU/CPU PC, ou NPU téléphone (ARCore Depth) | 0 € si téléphone ToF/ARCore, sinon 80 € | D435 = USB → sur PC ou téléphone USB-C OTG (pas sur le Pico !) ; ARCore Depth API = 0 € sur Android compatible | librealsense2, RTAB-Map (LGPL), ARCore Depth API — mûrs |
| **Lidar 2D** (RPLIDAR A1M8 ~80 €, ou LD19 ~60 €) | Balayage laser 360°, scan matching (ICP 2D) → carte 2D + odométrie | ±3 cm, dérive < 1 % sur une pièce ; carte 2D 5 cm/px | Scan 5,5–10 Hz → pose 5–10 Hz | Léger : parsing UART sur Pico possible, SLAM sur PC | **~60–90 €** | UART 115200 bps → Pico → WiFi → PC ; `hector_slam` (BSD) / Cartographer (Apache-2.0) | Protocole LD/A1 documenté, drivers ouverts (MIT) — très mûrs |
| **Lidar 3D** (RPLIDAR S3, Unitree L1) | Nuage 3D complet | cm | 10 Hz | PC | **300–500 €** ❌ hors budget | — | mûrs mais hors budget |
| **Photogrammétrie / SfM offline** (COLMAP, OpenMVG) | Milliers d'images fixes → reconstruction dense offline | mm–cm (avec mire de scale) | Minutes–heures | GPU PC | 0 € | Pipeline offline, export mesh/point cloud → Three.js | COLMAP (BSD), OpenMVG, OpenMVS — mûrs, **offline uniquement** |
| **Depth-from-stereo 2× ESP32-CAM (~10 € pièce)** | 2 caméras, baseline B, disparité | σ_z = z²σ_d/(fB) : ±10 cm à 3 m (B=8 cm) | 2–5 fps (SGM 320×240 sur ESP32) | ESP32 (240 MHz, 8 Mo PSRAM) | ~20 € | Synchro matérielle absente → appariement instable ; WiFi double flux | Possible mais **fragile et lent** — déconseillé sauf expérience |
| **Depth monoculaire par NN** (MiDaS, Depth Anything V2) | Réseau estimant la profondeur dense d'une image | Relative : AbsRel ~0,10–0,20 ; **métrique indoor (DA-V2 metric) : ~5–10 %** (±15–25 cm à 3 m) | MiDaS small 256×256 : 30–60 ms CPU tel, ~10 ms GPU ; DA-V2 small 518×518 : 10–20 fps RTX, 2–5 fps CPU | NPU/GPU tel ou GPU PC | 0 € | TFLite/HuggingFace prêts ; à combiner avec la pose SLAM pour un nuage métrique coloré | MiDaS (MIT), Depth Anything V2 (Apache-2.0) — très mûrs |
| **Fusion capteurs EKF** (odométrie roues + IMU + visuel) | Filtre d'état 3–6 ddl : encodeurs (0,365 mm/imp) + gyro Z + pose visuelle | **0,5–2 %** de la distance, cap < 1°/10 m (gyro calibré) | < 10 ms | Négligeable (PC) | 0 € (capteurs déjà là) | `Mapper` existe déjà côté PC (`rover_app.py`) → à étendre en EKF 6 ddl | Filtre complémentaire/EKF standard, `robot_localization` (ROS2) en option — très mûr |

### 2.2 Détection / suivi de personne & gestes

| Approche | Principe | Précision | Latence | Compute | Coût | Intégration | Maturité / librairies |
|---|---|---|---|---|---|---|---|
| **MediaPipe Tasks (EfficientDet-Lite) sur téléphone** | Détection d'objets TFLite, delegate GPU/NNAPI | mAP COCO ~25 (person AP ~45) ; fiable à 1–10 m | 10–25 ms/image | NPU/GPU tel | 0 € | Kotlin + `tasks-vision` ; envoi des coordonnées en JSON sur `:9091` | MediaPipe (Apache-2.0) — très mûr, recommandé |
| **YOLOv8-nano** (Ultralytics) | Détecteur one-stage, 3,2 M params, 8,7 GFLOPs | mAP 37,3 (person AP ~59) — meilleur qu'EfficientDet-Lite0 | 15–30 ms tel (NNAPI), 25 ms CPU PC | NPU tel ou CPU PC | 0 € | Export TFLite int8 → Android, ou ONNX → PC | Ultralytics (⚠️ **AGPL-3.0** — OK projet étudiant, licence entreprise si commercial) |
| **MediaPipe Pose** (33 landmarks) | Détection + squelette + tracking intégrés, mono/multi personne | Bonne à 1–5 m, 30+ fps tel | 20–40 ms tel | GPU tel | 0 € | Kotlin `tasks-vision` PoseLandmarker | Apache-2.0 — très mûr |
| **ByteTrack** | Association IoU multi-objets (pas d'apparence) | Bonne à 15 fps ; ID switches en occlusion | ~5–10 ms | CPU PC | 0 € | Python, plug sur YOLO/EfficientDet | Open-source (licence du dépôt à vérifier) — mûr |
| **DeepSORT** | ByteTrack + embedding d'apparence 128-d (ré-identification) | Meilleure en occlusion longue | 20–50 ms (embedding) | CPU/GPU PC | 0 € | Python | DeepSORT (GPLv3) — mûr |
| **MediaPipe Hands** (gestes #18) | 21 landmarks main, gestes par règles sur doigts levés | > 95 % sur 4–6 gestes distincts, main à 0,5–2 m | 20–40 ms tel | GPU tel | 0 € | Kotlin, commande rover directe (tel déjà connecté TCP 4242) | Apache-2.0 — très mûr, **recommandé pour #18** |

### 2.3 Jumeau numérique (rendu #13)

| Approche | Principe | Qualité | Latence | Compute | Coût | Intégration | Maturité |
|---|---|---|---|---|---|---|---|
| **Three.js + GLB du rover (depuis CATIA) + nuage SLAM/depth** | Viewer web (déjà prévu PC-7), modèle animé par la pose estimée, environnement = point cloud | Nuage sparse (SLAM) ou dense (depth-NN) ; rover fidèle au modèle CAO | < 500 ms (KPI) | GPU navigateur (WebGL) | 0 € | Export CATIA → STEP AP242 → GLB (FreeCAD/Blender, décimer < 100k tris, < 5 Mo) ; pose via WebSocket JSON ; points via WebSocket binaire | Three.js (MIT), GLTFLoader — mûrs |
| **Open3D / viser côté PC** | Visualisation point cloud native Python | Très bonne (filtres, voxels, ICP) | ~30–60 ms | CPU/GPU PC | 0 € | Open3D (MIT) en fenêtre séparée ou streaming vers Three.js | Mûr |
| **ROS2 RViz2 / Foxglove** | Viewer standard robotique | Bonne | ~100 ms | PC | 0 € | Si migration ROS2 (Phase 4) | Apache-2.0 — mûr |

---

## 3. Classement recommandé par cas d'usage (podiums)

### 📍 Positionnement sur carte (#6, #15, navigation)
1. **Fusion odométrie roues + IMU (+ correction visuelle EKF)** — 0 € (capteurs déjà embarqués), fonctionne dans le noir et sans texture, dérive 0,5–2 %, cap < 1°/10 m. Socle indispensable. Le `Mapper` PC existe déjà, à durcir.
2. **Lidar 2D RPLIDAR A1M8 (~80 €)** — carte 2D 360° fiable (±3 cm, dérive < 1 %), remplace avantageusement le balayage servo 19 pts pour l'évitement. Meilleur rapport robustesse/prix.
3. **SLAM visuel mono-inertial (ORB-SLAM3 VI, 0 €)** — gratuit et métrique grâce à l'IMU, mais dépend de la texture et de la lumière ; à utiliser comme **correction** dans l'EKF, pas seul.
4. SLAM mono pur — à éviter seul (échelle fausse, dérive 1–5 %).

### 🥽 Jumeau numérique 3D temps réel (#13 — objectif principal)
1. **PC : SLAM mono-inertial (ORB-SLAM3) + depth dense par NN (Depth Anything V2 metric ou MiDaS) + GLB du rover animé dans Three.js** — 0 €, atteint le KPI (> 10 000 pts, latence < 500 ms) : nuage coloré dense unprojecté frame par frame + pose + modèle CAO animé (roues depuis `tl c0..c3`, tourelle depuis l'angle servo).
2. **Lidar 2D (~80 €) → nuage "2.5D" + carte 2D** — plus fiable mais visuellement pauvre (pas de vraies hauteurs) ; excellent complément pour la carte de navigation.
3. **RGB-D (D435 80 € côté PC, ou ARCore Depth 0 € si téléphone compatible)** — nuage dense direct de meilleure qualité, mais caméra fixe au PC ou contrainte de placement sur le téléphone.
4. **Photogrammétrie offline COLMAP** — qualité maximale pour un modèle statique de la pièce (démo/compé), mais **pas temps réel**.

### 👤 Suivi de personne (#9)
1. **MediaPipe Tasks (EfficientDet-Lite0) ou MediaPipe Pose sur le téléphone** — 0 €, 10–40 ms, coordonnées envoyées en JSON au PC/rover (`track <x,y>`) ; latence bout-en-bout ~50–250 ms.
2. **YOLOv8-n + ByteTrack sur PC** (sur le flux MJPEG) — plus précis (person AP ~59) mais + latence réseau ; à choisir si le téléphone est limité.
3. **DeepSORT** — uniquement si occlusions longues fréquentes (ré-identification par apparence).

### ✋ Gestes de la main (#18)
1. **MediaPipe Hands sur le téléphone** (la caméra du rover voit la main devant lui) — 21 landmarks, 4–6 gestes par règles, latence bout-en-bout ~100–150 ms, taux > 95 %. Commandes directes vers le rover (le téléphone est déjà client TCP 4242).
2. Même pipeline côté PC sur le flux MJPEG — si besoin de plus de classes ou d'un overlay spectateur (prévu PC-1).

### 🛡️ Évitement prédictif (#15)
1. **Scan SRF05 continu (déjà là) + fusion vitesse → zone de freinage** dessinée sur mini-carte/radar — 0 €, arrêt anticipé > 40 cm.
2. **+ Lidar 2D (~80 €)** — remplacement 360°/8 Hz du balayage servo, bien meilleur en mouvement.
3. **+ depth relatif MiDaS** — pour les obstacles hors plan du sol (tables, chaises basses).

---

## 4. Architecture proposée — qui calcule quoi

```
┌──────────────┐   UART lidar (opt.)    ┌────────────────────────────────────────────┐
│  LIDAR 2D    │ ─────────────────────▶ │  RASPBERRY PI PICO W  (AUCUNE vision)      │
│  (opt. 80€)  │   scan brut WiFi ───▶ │  - exécute les commandes (move/go/turn)   │
└──────────────┘                      │  - remonte capteurs bruts :                │
┌──────────────┐   TCP 4242 (texte) ─▶ │    tl 15 champs / 50 ms (encodeurs, IMU,   │
│ TÉLÉPHONE    │ ◀──────────────────── │    bat, temp)  ~5 Ko/s                     │
│ Android      │   MJPEG 640×480@15 ─▶ │    scan 19 pts, dist                       │
│ (sur rover)  │   push TCP :9090 ───▶ │  - PAS de décodage vidéo, RAM insuffisante │
└──────┬───────┘   (0,4–0,9 Mo/s)      └────────────────────────────────────────────┘
       │ caméra locale
       │  ├─ MediaPipe Hands (gestes #18) ──▶ commandes rover direct (TCP 4242)  ~100–150 ms
       │  ├─ MediaPipe/EfficientDet (pers. #9) ─▶ coords JSON ─▶ PC :9091 et/ou rover
       │  └─ (opt.) ARCore Depth / MiDaS TFLite ─▶ depth map downsampled ─▶ PC
       ▼
┌──────────────────────────────────────────────────────────────────────────────┐
│  PC station de commande (victus-hugo)                                        │
│  - PushReader :9090 (existant) → OpenCV decode                               │
│  - SLAM ORB-SLAM3 mono-inertial (IMU rover à 100–200 Hz via tl) → pose 6 ddl │
│  - Depth NN (Depth Anything V2 / MiDaS) → nuage dense coloré par frame       │
│  - EKF fusion odo+IMU+visuel (Mapper étendu) → POSE FINALE (x,y,cap)         │
│  - Rendu : mini-carte 2D (tkinter) + viewer 3D Three.js (PC-1/PC-7)          │
│    · point cloud : WebSocket binaire (Float32 xyz + Uint8 rgb, 5–20k pts)    │
│    · pose rover + états : WebSocket JSON (~10 Hz)                            │
│    · modèle rover : GLB (export CATIA→STEP→GLB), animé par la pose           │
└──────────────────────────────────────────────────────────────────────────────┘
```

**Flux de données et formats**

| Flux | Canal | Format | Débit |
|---|---|---|---|
| Commandes PC/tel → rover | TCP 4242 (existant, texte) | `move vx vy w`, `track x y`… | ~0,1 kbit/s |
| Télémétrie rover → PC | TCP 4242, `tl` / 50 ms | texte 15 champs (à monter à 100–200 Hz pour l'IMU si SLAM VI) | ~5 Ko/s |
| Vidéo tel → PC | push TCP :9090 (existant) | MJPEG 640×480@15 | **0,4–0,9 Mo/s (dominant)** |
| Métadonnées vision (détection, gestes, pose SLAM) | TCP/WS JSON :9091 tel→PC ; WS local PC→UI | JSON (x,y,w,h,score,label / geste / pose) | < 2 Ko/s |
| Point cloud live → viewer 3D | WebSocket binaire local | ArrayBuffer little-endian (xyz float32 + rgb uint8), 5–20k pts | 0,4–3 Mo/s **en local** |
| Scan lidar (opt.) | UART→Pico→WiFi→PC | binaire ou texte `pt angle cm` | ~10–30 Ko/s |

**Bande passante 4G totale** : ~0,5–1 Mo/s montant (vidéo dominante) + ~10 Ko/s méta → compatible 4G (uplink 5–20 Mbit/s), mais en DERP dégradé : fallback 480p@10 fps (~0,2 Mo/s) ou migration **H.264/WebRTC** (0,3–0,8 Mbit/s, ÷5–10). Ne jamais streamer le point cloud sur la 4G : le SLAM tourne sur le PC, seuls les méta (pose, 5–20k pts downsample) passent en local PC→UI.

**ROS2 ou pas ?** Recommandation : **non pour l'instant**. Le protocole maison TCP 4242 texte est déjà en place, testé, à faible latence, et suffisant. Prévoir dès maintenant des **messages JSON** pour les métadonnées vision (facilite une migration ultérieure). ROS2 (Humble/Iron, Apache-2.0, `rclpy`, Nav2, rosbag2) à considérer en Phase 4 pour le **multirover (#17)** ou si le labo a déjà une infra ROS2 — `micro-ROS` sur Pico resterait overkill.

---

## 5. Plan de PoC incrémental (valider chaque brique avant intégration)

| PoC | Durée estimée | Objectif | Comment mesurer le succès |
|---|---|---|---|
| **PoC 0 — pré-requis** | 1 j | (a) Calibrer la caméra du téléphone (chessboard 9×6, 25 images, OpenCV → `intrinsics.json`) — **indispensable à tout SLAM** ; (b) logger fps/latence réels du flux MJPEG ; (c) exporter le rover en GLB (box + 4 roues cylindriques d'abord, modèle CATIA→STEP→GLB ensuite) | Erreur de reprojection calibration < 0,5 px ; GLB < 5 Mo chargeable dans Three.js |
| **PoC 1 — détection personne sur téléphone** | 2 j | MediaPipe Tasks (EfficientDet-Lite0, TFLite GPU delegate) sur la caméra locale à 15–20 fps → coordonnées normalisées en JSON vers le PC (:9091) → overlay bounding box sur la vidéo PC + log | Détection > 90 % à 1–3 m, latence détection→affichage < 300 ms, robuste à une occlusion partielle |
| **PoC 2 — SLAM mono sur PC** | 3 j | ORB-SLAM3 (ou OpenVSLAM) d'abord sur séquence EuRoC (offline), puis webcam live, puis **flux MJPEG réel du téléphone** via le `PushReader` existant → pose 6 ddl streamée en JSON | Dérive mesurée sur parcours boucle 10 m : mono pur 1–5 %, mono-inertial < 1 % ; latence pose < 300 ms ; dégradation JPEG quantifiée vs webcam |
| **PoC 3 — jumeau 3D live dans le viewer** ⭐ | 4 j | (a) nuage sparse ORB-SLAM3 → Three.js dans `mockup_interface.html`/PC-7 ; (b) depth dense Depth Anything V2/MiDaS par frame, unprojectée avec la pose → 30–50k pts downsample → WebSocket binaire ; (c) GLB du rover animé (pose fusion odo+IMU+SLAM, roues `tl c0..c3`, tourelle) | **KPI #13 : > 10 000 points live, latence affichage < 500 ms** |
| **PoC 4 — gestes main (#18)** | 2 j (parallélisable) | MediaPipe Hands sur le téléphone → 4 gestes (👆✋👉🤙) → commandes rover directes (`move`/`stop`/`scan`) | Taux de reconnaissance > 85 %, latence geste→moteurs < 300 ms |
| **PoC 5 — (optionnel, 80 €) lidar 2D** | 3 j | RPLIDAR A1 → UART → Pico (parser simple) → WiFi → PC → hector_slam/Cartographer → carte 2D, comparaison de dérive vs SLAM visuel | Carte 2D 5 cm/px, dérive < 1 % sur la pièce, scan 360° à 5–10 Hz |

Ordre conseillé : PoC 0 → PoC 1 + PoC 4 en parallèle (téléphone seul, sans SLAM) → PoC 2 → PoC 3 → PoC 5 si budget.

---

## 6. Résumé (15 lignes max)

- **Limites clés** : aucune profondeur métrique absolue en caméra 2D seule (échelle inconnue — l'ancrer via IMU/odométrie) ; aucun traitement possible sur le Pico W (264 Ko RAM, pas de FPU, USB device only) ; MJPEG 640×480@15 fps + 4G (10–150 ms) → viser < 500 ms de latence, pas du "temps réel" 100 ms ; SLAM muet en rotation pure/sans texture/dans le noir ; stereo ESP32-CAM (base 8 cm) = ±10 cm à 3 m, insuffisant ; RGB-D IR aveuglé par le soleil.
- **Top 3 des approches recommandées** :
  1. **Fusion odométrie roues (0,365 mm/imp) + IMU + SLAM visuel mono-inertial (ORB-SLAM3 VI) en EKF côté PC** — positionnement robuste 0,5–2 %, 0 €.
  2. **Jumeau 3D (#13) : SLAM VI + depth dense par NN (Depth Anything V2 metric / MiDaS) unprojecté + GLB du rover (CATIA→STEP→GLB) animé dans Three.js** — 0 €, atteint le KPI > 10 k pts / < 500 ms.
  3. **Téléphone = capteur intelligent** : MediaPipe Hands (gestes #18, ~100–150 ms) + EfficientDet/MediaPipe Pose (suivi personne #9) en TFLite GPU, métadonnées JSON vers PC/rover ; lidar 2D RPLIDAR A1 (~80 €) en option si budget pour une carte 2D 360° fiable.
- **Premier PoC à lancer** : **PoC 0 + PoC 1** — calibrer la caméra du téléphone (chessboard, < 0,5 px) puis détection de personne MediaPipe on-device envoyant les coordonnées au PC pour overlay sur la vidéo : valide caméra, inférence embarquée et canal de métadonnées, sans dépendre du SLAM.

*Document d'étude uniquement — aucune modification de code, aucun push.*
