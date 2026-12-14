#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Compatibilite reseau Windows (Winsock) / Linux (POSIX) */
#ifdef _WIN32
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0600
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #define FERMER_SOCKET(s) closesocket(s)
#else
    #include <unistd.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #define FERMER_SOCKET(s) close(s)
#endif

#include "logique/logique.h"

#define PORT 5000
#define LG_MESSAGE 256
#define MAX_SPECTATEURS 16
#define MAX_COUPS (TAILLE * TAILLE * 2)

/* Envoie un message a tous les spectateurs connectes */
void diffuserSpectateurs(int spectateurs[], int nbSpectateurs, const char *msg) {
    int i;
    for (i = 0; i < nbSpectateurs; i++) {
        if (spectateurs[i] >= 0) {
            send(spectateurs[i], msg, (int)strlen(msg) + 1, 0);
        }
    }
}

/* Initialise les flottes des deux joueurs cote serveur (arbitre) */
void initialiserPartieArbitre(Joueur *j1, Joueur *j2) {
    initialiserJoueur(j1);
    initialiserGrille(&j1->bateaux);
    initialiserGrille(&j1->tirs);
    placerBateau(&j1->bateaux, 1, 1);
    placerBateauHorizontal(&j1->bateaux, 4, 2, 3);

    initialiserJoueur(j2);
    initialiserGrille(&j2->bateaux);
    initialiserGrille(&j2->tirs);
    placerBateau(&j2->bateaux, 1, 1);
    placerBateauHorizontal(&j2->bateaux, 4, 2, 3);
}

int main(void) {
#ifdef _WIN32
    /* Initialisation obligatoire de Winsock sous Windows */
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("Erreur WSAStartup\n");
        return -1;
    }
#endif

    int socketEcoute;
    struct sockaddr_in addrLocal, addrClient;
    socklen_t longueurAdresse;

    int socketJoueur1, socketJoueur2;
    int spectateurs[MAX_SPECTATEURS];
    int nbSpectateurs;

    /* Historique des messages de coups pour synchroniser les spectateurs tardifs */
    char historique[MAX_COUPS][LG_MESSAGE];
    int nbCoupsHistorique;

    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];
    int lus, i;

    /* 1. Creation de la socket TCP d'ecoute */
    socketEcoute = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
        perror("erreur socket");
        return -1;
    }

    /* Reutilisation immediate du port en cas de relance */
    int oui = 1;
    setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, (const char *)&oui, sizeof(oui));

    /* 2. Association de la socket au port 5000 sur toutes les interfaces */
    memset(&addrLocal, 0, sizeof(addrLocal));
    addrLocal.sin_family = AF_INET;
    addrLocal.sin_port = htons(PORT);
    addrLocal.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(socketEcoute, (struct sockaddr *)&addrLocal, sizeof(addrLocal)) < 0) {
        perror("erreur bind");
        FERMER_SOCKET(socketEcoute);
        return -2;
    }

    /* 3. Mise en ecoute des connexions entrantes */
    if (listen(socketEcoute, 16) < 0) {
        perror("erreur listen");
        FERMER_SOCKET(socketEcoute);
        return -3;
    }

    printf("Serveur arbitre V3 (2 joueurs + spectateurs) en ecoute sur le port %d...\n", PORT);

    /* Boucle principale : enchainer les parties */
    while (1) {
        nbSpectateurs = 0;
        nbCoupsHistorique = 0;
        for (i = 0; i < MAX_SPECTATEURS; i++) {
            spectateurs[i] = -1;
        }

        /* Attente des deux premiers clients (Joueur 1 puis Joueur 2) */
        printf("Attente du Joueur 1...\n");
        longueurAdresse = sizeof(addrClient);
        socketJoueur1 = (int)accept(socketEcoute, (struct sockaddr *)&addrClient, &longueurAdresse);
        if (socketJoueur1 < 0) {
            perror("erreur accept joueur 1");
            continue;
        }
        printf("Joueur 1 connecte.\n");

        printf("Attente du Joueur 2...\n");
        longueurAdresse = sizeof(addrClient);
        socketJoueur2 = (int)accept(socketEcoute, (struct sockaddr *)&addrClient, &longueurAdresse);
        if (socketJoueur2 < 0) {
            perror("erreur accept joueur 2");
            FERMER_SOCKET(socketJoueur1);
            continue;
        }
        printf("Joueur 2 connecte.\n");

        /* Initialisation de l'etat de la partie cote serveur arbitre */
        Joueur j1, j2;
        initialiserPartieArbitre(&j1, &j2);

        /* Envoi des messages de demarrage avec attribution des roles */
        send(socketJoueur1, "start 1", (int)strlen("start 1") + 1, 0);
        send(socketJoueur2, "start 2", (int)strlen("start 2") + 1, 0);

        int tourJoueur = 1;
        int partieTerminee = 0;

        /* Boucle de jeu avec surveillance simultanee des joueurs et des nouveaux spectateurs */
        while (!partieTerminee) {
            fd_set lecture;
            FD_ZERO(&lecture);
            FD_SET(socketEcoute, &lecture);

            int sockActif = (tourJoueur == 1) ? socketJoueur1 : socketJoueur2;
            FD_SET(sockActif, &lecture);

            int maxFd = socketEcoute;
            if (sockActif > maxFd) maxFd = sockActif;

            for (i = 0; i < nbSpectateurs; i++) {
                if (spectateurs[i] >= 0) {
                    FD_SET(spectateurs[i], &lecture);
                    if (spectateurs[i] > maxFd) maxFd = spectateurs[i];
                }
            }

            if (select(maxFd + 1, &lecture, NULL, NULL, NULL) < 0) {
                perror("erreur select");
                break;
            }

            /* Connexion d'un nouveau spectateur pendant la partie */
            if (FD_ISSET(socketEcoute, &lecture)) {
                int sockSpec = (int)accept(socketEcoute, NULL, NULL);
                if (sockSpec >= 0) {
                    if (nbSpectateurs < MAX_SPECTATEURS) {
                        spectateurs[nbSpectateurs++] = sockSpec;
                        send(sockSpec, "spectateur", (int)strlen("spectateur") + 1, 0);
                        /* Envoi de l'etat courant (historique des coups deja joues) */
                        int h;
                        for (h = 0; h < nbCoupsHistorique; h++) {
                            send(sockSpec, historique[h], (int)strlen(historique[h]) + 1, 0);
                        }
                        printf("Nouveau spectateur connecte (total : %d).\n", nbSpectateurs);
                    } else {
                        FERMER_SOCKET(sockSpec);
                    }
                }
            }

            /* Verification d'une eventuelle deconnexion d'un spectateur */
            for (i = 0; i < nbSpectateurs; i++) {
                if (spectateurs[i] >= 0 && FD_ISSET(spectateurs[i], &lecture)) {
                    char tmp[16];
                    if (recv(spectateurs[i], tmp, sizeof(tmp), 0) <= 0) {
                        FERMER_SOCKET(spectateurs[i]);
                        spectateurs[i] = -1;
                    }
                }
            }

            /* Reception du coup du joueur actif */
            if (FD_ISSET(sockActif, &lecture)) {
                memset(messageRecu, 0, LG_MESSAGE);
                lus = recv(sockActif, messageRecu, LG_MESSAGE - 1, 0);
                if (lus <= 0) {
                    printf("Joueur %d deconnecte.\n", tourJoueur);
                    partieTerminee = 1;
                    break;
                }

                int caseJouee = atoi(messageRecu);
                int ligne = (caseJouee - 1) / TAILLE;
                int colonne = (caseJouee - 1) % TAILLE;

                /* L'arbitre valide le tir, met a jour les grilles et teste la victoire */
                int resultat;
                int aGagne = 0;
                if (tourJoueur == 1) {
                    resultat = tirer(&j2.bateaux, &j1.tirs, ligne, colonne);
                    aGagne = victoire(&j2.bateaux, &j1.tirs);
                } else {
                    resultat = tirer(&j1.bateaux, &j2.tirs, ligne, colonne);
                    aGagne = victoire(&j1.bateaux, &j2.tirs);
                }

                if (aGagne) {
                    const char *msgVictoire = (tourJoueur == 1) ? "1wins" : "2wins";
                    send(socketJoueur1, msgVictoire, (int)strlen(msgVictoire) + 1, 0);
                    send(socketJoueur2, msgVictoire, (int)strlen(msgVictoire) + 1, 0);
                    diffuserSpectateurs(spectateurs, nbSpectateurs, msgVictoire);
                    printf("Fin de partie V3 : %s\n", msgVictoire);
                    partieTerminee = 1;
                    break;
                }

                /* Sinon : envoi de "continue <case> <resultat>" a l'autre joueur et aux spectateurs */
                snprintf(messageAEnvoyer, LG_MESSAGE, "continue %d %d", caseJouee, resultat);
                if (nbCoupsHistorique < MAX_COUPS) {
                    strncpy(historique[nbCoupsHistorique++], messageAEnvoyer, LG_MESSAGE - 1);
                }

                if (tourJoueur == 1) {
                    send(socketJoueur2, messageAEnvoyer, (int)strlen(messageAEnvoyer) + 1, 0);
                    tourJoueur = 2;
                } else {
                    send(socketJoueur1, messageAEnvoyer, (int)strlen(messageAEnvoyer) + 1, 0);
                    tourJoueur = 1;
                }
                diffuserSpectateurs(spectateurs, nbSpectateurs, messageAEnvoyer);
                printf("Arbitre V3 -> %s\n", messageAEnvoyer);
            }
        }

        /* Fermeture des sockets de la partie terminee */
        FERMER_SOCKET(socketJoueur1);
        FERMER_SOCKET(socketJoueur2);
        for (i = 0; i < nbSpectateurs; i++) {
            if (spectateurs[i] >= 0) {
                FERMER_SOCKET(spectateurs[i]);
            }
        }
        printf("Fin de la partie V3.\n");
    }

    FERMER_SOCKET(socketEcoute);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}