#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "logique/logique.h"

#define PORT 5000
#define LG_MESSAGE 256
#define MAX_SPECTATEURS 16

void diffuserSpectateurs(int spectateurs[], int nbSpectateurs, const char *msg) {
    int i;
    for (i = 0; i < nbSpectateurs; i++) {
        if (spectateurs[i] >= 0) {
            send(spectateurs[i], msg, strlen(msg) + 1, 0);
        }
    }
}

int main(void) {
    int socketEcoute;
    struct sockaddr_in addrLocal, addrClient;
    socklen_t longueurAdresse;

    int socketJoueur1, socketJoueur2;
    int spectateurs[MAX_SPECTATEURS];
    int nbSpectateurs;

    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];
    int lus, i;

    /* 1. Creation de la socket d'ecoute TCP */
    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
        perror("erreur socket");
        exit(-1);
    }

    int oui = 1;
    setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &oui, sizeof(oui));

    memset(&addrLocal, 0, sizeof(addrLocal));
    addrLocal.sin_family = AF_INET;
    addrLocal.sin_port = htons(PORT);
    addrLocal.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(socketEcoute, (struct sockaddr *)&addrLocal, sizeof(addrLocal)) < 0) {
        perror("erreur bind");
        exit(-2);
    }

    if (listen(socketEcoute, 10) < 0) {
        perror("erreur listen");
        exit(-3);
    }

    printf("Serveur V3 (2 joueurs + spectateurs) en ecoute sur le port %d...\n", PORT);

    while (1) {
        nbSpectateurs = 0;
        for (i = 0; i < MAX_SPECTATEURS; i++) {
            spectateurs[i] = -1;
        }

        printf("Attente du Joueur 1...\n");
        longueurAdresse = sizeof(addrClient);
        socketJoueur1 = accept(socketEcoute, (struct sockaddr *)&addrClient, &longueurAdresse);
        if (socketJoueur1 < 0) {
            perror("erreur accept joueur 1");
            continue;
        }
        printf("Joueur 1 connecte.\n");

        printf("Attente du Joueur 2...\n");
        longueurAdresse = sizeof(addrClient);
        socketJoueur2 = accept(socketEcoute, (struct sockaddr *)&addrClient, &longueurAdresse);
        if (socketJoueur2 < 0) {
            perror("erreur accept joueur 2");
            close(socketJoueur1);
            continue;
        }
        printf("Joueur 2 connecte.\n");

        send(socketJoueur1, "start 1", strlen("start 1") + 1, 0);
        send(socketJoueur2, "start 2", strlen("start 2") + 1, 0);

        int tourJoueur = 1; 
        int partieTerminee = 0;

        while (!partieTerminee) {
            fd_set lecture;
            FD_ZERO(&lecture);
            FD_SET(socketEcoute, &lecture);

            int sockActif = (tourJoueur == 1) ? socketJoueur1 : socketJoueur2;
            FD_SET(sockActif, &lecture);

            int maxFd = socketEcoute;
            if (sockActif > maxFd) {
                maxFd = sockActif;
            }
            for (i = 0; i < nbSpectateurs; i++) {
                if (spectateurs[i] >= 0) {
                    FD_SET(spectateurs[i], &lecture);
                    if (spectateurs[i] > maxFd) {
                        maxFd = spectateurs[i];
                    }
                }
            }

            if (select(maxFd + 1, &lecture, NULL, NULL, NULL) < 0) {
                perror("erreur select");
                break;
            }

            if (FD_ISSET(socketEcoute, &lecture)) {
                int sockSpec = accept(socketEcoute, NULL, NULL);
                if (sockSpec >= 0) {
                    if (nbSpectateurs < MAX_SPECTATEURS) {
                        spectateurs[nbSpectateurs++] = sockSpec;
                        send(sockSpec, "spectateur", strlen("spectateur") + 1, 0);
                        printf("Nouveau spectateur connecte (total : %d).\n", nbSpectateurs);
                    } else {
                        close(sockSpec);
                    }
                }
            }

            for (i = 0; i < nbSpectateurs; i++) {
                if (spectateurs[i] >= 0 && FD_ISSET(spectateurs[i], &lecture)) {
                    char tmp[16];
                    if (recv(spectateurs[i], tmp, sizeof(tmp), 0) <= 0) {
                        close(spectateurs[i]);
                        spectateurs[i] = -1;
                    }
                }
            }

            if (FD_ISSET(sockActif, &lecture)) {
                memset(messageRecu, 0, LG_MESSAGE);
                lus = recv(sockActif, messageRecu, LG_MESSAGE - 1, 0);
                if (lus <= 0) {
                    printf("Joueur %d deconnecte.\n", tourJoueur);
                    partieTerminee = 1;
                    break;
                }

                if (strcmp(messageRecu, "1wins") == 0 || strcmp(messageRecu, "2wins") == 0) {
                    send(socketJoueur1, messageRecu, strlen(messageRecu) + 1, 0);
                    send(socketJoueur2, messageRecu, strlen(messageRecu) + 1, 0);
                    diffuserSpectateurs(spectateurs, nbSpectateurs, messageRecu);
                    printf("Fin de partie : %s\n", messageRecu);
                    partieTerminee = 1;
                    break;
                }

                snprintf(messageAEnvoyer, LG_MESSAGE, "continue %.*s", LG_MESSAGE - 10, messageRecu);
                if (tourJoueur == 1) {
                    send(socketJoueur2, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0);
                    tourJoueur = 2;
                } else {
                    send(socketJoueur1, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0);
                    tourJoueur = 1;
                }
                diffuserSpectateurs(spectateurs, nbSpectateurs, messageAEnvoyer);
                printf("Message diffuse : %s\n", messageAEnvoyer);
            }
        }

        close(socketJoueur1);
        close(socketJoueur2);
        for (i = 0; i < nbSpectateurs; i++) {
            if (spectateurs[i] >= 0) {
                close(spectateurs[i]);
            }
        }
        printf("Fin de la partie V3.\n");
    }

    close(socketEcoute);
    return 0;
}