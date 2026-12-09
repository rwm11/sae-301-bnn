
/*
 * BNN - Bataille Navale sur le Net
 * Version 1 - Client
 *
 * Le client représente le joueur 1.
 * Il se connecte au serveur, tire sur sa grille
 * et reçoit les tirs de son adversaire.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include "../logique/logique.h"

#define PORT 5000
#define TAILLE_MESSAGE 256
#define TAILLE_IP 16

/*
 * Envoie un message complet au serveur.
 * Chaque message se termine par un retour à la ligne.
 */
int envoyerMessage(SOCKET socketClient, const char *message)
{
    char buffer[TAILLE_MESSAGE];

    snprintf(buffer, sizeof(buffer), "%s\n", message);

    int longueur = (int)strlen(buffer);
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
 * Reçoit un message complet du serveur.
 * La réception s'arrête au caractère '\n'.
 */
int recevoirMessage(SOCKET socketClient, char *message, int taille)
{
    int position = 0;

    while (position < taille - 1)
    {
        char caractere;

        int resultat = recv(
            socketClient,
            &caractere,
            1,
            0
        );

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
 * Demande au joueur les coordonnées de son tir.
 * Refuse les coordonnées invalides ou déjà utilisées.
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

        if (sscanf(
            saisie,
            "%d %d %c",
            ligne,
            colonne,
            &caractereSupplementaire
        ) != 2)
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
int main()
{
    WSADATA donneesWinsock;
    SOCKET socketClient;

    struct sockaddr_in adresseServeur;

    char adresseIP[TAILLE_IP];
    char message[TAILLE_MESSAGE];

    Joueur joueur;

    /*
     * Cette grille mémorise les tirs reçus
     * sur les bateaux du joueur.
     */
    Grille tirsRecus;

    int ligne;
    int colonne;

    int ligneTirJoueur;
    int colonneTirJoueur;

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

    if (inet_pton(
        AF_INET,
        adresseIP,
        &adresseServeur.sin_addr
    ) != 1)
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

    if (connect(
        socketClient,
        (struct sockaddr *)&adresseServeur,
        sizeof(adresseServeur)
    ) == SOCKET_ERROR)
    {
        printf("Connexion impossible.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("Connexion etablie !\n");

    /*
     * Attente du message de démarrage.
     */
    if (!recevoirMessage(
        socketClient,
        message,
        sizeof(message)
    ))
    {
        printf("Le serveur a interrompu la connexion.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    if (strcmp(message, "start") != 0)
    {
        printf("Message de demarrage inattendu : %s\n", message);
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("La partie commence !\n");

    /*
     * Initialisation du joueur et des grilles.
     */
    initialiserJoueur(&joueur);
    initialiserGrille(&tirsRecus);

    srand((unsigned int)time(NULL) + 1U);

    /*
     * Placement aléatoire de la flotte du joueur.
     */
    if (!placerFlotteAleatoire(&joueur.bateaux))
    {
        printf("Impossible de placer la flotte.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    memcpy(message, "FLEET ", 6);

    int positionFlotte = 6;

    for (int i = 0; i < TAILLE; i++)
    {
        for (int j = 0; j < TAILLE; j++)
        {
            message[positionFlotte++] =
                joueur.bateaux.cases[i][j] == BATEAU ? '1' : '0';
        }
    }

    message[positionFlotte] = '\0';

    if (!envoyerMessage(socketClient, message))
    {
        printf("Impossible d'envoyer la flotte au serveur.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    /*
     * Boucle principale de la partie.
     */
    while (1)
    {
        /*
         * Affichage des deux grilles du joueur.
         */
        afficherGrilleBateaux(&joueur.bateaux, &tirsRecus);

        printf("\nGrille de mes tirs :\n");
        afficherGrille(&joueur.tirs);

        /*
         * Choix des coordonnées du tir.
         */
        if (!lireCoordonnees(
            &joueur.tirs,
            &ligne,
            &colonne
        ))

        {
            printf("Saisie interrompue.\n");
            break;
        }

        ligneTirJoueur = ligne;
        colonneTirJoueur = colonne;

        /*
         * Envoi du tir au serveur.
         */
        snprintf(
            message,
            sizeof(message),
            "SHOT %d %d",
            ligneTirJoueur,
            colonneTirJoueur
        );

        if (!envoyerMessage(socketClient, message))
        {
            printf("Erreur lors de l'envoi du tir.\n");
            break;
        }

        /*
         * Attente de la réponse du serveur.
         */
        if (!recevoirMessage(
            socketClient,
            message,
            sizeof(message)
        ))
        {
            printf("Le serveur a interrompu la connexion.\n");
            break;
        }

        /*
         * Le joueur 1 a gagné.
         * Le serveur transmet également le résultat
         * du dernier tir.
         */
        if (sscanf(
            message,
            "1wins %d",
            &resultatClient
        ) == 1)
        {
            if (resultatClient != 0 && resultatClient != 1)
            {
                printf("Resultat de tir invalide.\n");
                break;
            }

            joueur.tirs.cases[ligneTirJoueur][colonneTirJoueur] =
                resultatClient == 1 ? TOUCHE : RATE;

            printf("\nVous avez gagne la partie !\n");

            afficherGrille(&joueur.tirs);

            break;
        }

        /*
         * Le serveur transmet les résultats des deux tirs :
         *
         * continue ligneServeur colonneServeur
         *          resultatClient resultatServeur
         */
        if (sscanf(
            message,
            "continue %d %d %d %d",
            &ligne,
            &colonne,
            &resultatClient,
            &resultatServeur
        ) != 4)
        {
            printf("Reponse du serveur invalide : %s\n", message);
            break;
        }

        if (!coordonneeValide(ligne, colonne) ||
            (resultatClient != 0 && resultatClient != 1) ||
            (resultatServeur != 0 && resultatServeur != 1))
        {
            printf("Donnees de tir invalides.\n");
            break;
        }

        /*
         * Mise à jour de la grille des tirs du joueur.
         */
        joueur.tirs.cases[ligneTirJoueur][colonneTirJoueur] =
            resultatClient == 1 ? TOUCHE : RATE;

        printf("\nResultat de votre tir : %s\n",
            resultatClient == 1 ? "TOUCHE" : "RATE");

        /*
         * Attention : le serveur a envoyé les coordonnées
         * de son propre tir sur notre flotte.
         *
         * On utilise donc la grille tirsRecus.
         */
        int resultatLocal = tirer(
            &joueur.bateaux,
            &tirsRecus,
            ligne,
            colonne
        );

        if (resultatLocal < 0 || resultatLocal != resultatServeur)
        {
            printf("Erreur de synchronisation des tirs.\n");
            break;
        }

        printf("Le serveur a tire en ligne %d, colonne %d.\n",
            ligne,
            colonne);

        printf("Resultat du tir adverse : %s\n",
            resultatServeur == 1 ? "TOUCHE" : "RATE");

        /*
         * Vérification de la victoire du serveur.
         */
        if (victoire(&joueur.bateaux, &tirsRecus))
        {
            printf("\nLe serveur a gagne la partie.\n");

            /*
             * Confirmation de la victoire du serveur.
             */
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
