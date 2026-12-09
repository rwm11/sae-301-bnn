
/*
 * BNN_serveur_V1.c
 *
 * Version 1 de la Bataille Navale
 * Le serveur joue le rôle du joueur 2.
 *
 * Il :
 * - accepte la connexion du client ;
 * - initialise les deux flottes ;
 * - reçoit et vérifie les tirs du client ;
 * - effectue ses propres tirs ;
 * - détecte les conditions de victoire.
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
 * Le caractère '\n' marque la fin du message.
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
 * Reçoit un message jusqu'au caractère '\n'.
 * Cela évite de supposer qu'un appel à recv reçoit
 * forcément un message TCP complet.
 */
int recevoirMessage(SOCKET socketClient, char *message, int taille)
{
    int position = 0;
    char caractere;

    while (position < taille - 1)
    {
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
 * Choisit une case aléatoire qui n'a pas encore été jouée.
 */
void choisirTirAleatoire(Grille *tirs, int *ligneServeur, int *colonneServeur)
{
    do
    {
        *ligneServeur = rand() % TAILLE;
        *colonneServeur = rand() % TAILLE;
    }
    while (caseDejaJouee(tirs, *ligneServeur, *colonneServeur));
}

/*
 * Gère une partie entre le serveur et un client.
 */
void jouerPartie(SOCKET socketClient)
{
    Joueur serveur;
    Joueur client;

    char message[TAILLE_MESSAGE];

    int ligneServeur;
    int colonneServeur;

    int ligneClient;
    int colonneClient;

    int resultatClient;
    int resultatServeur;

    /*
     * Chaque joueur possède sa propre flotte
     * et sa propre grille de tirs.
     */
    initialiserJoueur(&serveur);
    initialiserJoueur(&client);

    /*
     * Placement aléatoire des deux flottes.
     */
    if (!placerFlotteAleatoire(&serveur.bateaux))
    {
        printf("Erreur lors du placement des flottes.\n");
        return;
    }

    printf("\nNouvelle partie commencee.\n");

    if (!envoyerMessage(socketClient, "start"))
    {
        printf("Impossible d'envoyer le message start.\n");
        return;
    }

     if (!recevoirMessage(socketClient, message, sizeof(message)))
    {
        printf("Impossible de recevoir la flotte du client.\n");
        return;
    }

    if (strncmp(message, "FLEET ", 6) != 0 ||
        strlen(message) != 6 + TAILLE * TAILLE)
    {
        printf("Format de flotte invalide.\n");
        return;
    }

    for (int i = 0; i < TAILLE; i++)
    {
        for (int j = 0; j < TAILLE; j++)
        {
            char caseFlotte = message[6 + i * TAILLE + j];

            if (caseFlotte == '1')
            {
                client.bateaux.cases[i][j] = BATEAU;
            }
            else if (caseFlotte != '0')
            {
                printf("Caractere invalide dans la flotte.\n");
                return;
            }
        }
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

        /*
         * Le message doit respecter le format :
         * SHOT ligne colonne
         */
        char caractereEnTrop;

        if (sscanf(message, "SHOT %d %d %c",
                   &ligneClient, &colonneClient, &caractereEnTrop) != 2)
        {
            printf("Message de tir invalide : %s\n", message);
            return;
        }

        if (!coordonneeValide(ligneClient, colonneClient) ||
            caseDejaJouee(&client.tirs, ligneClient, colonneClient))
        {
            printf("Tir invalide ou deja joue.\n");
            return;
        }

        printf("Le joueur 1 tire en ligne %d, colonne %d.\n",
               ligneClient, colonneClient);

        /*
         * 2. Le serveur vérifie le tir du client
         * sur sa propre flotte.
         */
        resultatClient = tirer(
            &serveur.bateaux,
            &client.tirs,
            ligneClient,
            colonneClient
        );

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
         * 3. Le serveur choisit son propre tir.
         */
        choisirTirAleatoire(
            &serveur.tirs,
            &ligneServeur,
            &colonneServeur
        );

        printf("Le serveur tire en ligne %d, colonne %d.\n",
               ligneServeur, colonneServeur);

        /*
         * 4. Le serveur vérifie son tir
         * sur la flotte du client.
         */
        resultatServeur = tirer(
            &client.bateaux,
            &serveur.tirs,
            ligneServeur,
            colonneServeur
        );

        /*
         * 5. Transmission des résultats au client.
         *
         * Format :
         * continue ligne colonne resultatClient resultatServeur
         *
         * 1 = touche
         * 0 = rate
         */
        snprintf(message, sizeof(message),
                 "continue %d %d %d %d",
                 ligneServeur, colonneServeur,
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
            /*
             * Le client doit confirmer la victoire du serveur
             * en envoyant le message 2wins.
             */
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

        /*
         * Si personne n'a gagné, la boucle recommence.
         * Le serveur attend le prochain tir du client.
         */
    }
}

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

    /*
     * Initialisation du générateur aléatoire.
     */
    srand((unsigned int)time(NULL) + 2);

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
     * Le serveur commence à écouter les connexions.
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
     * Le serveur peut accepter un nouveau client
     * après la fin ou la déconnexion d'une partie.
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

        /*
         * Fermeture de la connexion avec ce client.
         */
        closesocket(socketClient);

        printf("Connexion client fermee.\n");
        printf("En attente d'un nouveau client...\n");
    }

    /*
     * Ces instructions sont conservées pour une fermeture
     * propre si la boucle principale est interrompue.
     */
    closesocket(socketEcoute);
    WSACleanup();

    return 0;
}
