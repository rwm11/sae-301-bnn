
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <winsock2.h>
#include <ws2tcpip.h>

// Taille des messages échangés
#define LG_MESSAGE 256

// Dimensions de la grille
#define TAILLE 5
#define NB_CASES 25

// Grille du joueur : 0 = case libre, 1 = case jouée
int grille[NB_CASES];

/*
 * Affiche la grille de jeu de 5 x 5.
 */
void afficherGrille() {
    int ligne, colonne;

    printf("\n");

    for (ligne = 0; ligne < TAILLE; ligne++) {
        for (colonne = 0; colonne < TAILLE; colonne++) {

            // Calcul de la position dans le tableau
            int i = ligne * TAILLE + colonne;

            if (grille[i] == 1) {
                printf(" X ");
            } else {
                printf("%3d ", i + 1);
            }
        }

        printf("\n");
    }

    printf("\n");
}

int main(int argc, char *argv[]) {

    // Variables pour la connexion réseau
    WSADATA donneesWinsock;
    SOCKET descripteurSocket;
    struct sockaddr_in sockaddrDistant;
    int longueurAdresse;

    // Adresse IP et port du serveur
    char ip_dest[16];
    int port_dest;

    // Variables pour les échanges
    char message[LG_MESSAGE];
    int nb;
    int choix;
    int caseServeur;
    int i;

    // Vérifie que l'adresse IP et le port sont fournis
    if (argc != 3) {
        printf("Utilisation : %s adresse_ip port\n", argv[0]);
        return 1;
    }

    // Récupère l'adresse IP et le port
    strncpy(ip_dest, argv[1], 15);
    ip_dest[15] = '\0';
    port_dest = atoi(argv[2]);

    // Initialise la grille
    for (i = 0; i < NB_CASES; i++) {
        grille[i] = 0;
    }

    // ------------------------------------------------
    // INITIALISATION DE WINSOCK
    // ------------------------------------------------

    if (WSAStartup(MAKEWORD(2, 2), &donneesWinsock) != 0) {
        printf("Erreur lors de l'initialisation de Winsock.\n");
        return 1;
    }

    // ------------------------------------------------
    // CREATION DE LA SOCKET
    // ------------------------------------------------

    descripteurSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (descripteurSocket == INVALID_SOCKET) {
        printf("Erreur lors de la creation de la socket.\n");
        WSACleanup();
        return 1;
    }

    // Prépare l'adresse du serveur
    longueurAdresse = sizeof(sockaddrDistant);
    memset(&sockaddrDistant, 0, longueurAdresse);

    sockaddrDistant.sin_family = AF_INET;
    sockaddrDistant.sin_port = htons(port_dest);

    // Convertit l'adresse IP en format réseau
    if (inet_pton(AF_INET, ip_dest, &sockaddrDistant.sin_addr) != 1) {
        printf("Adresse IP invalide.\n");
        closesocket(descripteurSocket);
        WSACleanup();
        return 1;
    }

    // ------------------------------------------------
    // CONNEXION AU SERVEUR
    // ------------------------------------------------

    if (connect(descripteurSocket,
                (struct sockaddr *)&sockaddrDistant,
                longueurAdresse) == SOCKET_ERROR) {

        printf("Erreur de connexion au serveur : %d\n", WSAGetLastError());

        closesocket(descripteurSocket);
        WSACleanup();
        return 1;
    }

    printf("Connexion etablie avec %s:%d\n", ip_dest, port_dest);

    // Attend le message de démarrage du serveur
    nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);

    if (nb <= 0) {
        printf("Erreur de reception du message de demarrage.\n");
        closesocket(descripteurSocket);
        WSACleanup();
        return 1;
    }

    // Ajoute la fin de chaîne au message reçu
    message[nb] = '\0';

    // Vérifie que le serveur a bien envoyé "start"
    if (strcmp(message, "start") != 0) {
        printf("Message de demarrage invalide : %s\n", message);
        closesocket(descripteurSocket);
        WSACleanup();
        return 1;
    }

    printf("La partie commence !\n");

    // Affiche la grille au début de la partie
    afficherGrille();

    // ------------------------------------------------
    // BOUCLE PRINCIPALE DU JEU
    // ------------------------------------------------

    while (1) {

        printf("Entrez le numero de la case a jouer (1-%d) : ", NB_CASES);

        // Vérifie que l'utilisateur saisit un nombre
        if (scanf("%d", &choix) != 1) {
            printf("Saisie invalide.\n");

            // Vide les caractères restants dans le clavier
            while (getchar() != '\n');

            continue;
        }

        // Vérifie que le numéro est compris entre 1 et 25
        if (choix < 1 || choix > NB_CASES) {
            printf("Numero de case invalide.\n");
            continue;
        }

        // Vérifie que la case n'a pas déjà été jouée
        if (grille[choix - 1] == 1) {
            printf("Cette case a deja ete jouee.\n");
            continue;
        }

        // Transforme le numéro de case en texte
        snprintf(message, LG_MESSAGE, "%d", choix);

        // Envoie le choix au serveur
        if (send(descripteurSocket, message,
                 (int)strlen(message) + 1, 0) == SOCKET_ERROR) {

            printf("Erreur lors de l'envoi du message.\n");
            break;
        }

        // Attend la réponse du serveur
        nb = recv(descripteurSocket, message, LG_MESSAGE - 1, 0);

        if (nb <= 0) {
            printf("Le serveur est deconnecte.\n");
            break;
        }

        // Termine correctement le message reçu
        message[nb] = '\0';

        // Convertit la réponse du serveur en nombre
        caseServeur = atoi(message);

        printf("Le serveur a joue la case : %d\n", caseServeur);

        // Marque la case choisie par le joueur
        grille[choix - 1] = 1;

        // Réaffiche la grille
        afficherGrille();
    }

    // ------------------------------------------------
    // FERMETURE DE LA CONNEXION
    // ------------------------------------------------

    closesocket(descripteurSocket);
    WSACleanup();

    printf("Fin de la connexion du client.\n");

    return 0;
}
