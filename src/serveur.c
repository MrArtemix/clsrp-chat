/**
 * @file    serveur.c
 * @brief   Serveur TCP parallèle de chat - PSR2102 Exercice 2.
 *
 * @details
 * Ce fichier implémente le **serveur** du système de chat client/serveur
 * spécifié dans le Cahier des Charges UVCI/PSR2102/CDC-EX2/2026-002.
 *
 * Architecture (Décisions de Conception) :
 *  - **DC-11** : Modèle de parallélisme = `fork()` par connexion
 *               (un processus fils dédié par client connecté).
 *  - **DC-12** : Anti-zombie via `sigaction(SIGCHLD)` + `waitpid(-1,NULL,WNOHANG)`
 *               avec drapeau `SA_RESTART` pour ne pas interrompre `accept()`.
 *  - **DC-13** : Transport TCP (socket `SOCK_STREAM`, fiabilité + ordre garanti).
 *  - **DC-14** : Protocole applicatif = texte brut newline-delimited.
 *  - **DC-15** : Routage Q/R via `strstr()` sur table statique de 4 entrées.
 *
 * Invariants critiques :
 *  - **BNF-12** : Le père DOIT fermer `sock_service` immédiatement après `fork()`
 *               (sinon fuite de descripteur de fichier).
 *  - **BNF-13** : Le fils DOIT fermer `sock_ecoute` immédiatement après `fork()`
 *               (sinon le `accept()` du père ne fonctionnerait plus correctement).
 *  - **BNF-14** : `SO_REUSEADDR` doit être positionné AVANT `bind()` pour éviter
 *               `EADDRINUSE` au redémarrage immédiat du serveur.
 *
 * Compilation :
 * @code
 *   gcc -Wall -Wextra -Wpedantic -std=c99 -g \
 *       -D_POSIX_C_SOURCE=200809L \
 *       -o build/serveur src/serveur.c
 * @endcode
 *
 * Test rapide via `netcat` :
 * @code
 *   ./build/serveur &
 *   nc 127.0.0.1 9090
 *   > Comment allez-vous ?
 *   < Je vais bien DIEU fait grâce
 * @endcode
 *
 * @author  Étudiant M1 CIO&BC - UVCI
 * @date    Avril 2026
 * @version 2.0 - FINAL
 * @see     CDC_Exercice2_Chat_ClientServeur_GTK.pdf
 * @see     PSR2102_27_Diagrammes.pdf (Fig. 5, Fig. C, Fig. E)
 */

/* ============================================================================
 * Macros de portabilité POSIX
 * ============================================================================
 * _POSIX_C_SOURCE=200809L expose : sigaction, SA_RESTART, strdup, strcspn,
 * snprintf, INADDR_ANY, et toutes les fonctions POSIX.1-2008 nécessaires.
 * ========================================================================= */
#define _POSIX_C_SOURCE 200809L

/* ============================================================================
 * Includes
 * ========================================================================= */
#include <stdio.h>      /**< printf, perror, fprintf                       */
#include <stdlib.h>     /**< exit, EXIT_SUCCESS, EXIT_FAILURE              */
#include <string.h>     /**< strstr, strcspn, strlen, memset               */
#include <unistd.h>     /**< fork, close, read, write, getpid              */
#include <errno.h>      /**< errno, EINTR                                  */
#include <signal.h>     /**< sigaction, SIGCHLD, SA_RESTART                */
#include <sys/types.h>  /**< pid_t, ssize_t                                */
#include <sys/socket.h> /**< socket, bind, listen, accept, setsockopt      */
#include <sys/wait.h>   /**< waitpid, WNOHANG                              */
#include <netinet/in.h> /**< struct sockaddr_in, htons, htonl, INADDR_ANY  */
#include <arpa/inet.h>  /**< inet_ntoa (logs)                              */

/* ============================================================================
 * Constantes du protocole (§ 8.1 du CDC)
 * ========================================================================= */

/**
 * @def PORT
 * @brief Port TCP d'écoute du serveur (9090, imposé par le sujet).
 */
#define PORT         9090

/**
 * @def BACKLOG
 * @brief Taille maximale de la file d'attente des connexions en attente
 *        d'`accept()` (paramètre passé à `listen()`).
 *
 * Valeur 10 conforme au CDC §8.1. Permet d'absorber jusqu'à 10 clients
 * arrivant simultanément avant que le `accept()` du père ne les traite.
 */
#define BACKLOG      10

/**
 * @def BUFFER_SIZE
 * @brief Taille (en octets) du buffer de réception des messages clients.
 *
 * 1024 octets, dimensionné largement pour les messages du chat (qui sont
 * en pratique courts). Le dernier octet est réservé pour le `'\0'` de
 * null-termination après `read()`.
 */
#define BUFFER_SIZE  1024

/* ============================================================================
 * Table des Questions/Réponses imposées (DC-15)
 * ========================================================================= */

/**
 * @struct QR
 * @brief  Couple Question/Réponse pour le routage par mots-clés (DC-15).
 *
 * Le champ `question` est utilisé comme **clé de détection** par `strstr()` :
 * tout message contenant cette sous-chaîne déclenche la `reponse` associée.
 * La table se termine par un sentinelle `{NULL, NULL}` pour permettre une
 * itération générique sans paramètre de taille.
 */
typedef struct {
    const char *question;  /**< Sous-chaîne à rechercher avec strstr().     */
    const char *reponse;   /**< Réponse exacte renvoyée au client.          */
} QR;

/**
 * @brief Table statique des 4 questions/réponses imposées par le sujet.
 *
 * Cette table est le **cœur décisionnel** du serveur (DC-15). Elle est
 * constante (non modifiable à l'exécution) et de portée fichier (`static`).
 *
 * Les clés sont des sous-chaînes : le client peut formuler sa question
 * librement (« Bonjour, comment allez-vous ? » détecte Q1).
 *
 * @note Le sentinelle `{NULL, NULL}` permet d'ajouter facilement de nouvelles
 *       entrées sans recompilation de la fonction `traiter_client()`.
 */
static const QR table_qr[] = {
    { "Comment allez-vous", "Je vais bien DIEU fait grâce"                                },
    { "Qui est le respo",   "Dr. ATTA/Dr. KOURAOGO/Dr. EDJA"                              },
    { "soutenances",        "C'est au directeur de la pédagogie d'en décider, aucune idée"},
    { "Aurevoir",           "A bientôt"                                                   },
    { NULL,                 NULL                                                          }
};

/**
 * @brief Réponse par défaut si aucune clé `table_qr[]` n'est détectée (DC-15).
 */
static const char REPONSE_DEFAUT[] = "Je n'ai pas compris votre question.";

/**
 * @brief Mot-clé déclenchant la fermeture gracieuse de la session côté fils.
 */
static const char MOT_CLE_FIN[] = "Aurevoir";

/* ============================================================================
 * Prototypes (déclarations forward - § 8.1 du CDC)
 * ========================================================================= */
static void sigchld_handler(int sig);
static void traiter_client(int sock_service);

/* ============================================================================
 * Implémentations
 * ========================================================================= */

/**
 * @brief   Gestionnaire du signal SIGCHLD - réaper anti-zombie (DC-12).
 *
 * @param[in] sig  Numéro de signal (toujours SIGCHLD ici, paramètre ignoré).
 *
 * @details
 * Ce handler est déclenché automatiquement par le noyau à chaque fois qu'un
 * processus fils se termine via `exit(0)` dans `traiter_client()`. Sans ce
 * handler, le fils reste en état **zombie** (Z dans `ps aux`) jusqu'à ce que
 * le père appelle `wait()`/`waitpid()`.
 *
 * Stratégie :
 *  - Boucle `while(waitpid(-1, NULL, WNOHANG) > 0)` qui récolte **tous**
 *    les fils terminés en attente (POST : 0 zombie garanti).
 *  - `WNOHANG` rend l'appel **non bloquant** : si aucun fils n'est terminé,
 *    `waitpid()` retourne immédiatement 0 et la boucle s'arrête.
 *  - Le pid `-1` signifie « n'importe quel fils » (équivalent `wait()` mais
 *    non bloquant grâce à WNOHANG).
 *
 * @warning Le handler doit être **async-signal-safe** : on n'utilise QUE des
 *          appels système autorisés dans un contexte de signal (waitpid OK,
 *          printf interdit). Le `(void)sig` évite un warning -Wunused-parameter.
 *
 * @see CDC §7.3 - Algorithme SIGCHLD Handler
 * @see CDC §2.4 - Risque « Processus zombies »
 */
static void sigchld_handler(int sig)
{
    (void)sig;  /* Paramètre non utilisé - évite warning -Wunused-parameter. */

    /* Récolte non bloquante de TOUS les fils terminés disponibles.
     * Conserver errno pour ne pas perturber le code interrompu. */
    int saved_errno = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0) {
        /* Boucle vide volontairement : seul l'effet de bord (récolte) compte. */
    }
    errno = saved_errno;
}

/**
 * @brief   Traitement complet d'un client par un processus fils dédié.
 *
 * @param[in] sock_service  Descripteur de la socket TCP connectée au client
 *                          (retournée par `accept()` côté père).
 *
 * @pre  `sock_service >= 0` et la socket est connectée.
 * @pre  Cette fonction est exécutée **exclusivement** par un processus fils
 *       (DC-11). Le père n'y entre jamais.
 * @post La socket est fermée et `exit(0)` termine le fils, déclenchant
 *       SIGCHLD vers le père qui le récoltera via `sigchld_handler()`.
 *
 * @details
 * Boucle de service Q/R newline-delimited (DC-14) :
 *  1. `read()` bloquant sur `sock_service` (le noyau réveille le fils
 *     dès qu'un message arrive - pas de busy-wait, écoconception §6).
 *  2. **Assainissement du buffer** (CDC §2.4 risque corruption) :
 *      - `buf[n] = '\0'` : null-termine la chaîne C.
 *      - `buf[strcspn(buf,"\n")] = '\0'` : supprime le retour à la ligne
 *        ajouté par `netcat` (sinon `strstr` échoue sur les clés sans \n).
 *  3. **Routage Q/R** (DC-15) : itération sur `table_qr[]`, premier match
 *     `strstr()` retient la réponse. Sinon -> `REPONSE_DEFAUT`.
 *  4. `write()` de la réponse vers le client.
 *  5. Si le message contenait « Aurevoir » -> sortie de la boucle (fin
 *     gracieuse de session).
 *
 * @note Le processus fils ne contient PAS de boucle persistante après
 *       sortie : `exit(0)` immédiat (écoconception §6, processus à durée
 *       de vie minimale, CPU libéré dès la réponse).
 *
 * @see CDC §7.2 - Algorithme traiter_client()
 * @see CDC §4.2 - Détail fonctionnel
 * @see Diagramme Fig. C (PSR2102_27_Diagrammes.pdf)
 */
static void traiter_client(int sock_service)
{
    char buf[BUFFER_SIZE];

    /* Boucle de service tant que le client envoie des messages. */
    for (;;) {
        /* --- 1) Lecture bloquante d'un message client (DC-14) ---------- */
        ssize_t n = read(sock_service, buf, BUFFER_SIZE - 1);
        if (n == 0) {
            /* Déconnexion propre du client (FIN TCP reçu). */
            break;
        }
        if (n < 0) {
            perror("[fils] read");
            break;
        }

        /* --- 2) Assainissement systématique du buffer ----------------- */
        buf[n] = '\0';                      /* Null-termine la chaîne C.        */
        buf[strcspn(buf, "\r\n")] = '\0';   /* Supprime CR/LF (netcat, telnet). */

        /* Log diagnostique côté serveur (utile pour debug & soutenance). */
        printf("[fils %d] reçu  : \"%s\"\n", (int)getpid(), buf);
        fflush(stdout);

        /* --- 3) Routage Q/R par strstr() sur table statique (DC-15) --- */
        const char *reponse = REPONSE_DEFAUT;
        for (int i = 0; table_qr[i].question != NULL; ++i) {
            if (strstr(buf, table_qr[i].question) != NULL) {
                reponse = table_qr[i].reponse;
                break;
            }
        }

        /* --- 4) Envoi de la réponse au client (DC-14) ----------------- */
        size_t reponse_len = strlen(reponse);
        ssize_t nw = write(sock_service, reponse, reponse_len);
        if (nw < 0) {
            perror("[fils] write");
            break;
        }

        /* Log diagnostique côté serveur. */
        printf("[fils %d] envoi : \"%s\"\n", (int)getpid(), reponse);
        fflush(stdout);

        /* --- 5) Détection « Aurevoir » -> fin gracieuse de session ---- */
        if (strstr(buf, MOT_CLE_FIN) != NULL) {
            break;
        }
    }

    /* Fermeture propre de la socket service (BNF) puis sortie immédiate. */
    close(sock_service);
    printf("[fils %d] session terminée - exit(0)\n", (int)getpid());
    fflush(stdout);
    exit(EXIT_SUCCESS);
}

/**
 * @brief   Point d'entrée du serveur - boucle principale du processus père.
 *
 * @return  EXIT_SUCCESS en cas de fermeture propre, EXIT_FAILURE sur erreur fatale.
 *
 * @details
 * Séquence d'initialisation (CDC §7.1) :
 *  1. `socket(AF_INET, SOCK_STREAM, 0)` - création socket TCP IPv4 (DC-13).
 *  2. `setsockopt(SO_REUSEADDR=1)` AVANT `bind()` - évite EADDRINUSE (BNF-14).
 *  3. `bind(INADDR_ANY:9090)` - attache la socket au port 9090 sur toutes
 *     les interfaces (incl. 127.0.0.1).
 *  4. `listen(BACKLOG=10)` - passe en mode passif/écoute.
 *  5. `sigaction(SIGCHLD, handler, SA_RESTART)` - installe le réaper
 *     anti-zombie (DC-12) avec SA_RESTART pour que `accept()` reprenne
 *     automatiquement après l'interruption par SIGCHLD.
 *
 * Boucle infinie d'acceptation :
 *  - `accept()` bloquant - 0% CPU au repos (écoconception §6).
 *  - Si `accept() < 0` et `errno == EINTR` (rare grâce à SA_RESTART) -> retry.
 *  - `fork()` (DC-11) :
 *      * **Père** : `close(sock_service)` (BNF-12 - critique pour éviter
 *                   une fuite de descripteur de fichier) -> retour à `accept()`.
 *      * **Fils** : `close(sock_ecoute)` (BNF-13 - sinon le `accept()` du
 *                   père ne fonctionnerait plus) -> `traiter_client()` ->
 *                   `exit(0)` qui déclenche SIGCHLD vers le père.
 *
 * @note Le serveur tourne « pour toujours » jusqu'à interruption externe
 *       (SIGINT/Ctrl+C). Aucune fermeture explicite de `sock_ecoute` n'est
 *       prévue dans la boucle normale - c'est le rôle de l'OS au moment
 *       de la terminaison du processus.
 *
 * @see CDC §7.1 - Boucle principale serveur
 * @see CDC §3.2 - Architecture système globale
 * @see Diagramme Fig. 5 (PSR2102_27_Diagrammes.pdf)
 */
int main(void)
{
    int sock_ecoute;                     /* Socket d'écoute (père).             */
    int sock_service;                    /* Socket connectée (par accept()).    */
    struct sockaddr_in addr_serveur;     /* Adresse locale d'écoute.            */
    struct sockaddr_in addr_client;      /* Adresse du client connecté.         */
    socklen_t addr_client_len;           /* Taille de la struct sockaddr_in.    */
    struct sigaction sa;                 /* Configuration du handler SIGCHLD.   */
    int reuse = 1;                       /* Valeur SO_REUSEADDR (1 = activé).   */
    pid_t pid;                           /* PID retourné par fork().            */

    printf("[serveur] PSR2102 Chat (UVCI) : demarrage...\n");
    fflush(stdout);

    /* ====================================================================
     * 1) Création de la socket TCP IPv4 (DC-13)
     * ================================================================== */
    sock_ecoute = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_ecoute < 0) {
        perror("[serveur] socket");
        exit(EXIT_FAILURE);
    }

    /* ====================================================================
     * 2) SO_REUSEADDR AVANT bind() - évite EADDRINUSE au redémarrage (BNF-14)
     * ================================================================== */
    if (setsockopt(sock_ecoute, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof(reuse)) < 0) {
        perror("[serveur] setsockopt(SO_REUSEADDR)");
        close(sock_ecoute);
        exit(EXIT_FAILURE);
    }

    /* ====================================================================
     * 3) Liaison de la socket au port 9090 sur toutes les interfaces
     * ================================================================== */
    memset(&addr_serveur, 0, sizeof(addr_serveur));
    addr_serveur.sin_family      = AF_INET;
    addr_serveur.sin_addr.s_addr = htonl(INADDR_ANY);
    addr_serveur.sin_port        = htons(PORT);

    if (bind(sock_ecoute, (struct sockaddr *)&addr_serveur,
             sizeof(addr_serveur)) < 0) {
        perror("[serveur] bind");
        close(sock_ecoute);
        exit(EXIT_FAILURE);
    }

    /* ====================================================================
     * 4) Passage en mode écoute passive (BACKLOG = 10)
     * ================================================================== */
    if (listen(sock_ecoute, BACKLOG) < 0) {
        perror("[serveur] listen");
        close(sock_ecoute);
        exit(EXIT_FAILURE);
    }

    /* ====================================================================
     * 5) Installation du handler SIGCHLD avec SA_RESTART (DC-12)
     * ================================================================== */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;  /* SA_RESTART : accept() reprend
                                                 SA_NOCLDSTOP : ignorer STOP   */
    if (sigaction(SIGCHLD, &sa, NULL) < 0) {
        perror("[serveur] sigaction(SIGCHLD)");
        close(sock_ecoute);
        exit(EXIT_FAILURE);
    }

    printf("[serveur] En écoute sur 0.0.0.0:%d (BACKLOG=%d)\n", PORT, BACKLOG);
    printf("[serveur] PID père = %d - En attente de connexions…\n", (int)getpid());
    fflush(stdout);

    /* ====================================================================
     * 6) Boucle infinie d'acceptation des connexions clients
     * ================================================================== */
    for (;;) {
        addr_client_len = sizeof(addr_client);
        sock_service = accept(sock_ecoute,
                              (struct sockaddr *)&addr_client,
                              &addr_client_len);

        if (sock_service < 0) {
            /* SA_RESTART devrait éviter EINTR, mais on protège quand même. */
            if (errno == EINTR) {
                continue;
            }
            perror("[serveur] accept");
            continue;  /* Erreur transitoire, on reste en service. */
        }

        printf("[serveur] Connexion acceptée depuis %s:%d (sock=%d)\n",
               inet_ntoa(addr_client.sin_addr),
               (int)ntohs(addr_client.sin_port),
               sock_service);
        fflush(stdout);

        /* --- fork() : un fils par connexion (DC-11) ------------------ */
        pid = fork();
        if (pid < 0) {
            perror("[serveur] fork");
            close(sock_service);
            continue;
        }

        if (pid > 0) {
            /* ========== PROCESSUS PÈRE ============================== */
            /* BNF-12 : fermeture immédiate de sock_service côté père. */
            close(sock_service);
            /* Retour à accept() pour la prochaine connexion. */
        } else {
            /* ========== PROCESSUS FILS ============================== */
            /* BNF-13 : fermeture immédiate de sock_ecoute côté fils. */
            close(sock_ecoute);
            traiter_client(sock_service);
            /* traiter_client() ne retourne jamais (exit(0) à la fin). */
        }
    }

    /* Code mort - atteint uniquement si la boucle accept est cassée. */
    close(sock_ecoute);
    return EXIT_SUCCESS;
}
