# AstraRover webapp

Télécommande du rover (Pico W) depuis le navigateur d'un téléphone, hébergée
gratuitement sur **GitHub Pages**. Un seul fichier : `index.html`.

## Publier sur GitHub Pages (5 min, sans git)

1. Sur github.com → **New repository** → nom `rover-webapp`, **Public**
   (obligatoire pour GitHub Pages gratuit) → Create.
2. Dans le repo → **Add file → Upload files** → glisser `index.html`
   (ce dossier) → Commit.
3. **Settings → Pages → Build and deployment** → Source = *Deploy from a branch*,
   branche `main`, dossier `/ (root)` → Save.
4. Attendre 1–2 min → l'URL apparaît en haut de la page Pages :
   `https://<ton-user>.github.io/rover-webapp/`

Alternative avec la CLI : `gh repo create rover-webapp --public --source=. --push`
(puis Settings → Pages → main / root).

## Utiliser

1. Téléphone **sur le même WiFi que le rover** (ex. `SFR_3AF8`).
2. Ouvrir `https://<ton-user>.github.io/rover-webapp/`.
3. Renseigner **IP du rover** (`192.168.1.59`) et le **token**
   (`ASTRA-…`, commande `settoken` côté rover) → « Enregistrer & connecter ».
   Les deux sont mémorisés en `localStorage`.

## Fonctionnalités

- Joystick 2D tactile → `GET /move?vx=&vy=&w=` à 20 Hz tant que actif, stop au relâché
- Boutons ⟲ / ⟳ (maintenir) → rotation sur place
- **STOP** géant → `GET /stop`
- Slider vitesse 15–40 % → `GET /speed?p=`
- Télémétrie 2 Hz via `GET /status.json` : batterie (rouge < 6,4 V), **RSSI WiFi**,
  mode, firmware, bandeau **LOCKOUT** + auto-stop
- Journal des événements

## Prérequis firmware

Le firmware du rover doit répondre **CORS** (build ≥ 1415) :
`Access-Control-Allow-Origin: *` + preflight `OPTIONS → 204`, et
`/status.json` enrichi de `rssi` et `lockout`.
Sans ça, la page GitHub Pages est bloquée par le navigateur (cross-origin).

Astuce : la page servie par le rover lui-même (`http://192.168.1.59:8080/`)
fonctionne aussi, même sans GitHub Pages (même origine, pas de CORS).

## Sécurité

- Le token transite en paramètre d'URL (`?token=…`) : ne partage pas l'URL
  avec le token incluse. Le rover exige le token sur **toutes** les routes HTTP.
- Changer le token par défaut : `settoken <nouveau>` puis `conf save` côté rover.
- Ne jamais exposer le port 8080 du rover sur Internet sans relais authentifié.
