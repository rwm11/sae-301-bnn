/*
 * BNN_serveur_V2.c
 *
 * Version 2 de la Bataille Navale sur le Net.
 *
 * Le serveur ne joue plus : il arbitre une partie entre deux clients.
 * Le premier client connecte devient le joueur 1.
 * Le deuxieme client connecte devient le joueur 2.
 *
 * Le serveur :
 * - accepte les deux connexions ;
 * - attribue les roles ;
 * - recoit les deux flottes ;
 * - fait jouer les clients a tour de role ;
 * - verifie les tirs et detecte la victoire ;
 * - attend ensuite deux nouveaux clients.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include "../logique/logique.h"

#define PORT 5000
#define TAILLE_MESSAGE 256
#define NB_JOUEURS 2

/*
 * Envoie un message complet.
 * Le caractere '\n' indique la fin du message TCP.
 *
 * Retourne 1 si l'envoi reussit, 0 en cas d'erreur.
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
 * Recoit un message jusqu'au caractere '\n'.
 *
 * TCP ne garantit pas qu'un appel a recv() corresponde a un message
 * complet. On lit donc les caracteres jusqu'a la fin du message.
 *
 * Retourne 1 si un message complet est recu, 0 si la connexion
 * est interrompue ou si le message est trop long.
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
 * Recupere la flotte envoyee par un client.
 *
 * Format attendu :
 * FLEET suivi de 100 caracteres :
 * 1 = bateau
 * 0 = eau
 *
 * La fonction verifie le format et le nombre total de cases bateau.
 * La flotte du projet comporte 17 cases (5 + 4 + 3 + 3 + 2).
 *
 * Retourne 1 si la flotte est acceptee, 0 sinon.
 */
int recevoirFlotte(SOCKET socketClient, Grille *bateaux)
{
    char message[TAILLE_MESSAGE];
    int nombreBateaux = 0;

    if (!recevoirMessage(socketClient, message, sizeof(message)))
    {
        printf("Impossible de recevoir la flotte du client.\n");
        return 0;
    }

    if (strncmp(message, "FLEET ", 6) != 0 ||
        strlen(message) != 6 + NB_CASES)
    {
        printf("Format de flotte invalide.\n");
        return 0;
    }

    for (int ligne = 0; ligne < TAILLE; ligne++)
    {
        for (int colonne = 0; colonne < TAILLE; colonne++)
        {
            char valeur = message[6 + ligne * TAILLE + colonne];

            if (valeur == '1')
            {
                bateaux->cases[ligne][colonne] = BATEAU;
                nombreBateaux++;
            }
            else if (valeur == '0')
            {
                bateaux->cases[ligne][colonne] = EAU;
            }
            else
            {
                printf("Caractere invalide dans la flotte.\n");
                return 0;
            }
        }
    }

    if (nombreBateaux != 17)
    {
        printf("Flotte invalide : %d cases bateau au lieu de 17.\n",
               nombreBateaux);
        return 0;
    }

    return 1;
}

/*
 * Gere une partie entre les deux clients.
 *
 * joueurs[0] correspond au joueur 1.
 * joueurs[1] correspond au joueur 2.
 *
 * Le serveur conserve les grilles des deux joueurs et applique
 * lui-meme tous les tirs. Les clients ne decident jamais du resultat.
 */
void jouerPartie(SOCKET socketsJoueurs[NB_JOUEURS])
{
    Joueur joueurs[NB_JOUEURS];
    char message[TAILLE_MESSAGE];

    int joueurActif = 0; /* Le joueur 1 commence. */

    int ligne;
    int colonne;
    int resultatTir;
    int joueurAdverse;

    /* Initialise les deux joueurs et leurs grilles. */
    for (int i = 0; i < NB_JOUEURS; i++)
    {
        initialiserJoueur(&joueurs[i]);
    }

    printf("\nLes deux joueurs sont connectes. Nouvelle partie.\n");

    /*
     * Chaque client recoit son role.
     * Le premier client connecte est le joueur 1.
     */
    if (!envoyerMessage(socketsJoueurs[0], "start 1") ||
        !envoyerMessage(socketsJoueurs[1], "start 2"))
    {
        printf("Impossible d'envoyer les roles aux joueurs.\n");
        return;
    }

    /*
     * Reception des flottes.
     * Le serveur garde une copie des deux flottes pour arbitrer.
     */
    printf("Reception de la flotte du joueur 1...\n");

    if (!recevoirFlotte(socketsJoueurs[0], &joueurs[0].bateaux))
    {
        return;
    }

    printf("Reception de la flotte du joueur 2...\n");

    if (!recevoirFlotte(socketsJoueurs[1], &joueurs[1].bateaux))
    {
        return;
    }

    printf("Les deux flottes ont ete recues.\n");
    printf("Le joueur 1 commence.\n");

    /*
     * Boucle principale : les joueurs jouent a tour de role.
     */
    while (1)
    {
        joueurAdverse = 1 - joueurActif;

        printf("\nAttente du tir du joueur %d...\n", joueurActif + 1);

        /*
         * Seul le joueur dont c'est le tour peut envoyer un tir.
         */
        if (!recevoirMessage(
            socketsJoueurs[joueurActif],
            message,
            sizeof(message)
        ))
        {
            printf("Le joueur %d s'est deconnecte.\n", joueurActif + 1);
            return;
        }

        /*
         * Le message doit respecter le format :
         * SHOT ligne colonne
         *
         * Le %c supplementaire permet de detecter du texte en trop.
         */
        char caractereEnTrop;

        if (sscanf(
            message,
            "SHOT %d %d %c",
            &ligne,
            &colonne,
            &caractereEnTrop
        ) != 2)
        {
            printf("Message de tir invalide : %s\n", message);
            envoyerMessage(socketsJoueurs[joueurActif], "ERROR");
            return;
        }

        /*
         * Verifie les coordonnees et refuse les tirs deja effectues.
         */
        if (!coordonneeValide(ligne, colonne) ||
            caseDejaJouee(&joueurs[joueurActif].tirs, ligne, colonne))
        {
            printf("Tir invalide ou deja joue par le joueur %d.\n",
                   joueurActif + 1);
            envoyerMessage(socketsJoueurs[joueurActif], "ERROR");
            return;
        }

        printf("Joueur %d tire en ligne %d, colonne %d.\n",
               joueurActif + 1, ligne, colonne);

        /*
         * Le serveur applique le tir sur la flotte adverse.
         *
         * La grille de tirs du joueur actif memorise le resultat.
         */
        resultatTir = tirer(
            &joueurs[joueurAdverse].bateaux,
            &joueurs[joueurActif].tirs,
            ligne,
            colonne
        );

        if (resultatTir < 0)
        {
            printf("Impossible d'appliquer le tir.\n");
            envoyerMessage(socketsJoueurs[joueurActif], "ERROR");
            return;
        }

        /*
         * Le serveur verifie lui-meme si la flotte adverse
         * a ete entierement touchee.
         */
        int partieTerminee = victoire(
            &joueurs[joueurAdverse].bateaux,
            &joueurs[joueurActif].tirs
        );

        /*
         * Le serveur indique aux deux clients :
         * - quel joueur vient de tirer ;
         * - les coordonnees du tir ;
         * - le resultat (1 = touche, 0 = rate) ;
         * - le numero du prochain joueur.
         *
         * Format :
         * continue joueur ligne colonne resultat prochainJoueur
         *
         * Si la partie est terminee, prochainJoueur vaut 0.
         * Sinon, il vaut 1 ou 2.
         */
        int prochainJoueur;

        if (partieTerminee)
        {
            prochainJoueur = 0;
        }
        else
        {
            prochainJoueur = joueurAdverse + 1;
        }

        snprintf(
            message,
            sizeof(message),
            "continue %d %d %d %d %d",
            joueurActif + 1,
            ligne,
            colonne,
            resultatTir,
            prochainJoueur
        );

        if (!envoyerMessage(socketsJoueurs[0], message) ||
            !envoyerMessage(socketsJoueurs[1], message))
        {
            printf("Erreur lors de l'envoi du resultat aux joueurs.\n");
            return;
        }

        printf("Tir du joueur %d : %s.\n",
               joueurActif + 1,
               resultatTir == 1 ? "TOUCHE" : "RATE");

        /*
         * Si la partie est terminee, le serveur envoie ensuite
         * le message indiquant le joueur gagnant.
         */
        if (partieTerminee)
        {
            snprintf(message, sizeof(message), "%dwins", joueurActif + 1);

            envoyerMessage(socketsJoueurs[0], message);
            envoyerMessage(socketsJoueurs[1], message);

            printf("Le joueur %d a gagne la partie !\n", joueurActif + 1);
            return;
        }

        /* Aucun gagnant : le joueur adverse jouera au prochain tour. */
        joueurActif = joueurAdverse;
    }
}

/*
 * Programme principal du serveur.
 */
int main(void)
{
    WSADATA donneesWSA;

    SOCKET socketEcoute;
    SOCKET socketsJoueurs[NB_JOUEURS];

    struct sockaddr_in adresseServeur;
    struct sockaddr_in adresseClient;

    int tailleAdresseClient;

    /*
     * Initialisation de Winsock.
     */
    if (WSAStartup(MAKEWORD(2, 2), &donneesWSA) != 0)
    {
        printf("Erreur lors de l'initialisation de Winsock.\n");
        return 1;
    }

    /*
     * Creation de la socket d'ecoute.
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
     * Association de la socket au port 5000.
     */
    if (bind(
        socketEcoute,
        (struct sockaddr *)&adresseServeur,
        sizeof(adresseServeur)
    ) == SOCKET_ERROR)
    {
        printf("Erreur lors de bind.\n");
        closesocket(socketEcoute);
        WSACleanup();
        return 1;
    }

    /*
     * Le serveur commence a ecouter les connexions.
     */
    if (listen(socketEcoute, SOMAXCONN) == SOCKET_ERROR)
    {
        printf("Erreur lors de listen.\n");
        closesocket(socketEcoute);
        WSACleanup();
        return 1;
    }

    printf("Serveur BNN V2 en attente sur le port %d...\n", PORT);

    /*
     * Le serveur gere une partie a la fois.
     * Apres une partie, il attend deux nouveaux clients.
     */
    while (1)
    {
        /*
         * Le premier client connecte devient le joueur 1.
         */
        tailleAdresseClient = sizeof(adresseClient);

        socketsJoueurs[0] = accept(
            socketEcoute,
            (struct sockaddr *)&adresseClient,
            &tailleAdresseClient
        );

        if (socketsJoueurs[0] == INVALID_SOCKET)
        {
            printf("Erreur lors de accept pour le joueur 1.\n");
            continue;
        }

        printf("\nLe joueur 1 vient de se connecter.\n");
        printf("En attente du joueur 2...\n");

        /*
         * Le deuxieme client connecte devient le joueur 2.
         */
        tailleAdresseClient = sizeof(adresseClient);

        socketsJoueurs[1] = accept(
            socketEcoute,
            (struct sockaddr *)&adresseClient,
            &tailleAdresseClient
        );

        if (socketsJoueurs[1] == INVALID_SOCKET)
        {
            printf("Erreur lors de accept pour le joueur 2.\n");
            closesocket(socketsJoueurs[0]);
            continue;
        }

        printf("Le joueur 2 vient de se connecter.\n");

        /*
         * Lance la partie entre les deux clients.
         */
        jouerPartie(socketsJoueurs);

        /*
         * Ferme les deux connexions a la fin de la partie.
         * La socket d'ecoute reste ouverte.
         */
        closesocket(socketsJoueurs[0]);
        closesocket(socketsJoueurs[1]);

        printf("Partie terminee. Connexions fermees.\n");
        printf("En attente de deux nouveaux joueurs...\n");
    }

    /* Fermeture propre du serveur (fin de boucle normalement infinie). */
    closesocket(socketEcoute);
    WSACleanup();

    return 0;
}
