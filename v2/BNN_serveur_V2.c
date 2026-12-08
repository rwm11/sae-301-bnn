#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "logique/logique.h"

#define PORT 5000
#define LG_MESSAGE 256

int main(void) {
    int socketEcoute;
    struct sockaddr_in pointDeRencontreLocal;
    socklen_t longueurAdresse;

    int socketClient1, socketClient2;
    struct sockaddr_in addrClient1, addrClient2;

    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];
    int lus;

    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
        perror("erreur socket");
        exit(-1);
    }

    int oui = 1;
    setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &oui, sizeof(oui));

    longueurAdresse = sizeof(pointDeRencontreLocal);
    memset(&pointDeRencontreLocal, 0x00, longueurAdresse);
    pointDeRencontreLocal.sin_family = AF_INET;
    pointDeRencontreLocal.sin_port = htons(PORT);
    pointDeRencontreLocal.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(socketEcoute, (struct sockaddr *)&pointDeRencontreLocal, longueurAdresse) < 0) {
        perror("erreur bind");
        exit(-2);
    }

    if (listen(socketEcoute, 5) < 0) {
        perror("erreur listen");
        exit(-3);
    }

    printf("Serveur arbitre V2 en attente sur le port %d...\n", PORT);

    while (1) {
        printf("En attente du Joueur 1...\n");
        longueurAdresse = sizeof(addrClient1);
        socketClient1 = accept(socketEcoute, (struct sockaddr *)&addrClient1, &longueurAdresse);
        if (socketClient1 < 0) {
            perror("erreur accept joueur 1");
            continue;
        }
        printf("Joueur 1 connecte !\n");

        printf("En attente du Joueur 2...\n");
        longueurAdresse = sizeof(addrClient2);
        socketClient2 = accept(socketEcoute, (struct sockaddr *)&addrClient2, &longueurAdresse);
        if (socketClient2 < 0) {
            perror("erreur accept joueur 2");
            close(socketClient1);
            continue;
        }
        printf("Joueur 2 connecte !\n");

        if (send(socketClient1, "start", strlen("start") + 1, 0) < 0 ||
            send(socketClient2, "start", strlen("start") + 1, 0) < 0) {
            perror("erreur send start");
            close(socketClient1);
            close(socketClient2);
            continue;
        }
        printf("Message 'start' envoye aux deux joueurs.\n");

        while (1) {
            memset(messageRecu, 0x00, LG_MESSAGE);
            lus = recv(socketClient1, messageRecu, LG_MESSAGE - 1, 0);
            if (lus <= 0) {
                printf("Joueur 1 deconnecte ou erreur recv.\n");
                break;
            }

            if (strcmp(messageRecu, "2wins") == 0) {
                send(socketClient2, "2wins", strlen("2wins") + 1, 0);
                printf("Victoire du Joueur 2 (2wins).\n");
                break;
            }

            snprintf(messageAEnvoyer, LG_MESSAGE, "continue %s", messageRecu);
            if (send(socketClient2, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0) < 0) {
                perror("erreur send vers joueur 2");
                break;
            }
            printf("Arbitre -> Joueur 2 : %s\n", messageAEnvoyer);

            memset(messageRecu, 0x00, LG_MESSAGE);
            lus = recv(socketClient2, messageRecu, LG_MESSAGE - 1, 0);
            if (lus <= 0) {
                printf("Joueur 2 deconnecte ou erreur recv.\n");
                break;
            }

            if (strcmp(messageRecu, "1wins") == 0) {
                send(socketClient1, "1wins", strlen("1wins") + 1, 0);
                printf("Victoire du Joueur 1 (1wins).\n");
                break;
            }

            snprintf(messageAEnvoyer, LG_MESSAGE, "continue %s", messageRecu);
            if (send(socketClient1, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0) < 0) {
                perror("erreur send vers joueur 1");
                break;
            }
            printf("Arbitre -> Joueur 1 : %s\n", messageAEnvoyer);
        }

        close(socketClient1);
        close(socketClient2);
        printf("Fin de la partie, retour en attente de nouveaux joueurs.\n");
    }

    close(socketEcoute);
    return 0;
}