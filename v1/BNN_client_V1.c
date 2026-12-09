
/*
 * BNN - Bataille Navale sur le Net
 * Version 1 - Client
 *
 * Le client représente le joueur 1.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include "../logique/logique.h"

#define PORT 5000
#define TAILLE_MESSAGE 256
#define TAILLE_IP 16

/*
 * Envoie un message complet au serveur.
 */
int envoyerMessage(SOCKET socketClient, const char *message)
{
    char buffer[TAILLE_MESSAGE];

    int longueur = snprintf(buffer, sizeof(buffer), "%s\n", message);

    if (longueur < 0 || longueur >= TAILLE_MESSAGE)
    {
        return 0;
    }

    int totalEnvoye = 0;

    while (totalEnvoye < longueur)
    {
        int resultat = send(
            socketClient,
            buffer + totalEnvoye,
            longueur - totalEnvoye,
            0
        );

        if (resultat <= 0)
        {
            return 0;
        }

        totalEnvoye += resultat;
    }

    return 1;
}

/*
 * Reçoit un message complet jusqu'à '\n'.
 */
int recevoirMessage(SOCKET socketClient, char *message, int taille)
{
    int position = 0;

    while (position < taille - 1)
    {
        char caractere;

        int resultat = recv(socketClient, &caractere, 1, 0);

        if (resultat <= 0)
        {
            return 0;
        }

        if (caractere == '\n')
        {
            message[position] = '\0';
            return 1;
        }

        if (caractere != '\r')
        {
            message[position] = caractere;
            position++;
        }
    }

    message[position] = '\0';
    return 0;
}

/*
 * Récupère la flotte transmise par le serveur.
 *
 * Le message contient 100 chiffres après "FLEET " :
 * 0 = eau
 * 1 = bateau
 */
int recevoirFlotte(char *message, Grille *flotte)
{
    if (strncmp(message, "FLEET ", 6) != 0)
    {
        return 0;
    }

    if (strlen(message) != 6 + NB_CASES)
    {
        return 0;
    }

    int position = 6;
    int nombreBateaux = 0;

    for (int ligne = 0; ligne < TAILLE; ligne++)
    {
        for (int colonne = 0; colonne < TAILLE; colonne++)
        {
            char valeur = message[position++];

            if (valeur == '0')
            {
                flotte->cases[ligne][colonne] = EAU;
            }
            else if (valeur == '1')
            {
                flotte->cases[ligne][colonne] = BATEAU;
                nombreBateaux++;
            }
            else
            {
                return 0;
            }
        }
    }

    /*
     * La flotte classique contient 17 cases.
     */
    return nombreBateaux == 17;
}

/*
 * Affiche la grille des bateaux du joueur.
 *
 * B : bateau intact
 * X : bateau touché
 * O : tir adverse raté
 * ~ : eau
 */
void afficherGrilleBateaux(Grille *bateaux, Grille *tirsRecus)
{
    printf("\nGrille de mes bateaux :\n");

    printf("   ");

    for (int colonne = 0; colonne < TAILLE; colonne++)
    {
        printf("%2d ", colonne);
    }

    printf("\n");

    for (int ligne = 0; ligne < TAILLE; ligne++)
    {
        printf("%2d ", ligne);

        for (int colonne = 0; colonne < TAILLE; colonne++)
        {
            int bateau = bateaux->cases[ligne][colonne];
            int tir = tirsRecus->cases[ligne][colonne];

            char symbole;

            if (tir == TOUCHE)
            {
                symbole = 'X';
            }
            else if (tir == RATE)
            {
                symbole = 'O';
            }
            else if (bateau == BATEAU)
            {
                symbole = 'B';
            }
            else
            {
                symbole = '~';
            }

            printf(" %c ", symbole);
        }

        printf("\n");
    }
}

/*
 * Demande les coordonnées du tir du joueur.
 */
int lireCoordonnees(Grille *tirs, int *ligne, int *colonne)
{
    char saisie[100];
    char caractereSupplementaire;

    while (1)
    {
        printf("\nLigne et colonne du tir (0 a 9) : ");

        if (fgets(saisie, sizeof(saisie), stdin) == NULL)
        {
            return 0;
        }

        if (sscanf(saisie, "%d %d %c",
                   ligne, colonne, &caractereSupplementaire) != 2)
        {
            printf("Saisie invalide. Exemple : 3 5\n");
            continue;
        }

        if (!coordonneeValide(*ligne, *colonne))
        {
            printf("Coordonnees hors de la grille.\n");
            continue;
        }

        if (caseDejaJouee(tirs, *ligne, *colonne))
        {
            printf("Cette case a deja ete jouee.\n");
            continue;
        }

        return 1;
    }
}

/*
 * Programme principal du client.
 */
int main(void)
{
    WSADATA donneesWinsock;
    SOCKET socketClient;

    struct sockaddr_in adresseServeur;

    char adresseIP[TAILLE_IP];
    char message[TAILLE_MESSAGE];

    Joueur joueur;

    /*
     * Grille qui mémorise les tirs reçus sur nos bateaux.
     */
    Grille tirsRecus;

    /*
     * Coordonnées distinctes pour les deux tirs.
     */
    int ligneTirClient;
    int colonneTirClient;

    int ligneTirServeur;
    int colonneTirServeur;

    int resultatClient;
    int resultatServeur;

    /*
     * Initialisation de Winsock.
     */
    if (WSAStartup(MAKEWORD(2, 2), &donneesWinsock) != 0)
    {
        printf("Erreur lors de l'initialisation de Winsock.\n");
        return 1;
    }

    /*
     * Demande de l'adresse IP du serveur.
     */
    printf("Adresse IP du serveur : ");

    if (fgets(adresseIP, sizeof(adresseIP), stdin) == NULL)
    {
        WSACleanup();
        return 1;
    }

    adresseIP[strcspn(adresseIP, "\r\n")] = '\0';

    /*
     * Création de la socket TCP.
     */
    socketClient = socket(AF_INET, SOCK_STREAM, 0);

    if (socketClient == INVALID_SOCKET)
    {
        printf("Impossible de creer la socket.\n");
        WSACleanup();
        return 1;
    }

    /*
     * Préparation de l'adresse du serveur.
     */
    memset(&adresseServeur, 0, sizeof(adresseServeur));

    adresseServeur.sin_family = AF_INET;
    adresseServeur.sin_port = htons(PORT);

    if (inet_pton(AF_INET, adresseIP,
                  &adresseServeur.sin_addr) != 1)
    {
        printf("Adresse IP invalide.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    /*
     * Connexion au serveur.
     */
    printf("\nConnexion au serveur...\n");

    if (connect(socketClient,
                (struct sockaddr *)&adresseServeur,
                sizeof(adresseServeur)) == SOCKET_ERROR)
    {
        printf("Connexion impossible.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("Connexion etablie !\n");

    /*
     * Attente du message start.
     */
    if (!recevoirMessage(socketClient, message, sizeof(message)) ||
        strcmp(message, "start") != 0)
    {
        printf("Message de demarrage invalide ou connexion interrompue.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("La partie commence !\n");

    /*
     * Initialisation des grilles.
     */
    initialiserJoueur(&joueur);
    initialiserGrille(&tirsRecus);

    /*
     * Réception de la flotte créée par le serveur.
     *
     * Il ne faut surtout pas appeler placerFlotteAleatoire()
     * ici : le serveur possède déjà la flotte du joueur.
     */
    if (!recevoirMessage(socketClient, message, sizeof(message)) ||
        !recevoirFlotte(message, &joueur.bateaux))
    {
        printf("La flotte recue est invalide.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("Votre flotte a bien ete recue.\n");

    /*
     * Boucle principale de la partie.
     */
    while (1)
    {
        /*
         * Affichage de nos deux grilles.
         */
        afficherGrilleBateaux(&joueur.bateaux, &tirsRecus);

        printf("\nGrille de mes tirs :\n");
        afficherGrille(&joueur.tirs);

        /*
         * Choix des coordonnées de notre tir.
         */
        if (!lireCoordonnees(
            &joueur.tirs,
            &ligneTirClient,
            &colonneTirClient))
        {
            printf("Saisie interrompue.\n");
            break;
        }

        /*
         * Envoi de notre tir au serveur.
         */
        snprintf(message, sizeof(message),
                 "SHOT %d %d",
                 ligneTirClient,
                 colonneTirClient);

        if (!envoyerMessage(socketClient, message))
        {
            printf("Erreur lors de l'envoi du tir.\n");
            break;
        }

        /*
         * Attente de la réponse du serveur.
         */
        if (!recevoirMessage(socketClient, message, sizeof(message)))
        {
            printf("Le serveur a interrompu la connexion.\n");
            break;
        }

        /*
         * Le joueur 1 a gagné.
         * Le serveur transmet le résultat de notre dernier tir.
         */
        if (sscanf(message, "1wins %d", &resultatClient) == 1)
        {
            if (resultatClient != 0 && resultatClient != 1)
            {
                printf("Resultat de tir invalide.\n");
                break;
            }

            /*
             * On utilise les coordonnées de NOTRE tir.
             */
            joueur.tirs.cases[ligneTirClient][colonneTirClient] =
                resultatClient == 1 ? TOUCHE : RATE;

            printf("\nVous avez gagne la partie !\n");

            printf("\nGrille de mes tirs :\n");
            afficherGrille(&joueur.tirs);

            break;
        }

        /*
         * Lecture de la réponse contenant le tir du serveur
         * et les résultats des deux tirs.
         */
        if (sscanf(message,
                   "continue %d %d %d %d",
                   &ligneTirServeur,
                   &colonneTirServeur,
                   &resultatClient,
                   &resultatServeur) != 4)
        {
            printf("Reponse du serveur invalide : %s\n", message);
            break;
        }

        if (!coordonneeValide(ligneTirServeur, colonneTirServeur) ||
            (resultatClient != 0 && resultatClient != 1) ||
            (resultatServeur != 0 && resultatServeur != 1))
        {
            printf("Donnees de tir invalides.\n");
            break;
        }

        /*
         * Mise à jour de NOTRE grille de tirs
         * avec les coordonnées de NOTRE tir.
         */
        joueur.tirs.cases[ligneTirClient][colonneTirClient] =
            resultatClient == 1 ? TOUCHE : RATE;

        printf("\nResultat de votre tir : %s\n",
               resultatClient == 1 ? "TOUCHE" : "RATE");

        /*
         * Mise à jour de notre grille de bateaux
         * avec les coordonnées du tir du serveur.
         */
        int resultatLocal = tirer(
            &joueur.bateaux,
            &tirsRecus,
            ligneTirServeur,
            colonneTirServeur
        );

        if (resultatLocal < 0 || resultatLocal != resultatServeur)
        {
            printf("Erreur de synchronisation des tirs.\n");
            break;
        }

        printf("Le serveur a tire en ligne %d, colonne %d.\n",
               ligneTirServeur,
               colonneTirServeur);

        printf("Resultat du tir adverse : %s\n",
               resultatServeur == 1 ? "TOUCHE" : "RATE");

        /*
         * Vérification de la victoire du serveur.
         */
        if (victoire(&joueur.bateaux, &tirsRecus))
        {
            printf("\nLe serveur a gagne la partie.\n");

            if (!envoyerMessage(socketClient, "2wins"))
            {
                printf("Impossible de confirmer la fin de partie.\n");
            }

            break;
        }
    }

    /*
     * Fermeture de la connexion.
     */
    closesocket(socketClient);
    WSACleanup();

    printf("\nConnexion fermee.\n");

    return 0;
}
