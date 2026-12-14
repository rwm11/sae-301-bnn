/*
 * BATAILLE NAVALE - CLIENT V3
 *
 * Compatible Windows (Winsock) et Linux (sockets POSIX).
 * Le client peut etre un joueur ou un spectateur.
 *
 * Protocole texte : chaque message se termine par '\n'.
 * Joueur -> serveur : FLEET + 100 chiffres, puis SHOT ligne colonne.
 * Serveur -> joueurs : start 1 / start 2, continue ..., 1wins / 2wins.
 * Serveur -> spectateurs : spectateur, continue ..., 1wins / 2wins.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>

#ifdef _WIN32
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0600
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef SOCKET Socket;
    typedef int LongueurAdresse;
    #define SOCKET_INVALIDE INVALID_SOCKET
    #define FERMER_SOCKET(s) closesocket(s)
    #define ERREUR_SOCKET(s) ((s) == SOCKET_ERROR)
#else
    #include <unistd.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    typedef int Socket;
    typedef socklen_t LongueurAdresse;
    #define SOCKET_INVALIDE (-1)
    #define FERMER_SOCKET(s) close(s)
    #define ERREUR_SOCKET(s) ((s) < 0)
#endif

#include "logique/logique.h"

#define LG_MESSAGE 256
#define LG_IP 16

/* Ferme proprement Winsock uniquement sous Windows. */
static void nettoyerReseau(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

/*
 * Envoie un message complet, suivi d'un retour a la ligne.
 * send() peut n'envoyer qu'une partie des donnees : on boucle donc
 * jusqu'a ce que tout le message soit transmis.
 */
static int envoyerMessage(Socket socket, const char *message)
{
    char buffer[LG_MESSAGE];
    size_t longueur = strlen(message);
    size_t total = 0;

    if (longueur + 2 > sizeof(buffer)) {
        return 0;
    }

    memcpy(buffer, message, longueur);
    buffer[longueur] = '\n';
    longueur++;

    while (total < longueur) {
        int envoyes = send(socket, buffer + total,
                           (int)(longueur - total), 0);
        if (envoyes <= 0) {
            return 0;
        }
        total += (size_t)envoyes;
    }

    return 1;
}

/*
 * Lit un message jusqu'au retour a la ligne.
 * Cette fonction evite de supposer qu'un recv() correspond a un message.
 *
 * Retour : 1 = message lu, 0 = connexion fermee, -1 = erreur.
 */
static int recevoirMessage(Socket socket, char *message, int capacite)
{
    int position = 0;
    char caractere;

    while (position < capacite - 1) {
        int recus = recv(socket, &caractere, 1, 0);

        if (recus == 0) {
            return 0;
        }
        if (recus < 0) {
            return -1;
        }

        if (caractere == '\n') {
            message[position] = '\0';
            return 1;
        }

        if (caractere != '\r') {
            message[position++] = caractere;
        }
    }

    message[position] = '\0';
    return -1;
}

/* Construit le message FLEET suivi des 100 cases de la grille. */
static void preparerMessageFlotte(const Grille *grille, char *message)
{
    int position = 6;

    memcpy(message, "FLEET ", 6);

    for (int ligne = 0; ligne < TAILLE; ligne++) {
        for (int colonne = 0; colonne < TAILLE; colonne++) {
            message[position++] =
                (grille->cases[ligne][colonne] == BATEAU) ? '1' : '0';
        }
    }

    message[position] = '\0';
}

/* Affiche la grille du joueur avec ses bateaux et les tirs recus. */
static void afficherMesBateaux(const Grille *bateaux, const Grille *tirsRecus)
{
    Grille copie = *bateaux;

    for (int ligne = 0; ligne < TAILLE; ligne++) {
        for (int colonne = 0; colonne < TAILLE; colonne++) {
            if (tirsRecus->cases[ligne][colonne] == TOUCHE) {
                copie.cases[ligne][colonne] = TOUCHE;
            } else if (tirsRecus->cases[ligne][colonne] == RATE) {
                copie.cases[ligne][colonne] = RATE;
            }
        }
    }

    afficherGrille(&copie);
}

/* Vide les caracteres restants sur la ligne de saisie. */
static void viderLigneSaisie(void)
{
    int caractere;
    while ((caractere = getchar()) != '\n' && caractere != EOF) {
        /* On ignore le reste de la ligne. */
    }
}

/* Demande un tir valide, qui n'a pas deja ete joue. */
static int lireCoordonnees(const Grille *tirs, int *ligne, int *colonne)
{
    int lu;

    while (1) {
        printf("Ligne (0 a %d) : ", TAILLE - 1);
        lu = scanf("%d", ligne);
        if (lu != 1) {
            if (lu == EOF) {
                return 0;
            }
            printf("Saisie invalide.\n");
            viderLigneSaisie();
            continue;
        }

        printf("Colonne (0 a %d) : ", TAILLE - 1);
        lu = scanf("%d", colonne);
        if (lu != 1) {
            if (lu == EOF) {
                return 0;
            }
            printf("Saisie invalide.\n");
            viderLigneSaisie();
            continue;
        }
        viderLigneSaisie();

        if (!coordonneeValide(*ligne, *colonne)) {
            printf("Coordonnees hors de la grille.\n");
            continue;
        }

        if (caseDejaJouee((Grille *)tirs, *ligne, *colonne)) {
            printf("Cette case a deja ete jouee.\n");
            continue;
        }

        return 1;
    }
}

/* Affiche les messages recus par un spectateur jusqu'a la fin de partie. */
static void observerPartie(Socket socket)
{
    char message[LG_MESSAGE];

    printf("Vous etes connecte en tant que SPECTATEUR.\n");

    while (1) {
        int resultat = recevoirMessage(socket, message, sizeof(message));

        if (resultat <= 0) {
            printf("Connexion au serveur fermee.\n");
            break;
        }

        if (strncmp(message, "continue ", 9) == 0) {
            int joueur, ligne, colonne, touche, prochain;
            if (sscanf(message, "continue %d %d %d %d %d",
                       &joueur, &ligne, &colonne, &touche, &prochain) == 5) {
                printf("[Spectateur] Joueur %d tire en (%d, %d) : %s\n",
                       joueur, ligne, colonne,
                       touche == 1 ? "touche" : "rate");
            }
        } else if (strcmp(message, "1wins") == 0 ||
                   strcmp(message, "2wins") == 0) {
            printf("Fin de partie : %s\n", message);
            break;
        } else {
            printf("Message du serveur : %s\n", message);
        }
    }
}

int main(int argc, char *argv[])
{
    Socket socketServeur;
    struct sockaddr_in adresseServeur;
    char message[LG_MESSAGE];
    int role = 0;
    int joueurActif = 1;
    int partieFinie = 0;

#ifdef _WIN32
    WSADATA donneesWsa;
    if (WSAStartup(MAKEWORD(2, 2), &donneesWsa) != 0) {
        printf("Impossible d'initialiser Winsock.\n");
        return 1;
    }
#endif

    /* L'adresse IP et le port sont fournis au lancement du programme. */
    if (argc != 3) {
        printf("Utilisation : %s adresse_ip port\n", argv[0]);
        nettoyerReseau();
        return 1;
    }

    char *finPort;
    long port = strtol(argv[2], &finPort, 10);
    if (*argv[2] == '\0' || *finPort != '\0' || port < 1 || port > 65535) {
        printf("Numero de port invalide.\n");
        nettoyerReseau();
        return 1;
    }

    /* Creation de la socket TCP. */
    socketServeur = socket(AF_INET, SOCK_STREAM, 0);
    if (socketServeur == SOCKET_INVALIDE) {
        perror("Erreur socket");
        nettoyerReseau();
        return 1;
    }

    memset(&adresseServeur, 0, sizeof(adresseServeur));
    adresseServeur.sin_family = AF_INET;
    adresseServeur.sin_port = htons((unsigned short)port);

    if (inet_pton(AF_INET, argv[1], &adresseServeur.sin_addr) != 1) {
        printf("Adresse IPv4 invalide.\n");
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 1;
    }

    /* Connexion au serveur. */
    if (connect(socketServeur, (struct sockaddr *)&adresseServeur,
                (LongueurAdresse)sizeof(adresseServeur)) < 0) {
        perror("Erreur connect");
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 1;
    }

    printf("Connexion etablie avec %s:%ld.\n", argv[1], port);

    /* Le premier message indique le role attribue par le serveur. */
    if (recevoirMessage(socketServeur, message, sizeof(message)) != 1) {
        printf("Le serveur a ferme la connexion.\n");
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 1;
    }

    if (strcmp(message, "spectateur") == 0) {
        observerPartie(socketServeur);
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 0;
    }

    if (sscanf(message, "start %d", &role) != 1 ||
        (role != 1 && role != 2)) {
        printf("Message de demarrage invalide : %s\n", message);
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 1;
    }

    printf("La partie commence. Vous etes le joueur %d.\n", role);

    /* Chaque joueur prepare sa flotte localement puis la transmet a l'arbitre. */
    Joueur joueur;
    Grille tirsRecus;
    initialiserJoueur(&joueur);
    initialiserGrille(&tirsRecus);

    srand((unsigned int)time(NULL) + (unsigned int)role);
    if (!placerFlotteAleatoire(&joueur.bateaux)) {
        printf("Impossible de placer votre flotte.\n");
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 1;
    }

    preparerMessageFlotte(&joueur.bateaux, message);
    if (!envoyerMessage(socketServeur, message)) {
        printf("Impossible d'envoyer votre flotte.\n");
        FERMER_SOCKET(socketServeur);
        nettoyerReseau();
        return 1;
    }

    /* Le joueur 1 commence ; le serveur confirme ensuite chaque changement de tour. */
    while (!partieFinie) {
        if (joueurActif == role) {
            int ligne, colonne;

            printf("\nA vous de jouer !\n");
            printf("Grille de mes bateaux :\n");
            afficherMesBateaux(&joueur.bateaux, &tirsRecus);
            printf("Grille de mes tirs :\n");
            afficherGrille(&joueur.tirs);

            if (!lireCoordonnees(&joueur.tirs, &ligne, &colonne)) {
                printf("Fin de la saisie.\n");
                break;
            }

            snprintf(message, sizeof(message), "SHOT %d %d", ligne, colonne);
            if (!envoyerMessage(socketServeur, message)) {
                printf("Erreur lors de l'envoi du tir.\n");
                break;
            }
        } else {
            printf("\nEn attente du joueur %d...\n", joueurActif);
        }

        /* Les deux joueurs recoivent le resultat de chaque tir. */
        int lecture = recevoirMessage(socketServeur, message, sizeof(message));
        if (lecture <= 0) {
            printf("Connexion interrompue avec le serveur.\n");
            break;
        }

        if (strncmp(message, "ERROR ", 6) == 0) {
            printf("Le serveur refuse le tir : %s\n", message + 6);
            continue;
        }

        if (strncmp(message, "continue ", 9) == 0) {
            int joueurQuiTire, ligne, colonne, resultat, prochainJoueur;

            if (sscanf(message, "continue %d %d %d %d %d",
                       &joueurQuiTire, &ligne, &colonne,
                       &resultat, &prochainJoueur) != 5) {
                printf("Message de partie invalide : %s\n", message);
                break;
            }

            if (!coordonneeValide(ligne, colonne) ||
                (resultat != 0 && resultat != 1) ||
                (prochainJoueur != 0 && prochainJoueur != 1 &&
                 prochainJoueur != 2)) {
                printf("Donnees de tir invalides recues du serveur.\n");
                break;
            }

            if (joueurQuiTire == role) {
                /* Le tir vient de nous : on met a jour notre grille de tirs. */
                joueur.tirs.cases[ligne][colonne] =
                    resultat == 1 ? TOUCHE : RATE;
            } else {
                /* Le tir vient de l'adversaire : on met a jour notre grille de bateaux. */
                int resultatLocal = tirer(&joueur.bateaux, &tirsRecus,
                                          ligne, colonne);
                if (resultatLocal != resultat) {
                    printf("Attention : resultat local different de celui du serveur.\n");
                }
            }

            printf("Joueur %d a tire en (%d, %d) : %s.\n",
                   joueurQuiTire, ligne, colonne,
                   resultat == 1 ? "touche" : "rate");

            joueurActif = prochainJoueur;

            /* La valeur 0 indique qu'un message de victoire suit immediatement. */
            if (joueurActif == 0) {
                if (recevoirMessage(socketServeur, message, sizeof(message)) != 1) {
                    printf("Le serveur a ferme la connexion avant le resultat final.\n");
                } else {
                    printf("Fin de partie : %s\n", message);
                }
                partieFinie = 1;
            }
        } else if (strcmp(message, "1wins") == 0 ||
                   strcmp(message, "2wins") == 0) {
            /* Securite : accepte aussi un message de victoire sans continue. */
            printf("Fin de partie : %s\n", message);
            partieFinie = 1;
        } else {
            printf("Message inconnu du serveur : %s\n", message);
            break;
        }
    }

    FERMER_SOCKET(socketServeur);
    nettoyerReseau();
    printf("Deconnexion du client.\n");
    return 0;
}
