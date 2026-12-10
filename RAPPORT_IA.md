# Astra-Rover : rapport d'audit destiné à un agent IA

> Fichier sensible (décrit des failles). Ne pas committer ni publier sans accord de l'utilisateur.

## Ta mission (IA qui lit ce fichier)

1. **Vérifie d'abord, sans rien modifier.** Ce rapport vient d'une autre IA et peut contenir des erreurs. Pour chaque identifiant, lis le code toi-même et applique la méthode de la section « Vérification ».
2. Donne un statut à chacun : `CONFIRMÉ`, `ABSENT` (jamais eu ou déjà corrigé), `FAUX` (le rapport se trompe, explique pourquoi) ou `INCERTAIN`.
3. Cherche aussi des problèmes que ce rapport a manqués, surtout dans les parties listées dans `couverture_partielle`.
4. Montre le tableau de résultats à l'utilisateur, puis répare seulement les `CONFIRMÉ`, dans l'ordre de travail indiqué, avec son accord.
5. Après chaque correction, relance la vérification correspondante. Ne dis pas qu'un point est réparé sans l'avoir contrôlé ; signale ce que tu n'as pas pu compiler ou tester.

Les numéros de ligne peuvent avoir bougé : repère-toi aux noms de fonctions.

```yaml
date: 2026-12-10
branche: main
commit_audite: 09c7fb1
fichiers_modifies_par_l_audit: aucun (seul ce rapport a été ajouté)
etat_global:
  firmware_c: ne peut pas être construit (net.c tronqué)
  firmware_c_ble: ne peut pas être construit (net.c tronqué)
  app/rover_app.py: SyntaxError au chargement
verifications:
  syntaxe_python: tous les .py suivis ; seul app/rover_app.py échoue
  syntaxe_js: index.html, webapp_v2.html, mockup_interface.html OK
  tests_robustesse: 7/7 OK, mais contre un faux rover (ne teste pas le firmware)
  compilation_c: non faite (pas de gcc sur la machine)
couverture_partielle: [BLE, blackbox, relais USB/BLE, webapps, infra/, tools/, archive/]
```

## Niveaux de preuve

- `REPRODUIT` : exécuté et observé.
- `CODE` : déduit de la lecture du code, non exécuté.

Les numéros de ligne désignent `firmware_c/` au commit audité, sauf mention contraire. Les mêmes bugs sont à corriger dans `firmware_c_ble/`.

## Contraintes à respecter

1. Ne **pas** réactiver la protection batterie (`bat_crit_v` reste à 0) : décision explicite écrite dans `config.h` et `cfgstore.c`.
2. `config.h` marque le module ultrason/anti-collision et le plan mémoire flash `NE PAS TOUCHER` : demander à l'utilisateur avant de les modifier (concerne MOV-4).
3. Règles lwIP (en-tête de `net.c`) : pas de `tcp_write` ni de traitement long dans un callback ; `tcp_recv_cb` ne retourne pas d'erreur.
4. Ne jamais écrire de mot de passe, token ou clé dans un fichier suivi par git ni dans une réponse.
5. Ne pas réécrire l'historique git ni pousser sans accord explicite.

## Ordre de travail

`BUILD-1` → compiler et lancer les tests de `firmware_c*/tests/` → `OTA-1`, `MOV-*` → `SEC-*` → `MISC-*`

---

## Constats

### BUILD-1 · critique · REPRODUIT (Python), CODE (C) · trois fichiers tronqués

- Fichiers : `firmware_c/src/net.c` (s'arrête dans `bootsel_poll`, ligne 1235), `firmware_c_ble/src/net.c` (ligne 1218), `app/rover_app.py` (ligne 1482, `try` non fermé).
- Cause : la résolution des conflits (`0536f3e`, `9f433f6`, `7bfc22d`) a gardé des versions incomplètes. `serveur_tcp()` n'est plus définie alors que `main.c` l'appelle.
- Source de réparation : commit `2fbcfa1`, côté `Stashed changes`.
- Correctif : ajouter la fin manquante au contenu actuel, **sans remplacer** le début (il contient les masquages de secrets). Script à lancer depuis la racine du dépôt :

```python
import subprocess

def stashed(path):
    t = subprocess.run(['git', 'show', '2fbcfa1:' + path], capture_output=True,
                       check=True).stdout.decode('utf-8')
    out, m = [], 0
    for l in t.splitlines():
        if l.startswith('<<<<<<<'): m = 1; continue
        if m == 1 and l == '=======': m = 2; continue
        if m and l.startswith('>>>>>>>'): m = 0; continue
        if m != 1: out.append(l)
    return out

for p in ['firmware_c/src/net.c', 'firmware_c_ble/src/net.c', 'app/rover_app.py']:
    cur = open(p, encoding='utf-8').read().splitlines()
    tail = stashed(p)[len(cur):]
    if tail:
        with open(p, 'a', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(tail) + '\n')
    print(p, '+%d lignes' % len(tail))
```

- Résultat attendu : +498, +612, +430 lignes.
- Déjà contrôlé à blanc : syntaxe de `rover_app.py` valide ; accolades des deux `net.c` équilibrées ; pas de secret repéré dans les parties ajoutées. La compilation reste à vérifier.

### OTA-1 · critique · CODE · la signature OTA se contourne

- Où : `src/ota.c` `ota_feed()` (l. 312) ; boucle `serveur_tcp()` de `net.c` (partie à restaurer, bloc `ota_hash_done`).
- Problème : la passe 1 de `flashs` vérifie la signature du SHA-512, puis la passe 2 écrit un **nouvel** envoi sans le comparer à l'image vérifiée (seul un CRC est calculé).
- Scénario : envoyer une image signée en passe 1, une image quelconque de même longueur en passe 2.
- Correctif : conserver le SHA-512 de la passe 1, recalculer pendant la passe 2, comparer avant d'écrire la méta OTA ; ne rien appliquer si différent.

### SEC-1 · élevé · CODE · signature désactivable à distance

- Où : `net.c:960`, `set ota_allow_unsigned 1` (BLE : `net.c:1070`).
- Problème : le simple token suffit à réautoriser `flash` non signé.
- Correctif : accepter ce réglage uniquement depuis `SRC_USB`.

### SEC-2 · élevé · CODE · secrets exposés

- Des valeurs non masquées restent dans l'historique git : `GUIDE.md`, `client_pc.py`, `client_ble.py`, `archive/firmware_c_v0/src/config.h`.
- La clé privée TLS est suivie par git : `tls_cert.h` (`tls_key_der`, 121 octets).
- Le token est affiché au boot (`cfgstore.c:119`), renvoyé par `get` (`net.c:981`, `1009`), transmis en clair sur 4242 et 8080.
- Les valeurs par défaut sont publiques : token `ROVER_TOKEN` (`config.h:54`), mot de passe AP `AP_PASS` (`config.h:34`, remplacé littéralement par le texte de masquage).
- Action utilisateur : changer les mots de passe et le token, régénérer la clé TLS. Masquer les fichiers ne suffit pas.
- Correctif code : sortir les secrets dans un fichier local ignoré par git ; ne plus afficher le token.

### SEC-3 · élevé · CODE · interface web locale pilotable par un autre site

- Où : `app/rover_webui.py:441` (`do_GET`), serveur sur `127.0.0.1` (l. 582).
- Problème : actions en GET (`/api/send`, `/api/cmd`, `/api/connect`) sans contrôle de `Origin` ni de `Host`, avec `Access-Control-Allow-Origin: *`.
- Scénario : une page web ouverte sur le PC appelle `http://127.0.0.1:<port>/api/send?cmd=...`.
- Correctif : jeton de session exigé sur `/api/*`, vérification de `Host`, suppression de `*`.

### SEC-4 · moyen · CODE · pas de limite d'essais en HTTP

- Où : `src/httpd_min.c:217`. Le verrouillage anti-bruteforce du port 4242 ne s'applique pas au port 8080.
- Correctif : partager le compteur d'échecs de `net.c`.

### MOV-1 · critique · CODE · `mot` sans limite de valeur

- Où : `net.c:659` (BLE : `752`) → `set_cons()` (`motors.c:72`) → conversion `(int16_t)cur[i]` (`motors.c:268`).
- Scénario : `mot 100000 100000 100000 100000` : la rampe dépasse 32767, la conversion change le signe, les moteurs s'inversent.
- Correctif : borner chaque valeur à `±MOT_MAX` avant la somme anti-collision et dans `set_cons()`.

### MOV-2 · élevé · CODE · `nan` accepté

- Où : `go` `net.c:764`, `turn` `net.c:779` (BLE : `874`, `889`) ; aussi `set` (`strtof`).
- Problème : `nan` passe les tests de bornes ; les conditions d'arrêt sont toujours fausses, donc mouvement jusqu'au délai de 30 s.
- Correctif : `if (!isfinite(x))` → `err bad_args`.

### MOV-3 · élevé · CODE · `go` / `turn` sans sécurités

- Où : `src/odo.c` `odo_do_go` (l. 121), `odo_do_turn` (l. 174).
- Problème : les boucles bloquantes n'appellent ni `bootsel_poll()`, ni `alerts_poll()`, ni `odo_stall_check()` ; `go`/`turn` ne testent pas `alerts_lockout()` au démarrage. L'arrêt d'urgence physique, le verrouillage d'inclinaison et la détection de blocage sont inactifs jusqu'à 30 s.
- Correctif : appeler ces fonctions dans les deux boucles, arrêter si verrouillage ou e-stop, refuser au démarrage.

### MOV-4 · élevé · CODE · anti-collision figé pendant `scan_start`

- Où : `src/sensors.c:253` (`anti_collision_poll` sort si `scan_on`) ; `scan_step` ne met pas à jour la distance.
- Correctif proposé : alimenter la distance avec les mesures prises vers 90°. Contrainte 2 : demander avant.
- À signaler aussi : sans écho, `collision_gate_move` (l. 266) autorise le mouvement.

### MOV-5 · élevé · CODE · débordement du compteur de temps

- Où : `net.c:606` (BLE : `699`) et `net.c:532` (BLE : `613`).
- Problème : comparaisons signées sur `time_us_32()`. De ~36 à ~72 min après le dernier `stop`, tout `move` est ignoré sans réponse. Après 5 échecs d'authentification sans succès, le verrouillage réapparaît ~36 min plus tard.
- Correctif : `(uint32_t)(now - stop_epoch) < GUARD` ; remettre `auth_lockout_until` à 0 à l'expiration, ou utiliser `time_us_64()`.

### MISC-1 · élevé · REPRODUIT · `ota_flash.py` échoue toujours avec ce firmware

- Où : `ota_flash.py`, après `s.sendall(b"stop\n")`.
- Problème : la réponse `ok stop` n'est pas lue ; elle est prise pour la réponse à `flash` (`ERREUR : le rover n'est pas pret ( ok stop )`).
- Correctif : lire cette ligne avant de continuer.
- Test : faux serveur TCP répondant `hello`, `ok auth`, `ok stop`, `ready`.

### MISC-2 · moyen · CODE · calibration `bias`

- Où : `src/sensors.c:108-135`. `imu_bias[]` est écrasé (l. 131) avant le test d'immobilité (l. 135) ; si aucune lecture n'aboutit, division par zéro.
- Correctif : calculer dans des variables locales, copier seulement si `n > 0` et rover immobile.

### MISC-3 · moyen · CODE · « anti-brick » incomplet

- Où : `src/ota.c` `ota_boot_check` (l. 112). La restauration est exécutée par le firmware du slot A lui-même ; une coupure pendant la copie B→A exige un reflash USB. Aucun retour arrière si le nouveau firmware démarre puis plante.
- Correctif : documenter la limite, ou ajouter un bootloader séparé (décision utilisateur).

### MISC-4 · faible · CODE · OTA et console

- `ota_rx_pump` (`ota.c:296`) abandonne l'effacement sans client TCP : un `flash` envoyé par TLS laisse core1 parqué.
- `go`/`turn` depuis la console USB s'arrêtent aussitôt sans client réseau (`net_any_client`).

### MISC-5 · faible · REPRODUIT (détection) · encodage

- Environ 150 fichiers suivis (dont 105 hors `archive/`) ont des accents doublement encodés (`â€”`, `Ã©`).
- Correctif : reconversion en UTF-8 dans un commit séparé, après `BUILD-1`.

### MISC-6 · faible · CODE · duplication

- `firmware_c` et `firmware_c_ble` sont presque des copies ; `app/rover_widget.py` et `app/rover_widgets.py` sont identiques (seul `rover_widgets` est importé par `rover_app.py`) ; `client_pc.py` et `app/client_pc.py` diffèrent de peu.

### À vérifier · `infra/tailscale/termux-boot.sh`

- La passerelle écoute sur `127.0.0.1` : un PC ne peut l'atteindre par Tailscale que si une redirection existe sur le téléphone. Aucune n'a été trouvée dans `infra/`.

---

## Vérification

Tous les scripts se lancent depuis la racine du dépôt et ne modifient aucun fichier du projet.

### V-BUILD-1

```python
import ast, re
for p in ['firmware_c/src/net.c', 'firmware_c_ble/src/net.c']:
    t = open(p, encoding='utf-8').read()
    ok = re.search(r'^void serveur_tcp\(void\)', t, re.M)
    print(p, 'ABSENT' if ok else 'PRESENT')
try:
    ast.parse(open('app/rover_app.py', encoding='utf-8-sig').read())
    print('app/rover_app.py ABSENT')
except SyntaxError as e:
    print('app/rover_app.py PRESENT ligne', e.lineno)
```

### V-MISC-1 (faux rover local, aucun matériel)

```python
import os, socket, subprocess, sys, tempfile, threading
srv = socket.socket(); srv.bind(('127.0.0.1', 0)); srv.listen(1)
port = srv.getsockname()[1]
def rover():
    c, _ = srv.accept(); c.sendall(b'hello\n')
    reponses = {b'auth': b'ok auth\n', b'stop': b'ok stop\n', b'flash': b'ready\n'}
    try:
        for line in c.makefile('rb'):
            mot = line.split()[0]
            if mot not in reponses: break
            c.sendall(reponses[mot])
    except OSError:
        pass   # le client a ferme la connexion
threading.Thread(target=rover, daemon=True).start()
fd, chemin = tempfile.mkstemp(); os.write(fd, bytes(2048)); os.close(fd)
r = subprocess.run([sys.executable, '-B', 'ota_flash.py', '127.0.0.1', chemin, str(port), 'x',
                    '--no-reboot'], capture_output=True, timeout=40)
os.remove(chemin)
print('PRESENT' if b'ok stop' in r.stdout and r.returncode else 'a examiner', r.returncode)
```

### V-SEC-2 (n'affiche aucune valeur secrète)

```python
import subprocess
def git(*a):
    return subprocess.run(['git', *a], capture_output=True).stdout.decode('utf-8', 'replace')
marque = '*' * 3 + 'REMOVED' + '*' * 3
historique, commit = [], None
for l in git('log', '--all', '-p', '--format=@@C %h').splitlines():
    if l.startswith('@@C '): commit = l[4:]
    elif l[:1] in ('+', '-'): historique.append((commit, l[1:].strip()))
trouves = {}
for f in git('ls-files').splitlines():
    for l in open(f, encoding='utf-8', errors='replace').read().splitlines():
        if marque not in l: continue
        morceaux = l.strip().split(marque)
        a, b = morceaux[0], morceaux[-1]
        if len(a) < 8: continue
        for c, h in historique:
            if h.startswith(a) and h.endswith(b) and marque not in h and len(h) >= len(a) + len(b) + 4:
                if not h[len(a):].startswith('<'): trouves.setdefault(f, set()).add(c)
for f, c in trouves.items(): print('valeur non masquee dans l historique :', f, sorted(c)[:5])
```

Un résultat est un indice : confirme que la valeur est réelle sans la recopier. Pour la clé TLS, regarde si `tls_key_der` dans `tls_cert.h` contient des octets non nuls.

### V-MISC-5

```python
import subprocess
marques = (bytes([0xC3, 0x83, 0xC2]), bytes([0xC3, 0xA2, 0xE2, 0x82, 0xAC]))
fichiers = subprocess.run(['git', 'ls-files'], capture_output=True, text=True).stdout.splitlines()
mauvais = [f for f in fichiers if any(m in open(f, 'rb').read() for m in marques)]
print(len(mauvais), 'fichiers a accents casses')
```

### Vérifications par lecture

| ID | Quoi lire | Le problème est présent si |
|---|---|---|
| OTA-1 | `ota_feed`, `ota_verify_sig`, bloc `ota_hash_done` | rien ne compare les octets de la passe 2 à l'empreinte signée avant d'écrire la méta |
| SEC-1 | commande `set ota_allow_unsigned` | acceptée depuis TCP, TLS ou BLE |
| SEC-3 | `do_GET` dans `rover_webui.py` | `/api/send` agit sans jeton ni contrôle `Origin`/`Host` |
| SEC-4 | `http_handle` dans `httpd_min.c` | un mauvais token ne compte aucun échec |
| MOV-1 | branche `mot`, `set_cons`, `core1_moteurs` | aucune borne avant la conversion `(int16_t)` |
| MOV-2 | branches `go`, `turn`, `set` | aucun `isfinite` / `isnan` |
| MOV-3 | `odo_do_go`, `odo_do_turn` | pas de `bootsel_poll`, `alerts_poll` ni test de verrouillage dans les boucles |
| MOV-4 | `anti_collision_poll`, `scan_step` | la distance n'est plus mise à jour pendant un scan |
| MOV-5 | gardes `stop_epoch` et `auth_lockout_until` | différence convertie en `int32_t` sans expiration |
| MISC-2 | `imu_bias_calibrate` | `imu_bias` écrit avant le test d'immobilité |
| MISC-3 | `ota_boot_check`, `ota_apply_run` | la restauration vit dans le slot qu'elle doit réparer |
| MISC-4 | `ota_rx_pump`, `odo_do_go` | dépendance à `cli_pcb` ou à `net_any_client` |
| MISC-6 | comparer les dossiers et fichiers cités | les copies existent toujours |

Aide au raisonnement pour MOV-1 et MOV-5 (démonstration arithmétique, pas une preuve sur le rover) :

```python
def signe(x, bits):
    x &= (1 << bits) - 1
    return x - (1 << bits) if x >= 1 << (bits - 1) else x
print('MOV-1 :', signe(32760, 16), '->', signe(32880, 16))                  # 32760 -> -32656
for minutes in (1, 40):
    print('MOV-5 :', minutes, 'min, move ignore =', signe(minutes * 60 * 10**6, 32) < 150000)
```

## Résultats à remplir

| ID | Statut | Preuve (commande ou fichier:ligne) | Corrigé et revérifié |
|---|---|---|---|
| BUILD-1 | | | |
| OTA-1 | | | |
| SEC-1 | | | |
| SEC-2 | | | |
| SEC-3 | | | |
| SEC-4 | | | |
| MOV-1 | | | |
| MOV-2 | | | |
| MOV-3 | | | |
| MOV-4 | | | |
| MOV-5 | | | |
| MISC-1 | | | |
| MISC-2 | | | |
| MISC-3 | | | |
| MISC-4 | | | |
| MISC-5 | | | |
| MISC-6 | | | |
| Nouveaux constats | | | |
