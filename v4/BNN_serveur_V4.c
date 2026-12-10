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
#define MAX_PARTIES 4


typedef struct {
    int active;         
    int sockJ1;
    int sockJ2;
    int tour;           
} Partie;

void libererPartie(Partie *p) {
    if (p->sockJ1 >= 0) {
        close(p->sockJ1);
        p->sockJ1 = -1;
    }
    if (p->sockJ2 >= 0) {
        close(p->sockJ2);
        p->sockJ2 = -1;
    }
    p->active = 0;
    p->tour = 1;
}

int main(void) {
    int socketEcoute;
    struct sockaddr_in addrLocal, addrClient;
    socklen_t longueurAdresse;

    Partie parties[MAX_PARTIES];
    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];
    int i, lus;

    for (i = 0; i < MAX_PARTIES; i++) {
        parties[i].active = 0;
        parties[i].sockJ1 = -1;
        parties[i].sockJ2 = -1;
        parties[i].tour = 1;
    }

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

    if (listen(socketEcoute, 16) < 0) {
        perror("erreur listen");
        exit(-3);
    }

    printf("Serveur multi-parties V4 en ecoute sur le port %d...\n", PORT);

    while (1) {
        fd_set lecture;
        FD_ZERO(&lecture);
        FD_SET(socketEcoute, &lecture);
        int maxFd = socketEcoute;

        for (i = 0; i < MAX_PARTIES; i++) {
            if (parties[i].active == 2) {
                int sockActif = (parties[i].tour == 1) ? parties[i].sockJ1 : parties[i].sockJ2;
                if (sockActif >= 0) {
                    FD_SET(sockActif, &lecture);
                    if (sockActif > maxFd) {
                        maxFd = sockActif;
                    }
                }
            }
        }

        if (select(maxFd + 1, &lecture, NULL, NULL, NULL) < 0) {
            perror("erreur select");
            break;
        }

        if (FD_ISSET(socketEcoute, &lecture)) {
            longueurAdresse = sizeof(addrClient);
            int sockClient = accept(socketEcoute, (struct sockaddr *)&addrClient, &longueurAdresse);
            if (sockClient >= 0) {
                int placeTrouvee = 0;

                for (i = 0; i < MAX_PARTIES; i++) {
                    if (parties[i].active == 1) {
                        parties[i].sockJ2 = sockClient;
                        parties[i].active = 2;
                        parties[i].tour = 1;
                        send(parties[i].sockJ1, "start 1", strlen("start 1") + 1, 0);
                        send(parties[i].sockJ2, "start 2", strlen("start 2") + 1, 0);
                        printf("Partie %d demarree (J1 et J2 connectes).\n", i);
                        placeTrouvee = 1;
                        break;
                    }
                }

                if (!placeTrouvee) {
                    for (i = 0; i < MAX_PARTIES; i++) {
                        if (parties[i].active == 0) {
                            parties[i].sockJ1 = sockClient;
                            parties[i].sockJ2 = -1;
                            parties[i].active = 1;
                            parties[i].tour = 1;
                            printf("Nouvelle partie %d creee (en attente du Joueur 2).\n", i);
                            placeTrouvee = 1;
                            break;
                        }
                    }
                }

                if (!placeTrouvee) {
                    printf("Nombre maximum de parties atteint, connexion refusee.\n");
                    close(sockClient);
                }
            }
        }

        for (i = 0; i < MAX_PARTIES; i++) {
            if (parties[i].active == 2) {
                int sockActif = (parties[i].tour == 1) ? parties[i].sockJ1 : parties[i].sockJ2;
                int sockAutre = (parties[i].tour == 1) ? parties[i].sockJ2 : parties[i].sockJ1;

                if (sockActif >= 0 && FD_ISSET(sockActif, &lecture)) {
                    memset(messageRecu, 0, LG_MESSAGE);
                    lus = recv(sockActif, messageRecu, LG_MESSAGE - 1, 0);

                    if (lus <= 0) {
                        printf("Deconnexion dans la partie %d -> liberation des ressources.\n", i);
                        libererPartie(&parties[i]);
                        continue;
                    }

                    if (strcmp(messageRecu, "1wins") == 0 || strcmp(messageRecu, "2wins") == 0) {
                        send(parties[i].sockJ1, messageRecu, strlen(messageRecu) + 1, 0);
                        send(parties[i].sockJ2, messageRecu, strlen(messageRecu) + 1, 0);
                        printf("Partie %d terminee (%s) -> liberation des ressources.\n", i, messageRecu);
                        libererPartie(&parties[i]);
                        continue;
                    }

                    snprintf(messageAEnvoyer, LG_MESSAGE, "continue %.*s", LG_MESSAGE - 10, messageRecu);
                    send(sockAutre, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0);
                    parties[i].tour = (parties[i].tour == 1) ? 2 : 1;
                    printf("Partie %d : %s\n", i, messageAEnvoyer);
                }
            }
        }
    }

    for (i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active != 0) {
            libererPartie(&parties[i]);
        }
    }
    close(socketEcoute);
    return 0;
}