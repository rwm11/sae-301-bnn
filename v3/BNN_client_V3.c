#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "logique/logique.h"

#define LG_MESSAGE 256
#define NB_CASES (TAILLE * TAILLE)

static void envoyerMessageVictoire(int socketFd, int role) {
    char msgFin[LG_MESSAGE];
    int gagnant = (role == 1) ? 2 : 1;
    snprintf(msgFin, LG_MESSAGE, "%dwins", gagnant);
    send(socketFd, msgFin, strlen(msgFin) + 1, 0);
}

int main(int argc, char *argv[]) {
    int descripteurSocket;
    struct sockaddr_in sockaddrDistant;
    socklen_t longueurAdresse;

    char ip_dest[16];
    int port_dest;

    char message[LG_MESSAGE];
    int nb;
    int role = 1;
    int choix;
    int caseAdverse;
    int resultat;
    int partieFinie = 0;

    if (argc < 3) {
        printf("USAGE : %s ip port\n", argv[0]);
        exit(-1);
    }

    strncpy(ip_dest, argv[1], 15);
    ip_dest[15] = '\0';
    port_dest = atoi(argv[2]);

    Joueur joueur;
    initialiserJoueur(&joueur);
    initialiserGrille(&joueur.bateaux);
    initialiserGrille(&joueur.tirs);
    placerBateau(&joueur.bateaux, 1, 1);
    placerBateauHorizontal(&joueur.bateaux, 4, 2, 3);

    descripteurSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (descripteurSocket < 0) {
        perror("erreur socket");
        exit(-1);
    }

    longueurAdresse = sizeof(sockaddrDistant);
    memset(&sockaddrDistant, 0x00, longueurAdresse);
    sockaddrDistant.sin_family = AF_INET;
    sockaddrDistant.sin_port = htons(port_dest);
    inet_aton(ip_dest, &sockaddrDistant.sin_addr);

    if (connect(descripteurSocket, (struct sockaddr *)&sockaddrDistant, longueurAdresse) == -1) {
        perror("erreur connect");
        close(descripteurSocket);
        exit(-2);
    }
    printf("Connexion etablie avec %s:%d\n", ip_dest, port_dest);

    memset(message, 0, LG_MESSAGE);
    nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
    if (nb <= 0) {
        printf("Erreur de reception du message initial\n");
        close(descripteurSocket);
        exit(-3);
    }

    if (strcmp(message, "spectateur") == 0) {
        printf("Vous etes connecte en SPECTATEUR (vous observez la partie).\n");
        while (1) {
            memset(message, 0, LG_MESSAGE);
            nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
            if (nb <= 0) {
                printf("Connexion fermee.\n");
                break;
            }
            if (strcmp(message, "1wins") == 0 || strcmp(message, "2wins") == 0) {
                printf("Fin de partie : %s\n", message);
                break;
            }
            if (sscanf(message, "continue %d", &caseAdverse) == 1) {
                printf("[Spectateur] Coup joue sur la case : %d\n", caseAdverse);
            }
        }
        close(descripteurSocket);
        return 0;
    }

    sscanf(message, "start %d", &role);
    printf("La partie commence ! Vous etes le Joueur %d.\n", role);

    if (role == 2) {
        memset(message, 0, LG_MESSAGE);
        nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
        if (nb <= 0) {
            close(descripteurSocket);
            return 0;
        }
        if (strcmp(message, "1wins") == 0 || strcmp(message, "2wins") == 0) {
            printf("Fin de partie : %s !\n", message);
            close(descripteurSocket);
            return 0;
        }
        if (sscanf(message, "continue %d", &caseAdverse) == 1) {
            Tir t;
            t.ligne = (caseAdverse - 1) / TAILLE;
            t.colonne = (caseAdverse - 1) % TAILLE;
            resultat = tirer(&joueur.bateaux, &joueur.tirs, t.ligne, t.colonne);
            printf("Joueur 1 a joue la case %d (resultat : %d).\n", caseAdverse, resultat);
            if (victoire(&joueur.bateaux, &joueur.tirs)) {
                envoyerMessageVictoire(descripteurSocket, role);
                partieFinie = 1;
            }
        }
    }

    while (!partieFinie) {
        printf("\nMes bateaux :\n");
        afficherGrille(&joueur.bateaux);
        printf("Mes tirs :\n");
        afficherGrille(&joueur.tirs);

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

        snprintf(message, LG_MESSAGE, "%d", choix);
        if (send(descripteurSocket, message, strlen(message) + 1, 0) < 0) {
            perror("erreur send");
            break;
        }

        memset(message, 0, LG_MESSAGE);
        nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
        if (nb <= 0) {
            printf("Erreur de reception du message du serveur\n");
            break;
        }

        if (strcmp(message, "1wins") == 0) {
            printf("Le Joueur 1 a gagne (1wins) !\n");
            break;
        }

        if (strcmp(message, "2wins") == 0) {
            printf("Le Joueur 2 a gagne (2wins) !\n");
            break;
        }

        if (strncmp(message, "continue", 8) == 0) {
            if (sscanf(message, "continue %d", &caseAdverse) == 1) {
                printf("L'adversaire a joue la case : %d\n", caseAdverse);

                Tir t;
                t.ligne = (caseAdverse - 1) / TAILLE;
                t.colonne = (caseAdverse - 1) % TAILLE;

                resultat = tirer(&joueur.bateaux, &joueur.tirs, t.ligne, t.colonne);
                printf("Resultat sur vos bateaux : %d\n", resultat);

                if (victoire(&joueur.bateaux, &joueur.tirs)) {
                    envoyerMessageVictoire(descripteurSocket, role);
                    break;
                }
            }
        }
    }

    close(descripteurSocket);
    printf("Fin de la connexion du client\n");
    return 0;
}