#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Compatibilite reseau Windows (Winsock) / Linux (POSIX) */
#ifdef _WIN32
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0600
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #define FERMER_SOCKET(s) closesocket(s)
#else
    #include <unistd.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #define FERMER_SOCKET(s) close(s)
#endif

#include "logique/logique.h"

#define LG_MESSAGE 256
#define NB_CASES (TAILLE * TAILLE)

int main(int argc, char *argv[]) {
#ifdef _WIN32
    /* Initialisation obligatoire de Winsock sous Windows */
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("Erreur WSAStartup\n");
        return -1;
    }
#endif

    int descripteurSocket;
    struct sockaddr_in sockaddrDistant;
    socklen_t longueurAdresse;

    char ip_dest[16];
    int port_dest;

    char message[LG_MESSAGE];
    int nb;
    int role = 1;
    int choix;
    int caseAdverse, resultatAdverse;
    int partieFinie = 0;

    if (argc < 3) {
        printf("USAGE : %s ip port\n", argv[0]);
        return -1;
    }

    strncpy(ip_dest, argv[1], 15);
    ip_dest[15] = '\0';
    port_dest = atoi(argv[2]);

    /* Initialisation des grilles locales du joueur pour l'affichage */
    Joueur joueur;
    initialiserJoueur(&joueur);
    initialiserGrille(&joueur.bateaux);
    initialiserGrille(&joueur.tirs);
    placerBateau(&joueur.bateaux, 1, 1);
    placerBateauHorizontal(&joueur.bateaux, 4, 2, 3);

    /* 1. Creation de la socket client TCP */
    descripteurSocket = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (descripteurSocket < 0) {
        perror("erreur socket");
        return -1;
    }

    /* 2. Configuration de l'adresse du serveur */
    longueurAdresse = sizeof(sockaddrDistant);
    memset(&sockaddrDistant, 0x00, longueurAdresse);
    sockaddrDistant.sin_family = AF_INET;
    sockaddrDistant.sin_port = htons(port_dest);
    inet_pton(AF_INET, ip_dest, &sockaddrDistant.sin_addr);

    /* 3. Connexion au serveur */
    if (connect(descripteurSocket, (struct sockaddr *)&sockaddrDistant, longueurAdresse) == -1) {
        perror("erreur connect");
        FERMER_SOCKET(descripteurSocket);
        return -2;
    }
    printf("Connexion etablie avec %s:%d\n", ip_dest, port_dest);

    /* 4. Reception du role attribue par le serveur ("start 1", "start 2" ou "spectateur") */
    memset(message, 0, LG_MESSAGE);
    nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
    if (nb <= 0) {
        printf("Erreur de reception du message initial\n");
        FERMER_SOCKET(descripteurSocket);
        return -3;
    }

    /* Mode Spectateur : recoit l'etat courant et les coups diffuses, ne joue pas */
    if (strcmp(message, "spectateur") == 0) {
        printf("Vous etes connecte en SPECTATEUR (observation de la partie).\n");
        while (1) {
            memset(message, 0, LG_MESSAGE);
            nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
            if (nb <= 0) {
                printf("Connexion fermee par le serveur.\n");
                break;
            }
            if (strcmp(message, "1wins") == 0 || strcmp(message, "2wins") == 0) {
                printf("Fin de partie : %s\n", message);
                break;
            }
            if (sscanf(message, "continue %d %d", &caseAdverse, &resultatAdverse) >= 1) {
                printf("[Spectateur] Coup joue sur la case %d (resultat : %d)\n", caseAdverse, resultatAdverse);
            }
        }
        FERMER_SOCKET(descripteurSocket);
#ifdef _WIN32
        WSACleanup();
#endif
        return 0;
    }

    sscanf(message, "start %d", &role);
    printf("La partie commence ! Vous etes le Joueur %d.\n", role);

    /* Si Joueur 2 : attend d'abord le premier tir du Joueur 1 */
    if (role == 2) {
        printf("En attente du premier tir du Joueur 1...\n");
        memset(message, 0, LG_MESSAGE);
        nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
        if (nb <= 0) {
            FERMER_SOCKET(descripteurSocket);
            return 0;
        }
        if (strcmp(message, "1wins") == 0 || strcmp(message, "2wins") == 0) {
            printf("Fin de partie : %s !\n", message);
            FERMER_SOCKET(descripteurSocket);
            return 0;
        }
        if (sscanf(message, "continue %d %d", &caseAdverse, &resultatAdverse) >= 1) {
            int l = (caseAdverse - 1) / TAILLE;
            int c = (caseAdverse - 1) % TAILLE;
            tirer(&joueur.bateaux, &joueur.tirs, l, c);
            printf("Joueur 1 a joue la case %d (resultat : %d).\n", caseAdverse, resultatAdverse);
        }
    }

    /* Boucle principale du joueur */
    while (!partieFinie) {
        printf("\nMes bateaux :\n");
        afficherGrille(&joueur.bateaux);
        printf("Mes tirs :\n");
        afficherGrille(&joueur.tirs);

        /* Saisie et validation locale du numero de case */
        printf("Entrez le numero de la case a jouer (1-%d) : ", NB_CASES);
        if (scanf("%d", &choix) != 1) {
            printf("Saisie invalide.\n");
            while (getchar() != '\n');
            continue;
        }
        if (choix < 1 || choix > NB_CASES) {
            printf("Numero de case invalide.\n");
            continue;
        }

        /* Memorisation locale du tir sur la grille de tirs du joueur */
        joueur.tirs.cases[(choix - 1) / TAILLE][(choix - 1) % TAILLE] = 1;

        /* Envoi de la case choisie au serveur arbitre */
        snprintf(message, LG_MESSAGE, "%d", choix);
        if (send(descripteurSocket, message, (int)strlen(message) + 1, 0) < 0) {
            perror("erreur send");
            break;
        }

        /* Attente de la decision de l'arbitre ("1wins", "2wins" ou "continue <case> <res>") */
        printf("En attente du coup adverse...\n");
        memset(message, 0, LG_MESSAGE);
        nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
        if (nb <= 0) {
            printf("Connexion interrompue avec le serveur.\n");
            break;
        }

        if (strcmp(message, "1wins") == 0) {
            printf("Victoire du Joueur 1 (1wins) !\n");
            break;
        }

        if (strcmp(message, "2wins") == 0) {
            printf("Victoire du Joueur 2 (2wins) !\n");
            break;
        }

        if (sscanf(message, "continue %d %d", &caseAdverse, &resultatAdverse) >= 1) {
            int l = (caseAdverse - 1) / TAILLE;
            int c = (caseAdverse - 1) % TAILLE;
            tirer(&joueur.bateaux, &joueur.tirs, l, c);
            printf("L'adversaire a joue la case %d (resultat : %d).\n", caseAdverse, resultatAdverse);
        }
    }

    FERMER_SOCKET(descripteurSocket);
    printf("Fin de la connexion du client.\n");
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}