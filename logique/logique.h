#ifndef LOGIQUE_H
#define LOGIQUE_H

#define TAILLE 10

#define EAU   0
#define BATEAU 1
#define TOUCHE 2
#define RATE 3

typedef struct
{
    int cases[TAILLE][TAILLE];
} Grille;

typedef struct
{
    Grille bateaux;
    Grille tirs;
} Joueur;

typedef struct
{
    int ligne;
    int colonne;
} Tir;

void initialiserGrille(Grille *g);
void initialiserJoueur(Joueur *joueur);
void afficherGrille(Grille *g);
int placerBateau(Grille *g, int ligne, int colonne);
void placerBateauHorizontal(Grille *g, int ligne, int colonne, int taille);
int verifierTir(Grille *bateaux, Grille *tirs, int ligne, int colonne);
int victoire(Grille *bateaux, Grille *tirs);
int coordonneeValide(int ligne, int colonne);
int caseDejaJouee(Grille *tirs, int ligne, int colonne);
int tirer(Grille *bateaux, Grille *tirs, int ligne, int colonne);

#endif