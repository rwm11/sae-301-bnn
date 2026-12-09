
#include <stdio.h>
#include <stdlib.h>
#include "logique.h"

/*
 * Initialise toutes les cases d'une grille avec la valeur EAU.
 */
void initialiserGrille(Grille *g)
{
    if (g == NULL) {
        return;
    }

    for (int ligne = 0; ligne < TAILLE; ligne++) {
        for (int colonne = 0; colonne < TAILLE; colonne++) {
            g->cases[ligne][colonne] = EAU;
        }
    }
}

/*
 * Initialise les deux grilles d'un joueur.
 */
void initialiserJoueur(Joueur *joueur)
{
    if (joueur == NULL) {
        return;
    }

    initialiserGrille(&joueur->bateaux);
    initialiserGrille(&joueur->tirs);
}

/*
 * Affiche une grille avec ses coordonnées.
 *
 * Attention : cette fonction affiche les bateaux.
 * Il ne faut donc pas l'utiliser pour révéler la grille
 * de l'adversaire à l'autre joueur.
 */
void afficherGrille(Grille *g)
{
    if (g == NULL) {
        return;
    }

    printf("   ");

    for (int colonne = 0; colonne < TAILLE; colonne++) {
        printf("%2d ", colonne);
    }

    printf("\n");

    for (int ligne = 0; ligne < TAILLE; ligne++) {
        printf("%2d ", ligne);

        for (int colonne = 0; colonne < TAILLE; colonne++) {
            switch (g->cases[ligne][colonne]) {
                case EAU:
                    printf("~  ");
                    break;

                case BATEAU:
                    printf("B  ");
                    break;

                case TOUCHE:
                    printf("X  ");
                    break;

                case RATE:
                    printf("O  ");
                    break;

                default:
                    printf("?  ");
                    break;
            }
        }

        printf("\n");
    }
}

/*
 * Vérifie qu'une coordonnée appartient à la grille.
 */
int coordonneeValide(int ligne, int colonne)
{
    return ligne >= 0 &&
           ligne < TAILLE &&
           colonne >= 0 &&
           colonne < TAILLE;
}

/*
 * Place un bateau sur une seule case.
 *
 * Retourne 1 si le placement est possible,
 * et 0 si la case est invalide ou déjà occupée.
 */
int placerBateau(Grille *g, int ligne, int colonne)
{
    if (g == NULL || !coordonneeValide(ligne, colonne)) {
        return 0;
    }

    if (g->cases[ligne][colonne] != EAU) {
        return 0;
    }

    g->cases[ligne][colonne] = BATEAU;

    return 1;
}

/*
 * Place un bateau horizontalement.
 *
 * Si le placement est impossible, la grille reste inchangée.
 */
void placerBateauHorizontal(Grille *g, int ligne, int colonne, int taille)
{
    if (g == NULL ||
        ligne < 0 || ligne >= TAILLE ||
        colonne < 0 || colonne >= TAILLE ||
        taille <= 0 || taille > TAILLE - colonne) {
        return;
    }

    /* Vérifie que toutes les cases sont libres. */
    for (int i = 0; i < taille; i++) {
        if (g->cases[ligne][colonne + i] != EAU) {
            return;
        }
    }

    /* Place le bateau après vérification. */
    for (int i = 0; i < taille; i++) {
        g->cases[ligne][colonne + i] = BATEAU;
    }
}

/*
 * Place un bateau verticalement.
 *
 * Si le placement est impossible, la grille reste inchangée.
 */
void placerBateauVertical(Grille *g, int ligne, int colonne, int taille)
{
    if (g == NULL ||
        ligne < 0 || ligne >= TAILLE ||
        colonne < 0 || colonne >= TAILLE ||
        taille <= 0 || taille > TAILLE - ligne) {
        return;
    }

    /* Vérifie que toutes les cases sont libres. */
    for (int i = 0; i < taille; i++) {
        if (g->cases[ligne + i][colonne] != EAU) {
            return;
        }
    }

    /* Place le bateau après vérification. */
    for (int i = 0; i < taille; i++) {
        g->cases[ligne + i][colonne] = BATEAU;
    }
}

/*
 * Vérifie si un bateau peut être placé à une position donnée.
 * La direction vaut 0 pour horizontal et 1 pour vertical.
 */
static int placementPossible(Grille *g, int ligne, int colonne,
                             int taille, int direction)
{
    if (g == NULL || taille <= 0 ||
        !coordonneeValide(ligne, colonne)) {
        return 0;
    }

    for (int i = 0; i < taille; i++) {
        int l = ligne;
        int c = colonne;

        if (direction == 0) {
            c += i;
        } else {
            l += i;
        }

        if (!coordonneeValide(l, c) || g->cases[l][c] != EAU) {
            return 0;
        }
    }

    return 1;
}

/*
 * Place automatiquement les cinq bateaux classiques.
 *
 * Flotte :
 * - 1 porte-avions de 5 cases
 * - 1 croiseur de 4 cases
 * - 2 contre-torpilleurs de 3 cases
 * - 1 torpilleur de 2 cases
 *
 * Retourne 1 si toute la flotte a été placée,
 * et 0 en cas d'échec.
 *
 * La fonction utilise rand() : le programme principal
 * doit initialiser le générateur avec srand().
 */
int placerFlotteAleatoire(Grille *g)
{
    int tailles[NB_BATEAUX] = {5, 4, 3, 3, 2};

    if (g == NULL) {
        return 0;
    }

    initialiserGrille(g);

    for (int bateau = 0; bateau < NB_BATEAUX; bateau++) {
        int place = 0;
        int tentatives = 0;

        /* Cherche une position libre pour le bateau. */
        while (!place && tentatives < 1000) {
            int ligne = rand() % TAILLE;
            int colonne = rand() % TAILLE;
            int direction = rand() % 2;

            if (placementPossible(g, ligne, colonne,
                                  tailles[bateau], direction)) {

                if (direction == 0) {
                    placerBateauHorizontal(g, ligne, colonne,
                                            tailles[bateau]);
                } else {
                    placerBateauVertical(g, ligne, colonne,
                                          tailles[bateau]);
                }

                place = 1;
            }

            tentatives++;
        }

        /* Impossible de placer ce bateau. */
        if (!place) {
            initialiserGrille(g);
            return 0;
        }
    }

    return 1;
}

/*
 * Vérifie si une case a déjà été jouée.
 */
int caseDejaJouee(Grille *tirs, int ligne, int colonne)
{
    if (tirs == NULL || !coordonneeValide(ligne, colonne)) {
        return 0;
    }

    return tirs->cases[ligne][colonne] == TOUCHE ||
           tirs->cases[ligne][colonne] == RATE;
}

/*
 * Vérifie le résultat d'un tir.
 *
 * Retourne :
 *  1 : bateau touché
 *  0 : tir dans l'eau
 * -1 : coordonnées invalides ou grille incorrecte
 */
int verifierTir(Grille *bateaux, Grille *tirs, int ligne, int colonne)
{
    if (bateaux == NULL || tirs == NULL ||
        !coordonneeValide(ligne, colonne)) {
        return -1;
    }

    if (bateaux->cases[ligne][colonne] == BATEAU) {
        tirs->cases[ligne][colonne] = TOUCHE;
        return 1;
    }

    tirs->cases[ligne][colonne] = RATE;

    return 0;
}

/*
 * Effectue un tir en empêchant de jouer deux fois
 * sur la même case.
 *
 * Retourne :
 *  1 : bateau touché
 *  0 : tir dans l'eau
 * -1 : coordonnées invalides
 * -2 : case déjà jouée
 */
int tirer(Grille *bateaux, Grille *tirs, int ligne, int colonne)
{
    if (bateaux == NULL || tirs == NULL ||
        !coordonneeValide(ligne, colonne)) {
        return -1;
    }

    if (caseDejaJouee(tirs, ligne, colonne)) {
        return -2;
    }

    return verifierTir(bateaux, tirs, ligne, colonne);
}

/*
 * Vérifie si tous les bateaux ont été touchés.
 *
 * Retourne 1 si le joueur a perdu tous ses bateaux,
 * et 0 dans les autres cas.
 */
int victoire(Grille *bateaux, Grille *tirs)
{
    int nombreBateaux = 0;

    if (bateaux == NULL || tirs == NULL) {
        return 0;
    }

    for (int ligne = 0; ligne < TAILLE; ligne++) {
        for (int colonne = 0; colonne < TAILLE; colonne++) {

            if (bateaux->cases[ligne][colonne] == BATEAU) {
                nombreBateaux++;

                if (tirs->cases[ligne][colonne] != TOUCHE) {
                    return 0;
                }
            }
        }
    }

    /* Une grille sans bateau ne constitue pas une victoire. */
    return nombreBateaux > 0;
}
