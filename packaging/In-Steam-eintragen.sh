#!/bin/bash
# Steam Deck / Linux: Spiel mit Bildern in die Steam-Bibliothek eintragen.
# Adds the game and its pictures to the Steam library.
cd "$(dirname "$(readlink -f "$0")")" || exit 1
python3 steam_eintragen.py "$@"; code=$?
[ -t 0 ] && read -r -p "Enter schließt dieses Fenster / Enter closes this window "
exit $code
