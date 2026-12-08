
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include "logique/logique.h"

// Port utilisé par le serveur
#define PORT 5000

// Taille des messages échangés
#define LG_MESSAGE 256

// Nombre de cases de la grille
#define NB_CASES 25

int main(void) {

    // ------------------------------------------------
    // INITIALISATION DE WINSOCK
    // ------------------------------------------------

    WSADATA donneesWinsock;

    if (WSAStartup(MAKEWORD(2, 2), &donneesWinsock) != 0) {
        printf("Erreur lors de l'initialisation de Winsock.\n");
        return 1;
    }

    // ------------------------------------------------
    // VARIABLES RESEAU
    // ------------------------------------------------

    SOCKET socketEcoute;
    SOCKET socketDialogue;

    struct sockaddr_in pointDeRencontreLocal;
    struct sockaddr_in pointDeRencontreDistant;

    int longueurAdresse;

    // Variables pour les messages
    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];

    int lus;
    int caseClient;
    int caseServeur;

    // Initialise le générateur de nombres aléatoires
    srand((unsigned int)time(NULL));

    // ------------------------------------------------
    // CREATION DE LA SOCKET D'ECOUTE
    // ------------------------------------------------

    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);

    if (socketEcoute == INVALID_SOCKET) {
        printf("Erreur lors de la creation de la socket d'ecoute.\n");
        WSACleanup();
        return 1;
    }

    // Prépare l'adresse locale du serveur
    longueurAdresse = sizeof(pointDeRencontreLocal);

    memset(&pointDeRencontreLocal, 0, longueurAdresse);

    pointDeRencontreLocal.sin_family = AF_INET;
    pointDeRencontreLocal.sin_port = htons(PORT);
    pointDeRencontreLocal.sin_addr.s_addr = INADDR_ANY;

    // ------------------------------------------------
    // ASSOCIATION DE LA SOCKET AU PORT
    // ------------------------------------------------

    if (bind(socketEcoute,
             (struct sockaddr *)&pointDeRencontreLocal,
             longueurAdresse) == SOCKET_ERROR) {

        printf("Erreur lors de l'association de la socket au port.\n");

        closesocket(socketEcoute);
        WSACleanup();
        return 1;
    }

    // ------------------------------------------------
    // MISE EN ECOUTE DU SERVEUR
    // ------------------------------------------------

    if (listen(socketEcoute, 5) == SOCKET_ERROR) {
        printf("Erreur lors de la mise en ecoute.\n");

        closesocket(socketEcoute);
        WSACleanup();
        return 1;
    }

    printf("Serveur en attente de connexions sur le port %d...\n", PORT);

    // ------------------------------------------------
    // BOUCLE D'ATTENTE DES CLIENTS
    // ------------------------------------------------

    while (1) {

        // Attend la connexion d'un client
        longueurAdresse = sizeof(pointDeRencontreDistant);

        socketDialogue = accept(
            socketEcoute,
            (struct sockaddr *)&pointDeRencontreDistant,
            &longueurAdresse
        );

        if (socketDialogue == INVALID_SOCKET) {
            printf("Erreur lors de l'acceptation du client.\n");
            continue;
        }

        printf("Un client est connecte !\n");

        // ------------------------------------------------
        // ENVOI DU MESSAGE DE DEMARRAGE
        // ------------------------------------------------

        if (send(socketDialogue, "start", sizeof("start"), 0) == SOCKET_ERROR) {
            printf("Erreur lors de l'envoi du message de demarrage.\n");

            closesocket(socketDialogue);
            continue;
        }

        // ------------------------------------------------
        // BOUCLE PRINCIPALE DU JEU
        // ------------------------------------------------

        while (1) {

            // Attend le choix du client
            lus = recv(
                socketDialogue,
                messageRecu,
                LG_MESSAGE - 1,
                0
            );

            if (lus <= 0) {
                printf("Le client est deconnecte.\n");
                break;
            }

            // Termine correctement le message reçu
            messageRecu[lus] = '\0';

            // Convertit le message en nombre
            caseClient = atoi(messageRecu);

            printf("Case recue du client : %d\n", caseClient);

            // Choisit une case aléatoire entre 1 et 25
            caseServeur = rand() % NB_CASES + 1;

            printf("Case choisie par le serveur : %d\n", caseServeur);

            // Transforme le numéro en texte
            snprintf(
                messageAEnvoyer,
                LG_MESSAGE,
                "%d",
                caseServeur
            );

            // Envoie le choix du serveur au client
            if (send(
                    socketDialogue,
                    messageAEnvoyer,
                    (int)strlen(messageAEnvoyer) + 1,
                    0
                ) == SOCKET_ERROR) {

                printf("Erreur lors de l'envoi de la reponse.\n");
                break;
            }
        }

        // Ferme la connexion avec le client
        closesocket(socketDialogue);

        printf("Connexion client fermee.\n");
        printf("En attente d'un nouveau client...\n");
    }

    // ------------------------------------------------
    // FERMETURE DU SERVEUR
    // ------------------------------------------------

    closesocket(socketEcoute);
    WSACleanup();

    return 0;
}

