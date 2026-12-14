## SAE S3 - Sockets
**Membres du groupe :**
- TALBI Marouan TP.D (propriétaire du GitHub)
- GAUGAIN Mathys TP.B
- PAEPE Théo TP.A
- LECLERC Arthur TP.B
---

## Lancement des versions
**Prérequis :**
- Posséder le compilateur `gcc`.
- Posséder un OS Windows ou une VM Windows. (Linux compatible à partir de la V3)

**Compilation :**
Pour compiler les différentes versions du projet, exécutez, dans le dossier de la version que vous souhaitez compiler, la commande suivante :

```c
gcc leProgamme.c ../logique/logique.c -o nomExecutable.exe (-lws2_32 pour Windows)
```

**Lancement du projet :**
- Les versions V0 et V1 ne nécessitent pas d'autres joueurs pour fonctionner. Vous pouvez utiliser votre adresse locale (127.0.0.1) pour lancer le programme client.
- Pour les versions de la V2 à la V4, il est nécessaire d'utiliser l'adresse du réseau sur lequel vous êtes connécté pour que les clients puissent se connecter à votre serveur.

Pour lancer une partie. Exécutez d'abord le serveur :
```c
./nomDuServeur.exe
```
Puis chaque utilisateur exécute le programme client :
```c
./nomProgrammeClient.exe
```

## Détails des différentes versions 
**V0 :**
- Le client voit la grille de ses tirs.

**V1 :**
- Le client a sa propre grille de bateaux (généré automatiquement).
- Le serveur joue contre lui.

**V2 :**
- Le serveur sert maintenant d'intermédiaire.
- Deux joueurs jouent l'un contre l'autre.

**V3 :**
- La partie peut maintenant être visionnée par d'autres clients connectés

**V4 :**
- Le serveur peut gérer plusieurs parties en simultanées


