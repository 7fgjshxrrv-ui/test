#ifndef GRAPHE_H
#define GRAPHE_H

/* Calcule les pertes (k.m3.year-1) sur tout le réseau aval d'une usine.
   out_trouve = 1 si l'usine apparaît dans des lignes utiles, sinon 0.
   Retourne -1.0 si erreur ou usine non trouvée. */
double calculer_fuites_km3(const char *chemin_csv, const char *id_usine, int *out_trouve);

#endif
