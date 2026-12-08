#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "logique/logique.h"

#define PORT 5000
#define LG_MESSAGE 256
#define NB_CASES 25

int main(void) {
    int socketEcoute;
    struct sockaddr_in pointDeRencontreLocal;
    socklen_t longueurAdresse;

    int socketDialogue;
    struct sockaddr_in pointDeRencontreDistant;

    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];
    int lus;
    int caseClient, caseServeur;

    srand(time(NULL));

    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
        perror("socket");
        exit(-1);
    }
    printf("Socket créée\n");

    int oui = 1;
    setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &oui, sizeof(oui));

    longueurAdresse = sizeof(pointDeRencontreLocal);
    memset(&pointDeRencontreLocal, 0x00, longueurAdresse);
    pointDeRencontreLocal.sin_family = AF_INET;
    pointDeRencontreLocal.sin_port = htons(PORT);
    pointDeRencontreLocal.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(socketEcoute, (struct sockaddr *)&pointDeRencontreLocal, longueurAdresse) < 0) {
        perror("bind");
        exit(-2);
    }
    printf("Socket liée au port %d\n", PORT);

    if (listen(socketEcoute, 5) < 0) {
        perror("listen");
        exit(-3);
    }
    printf("Socket en écoute\n");

    while(1) {
        printf("En attente d'une connexion...\n");
        longueurAdresse = sizeof(pointDeRencontreDistant);
        socketDialogue = accept(socketEcoute, (struct sockaddr *)&pointDeRencontreDistant, &longueurAdresse);
        if (socketDialogue < 0) {
            perror("accept");
            exit(-4);
        }
        printf("Connexion établie\n");

        if (send(socketDialogue, "start", strlen("start") + 1, 0) < 0) {
            perror("send start");
            close(socketDialogue);
            continue;
        }
        printf("Message 'start' envoyé\n");

        while (1) {
            memset(messageRecu, 0x00, LG_MESSAGE);
            lus = recv(socketDialogue, messageRecu, LG_MESSAGE, 0);
            if (lus < 0) {
                perror("recv");
                break;
            }
            if (lus == 0) {
                printf("Client déconnecté\n");
                break;
            }
            caseClient = atoi(messageRecu);
            printf("Case reçue du client : %d\n", caseClient);
            caseServeur = rand() % NB_CASES + 1;
            snprintf(messageAEnvoyer, LG_MESSAGE, "%d", caseServeur);
            if (send(socketDialogue, messageAEnvoyer, strlen(messageAEnvoyer) + 1, 0) < 0) {
                perror("send caseServeur");
                break;
            }
            printf("Case envoyée au client : %d\n", caseServeur);
        }
        close(socketDialogue);
    }
    close(socketEcoute);
    return 0;
}