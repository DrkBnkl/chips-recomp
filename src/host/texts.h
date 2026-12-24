/* Short status messages in the player's language, written for this port. The story and the hints are
   not included: they always come from the ROM, in English. | forces a line break (20 letters, 8 lines);
   {n} is replaced by a number the game has prepared, {c} by the code being entered, {p} by the level's code. */
/* messages by number; 0 = keep the original */
static const char *const message_text[4][12]={
{0,"HOPPLA","ZEIT ABGELAUFEN",0,0,"CODE:{p}","PAUSE",0,"DU SCHEINST HIER|FESTZUSTECKEN.|MÖCHTEST DU DIESEN|LEVEL AUSLASSEN?| |JA   NEIN","GIB BITTE DEN|CODE FÜR DEN|STARTLEVEL EIN.|TASTE A STARTET.| |CODE:{c}","ZEITBONUS {0}|LEVELBONUS {1}|LEVELPUNKTE {2}|GESAMT {3}","GESAMT {3}"},
{0,"OUPS","TEMPS ÉCOULÉ",0,0,"CODE:{p}","PAUSE",0,"TU SEMBLES AVOIR|DES ENNUIS.|VEUX-TU SAUTER|CE NIVEAU?| |OUI   NON","ENTRE LE CODE|DU NIVEAU DE|DÉPART.|TOUCHE A: DÉBUT.| |CODE:{c}","BONUS TEMPS {0}|BONUS NIVEAU {1}|SCORE NIVEAU {2}|TOTAL {3}","TOTAL {3}"},
{0,"¡UY!","SE ACABÓ EL TIEMPO",0,0,"CODE:{p}","PAUSA",0,"PARECE QUE TIENES|PROBLEMAS.|¿QUIERES SALTARTE|ESTE NIVEL?| |SI   NO","ESCRIBE EL CÓDIGO|DEL NIVEL|INICIAL.|TECLA A: EMPEZAR.| |CODE:{c}","BONUS TIEMPO {0}|BONUS NIVEL {1}|PUNTOS {2}|TOTAL {3}","TOTAL {3}"},
{0,"OPS","TEMPO SCADUTO",0,0,"CODE:{p}","PAUSA",0,"SEMBRI IN|DIFFICOLTÀ.|VUOI SALTARE|QUESTO LIVELLO?| |SI   NO","INSERISCI IL|CODICE DEL LIVELLO|INIZIALE.|TASTO A: INIZIA.| |CODE:{c}","BONUS TEMPO {0}|BONUS LIVELLO {1}|PUNTI {2}|TOTALE {3}","TOTALE {3}"}};
/* praise by the number of attempts */
static const char *const praise_text[4][5]={
{"ERSTER VERSUCH!","GUT GEMACHT!","GUT GEMACHT!","LEVEL GESCHAFFT!","ENDLICH GESCHAFFT!"},
{"PREMIER ESSAI!","BIEN JOUÉ!","BIEN JOUÉ!","NIVEAU TERMINÉ!","ENFIN TERMINÉ!"},
{"¡PRIMER INTENTO!","¡BIEN HECHO!","¡BIEN HECHO!","¡NIVEL SUPERADO!","¡POR FIN SUPERADO!"},
{"PRIMO TENTATIVO!","BEN FATTO!","BEN FATTO!","LIVELLO FINITO!","FINALMENTE FINITO!"}};
