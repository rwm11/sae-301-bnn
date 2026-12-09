
/*
 * BNN - Bataille Navale sur le Net
 * Version 1 - Serveur
 *
 * Le serveur joue le rôle du joueur 2.
 * Il gère la partie contre un client.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include "../logique/logique.h"

#define PORT 5000
#define TAILLE_MESSAGE 256

/*
 * Envoie un message complet au client.
 * Chaque message se termine par '\n'.
 */
int envoyerMessage(SOCKET socketClient, const char *message)
{
    char buffer[TAILLE_MESSAGE];

    int longueur = snprintf(buffer, sizeof(buffer), "%s\n", message);

    if (longueur < 0 || longueur >= TAILLE_MESSAGE)
    {
        return 0;
    }

    int totalEnvoye = 0;

    while (totalEnvoye < longueur)
    {
        int resultat = send(
            socketClient,
            buffer + totalEnvoye,
            longueur - totalEnvoye,
            0
        );

        if (resultat <= 0)
        {
            return 0;
        }

        totalEnvoye += resultat;
    }

    return 1;
}

/*
 * Reçoit un message complet jusqu'à '\n'.
 */
int recevoirMessage(SOCKET socketClient, char *message, int taille)
{
    int position = 0;

    while (position < taille - 1)
    {
        char caractere;

        int resultat = recv(socketClient, &caractere, 1, 0);

        if (resultat <= 0)
        {
            return 0;
        }

        if (caractere == '\n')
        {
            message[position] = '\0';
            return 1;
        }

        if (caractere != '\r')
        {
            message[position] = caractere;
            position++;
        }
    }

    message[position] = '\0';
    return 0;
}

/*
 * Transmet au client la disposition de sa propre flotte.
 *
 * Le message contient 100 chiffres :
 * 0 = eau
 * 1 = bateau
 *
 * Le serveur et le client possèdent ainsi exactement
 * la même grille de bateaux pour le joueur 1.
 */
int envoyerFlotte(SOCKET socketClient, Grille *flotte)
{
    char message[TAILLE_MESSAGE];
    int position = 0;

    position += snprintf(message, sizeof(message), "FLEET ");

    for (int ligne = 0; ligne < TAILLE; ligne++)
    {
        for (int colonne = 0; colonne < TAILLE; colonne++)
        {
            int valeur = flotte->cases[ligne][colonne];

            if (valeur != EAU && valeur != BATEAU)
            {
                return 0;
            }

            message[position++] = valeur == BATEAU ? '1' : '0';
        }
    }

    message[position] = '\0';

    return envoyerMessage(socketClient, message);
}

/*
 * Choisit une case aléatoire qui n'a pas encore été jouée.
 */
void choisirTirAleatoire(Grille *tirs, int *ligne, int *colonne)
{
    do
    {
        *ligne = rand() % TAILLE;
        *colonne = rand() % TAILLE;
    }
    while (caseDejaJouee(tirs, *ligne, *colonne));
}

/*
 * Gère une partie entre le serveur et un client.
 */
void jouerPartie(SOCKET socketClient)
{
    Joueur serveur;
    Joueur client;

    char message[TAILLE_MESSAGE];

    int ligne;
    int colonne;

    int resultatClient;
    int resultatServeur;

    /*
     * Initialisation des deux joueurs.
     */
    initialiserJoueur(&serveur);
    initialiserJoueur(&client);

    /*
     * Le serveur crée les deux flottes.
     */
    if (!placerFlotteAleatoire(&serveur.bateaux) ||
        !placerFlotteAleatoire(&client.bateaux))
    {
        printf("Erreur lors du placement des flottes.\n");
        return;
    }

    printf("\nNouvelle partie commencee.\n");

    /*
     * Le serveur annonce le début de la partie.
     */
    if (!envoyerMessage(socketClient, "start"))
    {
        printf("Impossible d'envoyer start.\n");
        return;
    }

    /*
     * Le serveur transmet au client sa flotte.
     * Le client ne doit pas générer une autre flotte.
     */
    if (!envoyerFlotte(socketClient, &client.bateaux))
    {
        printf("Impossible d'envoyer la flotte du client.\n");
        return;
    }

    /*
     * Boucle principale de la partie.
     */
    while (1)
    {
        /*
         * 1. Réception du tir du joueur 1.
         */
        if (!recevoirMessage(socketClient, message, sizeof(message)))
        {
            printf("Le client s'est deconnecte.\n");
            return;
        }

        char caractereEnTrop;

        if (sscanf(message, "SHOT %d %d %c",
                   &ligne, &colonne, &caractereEnTrop) != 2)
        {
            printf("Message de tir invalide : %s\n", message);
            return;
        }

        if (!coordonneeValide(ligne, colonne) ||
            caseDejaJouee(&client.tirs, ligne, colonne))
        {
            printf("Tir invalide ou deja joue.\n");
            return;
        }

        printf("\nJoueur 1 : tir en ligne %d, colonne %d.\n",
               ligne, colonne);

        /*
         * 2. Le tir du joueur 1 vise la flotte du serveur.
         *
         * client.tirs mémorise les tirs du joueur 1.
         */
        resultatClient = tirer(
            &serveur.bateaux,
            &client.tirs,
            ligne,
            colonne
        );

        printf("Resultat du tir du joueur 1 : %s\n",
               resultatClient == 1 ? "TOUCHE" : "RATE");

        /*
         * Si tous les bateaux du serveur sont touchés,
         * le joueur 1 gagne.
         */
        if (victoire(&serveur.bateaux, &client.tirs))
        {
            snprintf(message, sizeof(message),
                     "1wins %d", resultatClient);

            envoyerMessage(socketClient, message);

            printf("Le joueur 1 a gagne !\n");
            return;
        }

        /*
         * 3. Le serveur choisit son tir.
         *
         * serveur.tirs mémorise les tirs du serveur
         * contre la flotte du joueur 1.
         */
        choisirTirAleatoire(&serveur.tirs, &ligne, &colonne);

        printf("Joueur 2 (serveur) : tir en ligne %d, colonne %d.\n",
               ligne, colonne);

        /*
         * 4. Le tir du serveur vise la flotte du client.
         */
        resultatServeur = tirer(
            &client.bateaux,
            &serveur.tirs,
            ligne,
            colonne
        );

        printf("Resultat du tir du serveur : %s\n",
               resultatServeur == 1 ? "TOUCHE" : "RATE");

        /*
         * 5. Transmission au client des résultats.
         *
         * continue ligneServeur colonneServeur
         *          resultatClient resultatServeur
         */
        snprintf(message, sizeof(message),
                 "continue %d %d %d %d",
                 ligne, colonne,
                 resultatClient, resultatServeur);

        if (!envoyerMessage(socketClient, message))
        {
            printf("Erreur lors de l'envoi des resultats.\n");
            return;
        }

        /*
         * 6. Vérification de la victoire du serveur.
         */
        if (victoire(&client.bateaux, &serveur.tirs))
        {
            if (!recevoirMessage(socketClient, message, sizeof(message)))
            {
                printf("Le client s'est deconnecte.\n");
                return;
            }

            if (strcmp(message, "2wins") == 0)
            {
                printf("Le serveur a gagne !\n");
            }
            else
            {
                printf("Confirmation de victoire invalide.\n");
            }

            return;
        }
    }
}

/*
 * Programme principal du serveur.
 */
int main(void)
{
    WSADATA donneesWSA;

    SOCKET socketEcoute;
    SOCKET socketClient;

    struct sockaddr_in adresseServeur;
    struct sockaddr_in adresseClient;

    int tailleAdresseClient = sizeof(adresseClient);

    /*
     * Initialisation de Winsock.
     */
    if (WSAStartup(MAKEWORD(2, 2), &donneesWSA) != 0)
    {
        printf("Erreur lors de l'initialisation de Winsock.\n");
        return 1;
    }

    srand((unsigned int)time(NULL) + 2U);

    /*
     * Création du socket serveur.
     */
    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);

    if (socketEcoute == INVALID_SOCKET)
    {
        printf("Erreur lors de la creation du socket.\n");
        WSACleanup();
        return 1;
    }

    /*
     * Configuration de l'adresse du serveur.
     */
    memset(&adresseServeur, 0, sizeof(adresseServeur));

    adresseServeur.sin_family = AF_INET;
    adresseServeur.sin_port = htons(PORT);
    adresseServeur.sin_addr.s_addr = INADDR_ANY;

    /*
     * Association du socket au port 5000.
     */
    if (bind(socketEcoute,
             (struct sockaddr *)&adresseServeur,
             sizeof(adresseServeur)) == SOCKET_ERROR)
    {
        printf("Erreur lors de bind.\n");
        closesocket(socketEcoute);
        WSACleanup();
        return 1;
    }

    /*
     * Mise en écoute du serveur.
     */
    if (listen(socketEcoute, SOMAXCONN) == SOCKET_ERROR)
    {
        printf("Erreur lors de listen.\n");
        closesocket(socketEcoute);
        WSACleanup();
        return 1;
    }

    printf("Serveur BNN V1 en attente sur le port %d...\n", PORT);

    /*
     * Le serveur attend les connexions successives.
     */
    while (1)
    {
        socketClient = accept(
            socketEcoute,
            (struct sockaddr *)&adresseClient,
            &tailleAdresseClient
        );

        if (socketClient == INVALID_SOCKET)
        {
            printf("Erreur lors de accept.\n");
            continue;
        }

        printf("\nUn client vient de se connecter.\n");

        jouerPartie(socketClient);

        closesocket(socketClient);

        printf("Connexion client fermee.\n");
        printf("En attente d'un nouveau client...\n");
    }

    closesocket(socketEcoute);
    WSACleanup();

    return 0;
}

