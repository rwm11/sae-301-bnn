/*
 * BNN_client_V2.c
 *
 * Version 2 de la Bataille Navale sur le Net.
 *
 * Le client peut etre le joueur 1 ou le joueur 2.
 * Le serveur attribue le role selon l'ordre de connexion.
 *
 * Le client :
 * - se connecte au serveur ;
 * - recoit son numero de joueur ;
 * - place sa flotte et l'envoie au serveur ;
 * - joue lorsque c'est son tour ;
 * - recoit les tirs et les resultats transmis par le serveur ;
 * - met a jour ses deux grilles.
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
 * Chaque message se termine par '\n'.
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
 * Recoit un message complet jusqu'a '\n'.
 */
int recevoirMessage(SOCKET socketClient, char *message, int taille)
{
    int position = 0;
    char caractere;

    while (position < taille - 1)
    {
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
 * Affiche la grille des bateaux du joueur.
 *
 * B : bateau intact
 * X : bateau touche
 * O : tir adverse dans l'eau
 * ~ : eau
 */
void afficherGrilleBateaux(Grille *bateaux, Grille *tirsRecus)
{
    printf("\nMa grille de bateaux :\n");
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
 * Demande des coordonnees et refuse :
 * - les coordonnees hors de la grille ;
 * - les cases deja visees.
 *
 * Retourne 1 si la saisie est correcte, 0 si la saisie est interrompue.
 */
int lireCoordonnees(Grille *tirs, int *ligne, int *colonne)
{
    char saisie[100];
    char caractereEnTrop;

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
            &caractereEnTrop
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
            printf("Cette case a deja ete visee.\n");
            continue;
        }

        return 1;
    }
}

/*
 * Construit le message contenant la flotte du joueur.
 *
 * Le message contient le texte "FLEET " suivi des 100 cases :
 * 1 pour un bateau et 0 pour une case d'eau.
 */
void preparerMessageFlotte(Grille *bateaux, char *message)
{
    int position = 0;

    memcpy(message, "FLEET ", 6);
    position = 6;

    for (int ligne = 0; ligne < TAILLE; ligne++)
    {
        for (int colonne = 0; colonne < TAILLE; colonne++)
        {
            if (bateaux->cases[ligne][colonne] == BATEAU)
            {
                message[position] = '1';
            }
            else
            {
                message[position] = '0';
            }

            position++;
        }
    }

    message[position] = '\0';
}

/*
 * Programme principal du client.
 */
int main(void)
{
    WSADATA donneesWSA;
    SOCKET socketClient;

    struct sockaddr_in adresseServeur;

    char adresseIP[TAILLE_IP];
    char message[TAILLE_MESSAGE];

    Joueur joueur;
    Grille tirsRecus;

    int numeroJoueur;
    int joueurActif = 1;

    int ligne;
    int colonne;
    int joueurQuiTire;
    int prochainJoueur;
    int resultatTir;

    /*
     * Initialisation de Winsock.
     */
    if (WSAStartup(MAKEWORD(2, 2), &donneesWSA) != 0)
    {
        printf("Erreur lors de l'initialisation de Winsock.\n");
        return 1;
    }

    /*
     * Demande de l'adresse IPv4 du serveur.
     */
    printf("Adresse IP du serveur : ");

    if (fgets(adresseIP, sizeof(adresseIP), stdin) == NULL)
    {
        WSACleanup();
        return 1;
    }

    adresseIP[strcspn(adresseIP, "\r\n")] = '\0';

    /*
     * Creation de la socket TCP.
     */
    socketClient = socket(AF_INET, SOCK_STREAM, 0);

    if (socketClient == INVALID_SOCKET)
    {
        printf("Impossible de creer la socket.\n");
        WSACleanup();
        return 1;
    }

    /*
     * Preparation de l'adresse du serveur.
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

    printf("Connexion etablie. En attente de l'autre joueur...\n");

    /*
     * Le serveur attribue le role selon l'ordre de connexion.
     */
    if (!recevoirMessage(socketClient, message, sizeof(message)))
    {
        printf("Le serveur a interrompu la connexion.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    if (strcmp(message, "start 1") == 0)
    {
        numeroJoueur = 1;
    }
    else if (strcmp(message, "start 2") == 0)
    {
        numeroJoueur = 2;
    }
    else
    {
        printf("Message de demarrage inattendu : %s\n", message);
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("\nVous etes le joueur %d.\n", numeroJoueur);

    /*
     * Initialisation des grilles du joueur.
     */
    initialiserJoueur(&joueur);
    initialiserGrille(&tirsRecus);

    srand((unsigned int)time(NULL) + (unsigned int)numeroJoueur);

    /*
     * Placement aleatoire de la flotte.
     */
    if (!placerFlotteAleatoire(&joueur.bateaux))
    {
        printf("Impossible de placer la flotte.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    /*
     * Envoi de la flotte au serveur.
     */
    preparerMessageFlotte(&joueur.bateaux, message);

    if (!envoyerMessage(socketClient, message))
    {
        printf("Impossible d'envoyer la flotte au serveur.\n");
        closesocket(socketClient);
        WSACleanup();
        return 1;
    }

    printf("Flotte envoyee. En attente du debut de la partie...\n");

    /*
     * Le joueur 1 commence. Le joueur 2 attend son tour.
     */
    joueurActif = 1;

    /*
     * Boucle principale du jeu.
     */
    while (1)
    {
        /*
         * Affichage des deux grilles avant le prochain tour.
         */
        afficherGrilleBateaux(&joueur.bateaux, &tirsRecus);

        printf("\nGrille de mes tirs :\n");
        afficherGrille(&joueur.tirs);

        /*
         * Si c'est notre tour, on demande les coordonnees et on les envoie.
         * Sinon, on attend le tir de l'adversaire.
         */
        if (joueurActif == numeroJoueur)
        {
            printf("\nC'est votre tour.\n");

            if (!lireCoordonnees(&joueur.tirs, &ligne, &colonne))
            {
                printf("Saisie interrompue.\n");
                break;
            }

            snprintf(
                message,
                sizeof(message),
                "SHOT %d %d",
                ligne,
                colonne
            );

            if (!envoyerMessage(socketClient, message))
            {
                printf("Erreur lors de l'envoi du tir.\n");
                break;
            }
        }
        else
        {
            printf("\nC'est au joueur %d de jouer. Attente du tir...\n",
                   joueurActif);
        }

        /*
         * Les deux clients recoivent le meme message du serveur.
         * Il indique quel joueur a tire et le resultat.
         */
        if (!recevoirMessage(socketClient, message, sizeof(message)))
        {
            printf("Le serveur a interrompu la connexion.\n");
            break;
        }

        /*
         * Le serveur annonce la fin de partie.
         * Exemple : 1wins ou 2wins.
         */
        if (strcmp(message, "1wins") == 0 ||
            strcmp(message, "2wins") == 0)
        {
            int gagnant = message[0] - '0';

            if (gagnant == numeroJoueur)
            {
                printf("\nFelicitations, vous avez gagne !\n");
            }
            else
            {
                printf("\nLa partie est terminee : le joueur %d a gagne.\n",
                       gagnant);
            }

            break;
        }

        /*
         * Format attendu :
         * continue joueurQuiTire ligne colonne resultat prochainJoueur
         */
        char caractereEnTrop;

        if (sscanf(
            message,
            "continue %d %d %d %d %d %c",
            &joueurQuiTire,
            &ligne,
            &colonne,
            &resultatTir,
            &prochainJoueur,
            &caractereEnTrop
        ) != 5)
        {
            printf("Message du serveur invalide : %s\n", message);
            break;
        }

        /*
         * Verification des informations recues.
         */
        if ((joueurQuiTire != 1 && joueurQuiTire != 2) ||
            !coordonneeValide(ligne, colonne) ||
            (resultatTir != 0 && resultatTir != 1) ||
            (prochainJoueur != 0 && prochainJoueur != 1 &&
             prochainJoueur != 2))
        {
            printf("Donnees de tir invalides.\n");
            break;
        }

        /*
         * Si c'est nous qui avons tire, on met a jour notre grille de tirs.
         */
        if (joueurQuiTire == numeroJoueur)
        {
            joueur.tirs.cases[ligne][colonne] =
                resultatTir == 1 ? TOUCHE : RATE;

            printf("\nVotre tir en ligne %d, colonne %d : %s.\n",
                   ligne,
                   colonne,
                   resultatTir == 1 ? "TOUCHE" : "RATE");
        }
        else
        {
            /*
             * Sinon, l'adversaire vient de tirer sur notre flotte.
             * On applique le tir sur notre grille et on verifie le resultat
             * annonce par le serveur.
             */
            int resultatLocal = tirer(
                &joueur.bateaux,
                &tirsRecus,
                ligne,
                colonne
            );

            if (resultatLocal < 0 || resultatLocal != resultatTir)
            {
                printf("Erreur : nos grilles ne sont plus synchronisees.\n");
                break;
            }

            printf("\nLe joueur %d a tire en ligne %d, colonne %d : %s.\n",
                   joueurQuiTire,
                   ligne,
                   colonne,
                   resultatTir == 1 ? "TOUCHE" : "RATE");
        }

        /*
         * Si prochainJoueur vaut 0, le serveur indique que le tir
         * vient de terminer la partie. Il envoie alors juste apres
         * le message continue le message 1wins ou 2wins.
         */
        if (prochainJoueur == 0)
        {
            if (!recevoirMessage(socketClient, message, sizeof(message)))
            {
                printf("Le serveur a interrompu la connexion.\\n");
                break;
            }

            if (strcmp(message, "1wins") != 0 &&
                strcmp(message, "2wins") != 0)
            {
                printf("Message de fin de partie invalide : %s\\n", message);
                break;
            }

            int gagnant = message[0] - '0';

            if (gagnant == numeroJoueur)
            {
                printf("\\nFelicitations, vous avez gagne !\\n");
            }
            else
            {
                printf("\\nLa partie est terminee : le joueur %d a gagne.\\n",
                       gagnant);
            }

            break;
        }

        /*
         * Memorise le joueur qui devra jouer ensuite.
         */
        joueurActif = prochainJoueur;
    }

    /*
     * Fermeture de la connexion.
     */
    closesocket(socketClient);
    WSACleanup();

    printf("\nConnexion fermee.\n");

    return 0;
}
