/*
 * BATAILLE NAVALE - SERVEUR V3
 *
 * Compatible Windows (Winsock) et Linux (sockets POSIX).
 * Le serveur arbitre la partie : il conserve les deux flottes,
 * valide les tirs et annonce le resultat a tous les participants.
 * Il accepte egalement des spectateurs pendant une partie.
 *
 * Tous les messages texte se terminent par '\n'.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0600
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef SOCKET Socket;
    typedef int LongueurAdresse;
    #define SOCKET_INVALIDE INVALID_SOCKET
    #define FERMER_SOCKET(s) closesocket(s)
#else
    #include <unistd.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    typedef int Socket;
    typedef socklen_t LongueurAdresse;
    #define SOCKET_INVALIDE (-1)
    #define FERMER_SOCKET(s) close(s)
#endif

#include "logique/logique.h"

#define PORT 5000
#define LG_MESSAGE 256
#define MAX_SPECTATEURS 16
#define MAX_HISTORIQUE (NB_CASES * 2)

/* Sous Windows, le premier parametre de select est ignore. */
#ifdef _WIN32
    #define PARAMETRE_SELECT(maximum) 0
#else
    #define PARAMETRE_SELECT(maximum) ((int)(maximum) + 1)
#endif

/*
 * Envoie un message complet termine par '\n'.
 * La boucle gere les envois partiels possibles avec TCP.
 */
static int envoyerMessage(Socket socket, const char *message)
{
    char buffer[LG_MESSAGE];
    size_t longueur = strlen(message);
    size_t total = 0;

    if (longueur + 2 > sizeof(buffer)) {
        return 0;
    }

    memcpy(buffer, message, longueur);
    buffer[longueur] = '\n';
    longueur++;

    while (total < longueur) {
        int envoyes = send(socket, buffer + total,
                           (int)(longueur - total), 0);
        if (envoyes <= 0) {
            return 0;
        }
        total += (size_t)envoyes;
    }

    return 1;
}

/* Lit une ligne complete sur une socket TCP. */
static int recevoirMessage(Socket socket, char *message, int capacite)
{
    int position = 0;
    char caractere;

    while (position < capacite - 1) {
        int recus = recv(socket, &caractere, 1, 0);

        if (recus == 0) {
            return 0;
        }
        if (recus < 0) {
            return -1;
        }

        if (caractere == '\n') {
            message[position] = '\0';
            return 1;
        }

        if (caractere != '\r') {
            message[position++] = caractere;
        }
    }

    message[position] = '\0';
    return -1;
}

/* Envoie un meme message aux deux joueurs. */
static int envoyerAuxJoueurs(Socket joueurs[2], const char *message)
{
    int ok1 = envoyerMessage(joueurs[0], message);
    int ok2 = envoyerMessage(joueurs[1], message);
    return ok1 && ok2;
}

/*
 * Recoit et verifie la flotte d'un joueur.
 * Le message doit contenir exactement 100 chiffres (0 ou 1)
 * et 17 cases de bateau, correspondant a la flotte du projet.
 */
static int recevoirFlotte(Socket socket, Grille *flotte)
{
    char message[LG_MESSAGE];
    int nombreBateaux = 0;

    if (recevoirMessage(socket, message, sizeof(message)) != 1) {
        return 0;
    }

    if (strncmp(message, "FLEET ", 6) != 0 ||
        strlen(message) != 6 + NB_CASES) {
        return 0;
    }

    initialiserGrille(flotte);

    for (int i = 0; i < NB_CASES; i++) {
        char valeur = message[6 + i];

        if (valeur != '0' && valeur != '1') {
            return 0;
        }

        if (valeur == '1') {
            int ligne = i / TAILLE;
            int colonne = i % TAILLE;
            flotte->cases[ligne][colonne] = BATEAU;
            nombreBateaux++;
        }
    }

    return nombreBateaux == 17;
}

/* Envoie un coup a tous les spectateurs encore connectes. */
static void diffuserSpectateurs(Socket spectateurs[],
                                const char *message)
{
    for (int i = 0; i < MAX_SPECTATEURS; i++) {
        if (spectateurs[i] != SOCKET_INVALIDE) {
            if (!envoyerMessage(spectateurs[i], message)) {
                FERMER_SOCKET(spectateurs[i]);
                spectateurs[i] = SOCKET_INVALIDE;
            }
        }
    }
}

/* Ajoute un spectateur et lui transmet les coups deja joues. */
static void ajouterSpectateur(Socket socket,
                              Socket spectateurs[],
                              char historique[][LG_MESSAGE],
                              int nbHistorique)
{
    int place = -1;

    for (int i = 0; i < MAX_SPECTATEURS; i++) {
        if (spectateurs[i] == SOCKET_INVALIDE) {
            place = i;
            break;
        }
    }

    if (place == -1) {
        printf("Limite de spectateurs atteinte.\n");
        FERMER_SOCKET(socket);
        return;
    }

    spectateurs[place] = socket;

    if (!envoyerMessage(socket, "spectateur")) {
        FERMER_SOCKET(socket);
        spectateurs[place] = SOCKET_INVALIDE;
        return;
    }

    /* Rejoue l'historique pour que le spectateur comprenne la partie en cours. */
    for (int i = 0; i < nbHistorique; i++) {
        if (!envoyerMessage(socket, historique[i])) {
            FERMER_SOCKET(socket);
            spectateurs[place] = SOCKET_INVALIDE;
            return;
        }
    }

    printf("Un spectateur a rejoint la partie.\n");
}

/* Initialise les deux structures de joueurs avant de recevoir leurs flottes. */
static void initialiserJoueurs(Joueur joueurs[2])
{
    initialiserJoueur(&joueurs[0]);
    initialiserJoueur(&joueurs[1]);

    initialiserGrille(&joueurs[0].bateaux);
    initialiserGrille(&joueurs[0].tirs);
    initialiserGrille(&joueurs[1].bateaux);
    initialiserGrille(&joueurs[1].tirs);
}

/* Gere une partie complete entre deux joueurs et zero a seize spectateurs. */
static void jouerPartie(Socket socketEcoute, Socket joueurs[2])
{
    Joueur etat[2];
    Socket spectateurs[MAX_SPECTATEURS];
    char historique[MAX_HISTORIQUE][LG_MESSAGE];
    char message[LG_MESSAGE];
    int nbHistorique = 0;
    int joueurActif = 0; /* 0 = joueur 1, 1 = joueur 2 */
    int partieTerminee = 0;

    for (int i = 0; i < MAX_SPECTATEURS; i++) {
        spectateurs[i] = SOCKET_INVALIDE;
    }

    initialiserJoueurs(etat);

    /* Attribution des roles : le premier client est le joueur 1. */
    if (!envoyerMessage(joueurs[0], "start 1") ||
        !envoyerMessage(joueurs[1], "start 2")) {
        printf("Impossible d'envoyer les messages de demarrage.\n");
        return;
    }

    /* Le serveur recupere les deux flottes : elles deviennent la reference. */
    printf("Reception de la flotte du joueur 1...\n");
    if (!recevoirFlotte(joueurs[0], &etat[0].bateaux)) {
        printf("Flotte du joueur 1 invalide ou connexion perdue.\n");
        return;
    }

    printf("Reception de la flotte du joueur 2...\n");
    if (!recevoirFlotte(joueurs[1], &etat[1].bateaux)) {
        printf("Flotte du joueur 2 invalide ou connexion perdue.\n");
        return;
    }

    printf("Les deux flottes sont recues. La partie commence.\n");

    /*
     * select surveille :
     * - la socket d'ecoute pour accepter un spectateur ;
     * - la socket du joueur dont c'est le tour ;
     * - les sockets des spectateurs pour detecter leur deconnexion.
     */
    while (!partieTerminee) {
        fd_set lectures;
        Socket socketActive = joueurs[joueurActif];
        Socket maximum = socketEcoute;

        FD_ZERO(&lectures);
        FD_SET(socketEcoute, &lectures);
        FD_SET(socketActive, &lectures);

        if (socketActive > maximum) {
            maximum = socketActive;
        }

        for (int i = 0; i < MAX_SPECTATEURS; i++) {
            if (spectateurs[i] != SOCKET_INVALIDE) {
                FD_SET(spectateurs[i], &lectures);
                if (spectateurs[i] > maximum) {
                    maximum = spectateurs[i];
                }
            }
        }

        if (select(PARAMETRE_SELECT(maximum), &lectures,
                   NULL, NULL, NULL) < 0) {
            perror("Erreur select");
            break;
        }

        /* Un nouveau client peut rejoindre en tant que spectateur. */
        if (FD_ISSET(socketEcoute, &lectures)) {
            Socket nouveau = accept(socketEcoute, NULL, NULL);
            if (nouveau != SOCKET_INVALIDE) {
                ajouterSpectateur(nouveau, spectateurs,
                                  historique, nbHistorique);
            }
        }

        /* Detecte les spectateurs qui ont ferme leur connexion. */
        for (int i = 0; i < MAX_SPECTATEURS; i++) {
            if (spectateurs[i] != SOCKET_INVALIDE &&
                FD_ISSET(spectateurs[i], &lectures)) {
                char temporaire[16];
                int recus = recv(spectateurs[i], temporaire,
                                 sizeof(temporaire), 0);
                if (recus <= 0) {
                    FERMER_SOCKET(spectateurs[i]);
                    spectateurs[i] = SOCKET_INVALIDE;
                }
            }
        }

        /* Reception du tir du joueur dont c'est le tour. */
        if (FD_ISSET(socketActive, &lectures)) {
            int ligne, colonne;
            int resultat;
            int joueurAdverse = 1 - joueurActif;
            int aGagne;
            int prochainJoueur;
            int joueurNumero = joueurActif + 1;

            if (recevoirMessage(socketActive, message,
                                sizeof(message)) != 1) {
                printf("Le joueur %d s'est deconnecte.\n", joueurNumero);
                break;
            }

            if (sscanf(message, "SHOT %d %d", &ligne, &colonne) != 2) {
                envoyerMessage(socketActive, "ERROR format attendu : SHOT ligne colonne");
                continue;
            }

            /* tirer() verifie les limites et empeche de rejouer une case. */
            resultat = tirer(&etat[joueurAdverse].bateaux,
                             &etat[joueurActif].tirs, ligne, colonne);

            if (resultat == -1) {
                envoyerMessage(socketActive, "ERROR coordonnees invalides");
                continue;
            }
            if (resultat == -2) {
                envoyerMessage(socketActive, "ERROR case deja jouee");
                continue;
            }

            aGagne = victoire(&etat[joueurAdverse].bateaux,
                              &etat[joueurActif].tirs);

            /* 0 signifie que le coup est gagnant et qu'aucun tour ne suit. */
            prochainJoueur = aGagne ? 0 : joueurAdverse + 1;

            snprintf(message, sizeof(message),
                     "continue %d %d %d %d %d",
                     joueurNumero, ligne, colonne, resultat, prochainJoueur);

            /* Conserve le coup pour les spectateurs qui arriveront plus tard. */
            if (nbHistorique < MAX_HISTORIQUE) {
                strncpy(historique[nbHistorique], message, LG_MESSAGE - 1);
                historique[nbHistorique][LG_MESSAGE - 1] = '\0';
                nbHistorique++;
            }

            if (!envoyerAuxJoueurs(joueurs, message)) {
                printf("Erreur lors de la diffusion du coup aux joueurs.\n");
                break;
            }
            diffuserSpectateurs(spectateurs, message);

            printf("Joueur %d : tir en (%d, %d), resultat %d.\n",
                   joueurNumero, ligne, colonne, resultat);

            if (aGagne) {
                const char *victoireMessage =
                    (joueurActif == 0) ? "1wins" : "2wins";

                envoyerAuxJoueurs(joueurs, victoireMessage);
                diffuserSpectateurs(spectateurs, victoireMessage);

                printf("Fin de partie : %s.\n", victoireMessage);
                partieTerminee = 1;
            } else {
                joueurActif = joueurAdverse;
            }
        }
    }

    /* Tous les spectateurs sont deconnectes a la fin de la partie. */
    for (int i = 0; i < MAX_SPECTATEURS; i++) {
        if (spectateurs[i] != SOCKET_INVALIDE) {
            FERMER_SOCKET(spectateurs[i]);
        }
    }
}

int main(void)
{
    Socket socketEcoute;
    struct sockaddr_in adresseLocale;
    int option = 1;

#ifdef _WIN32
    WSADATA donneesWsa;
    if (WSAStartup(MAKEWORD(2, 2), &donneesWsa) != 0) {
        printf("Impossible d'initialiser Winsock.\n");
        return 1;
    }
#endif

    /* Creation de la socket d'ecoute TCP. */
    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute == SOCKET_INVALIDE) {
        perror("Erreur socket");
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    /* Autorise la reutilisation du port apres l'arret du serveur. */
    setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR,
               (const char *)&option, (int)sizeof(option));

    memset(&adresseLocale, 0, sizeof(adresseLocale));
    adresseLocale.sin_family = AF_INET;
    adresseLocale.sin_port = htons(PORT);
    adresseLocale.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(socketEcoute, (struct sockaddr *)&adresseLocale,
             (LongueurAdresse)sizeof(adresseLocale)) < 0) {
        perror("Erreur bind");
        FERMER_SOCKET(socketEcoute);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    if (listen(socketEcoute, 16) < 0) {
        perror("Erreur listen");
        FERMER_SOCKET(socketEcoute);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    printf("Serveur BNN V3 en ecoute sur le port %d.\n", PORT);

    /* Le serveur enchaine les parties : premier client = joueur 1,
       deuxieme client = joueur 2. Les suivants pourront etre spectateurs. */
    while (1) {
        Socket joueurs[2];

        printf("\nAttente du joueur 1...\n");
        joueurs[0] = accept(socketEcoute, NULL, NULL);
        if (joueurs[0] == SOCKET_INVALIDE) {
            perror("Erreur accept joueur 1");
            continue;
        }

        printf("Joueur 1 connecte. Attente du joueur 2...\n");
        joueurs[1] = accept(socketEcoute, NULL, NULL);
        if (joueurs[1] == SOCKET_INVALIDE) {
            perror("Erreur accept joueur 2");
            FERMER_SOCKET(joueurs[0]);
            continue;
        }

        printf("Joueur 2 connecte.\n");
        jouerPartie(socketEcoute, joueurs);

        FERMER_SOCKET(joueurs[0]);
        FERMER_SOCKET(joueurs[1]);
        printf("Partie terminee. Le serveur attend deux nouveaux joueurs.\n");
    }

    FERMER_SOCKET(socketEcoute);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
