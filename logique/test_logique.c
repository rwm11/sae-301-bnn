#include <stdio.h>
#include "logique.h"

int main()
{
    Joueur joueur;
    Joueur adversaire;

    initialiserJoueur(&joueur);
    initialiserJoueur(&adversaire);

    placerBateauHorizontal(&adversaire.bateaux, 4, 3, 3);

    if (tirer(&adversaire.bateaux, &joueur.tirs, 4, 3) != 1 ||
        tirer(&adversaire.bateaux, &joueur.tirs, 4, 4) != 1 ||
        tirer(&adversaire.bateaux, &joueur.tirs, 4, 5) != 1) {
        return 1;
    }

    if (adversaire.bateaux.cases[4][3] != BATEAU ||
        adversaire.bateaux.cases[4][4] != BATEAU ||
        adversaire.bateaux.cases[4][5] != BATEAU) {
        return 2;
    }

    if (joueur.tirs.cases[4][3] != TOUCHE ||
        joueur.tirs.cases[4][4] != TOUCHE ||
        joueur.tirs.cases[4][5] != TOUCHE) {
        return 3;
    }

    if (!victoire(&adversaire.bateaux, &joueur.tirs)) {
        return 4;
    }

    printf("Tests reussis\n");

    return 0;
}