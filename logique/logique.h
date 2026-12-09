
#ifndef LOGIQUE_H
#define LOGIQUE_H

/* Dimensions de la grille de bataille navale */
#define TAILLE 10
#define NB_CASES (TAILLE * TAILLE)

/* Etats possibles d'une case */
#define EAU 0
#define BATEAU 1
#define TOUCHE 2
#define RATE 3

/* Nombre de bateaux dans la flotte */
#define NB_BATEAUX 5

/* Représente une grille de 10 lignes et 10 colonnes */
typedef struct
{
    int cases[TAILLE][TAILLE];
} Grille;

/* Chaque joueur possède sa grille de bateaux et sa grille de tirs */
typedef struct
{
    Grille bateaux;
    Grille tirs;
} Joueur;

/* Représente les coordonnées d'un tir */
typedef struct
{
    int ligne;
    int colonne;
} Tir;

/* Initialisation */
void initialiserGrille(Grille *g);
void initialiserJoueur(Joueur *joueur);

/* Affichage */
void afficherGrille(Grille *g);

/* Placement des bateaux */
int placerBateau(Grille *g, int ligne, int colonne);
void placerBateauHorizontal(Grille *g, int ligne, int colonne, int taille);
void placerBateauVertical(Grille *g, int ligne, int colonne, int taille);
int placerFlotteAleatoire(Grille *g);

/* Gestion des tirs */
int verifierTir(Grille *bateaux, Grille *tirs, int ligne, int colonne);
int tirer(Grille *bateaux, Grille *tirs, int ligne, int colonne);
int caseDejaJouee(Grille *tirs, int ligne, int colonne);

/* Vérification de la partie */
int victoire(Grille *bateaux, Grille *tirs);

/* Vérification des coordonnées */
int coordonneeValide(int ligne, int colonne);

#endif
