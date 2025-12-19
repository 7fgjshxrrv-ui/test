#define _GNU_SOURCE
#include "graphe.h"
#include "outils.h"
#include "noeud.h"
#include "avl_noeud.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Parcours DFS : répartition équitable + pertes sur chaque tronçon */
static double dfs_fuites(Noeud *n, double volume_km3) {
    if (!n || n->nb_enfants == 0) return 0.0;
    if (n->en_cours) return 0.0; /* sécurité cycle (normalement on a un arbre orienté) */

    n->en_cours = 1;

    double total = 0.0;
    int deg = n->nb_enfants;

    for (Arete *a = n->enfants; a; a = a->suivant) {
        double part = volume_km3 / (double)deg;
        double perte = part * (a->fuite_pct / 100.0);
        double restant = part - perte;
        total += perte;
        total += dfs_fuites(a->enfant, restant);
    }

    n->en_cours = 0;
    return total;
}

/* On lit le CSV en une passe et on extrait uniquement les lignes utiles pour id_usine :
   - sources -> usine (pour obtenir le volume réellement traité)
   - usine -> stockage
   - aval du réseau (lignes dont col1 == id_usine)
*/
double calculer_fuites_km3(const char *chemin_csv, const char *id_usine, int *out_trouve) {
    if (out_trouve) *out_trouve = 0;

    FILE *in = fopen(chemin_csv, "r");
    if (!in) return -1.0;

    AVLNoeud *map = NULL;
    double volume_reel_usine_km3 = 0.0;
    int trouve = 0;

    char *ligne = NULL;
    size_t cap = 0;
    ssize_t len;

    while ((len = getline(&ligne, &cap, in)) != -1) {
        (void)len;
        couper_fin_ligne(ligne);

        char *cols[5];
        decouper_csv_5(ligne, cols);

        const char *c1 = cols[0];
        const char *c2 = cols[1];
        const char *c3 = cols[2];
        const char *c4 = cols[3];
        const char *c5 = cols[4];

        /* 1) Spring -> Facility : c2=Spring, c3=id_usine, c4=vol, c5=fuite */
        if (commence_par(c2, "Spring #") && strcmp(c3, id_usine) == 0 && !est_tiret(c4) && !est_tiret(c5)) {
            double vol, fuite;
            if (lire_double(c4, &vol) && lire_double(c5, &fuite)) {
                if (fuite < 0.0) fuite = 0.0;
                if (fuite > 100.0) fuite = 100.0;
                volume_reel_usine_km3 += vol * (1.0 - fuite / 100.0);
                trouve = 1;
            }
            continue;
        }

        /* 2) Usine -> Storage : c2=id_usine, c3=Storage, c5=fuite */
        if (strcmp(c2, id_usine) == 0 && commence_par(c3, "Storage #") && !est_tiret(c5)) {
            double fuite;
            if (lire_double(c5, &fuite)) {
                if (fuite < 0.0) fuite = 0.0;
                if (fuite > 100.0) fuite = 100.0;

                Noeud *parent = NULL;
                Noeud *enfant = NULL;

                map = avl_noeud_inserer_ou_get(map, c2, &parent);
                map = avl_noeud_inserer_ou_get(map, c3, &enfant);
                if (!map || !parent || !enfant) {
                    free(ligne);
                    fclose(in);
                    avl_noeud_liberer(map);
                    return -1.0;
                }

                noeud_ajouter_enfant(parent, enfant, fuite);
                trouve = 1;
            }
            continue;
        }

        /* 3) Aval : lignes dont col1 == id_usine (parent=c2, enfant=c3, fuite=c5) */
        if (strcmp(c1, id_usine) == 0 && !est_tiret(c2) && !est_tiret(c3) && !est_tiret(c5)) {
            double fuite;
            if (lire_double(c5, &fuite)) {
                if (fuite < 0.0) fuite = 0.0;
                if (fuite > 100.0) fuite = 100.0;

                Noeud *parent = NULL;
                Noeud *enfant = NULL;

                map = avl_noeud_inserer_ou_get(map, c2, &parent);
                map = avl_noeud_inserer_ou_get(map, c3, &enfant);
                if (!map || !parent || !enfant) {
                    free(ligne);
                    fclose(in);
                    avl_noeud_liberer(map);
                    return -1.0;
                }

                noeud_ajouter_enfant(parent, enfant, fuite);
                trouve = 1;
            }
            continue;
        }

        (void)c4; /* non utilisé ici */
    }

    free(ligne);
    fclose(in);

    if (out_trouve) *out_trouve = trouve;
    if (!trouve) {
        avl_noeud_liberer(map);
        return -1.0;
    }

    Noeud *racine = avl_noeud_trouver(map, id_usine);
    if (!racine) {
        if (out_trouve) *out_trouve = 0;
        avl_noeud_liberer(map);
        return -1.0;
    }

    double pertes = dfs_fuites(racine, volume_reel_usine_km3);

    avl_noeud_liberer(map);
    return pertes;
}
