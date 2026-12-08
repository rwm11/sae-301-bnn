#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "logique/logique.h"

#define LG_MESSAGE 256
#define TAILLE 5
#define NB_CASES 25

int grille[NB_CASES];

void afficherGrille() {
    int ligne, colonne;
    printf("\n");
    for (ligne = 0; ligne < TAILLE; ligne++) {
        for (colonne = 0; colonne < TAILLE; colonne++) {
            int i = ligne * TAILLE + colonne;
            if (grille[i] == 1)
                printf(" X ");
            else
                printf("%3d ", i + 1);
        }
        printf("\n");
    }
    printf("\n");
}

int main(int argc, char *argv[]) {
    int descripteurSocket;
    struct sockaddr_in sockaddrDistant;
    socklen_t longueurAdresse;

    char ip_dest[16];
    int port_dest;

    char message[LG_MESSAGE];
    int nb;
    int choix;
    int i;

    if (argc < 3) {
        printf("USAGE : %s ip port\n", argv[0]);
        exit(-1);
    }
    strncpy(ip_dest, argv[1], 15);
    ip_dest[15] = '\0';
    port_dest = atoi(argv[2]);

    for (i = 0; i < NB_CASES; i++) {
        grille[i] = 0;
    }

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
    printf("Connexion établie avec %s:%d réussie\n", ip_dest, port_dest);

    memset(message, 0, LG_MESSAGE);
    nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
    if (nb <= 0) {
        printf("Erreur de réception du message de démarrage\n");
        close(descripteurSocket);
        exit(-3);
    }
    printf("La partie commence !\n");
    afficherGrille();

    while(1) {
        printf("Entrez le numéro de la case à jouer (1-%d) : ", NB_CASES);
        if (scanf("%d", &choix) != 1) {
            printf("Saisie invalide.\n");
            while (getchar() != '\n');
            continue;
        }
        if (choix < 1 || choix > NB_CASES) {
            printf("Numéro de case invalide. Veuillez réessayer.\n");
            continue;
        }
        if (grille[choix - 1] == 1) {
            printf("Case déjà jouée. Veuillez réessayer.\n");
            continue;
        }

        sprintf(message, "%d", choix);
        if (send(descripteurSocket, message, strlen(message) + 1, 0) < 0) {
            perror("send");
            break;
        }

        memset(message, 0, LG_MESSAGE);
        nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);
        if (nb <= 0) {
            printf("Erreur de réception du message du serveur\n");
            break;
        }
        int caseServeur = atoi(message);
        printf("Le serveur a joué la case : %d\n", caseServeur);

        grille[choix - 1] = 1;

        afficherGrille();
    }

    close(descripteurSocket);
    printf("Fin de la connexion du client\n");
    return 0;
}