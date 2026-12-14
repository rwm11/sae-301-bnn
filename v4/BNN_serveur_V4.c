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
#define MAX_PARTIES 4

/* Structure representant une partie independante (sockets + grilles + tour) */
typedef struct {
    int active;     /* 0 = libre, 1 = attente J2, 2 = partie en cours */
    int sockJ1;
    int sockJ2;
    int tour;       /* 1 = tour de J1, 2 = tour de J2 */
    Joueur j1;      /* Etat et grilles du Joueur 1 */
    Joueur j2;      /* Etat et grilles du Joueur 2 */
} Partie;

/* Initialise les flottes des deux joueurs d'une partie */
void initialiserGrillesPartie(Partie *p) {
    initialiserJoueur(&p->j1);
    initialiserGrille(&p->j1.bateaux);
    initialiserGrille(&p->j1.tirs);
    placerBateau(&p->j1.bateaux, 1, 1);
    placerBateauHorizontal(&p->j1.bateaux, 4, 2, 3);

    initialiserJoueur(&p->j2);
    initialiserGrille(&p->j2.bateaux);
    initialiserGrille(&p->j2.tirs);
    placerBateau(&p->j2.bateaux, 1, 1);
    placerBateauHorizontal(&p->j2.bateaux, 4, 2, 3);
}

/* Ferme les sockets et libere l'emplacement de la partie terminee */
void libererPartie(Partie *p) {
    if (p->sockJ1 >= 0) {
        FERMER_SOCKET(p->sockJ1);
        p->sockJ1 = -1;
    }
    if (p->sockJ2 >= 0) {
        FERMER_SOCKET(p->sockJ2);
        p->sockJ2 = -1;
    }
    p->active = 0;
    p->tour = 1;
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

    Partie parties[MAX_PARTIES];
    char messageRecu[LG_MESSAGE];
    char messageAEnvoyer[LG_MESSAGE];
    int i, lus;

    /* Initialisation du tableau des parties simultanees */
    for (i = 0; i < MAX_PARTIES; i++) {
        parties[i].active = 0;
        parties[i].sockJ1 = -1;
        parties[i].sockJ2 = -1;
        parties[i].tour = 1;
    }

    /* 1. Creation de la socket TCP d'ecoute */
    socketEcoute = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
        perror("erreur socket");
        return -1;
    }

    int oui = 1;
    setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, (const char *)&oui, sizeof(oui));

    /* 2. Association au port 5000 */
    memset(&addrLocal, 0, sizeof(addrLocal));
    addrLocal.sin_family = AF_INET;
    addrLocal.sin_port = htons(PORT);
    addrLocal.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(socketEcoute, (struct sockaddr *)&addrLocal, sizeof(addrLocal)) < 0) {
        perror("erreur bind");
        FERMER_SOCKET(socketEcoute);
        return -2;
    }

    /* 3. Mise en ecoute */
    if (listen(socketEcoute, 16) < 0) {
        perror("erreur listen");
        FERMER_SOCKET(socketEcoute);
        return -3;
    }

    printf("Serveur arbitre multi-parties V4 en ecoute sur le port %d...\n", PORT);

    /* Boucle principale : multiplexage via select() de toutes les parties actives */
    while (1) {
        fd_set lecture;
        FD_ZERO(&lecture);
        FD_SET(socketEcoute, &lecture);
        int maxFd = socketEcoute;

        /* Ajout du joueur actif de chaque partie en cours dans l'ensemble select() */
        for (i = 0; i < MAX_PARTIES; i++) {
            if (parties[i].active == 2) {
                int sockActif = (parties[i].tour == 1) ? parties[i].sockJ1 : parties[i].sockJ2;
                if (sockActif >= 0) {
                    FD_SET(sockActif, &lecture);
                    if (sockActif > maxFd) {
                        maxFd = sockActif;
                    }
                }
            }
        }

        if (select(maxFd + 1, &lecture, NULL, NULL, NULL) < 0) {
            perror("erreur select");
            break;
        }

        /* Nouvelle connexion client : association a une partie en attente ou creation d'une nouvelle */
        if (FD_ISSET(socketEcoute, &lecture)) {
            longueurAdresse = sizeof(addrClient);
            int sockClient = (int)accept(socketEcoute, (struct sockaddr *)&addrClient, &longueurAdresse);
            if (sockClient >= 0) {
                int placeTrouvee = 0;

                /* Recherche d'une partie en attente d'un deuxieme joueur */
                for (i = 0; i < MAX_PARTIES; i++) {
                    if (parties[i].active == 1) {
                        parties[i].sockJ2 = sockClient;
                        parties[i].active = 2;
                        parties[i].tour = 1;
                        initialiserGrillesPartie(&parties[i]);
                        send(parties[i].sockJ1, "start 1", (int)strlen("start 1") + 1, 0);
                        send(parties[i].sockJ2, "start 2", (int)strlen("start 2") + 1, 0);
                        printf("Partie %d demarree (J1 et J2 connectes).\n", i);
                        placeTrouvee = 1;
                        break;
                    }
                }

                /* Sinon creation d'une nouvelle partie en attente du Joueur 2 */
                if (!placeTrouvee) {
                    for (i = 0; i < MAX_PARTIES; i++) {
                        if (parties[i].active == 0) {
                            parties[i].sockJ1 = sockClient;
                            parties[i].sockJ2 = -1;
                            parties[i].active = 1;
                            parties[i].tour = 1;
                            printf("Nouvelle partie %d creee (en attente du Joueur 2).\n", i);
                            placeTrouvee = 1;
                            break;
                        }
                    }
                }

                if (!placeTrouvee) {
                    printf("Nombre maximum de parties simultanees atteint.\n");
                    FERMER_SOCKET(sockClient);
                }
            }
        }

        /* Traitement des coups sur chaque partie active independamment */
        for (i = 0; i < MAX_PARTIES; i++) {
            if (parties[i].active == 2) {
                int sockActif = (parties[i].tour == 1) ? parties[i].sockJ1 : parties[i].sockJ2;
                int sockAutre = (parties[i].tour == 1) ? parties[i].sockJ2 : parties[i].sockJ1;

                if (sockActif >= 0 && FD_ISSET(sockActif, &lecture)) {
                    memset(messageRecu, 0, LG_MESSAGE);
                    lus = recv(sockActif, messageRecu, LG_MESSAGE - 1, 0);

                    if (lus <= 0) {
                        printf("Deconnexion dans la partie %d -> liberation des ressources.\n", i);
                        libererPartie(&parties[i]);
                        continue;
                    }

                    int caseJouee = atoi(messageRecu);
                    int ligne = (caseJouee - 1) / TAILLE;
                    int colonne = (caseJouee - 1) % TAILLE;

                    /* Arbitrage et verification de victoire pour la partie i */
                    int resultat;
                    int aGagne = 0;
                    if (parties[i].tour == 1) {
                        resultat = tirer(&parties[i].j2.bateaux, &parties[i].j1.tirs, ligne, colonne);
                        aGagne = victoire(&parties[i].j2.bateaux, &parties[i].j1.tirs);
                    } else {
                        resultat = tirer(&parties[i].j1.bateaux, &parties[i].j2.tirs, ligne, colonne);
                        aGagne = victoire(&parties[i].j1.bateaux, &parties[i].j2.tirs);
                    }

                    if (aGagne) {
                        const char *msgVictoire = (parties[i].tour == 1) ? "1wins" : "2wins";
                        send(parties[i].sockJ1, msgVictoire, (int)strlen(msgVictoire) + 1, 0);
                        send(parties[i].sockJ2, msgVictoire, (int)strlen(msgVictoire) + 1, 0);
                        printf("Partie %d terminee (%s) -> liberation des ressources.\n", i, msgVictoire);
                        libererPartie(&parties[i]);
                        continue;
                    }

                    /* Alternance des tours au sein de la partie i */
                    snprintf(messageAEnvoyer, LG_MESSAGE, "continue %d %d", caseJouee, resultat);
                    send(sockAutre, messageAEnvoyer, (int)strlen(messageAEnvoyer) + 1, 0);
                    parties[i].tour = (parties[i].tour == 1) ? 2 : 1;
                    printf("Partie %d : %s\n", i, messageAEnvoyer);
                }
            }
        }
    }

    for (i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active != 0) {
            libererPartie(&parties[i]);
        }
    }
    FERMER_SOCKET(socketEcoute);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}