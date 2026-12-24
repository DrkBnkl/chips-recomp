#include "lang.h"
#include "texts.h"
#include "../toy/options.h"
#include "../game/state.h"
#include "../game/game.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>
/* menus: German is the key, then English, French, Spanish, Italian */
static const char *const words[][5]={
{"Weiterspielen","Continue","Continuer","Continuar","Continua"},
{"Level neu starten","Restart level","Recommencer le niveau","Reiniciar nivel","Ricomincia livello"},
{"Level wählen","Choose level","Choisir un niveau","Elegir nivel","Scegli livello"},
{"Spielstand speichern","Save game","Sauvegarder","Guardar partida","Salva partita"},
{"Spielstand laden","Load game","Charger une partie","Cargar partida","Carica partita"},
{"Einstellungen","Settings","Réglages","Ajustes","Impostazioni"},
{"Zum Titelbild","Title screen","Écran titre","Pantalla de título","Schermata del titolo"},
{"Spiel beenden","Quit game","Quitter le jeu","Salir del juego","Esci dal gioco"},
{"Neues Spiel","New game","Nouvelle partie","Nueva partida","Nuova partita"},
{"Grafik","Graphics","Graphismes","Gráficos","Grafica"},
{"Ton","Sound","Son","Sonido","Audio"},
{"Steuerung","Controls","Commandes","Controles","Comandi"},
{"Zurück","Back","Retour","Volver","Indietro"},
{"Sprache","Language","Langue","Idioma","Lingua"},
{"Vibration","Vibration","Vibration","Vibración","Vibrazione"},
{"Stand 1","Slot 1","Partie 1","Partida 1","Partita 1"},
{"Stand 2","Slot 2","Partie 2","Partida 2","Partita 2"},
{"Stand 3","Slot 3","Partie 3","Partida 3","Partita 3"},
{"Automatisch","Automatic","Automatique","Automática","Automatica"},
{"Code eingeben","Enter code","Entrer un code","Escribir código","Inserisci codice"},
{"Darstellung","Style","Affichage","Aspecto","Stile"},
{"Pixel in 3D","3D pixels","Pixels en 3D","Píxeles 3D","Pixel in 3D"},
{"Original","Original","Original","Original","Originale"},
{"Qualität","Quality","Qualité","Calidad","Qualità"},
{"Auto","Auto","Auto","Auto","Auto"},{"Hoch","High","Haute","Alta","Alta"},{"Mittel","Medium","Moyenne","Media","Media"},{"Niedrig","Low","Basse","Baja","Bassa"},
{"Kamera","Camera","Caméra","Cámara","Telecamera"},
{"Flach","Low angle","Basse","Baja","Bassa"},{"Normal","Normal","Normale","Normal","Normale"},{"Steil","Steep","Haute","Alta","Alta"},
{"Ausschnitt","View","Vue","Vista","Visuale"},
{"Nah","Near","Proche","Cerca","Vicina"},{"Weit","Far","Large","Lejos","Lontana"},
{"Vollbild","Full screen","Plein écran","Pantalla completa","Schermo intero"},
{"Gesamt","Master","Général","General","Generale"},
{"Musik","Music","Musique","Música","Musica"},
{"Geräusche","Effects","Bruitages","Efectos","Effetti"},
{"Nach oben","Up","Haut","Arriba","Su"},{"Nach unten","Down","Bas","Abajo","Giù"},{"Nach links","Left","Gauche","Izquierda","Sinistra"},{"Nach rechts","Right","Droite","Derecha","Destra"},
{"Taste A (Bestätigen)","Button A (confirm)","Bouton A (valider)","Botón A (aceptar)","Tasto A (conferma)"},
{"Taste B","Button B","Bouton B","Botón B","Tasto B"},
{"Neustart (halten)","Restart (hold)","Recommencer (tenir)","Reiniciar (mantener)","Ricomincia (tenere)"},
{"Zurückspulen (halten)","Rewind (hold)","Rembobiner (tenir)","Rebobinar (mantener)","Riavvolgi (tenere)"},
{"Levelkarte","Level map","Carte du niveau","Mapa del nivel","Mappa del livello"},
{"Musik an/aus","Music on/off","Musique oui/non","Música sí/no","Musica sì/no"},
{"Pause","Pause","Pause","Pausa","Pausa"},
{"3D / Original","3D / Original","3D / Original","3D / Original","3D / Originale"},
{"Standardbelegung","Default controls","Commandes par défaut","Controles iniciales","Comandi predefiniti"},
{"Menü","Menu","Menu","Menú","Menu"},
{"Tastatur","Keyboard","Clavier","Teclado","Tastiera"},{"Gamepad","Gamepad","Manette","Mando","Gamepad"},
{"noch gesperrt","still locked","encore verrouillé","aún bloqueado","ancora bloccato"},
{"geschafft, Rest %d s","done, %d s left","réussi, reste %d s","superado, quedan %d s","superato, restano %d s"},
{"geschafft","done","réussi","superado","superato"},{"offen","open","ouvert","abierto","aperto"},{"leer","empty","vide","vacío","vuoto"},
{"Level %d","Level %d","Niveau %d","Nivel %d","Livello %d"},
{"Level %d: %s","Level %d: %s","Niveau %d: %s","Nivel %d: %s","Livello %d: %s"},
{"Drücken","Press","Appuyer","Pulsa","Premi"},
{"Neue Taste drücken, Esc bricht ab","Press the new key, Esc cancels","Appuyez sur la nouvelle touche, Esc annule","Pulsa la tecla nueva, Esc cancela","Premi il nuovo tasto, Esc annulla"},
{"Enter: ändern   Links/Rechts: Tastatur oder Gamepad","Enter: change   Left/Right: keyboard or gamepad","Entrée: changer   Gauche/Droite: clavier ou manette","Intro: cambiar   Izq./Der.: teclado o mando","Invio: cambia   Sin./Des.: tastiera o gamepad"},
{"Pfeile: wählen, ändern   Enter: bestätigen   Esc: zurück","Arrows: select, change   Enter: confirm   Esc: back","Flèches: choisir   Entrée: valider   Esc: retour","Flechas: elegir, cambiar   Intro: aceptar   Esc: volver","Frecce: scegli, cambia   Invio: conferma   Esc: indietro"},
{"Dieses Level ist noch nicht freigespielt","This level is still locked","Ce niveau est encore verrouillé","Este nivel aún está bloqueado","Questo livello è ancora bloccato"},
{"Dieser Platz ist leer","This slot is empty","Cet emplacement est vide","Este hueco está vacío","Questo posto è vuoto"},
{"Gespeichert","Saved","Sauvegardé","Guardado","Salvato"},
{"Speichern hat nicht geklappt","Saving failed","Échec de la sauvegarde","No se pudo guardar","Salvataggio non riuscito"},
{"Gerade nicht möglich: Das Level ist vorbei","Not possible now: the level is over","Impossible: le niveau est terminé","Ahora no: el nivel ha terminado","Ora non si può: il livello è finito"},
{"Pfeil hoch","Up arrow","Flèche haut","Flecha arriba","Freccia su"},{"Pfeil runter","Down arrow","Flèche bas","Flecha abajo","Freccia giù"},{"Pfeil links","Left arrow","Flèche gauche","Flecha izq.","Freccia sin."},{"Pfeil rechts","Right arrow","Flèche droite","Flecha der.","Freccia des."},
{"Leertaste","Space","Espace","Espacio","Spazio"},{"Rücktaste","Backspace","Retour arrière","Retroceso","Backspace"},{"Enter","Enter","Entrée","Intro","Invio"},
{"Kreuz hoch","D-pad up","Croix haut","Cruceta arriba","Croce su"},{"Kreuz runter","D-pad down","Croix bas","Cruceta abajo","Croce giù"},{"Kreuz links","D-pad left","Croix gauche","Cruceta izq.","Croce sin."},{"Kreuz rechts","D-pad right","Croix droite","Cruceta der.","Croce des."},
{"Steuerkreuz","D-pad","Croix","Cruceta","Croce"},{"Pfeile","Arrows","Flèches","Flechas","Frecce"},
{"%s: Start     %s: Einstellungen","%s: start     %s: settings","%s: jouer     %s: réglages","%s: empezar     %s: ajustes","%s: inizia     %s: impostazioni"},
{"%s: weiter","%s: next","%s: suite","%s: seguir","%s: avanti"},
{"%s: Buchstaben     %s: Start","%s: letters     %s: start","%s: lettres     %s: jouer","%s: letras     %s: empezar","%s: lettere     %s: inizia"},
{"%s: wählen     %s: bestätigen","%s: choose     %s: confirm","%s: choisir     %s: valider","%s: elegir     %s: aceptar","%s: scegli     %s: conferma"},
{"Zurückspulen","Rewind","Rembobinage","Rebobinar","Riavvolgi"},
{"Weiter mit einer Richtungstaste","Press a direction to go on","Une direction pour reprendre","Pulsa una dirección para seguir","Premi una direzione per riprendere"},
{"%s halten: zurückspulen","Hold %s: rewind","Tenir %s: rembobiner","Mantén %s: rebobinar","Tieni %s: riavvolgi"},
{"Karte schließen: beliebige Taste","Any key closes the map","Une touche ferme la carte","Cualquier tecla cierra el mapa","Un tasto chiude la mappa"},
{"Diese Datei passt nicht","This file does not fit","Ce fichier ne convient pas","Este archivo no sirve","Questo file non va bene"},
{"ROM hier hineinziehen","Drop the ROM here","Glissez la ROM ici","Arrastra la ROM aquí","Trascina qui la ROM"},
{"Chip's Challenge (USA, Europe) für Atari Lynx, .lnx","Chip's Challenge (USA, Europe) for Atari Lynx, .lnx","Chip's Challenge (USA, Europe) pour Atari Lynx, .lnx","Chip's Challenge (USA, Europe) para Atari Lynx, .lnx","Chip's Challenge (USA, Europe) per Atari Lynx, .lnx"},
{"ROM nicht gefunden oder falsch. Erwartet wird Chip's Challenge (USA, Europe) für Atari Lynx: chips spiel.lnx","ROM missing or wrong. Chip's Challenge (USA, Europe) for Atari Lynx is needed: chips game.lnx","ROM absente ou incorrecte. Il faut Chip's Challenge (USA, Europe) pour Atari Lynx : chips jeu.lnx","Falta la ROM o no es correcta. Se necesita Chip's Challenge (USA, Europe) para Atari Lynx: chips juego.lnx","ROM mancante o errata. Serve Chip's Challenge (USA, Europe) per Atari Lynx: chips gioco.lnx"}};
const char *tr(const char *g){
    if (opt.lang>0) for (int i=0;i<(int)(sizeof words/sizeof *words);i++) if (!strcmp(words[i][0],g)) return words[i][opt.lang];
#ifdef TESTING
    if (opt.lang>0) fprintf(stderr,"ohne Übersetzung: %s\n",g);
#endif
    return g;
}
const char *caption(int i){
    static const char *const c[N_LANG][4]={{"LEVEL","ZEIT:","CHIPS","REST:"},{"LEVEL","TIME:","CHIPS","LEFT:"},{"NIVEAU","TEMPS:","PUCES","RESTE:"},{"NIVEL","TIEMPO:","CHIPS","FALTAN:"},{"LIVELLO","TEMPO:","CHIP","RESTO:"}};
    return c[opt.lang][i];
}
/* the first language of the system, or English if the game does not speak it */
int system_language(void){
    int found=L_EN; SDL_Locale *l=SDL_GetPreferredLocales();
    static const char *const code[N_LANG]={"de","en","fr","es","it"};
    if (l&&l->language) for (int i=0;i<N_LANG;i++) if (!strcmp(l->language,code[i])) found=i;
    SDL_free(l); return found;
}
/* fill in numbers and codes */
static const char *fill(const char *s){
    static char out[300]; char *o=out;
    while (*s && o<out+280){
        if (*s!='{') { *o++=*s++; continue; }
        u16 p=s[1]=='c'?0x268B:s[1]=='p'?0x26F4:ram[0x32A0+s[1]-'0']|ram[0x32A4+s[1]-'0']<<8; int max=s[1]=='c'||s[1]=='p'?4:7;
        for (int i=0;i<max&&ram[p+i];i++) { u8 c=ram[p+i]; *o++=c>=0x0C&&c<=0x25?'A'+c-0x0C:c>=2&&c<=11?'0'+c-2:' '; }
        s+=3;
    }
    *o=0; return out;
}
const char *translated(u16 t){
    int l=opt.lang==L_DE?0:opt.lang-1; if (opt.lang==L_EN) return 0;
    if (t==(ram[0x33C1+4]|ram[0x33CD+4]<<8)) return 0;                 /* names of levels stay as they are */
    for (int i=0;i<5;i++) if (t==(ram[0x3407+i]|ram[0x340C+i]<<8)) return praise_text[l][i];
    for (int i=1;i<12;i++) if (message_text[l][i] && t==(ram[0x33C1+i]|ram[0x33CD+i]<<8)) return fill(message_text[l][i]);
    return 0;
}
void texts_check(void){
    int bad=0;
    for (int l=0;l<4;l++) for (int m=0;m<17;m++){
        const char *s=m<12?message_text[l][m]:praise_text[l][m-12]; if (!s) continue;
        int lines=1,n=0,w=0; for (const char *p=s;;p++) { if (!*p||*p=='|') { if (n>w) w=n; n=0; if (!*p) break; lines++; } else if ((*p&0xC0)!=0x80) n++; }
        if (lines>8||w>20||(m==8&&lines!=6)||(m==9&&lines!=6)) { bad++; printf("language %d message %d: %d lines, %d wide: %s\n",l,m,lines,w,s); }
    }
    printf("texts: %d too large\n",bad);
}
