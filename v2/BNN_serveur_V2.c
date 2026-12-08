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

    int socketJoueur1, socketJoueur2;
    struct sockaddr_in addrJoueur1, addrJoueur2;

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
        printf("Attente du Joueur 1...\n");
        longueurAdresse = sizeof(addrJoueur1);
        socketJoueur1 = accept(socketEcoute, (struct sockaddr *)&addrJoueur1, &longueurAdresse);
        if (socketJoueur1 < 0) {
            perror("erreur accept joueur 1");
            continue;
        }
        printf("Joueur 1 connecte.\n");

        printf("Attente du Joueur 2...\n");
        longueurAdresse = sizeof(addrJoueur2);
        socketJoueur2 = accept(socketEcoute, (struct sockaddr *)&addrJoueur2, &longueurAdresse);
        if (socketJoueur2 < 0) {
            perror("erreur accept joueur 2");
            close(socketJoueur1);
            continue;
        }
        printf("Joueur 2 connecte.\n");

        if (send(socketJoueur1, "start 1", strlen("start 1") + 1, 0) < 0 ||
            send(socketJoueur2, "start 2", strlen("start 2") + 1, 0) < 0) {
            perror("erreur send start");
            close(socketJoueur1);
            close(socketJoueur2);
            continue;
        }
        printf("Messages 'start 1' et 'start 2' envoyes.\n");

        while (1) {
            memset(messageRecu, 0x00, LG_MESSAGE);
            lus = recv(socketJoueur1, messageRecu, LG_MESSAGE - 1, 0);
            if (lus <= 0) {
                printf("Joueur 1 deconnecte ou erreur recv.\n");
                break;
            }

            if (strcmp(messageRecu, "2wins") == 0) {
                send(socketJoueur1, "2wins", strlen("2wins") + 1, 0);
                send(socketJoueur2, "2wins", strlen("2wins") + 1, 0);
                printf("Victoire du Joueur 2 (2wins).\n");
                break;
            }

            snprintf(messageAEnvoyer, LG_MESSAGE, "continue %s", messageRecu);
            if (send(socketJoueur2, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0) < 0) {
                perror("erreur send vers joueur 2");
                break;
            }
            printf("Serveur -> Joueur 2 : %s\n", messageAEnvoyer);

            memset(messageRecu, 0x00, LG_MESSAGE);
            lus = recv(socketJoueur2, messageRecu, LG_MESSAGE - 1, 0);
            if (lus <= 0) {
                printf("Joueur 2 deconnecte ou erreur recv.\n");
                break;
            }

            if (strcmp(messageRecu, "1wins") == 0) {
                send(socketJoueur1, "1wins", strlen("1wins") + 1, 0);
                send(socketJoueur2, "1wins", strlen("1wins") + 1, 0);
                printf("Victoire du Joueur 1 (1wins).\n");
                break;
            }

            snprintf(messageAEnvoyer, LG_MESSAGE, "continue %s", messageRecu);
            if (send(socketJoueur1, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0) < 0) {
                perror("erreur send vers joueur 1");
                break;
            }
            printf("Serveur -> Joueur 1 : %s\n", messageAEnvoyer);
        }

        close(socketJoueur1);
        close(socketJoueur2);
        printf("Fin de la partie, retour en attente de nouveaux joueurs.\n");
    }

    close(socketEcoute);
    return 0;
}