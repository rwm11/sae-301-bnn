#include <stdio.h>
#include "logique.h"

void initialiserGrille(Grille *g)
{
    if (g == NULL) {
        return;
    }

    for(int i = 0; i < TAILLE; i++)
    {
        for(int j = 0; j < TAILLE; j++)
        {
            g->cases[i][j] = EAU;
        }
    }
}

void initialiserJoueur(Joueur *joueur)
{
    if (joueur == NULL) {
        return;
    }

    initialiserGrille(&joueur->bateaux);
    initialiserGrille(&joueur->tirs);
}

void afficherGrille(Grille *g)
{
    if (g == NULL) {
        return;
    }

    printf("  ");

    for(int j = 0; j < TAILLE; j++)
    {
        printf("%d ", j);
    }

    printf("\n");

    for(int i = 0; i < TAILLE; i++)
    {
        printf("%d ", i);

        for(int j = 0; j < TAILLE; j++)
        {
            switch(g->cases[i][j])
            {
                case EAU:
                    printf("~ ");
                    break;

                case BATEAU:
                    printf("B ");
                    break;

                case TOUCHE:
                    printf("X ");
                    break;

                case RATE:
                    printf("O ");
                    break;
            }
        }

        printf("\n");
    }
}

int placerBateau(Grille *g, int ligne, int colonne)
{
    if (g == NULL || ligne < 0 || ligne >= TAILLE ||
        colonne < 0 || colonne >= TAILLE) {
        return 0;
    }

    g->cases[ligne][colonne] = BATEAU;
    return 1;
}

void placerBateauHorizontal(Grille *g, int ligne, int colonne, int taille)
{
    if (g == NULL || ligne < 0 || ligne >= TAILLE ||
        colonne < 0 || colonne >= TAILLE ||
        taille <= 0 || taille > TAILLE - colonne) {
        return;
    }

    for (int i = 0; i < taille; i++)
    {
        g->cases[ligne][colonne + i] = BATEAU;
    }
}

int tirer(Grille *bateaux, Grille *tirs, int ligne, int colonne)
{
    if (bateaux == NULL || tirs == NULL ||
        !coordonneeValide(ligne, colonne))
    {
        return -1;
    }

    if(caseDejaJouee(tirs, ligne, colonne))
    {
        return -2;
    }

    return verifierTir(bateaux, tirs, ligne, colonne);
}

int verifierTir(Grille *bateaux, Grille *tirs, int ligne, int colonne)
{
    if (bateaux == NULL || tirs == NULL ||
        !coordonneeValide(ligne, colonne)) {
        return -1;
    }

    if(bateaux->cases[ligne][colonne] == BATEAU)
    {
        tirs->cases[ligne][colonne] = TOUCHE;
        return 1;
    }

    tirs->cases[ligne][colonne] = RATE;
    return 0;
}

int victoire(Grille *bateaux, Grille *tirs)
{
    if (bateaux == NULL || tirs == NULL) {
        return 0;
    }

    for(int i = 0; i < TAILLE; i++)
    {
        for(int j = 0; j < TAILLE; j++)
        {
            if(bateaux->cases[i][j] == BATEAU &&
               tirs->cases[i][j] != TOUCHE)
            {
                return 0;
            }
        }
    }

    return 1;
}

int coordonneeValide(int ligne, int colonne)
{
    return ligne >= 0 &&
           ligne < TAILLE &&
           colonne >= 0 &&
           colonne < TAILLE;
}

int caseDejaJouee(Grille *tirs, int ligne, int colonne)
{
    if (tirs == NULL || !coordonneeValide(ligne, colonne)) {
        return 0;
    }

    return tirs->cases[ligne][colonne] == TOUCHE ||
           tirs->cases[ligne][colonne] == RATE;
}


int main()
{
    Joueur joueur;
    Joueur adversaire;

    initialiserJoueur(&joueur);
    initialiserJoueur(&adversaire);

    placerBateauHorizontal(&joueur.bateaux, 2, 1, 5);
    placerBateauHorizontal(&adversaire.bateaux, 4, 3, 3);

    printf("Grille des bateaux du joueur :\n");
    afficherGrille(&joueur.bateaux);
    printf("\nGrille des tirs du joueur :\n");
    afficherGrille(&joueur.tirs);
    printf("Victoire : %d\n", victoire(&adversaire.bateaux, &joueur.tirs));

    tirer(&adversaire.bateaux, &joueur.tirs, -1, 3);
    tirer(&adversaire.bateaux, &joueur.tirs, 4, 3);
    tirer(&adversaire.bateaux, &joueur.tirs, 4, 4);
    tirer(&adversaire.bateaux, &joueur.tirs, 4, 5);

    printf("\nGrille des tirs apres les tirs :\n");
    afficherGrille(&joueur.tirs);
    printf("Victoire : %d\n", victoire(&adversaire.bateaux, &joueur.tirs));

    return 0;
}