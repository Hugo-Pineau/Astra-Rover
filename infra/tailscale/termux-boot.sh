#!/data/data/com.termux/files/usr/bin/bash
# termux-boot.sh — démarre la passerelle rover au boot du téléphone (variante TAILSCALE)
#
# Installation (une fois, sur le téléphone Android) :
#   1. installer Termux + Termux:Boot (F-Droid) et ouvrir Termux:Boot une fois
#   2. dans Termux :
#        pkg update && pkg install -y python termux-api
#        mkdir -p ~/rover ~/.termux/boot
#        cp rover_gateway.py ~/rover/
#        cp termux-boot.sh ~/.termux/boot/rover-gateway.sh
#        chmod +x ~/.termux/boot/rover-gateway.sh
#   3. lancer une fois à la main pour valider :  bash ~/.termux/boot/rover-gateway.sh
#   4. désactiver l'optimisation de batterie pour Termux (Paramètres Android)
#
# Ce que fait le script : wakelock (Android ne gèle pas Termux), deux passerelles
# supervisées (contrôle 4242 et API HTTP 8080), journal dans ~/rover/gateway.log.

termux-wake-lock 2>/dev/null || true
mkdir -p "$HOME/rover"
LOG="$HOME/rover/gateway.log"
[ -f "$LOG" ] && tail -n 500 "$LOG" > "$LOG.old"

echo "=== $(date '+%Y-%m-%d %H:%M:%S') boot : démarrage des passerelles ===" >> "$LOG"

surveiller() {          # $1 = port d'écoute local, $2 = port du rover sur le hotspot
    while true; do
        python "$HOME/rover/rover_gateway.py" \
            --listen "127.0.0.1:$1" --rover-port "$2" --rescan 30 >> "$LOG" 2>&1
        echo "=== $(date '+%H:%M:%S') passerelle $1 arrêtée (code $?) — relance 3 s ===" >> "$LOG"
        sleep 3
    done
}

surveiller 4242 4242 &
surveiller 8080 8080 &
wait
