PSR2102 - Chat Client/Serveur Parallèle GTK+ {#mainpage}
=============================================

> **Université Virtuelle de Côte d'Ivoire (UVCI)** - M1 CIO&BC
> Module PSR2102 Programmation Systeme et Reseau, Avril 2026
> Encadrement : Dr. ATTA Amanvon Ferdinand

---

# 1. Présentation générale

## 1.1 Description du projet

**PSR2102 - Chat Client/Serveur Parallèle GTK+** est un système de chat en temps
réel sur TCP, composé de deux programmes C indépendants communiquant via le
loopback `127.0.0.1:9090` :

- Un **serveur parallèle** POSIX pur (`serveur.c`) qui accepte des connexions
  concurrentes en créant un processus fils par client (`fork-per-connection`)
  avec récolte anti-zombie via `sigaction(SIGCHLD)` et `waitpid(WNOHANG)`.
- Un **client graphique GTK+2.0** (`client_gtk.c`) doté d'une interface
  alignée sur la charte colorimétrique UVCI et conforme aux directives
  d'accessibilité **WCAG 2.1 AA**.

## 1.2 Objectifs

1. **Démontrer la maîtrise** des 3 piliers PSR2102 : processus (Leçon 2),
   signaux (Leçon 4), sockets TCP (Leçon 6).
2. **Livrer un code de qualité industrielle** : 0 warning à la compilation,
   0 zombie à l'exécution, 0 fuite de descripteur, tests automatisés.
3. **Respecter strictement le CDC UVCI** (décisions DC-11..DC-16, besoins
   fonctionnels BF-01..BF-13, besoins non-fonctionnels BNF-01..BNF-15).
4. **Fournir une expérience utilisateur** de niveau professionnel inspirée
   des messageries modernes (Slack/WhatsApp) dans les contraintes GTK+2.0.

## 1.3 Cas d'usage

| Cas d'usage                          | Acteur                | Description |
|--------------------------------------|-----------------------|-------------|
| Poser une question préconfigurée     | Étudiant UVCI         | Clic sur l'un des 4 boutons Q/R imposés |
| Saisir une question libre            | Étudiant UVCI         | Saisie texte dans `GtkEntry` + Entrée   |
| Fermer la session proprement         | Étudiant UVCI         | Bouton « Quitter » envoie `Aurevoir`    |
| Tester le serveur sans GUI           | Correcteur / CI       | `nc 127.0.0.1 9090` puis texte libre    |
| Vérifier l'absence de zombies        | Correcteur            | `ps aux \| awk '$8 ~ /Z/'` après stress |
| Stress multi-client                  | Correcteur / CI       | N clients simultanés via `nc &` forks   |

## 1.4 Public cible

| Public           | Usage attendu                                                      |
|------------------|--------------------------------------------------------------------|
| **Développeur C**| Lecture du code source, extension de la table Q/R, debug GDB       |
| **Architecte**   | Évaluation des choix `fork()` vs threads, analyse résilience       |
| **DevOps**       | Build Docker, déploiement, monitoring, CI/CD                        |
| **Auditeur**     | Vérification conformité CDC, sécurité, qualité de code              |
| **Enseignant**   | Évaluation de la conformité aux lectures pédagogiques PSR2102       |
| **Étudiant**     | Exemple de référence pour serveurs parallèles POSIX                 |

---

# 2. Architecture globale

## 2.1 Description des composants

Le système est un **monolithe distribué** : deux binaires autonomes exécutés
sur la même machine (loopback) communiquent via un socket TCP. Il n'y a ni
base de données, ni cache, ni message broker.

| Composant           | Rôle                                                       | Fichier               |
|---------------------|------------------------------------------------------------|-----------------------|
| **Serveur père**    | Accepte les connexions, forke un fils par client            | `src/serveur.c::main` |
| **Serveur fils**    | Traite un client unique jusqu'à sa déconnexion              | `src/serveur.c::traiter_client` |
| **Reaper SIGCHLD**  | Récolte les fils terminés en mode non bloquant              | `src/serveur.c::sigchld_handler` |
| **Client GTK+**     | Interface utilisateur graphique                             | `src/client_gtk.c`    |
| **Pipeline I/O**    | Envoi/réception synchrone côté client                        | `src/client_gtk.c::envoyer_message` |
| **Affichage taggé** | Insertion colorée dans `GtkTextBuffer`                      | `src/client_gtk.c::append_text` |
| **Table Q/R**       | Routage statique des réponses imposées                      | `src/serveur.c::table_qr[]` |

## 2.2 Flux de données

```mermaid
flowchart LR
    U[Utilisateur] -->|clic bouton Q/R| C[Client GTK+]
    C -->|write msg\\n| S[(Serveur Père)]
    S -->|fork per connection| F[Serveur Fils]
    F -->|strstr table_qr| R[Table Q/R statique]
    R -->|réponse| F
    F -->|write reponse| C
    C -->|append_text tag| U
    F -.->|exit 0| RE[sigchld_handler]
    RE -.->|waitpid WNOHANG| S
```

## 2.3 Interaction entre processus

Les interactions sont **strictement TCP** entre client et serveur, et
**signaux UNIX** entre père et fils (côté serveur).

- **Client ↔ Serveur père** : `connect()` / `accept()` (3-way handshake TCP).
- **Serveur père -> Serveur fils** : création par `fork()` (héritage FD, signaux).
- **Serveur fils -> Serveur père** : `exit(0)` -> `SIGCHLD` -> `sigchld_handler`.
- **Client ↔ Serveur fils** : lectures/écritures sur `sock_service` hérité.

---

# 3. Vues architecturales (modèle C4)

Le modèle **C4 (Context, Container, Component, Code)** de Simon Brown est
utilisé pour présenter trois niveaux d'abstraction progressive.

## 3.1 Vue Contexte (Niveau 1)

Situe le système dans son environnement et identifie les acteurs externes.

```mermaid
flowchart TB
    subgraph ENV["Environnement utilisateur UVCI"]
        U[Étudiant M1 CIO&BC]
        A[Auditeur / Correcteur]
    end

    subgraph SYS["PSR2102 Chat System"]
        APP[Système de chat GTK+ / TCP]
    end

    subgraph OS["Environnement système"]
        K[Noyau Linux/macOS]
        X[Serveur d'affichage X11/Quartz]
        NC[Outils réseau netcat/telnet]
    end

    U -->|interagit via clavier/souris| APP
    A -->|teste via CLI| NC
    NC -->|TCP :9090| APP
    APP -->|sockets/signaux/fork| K
    APP -->|rendu graphique| X
```

**Acteurs externes** :

- **Étudiant / Utilisateur final** : interagit avec le client GTK+ pour
  poser des questions et lire les réponses.
- **Auditeur / Correcteur** : utilise `netcat` ou `telnet` pour tester le
  serveur sans dépendance GUI.
- **Noyau OS** : fournit les primitives `fork`, `sigaction`, `socket`, etc.
- **Serveur d'affichage X11/Quartz** : rend la fenêtre GTK+ sur l'écran.

## 3.2 Vue Conteneur (Niveau 2)

Décompose le système en conteneurs (unités déployables).

```mermaid
flowchart LR
    subgraph HOST["Machine locale (127.0.0.1)"]
        direction LR

        subgraph C1["Container : Client GTK+"]
            CLI["build/client_gtk<br/>Binaire ELF/Mach-O<br/>libgtk2.0-0 + libc"]
        end

        subgraph C2["Container : Serveur TCP"]
            SRV["build/serveur<br/>Binaire ELF/Mach-O<br/>libc POSIX pur"]
        end

        CLI <-->|TCP 9090<br/>texte newline-delimited| SRV
    end

    FS[(Filesystem : src/, build/, docs/)]
    FS -.->|compile time| CLI
    FS -.->|compile time| SRV
```

**Conteneurs** :

- **`build/serveur`** - exécutable POSIX, aucune dépendance externe au runtime.
  Taille ≈ 10 KiB. Dépend uniquement de la libc.
- **`build/client_gtk`** - exécutable lié dynamiquement à `libgtk-2.0`,
  `libgdk-2.0`, `libglib-2.0`, `libpango`, `libcairo`. Taille ≈ 28 KiB.
- **Filesystem projet** : sources (`src/`), binaires (`build/`), documentation
  (`docs/`), tests (`tests/`), conteneurisation (`docker/`).

## 3.3 Vue Composant (Niveau 3)

Décompose chaque conteneur en modules internes.

### 3.3.1 Composants du serveur (`serveur.c`)

```mermaid
flowchart TB
    subgraph SRV["build/serveur"]
        MAIN[main<br/>Point d'entrée<br/>socket/bind/listen/accept]
        SIG[sigchld_handler<br/>Récolte anti-zombie<br/>waitpid WNOHANG]
        TRT[traiter_client<br/>Boucle read/write<br/>Exécuté par fils]
        TABLE[table_qr<br/>Table Q/R statique<br/>4 entrées + sentinelle]
    end

    MAIN -->|installe via sigaction| SIG
    MAIN -->|fork puis appelle| TRT
    TRT -->|itère avec strstr| TABLE
    SIG -.->|SIGCHLD après exit fils| MAIN
```

### 3.3.2 Composants du client (`client_gtk.c`)

```mermaid
flowchart TB
    subgraph CLI["build/client_gtk"]
        M[main<br/>Init GTK + TCP]
        UI[build_ui<br/>Construction widgets]
        CN[connect_to_server<br/>socket/connect TCP]
        EM[envoyer_message<br/>Pipeline write/read]
        AT[append_text<br/>Insert taggé GtkTextBuffer]
        US[update_status<br/>Indicateur Connecté/Déconnecté]
        CB[Callbacks Q/R<br/>cb_question1..3<br/>cb_aurevoir/envoyer/quitter]
    end

    M --> UI
    M --> CN
    UI --> CB
    CB --> EM
    EM --> AT
    EM --> US
    CN -.-> US
```

---

# 4. Diagrammes techniques

## 4.1 Diagramme de séquence - Session complète

Cette séquence couvre un scénario nominal : démarrage, connexion, échange
Q/R, déconnexion gracieuse.

```mermaid
sequenceDiagram
    autonumber
    actor U as Utilisateur
    participant C as Client GTK+
    participant P as Serveur Père
    participant F as Serveur Fils
    participant K as Noyau (SIGCHLD)

    Note over P: Phase 1 - Initialisation
    P->>P: socket(AF_INET, SOCK_STREAM)
    P->>P: setsockopt(SO_REUSEADDR)
    P->>P: bind + listen(BACKLOG=10)
    P->>P: sigaction(SIGCHLD, SA_RESTART)
    P->>P: accept() [BLOCK]

    Note over C,P: Phase 2 - Connexion TCP
    U->>C: lance ./client_gtk
    C->>C: gtk_init + build_ui
    C->>P: socket() + connect(127.0.0.1:9090)
    P->>P: accept() retourne sock_service
    P->>F: fork()
    P->>P: close(sock_service) [BNF-12]
    F->>F: close(sock_ecoute) [BNF-13]
    P->>P: accept() [reprend BLOCK]

    Note over C,F: Phase 3 - Échanges Q/R
    U->>C: clic bouton Q1
    C->>C: append_text Vous : Comment allez-vous ?
    C->>F: write "Comment allez-vous ?"
    F->>F: read (déblocage)
    F->>F: buf[n]=0; strcspn
    F->>F: strstr(buf, "Comment allez-vous")
    F->>C: write "Je vais bien DIEU fait grâce"
    C->>C: append_text Serveur : Je vais bien...

    Note over C,F: Phase 4 - Fermeture gracieuse
    U->>C: clic Aurevoir
    C->>F: write "Aurevoir"
    F->>C: write "A bientôt"
    F->>F: close(sock_service)
    F->>K: exit(0)
    K->>P: SIGCHLD
    P->>P: sigchld_handler
    P->>P: waitpid(-1, NULL, WNOHANG)
    C->>C: close(g_sock)
    C->>C: gtk_main_quit
```

## 4.2 Diagramme de classes / structures

Bien que le code soit écrit en C procédural, la modélisation UML de la
structure `QR` et des modules clarifie les responsabilités.

```mermaid
classDiagram
    class QR {
        +const char* question
        +const char* reponse
    }

    class ServeurModule {
        -int sock_ecoute
        -int sock_service
        -pid_t pid_fils
        +main() int
        +sigchld_handler(int sig) void
        +traiter_client(int sock) void
    }

    class ClientGTKModule {
        -int g_sock
        -GtkWidget* g_text_view
        -GtkTextBuffer* g_buffer
        -GtkWidget* g_entry
        -GtkWidget* g_status_label
        -unsigned int g_msg_count
        +main(argc, argv) int
        +build_ui() GtkWidget*
        +connect_to_server() int
        +envoyer_message(msg) void
        +append_text(prefix, msg, tag) void
        +update_status(connected) void
        +cb_question1..3(btn, ud) void
        +cb_aurevoir(btn, ud) void
        +cb_envoyer(btn, ud) void
        +cb_quitter(btn, ud) void
    }

    class TableQR {
        <<static>>
        +table_qr[] QR
    }

    ServeurModule "1" --> "*" QR : utilise
    TableQR "1" --> "1..*" QR : contient
    ServeurModule ..> TableQR : consulte via strstr
    ClientGTKModule ..> ServeurModule : dialogue TCP
```

## 4.3 Diagramme de flux de données (DFD)

```mermaid
flowchart LR
    U([Utilisateur]) -->|texte brut| E[GtkEntry]
    CB[Boutons Q/R] -->|libellé constant| EM
    E -->|texte saisi| EM[envoyer_message]
    EM -->|write socket| N((Socket TCP))
    N -->|read socket| F[traiter_client]
    F -->|strstr| TQ[(table_qr)]
    TQ -->|reponse const| F
    F -->|write socket| N
    N -->|read socket| EM
    EM -->|append_text tag| TV[GtkTextView]
    TV -->|rendu Pango| U
```

## 4.4 Diagramme d'états - Session fils

```mermaid
stateDiagram-v2
    [*] --> Créé : fork from père
    Créé --> PrêtLecture : close(sock_ecoute)
    PrêtLecture --> EnLecture : read() [BLOCK]
    EnLecture --> Traitement : n > 0
    EnLecture --> Déconnecté : n <= 0
    Traitement --> Envoi : strstr match
    Traitement --> Envoi : default response
    Envoi --> PrêtLecture : msg != Aurevoir
    Envoi --> Fermeture : msg == Aurevoir
    Déconnecté --> Fermeture
    Fermeture --> Zombie : exit 0
    Zombie --> [*] : waitpid récolte
```

---

# 5. Documentation du code (format Doxygen)

Tous les éléments publics et statiques sont documentés selon la convention
Doxygen/Javadoc. Voici des extraits réels tirés du code source.

## 5.1 Documentation d'un fichier

```c
/**
 * @file    serveur.c
 * @brief   Serveur TCP parallèle de chat - PSR2102 Exercice 2.
 *
 * @details
 * Architecture (Décisions de Conception) :
 *  - DC-11 : Modèle de parallélisme = fork() par connexion
 *  - DC-12 : Anti-zombie via sigaction(SIGCHLD) + waitpid(-1,NULL,WNOHANG)
 *  - DC-13 : Transport TCP (SOCK_STREAM)
 *  - DC-14 : Protocole applicatif = texte brut newline-delimited
 *  - DC-15 : Routage Q/R via strstr() sur table statique de 4 entrées
 *
 * @author  Étudiant M1 CIO&BC - UVCI
 * @date    Avril 2026
 * @version 2.0 - FINAL
 * @see     CDC_Exercice2_Chat_ClientServeur_GTK.pdf
 */
```

## 5.2 Documentation d'une structure

```c
/**
 * @struct QR
 * @brief  Couple Question/Réponse pour le routage par mots-clés (DC-15).
 *
 * Le champ `question` est utilisé comme clé de détection par strstr().
 * La table se termine par un sentinelle {NULL, NULL}.
 */
typedef struct {
    const char *question;  /**< Sous-chaîne à rechercher.      */
    const char *reponse;   /**< Réponse exacte renvoyée.       */
} QR;
```

## 5.3 Documentation d'une fonction (statique)

```c
/**
 * @brief   Gestionnaire du signal SIGCHLD - réaper anti-zombie (DC-12).
 *
 * @param[in] sig  Numéro de signal (toujours SIGCHLD ici, ignoré).
 *
 * @details
 * Boucle `while(waitpid(-1, NULL, WNOHANG) > 0)` qui récolte
 * tous les fils terminés en attente (POST : 0 zombie garanti).
 *
 * @warning Le handler est async-signal-safe (préserve errno,
 *          n'appelle que waitpid()).
 *
 * @see CDC §7.3 - Algorithme SIGCHLD Handler
 */
static void sigchld_handler(int sig);
```

## 5.4 Documentation d'une fonction avec pipeline

```c
/**
 * @brief   Pipeline complet d'envoi d'un message au serveur + lecture réponse.
 *
 * @param[in] msg  Message texte à envoyer (non NULL, < BUFFER_SIZE).
 *
 * @details
 * Implémente l'algorithme CDC §7.4 :
 *  1. Vérification de la connexion (g_sock >= 0)
 *  2. Feedback immédiat : affiche "Vous : msg" AVANT l'écriture
 *  3. write() vers la socket
 *  4. read() bloquant pour la réponse
 *  5. Affichage "Serveur : reponse" (tag vert)
 *  6. Si "Aurevoir" -> close + gtk_main_quit()
 *
 * @note Architecture synchrone acceptable pour ce TP (CDC §2.4).
 *
 * @see envoyer_message
 * @see CDC §7.4
 */
static void envoyer_message(const char *msg);
```

## 5.5 Tags Doxygen utilisés

| Tag            | Usage                                                      |
|----------------|------------------------------------------------------------|
| `@file`        | Documentation au niveau fichier                            |
| `@brief`       | Résumé court (une ligne)                                   |
| `@details`     | Description détaillée                                       |
| `@param[in]`   | Paramètre d'entrée                                          |
| `@param[out]`  | Paramètre de sortie                                         |
| `@return`      | Valeur de retour                                            |
| `@pre`         | Précondition                                                |
| `@post`        | Postcondition                                               |
| `@note`        | Note importante                                             |
| `@warning`     | Avertissement (sécurité, limite)                            |
| `@see`         | Référence croisée (fichier, fonction, CDC)                  |
| `@ref`         | Lien hypertexte vers un symbole                             |
| `@image html`  | Inclusion d'une image dans la sortie HTML                   |

---

# 6. Structure du projet

```
PSR2102_Ex2_Chat_GTK/
├── src/                              # Code source C
│   ├── serveur.c                     #   - Serveur TCP parallèle (450 L)
│   └── client_gtk.c                  #   - Client graphique GTK+2 (829 L)
│
├── build/                            # Binaires compilés (généré par make)
│   ├── serveur                       #   - ELF/Mach-O ~10 KiB
│   └── client_gtk                    #   - ELF/Mach-O ~28 KiB
│
├── tests/                            # Scripts d'intégration Bash
│   ├── test_qr.sh                    #   - Tests des 4 Q/R + défaut (T-02..T-06)
│   ├── test_zombies.sh               #   - Vérification 0 zombie (T-07)
│   └── test_multiclient.sh           #   - Multi-client simultané (T-08)
│
├── docker/                           # Conteneurisation Ubuntu 22.04
│   ├── Dockerfile                    #   - Image de build + runtime
│   ├── docker-compose.yml            #   - Orchestration dev + serveur
│   └── README.md                     #   - Guide X11/XQuartz
│
├── docs/                             # Documentation Doxygen
│   ├── Doxyfile                      #   - Configuration Doxygen
│   ├── mainpage.md                   #   - Ce fichier (mainpage)
│   ├── screenshot.png                #   - Capture interface (session remplie)
│   ├── screenshot_empty.png          #   - Capture interface (vue initiale)
│   └── html/                         #   - Sortie générée par Doxygen
│       ├── index.html                #     -> page d'accueil
│       ├── serveur_8c.html           #     -> doc serveur.c
│       ├── client__gtk_8c.html       #     -> doc client_gtk.c
│       └── ...                       #     -> 19 pages + 30 graphes dot
│
├── Makefile                          # Orchestration build/test/docs/clean
├── README.md                         # README production-ready
├── .gitignore                        # Exclusions git
├── CDC_Exercice2_Chat_ClientServeur_GTK.pdf     # Cahier des charges (29 p)
└── PSR2102_27_Diagrammes.pdf                     # Diagrammes de conception (25 p)
```

## 6.1 Explication des dossiers

| Dossier    | Rôle                                                              |
|------------|-------------------------------------------------------------------|
| `src/`     | **Unique** emplacement des sources C. Deux fichiers, zéro header. |
| `build/`   | Artefacts de compilation. Jamais commité (`.gitignore`).          |
| `tests/`   | Scripts shell d'intégration. Invoqués par `make test`.            |
| `docker/`  | Conteneurisation reproductible Ubuntu 22.04 LTS.                  |
| `docs/`    | Doxyfile, mainpage, screenshots, sortie HTML générée.             |

---

# 7. Installation et build

## 7.1 Dépendances

| Dépendance         | Version min | Rôle                                 |
|--------------------|-------------|--------------------------------------|
| GCC ou Clang       | 9.3.0       | Compilation                          |
| GNU Make           | 4.2         | Orchestration                        |
| pkg-config         | 0.29        | Flags GTK+                           |
| libgtk2.0-dev      | 2.24.x      | Headers + libs GTK+                  |
| netcat-openbsd     | 1.x         | Tests d'intégration                  |
| doxygen (opt.)     | 1.8.17      | Génération de la doc                 |
| graphviz (opt.)    | 2.40        | Call graphs Doxygen                  |

## 7.2 Installation des dépendances

### Ubuntu 20.04 / 22.04 LTS

```bash
sudo apt update
sudo apt install -y gcc make pkg-config libgtk2.0-dev netcat-openbsd procps
sudo apt install -y doxygen graphviz   # optionnel
```

### macOS (Homebrew)

```bash
brew install gtk+ pkg-config
brew install doxygen graphviz           # optionnel
```

### Docker (reproductibilité garantie)

```bash
docker compose -f docker/docker-compose.yml build
```

## 7.3 Compilation

```bash
make all                # compile serveur + client
make serveur            # serveur uniquement
make client             # client uniquement
make release            # build -O2 -DNDEBUG
make clean              # nettoie build/
```

## 7.4 Vérification du build

```bash
gcc --version                     # >= 9.3.0
pkg-config --modversion gtk+-2.0  # 2.24.x
ls -la build/                     # serveur + client_gtk présents
```

## 7.5 Génération de la documentation

```bash
make docs                 # génère docs/html/index.html
open docs/html/index.html # macOS
xdg-open docs/html/index.html  # Linux
```

---

# 8. Utilisation

## 8.1 Exemple nominal - Client GTK+

```bash
./build/serveur &          # démarre en arrière-plan
./build/client_gtk         # ouvre la fenêtre graphique
```

Dans la fenêtre :

1. **Clic sur Q1** « Comment allez-vous ? »
   -> Affichage bleu : `Vous : Comment allez-vous ?`
   -> Affichage vert : `Serveur : Je vais bien DIEU fait grâce`
2. **Saisie libre** : `Bonjour` + Entrée
   -> `Vous : Bonjour`
   -> `Serveur : Je n'ai pas compris votre question.`
3. **Clic sur « Quitter »**
   -> Envoie `Aurevoir` -> reçoit `A bientôt` -> ferme proprement

@image html screenshot.png "Interface GTK+2 du client - session complète avec 10 messages" width=600

## 8.2 Exemple CLI - Test via netcat

```bash
./build/serveur &
nc 127.0.0.1 9090

> Comment allez-vous ?
< Je vais bien DIEU fait grâce
> Qui est le respo du master ?
< Dr. ATTA/Dr. KOURAOGO/Dr. EDJA
> Les soutenances ?
< C'est au directeur de la pédagogie d'en décider, aucune idée
> Aurevoir
< A bientôt
[connexion fermée par le serveur]
```

## 8.3 Stress test - Multi-client

```bash
./build/serveur &
for i in $(seq 1 10); do
    (printf 'Comment allez-vous ?\nAurevoir\n'; sleep 0.3) \
        | nc 127.0.0.1 9090 &
done
wait
# Vérification : 0 zombie attendu
ps aux | awk '$8 ~ /Z/'
```

---

# 9. API - Protocole applicatif (DC-14)

Le protocole est **texte brut ligne-délimité** sur TCP. Aucune couche HTTP,
JSON ou gRPC. Le serveur n'expose **aucun endpoint REST**.

## 9.1 Format

- Requête client : `<texte UTF-8>\n`
- Réponse serveur : `<texte UTF-8>` (pas de `\n` terminal)
- Taille max : 1023 octets utiles + 1 octet `\0`
- Transport : TCP `SOCK_STREAM` sur port 9090

## 9.2 Endpoints (entrées de la table Q/R)

| Clé `strstr`          | Réponse retournée                                                  | Close after ? |
|-----------------------|--------------------------------------------------------------------|---------------|
| `Comment allez-vous`  | `Je vais bien DIEU fait grâce`                                     | Non           |
| `Qui est le respo`    | `Dr. ATTA/Dr. KOURAOGO/Dr. EDJA`                                   | Non           |
| `soutenances`         | `C'est au directeur de la pédagogie d'en décider, aucune idée`     | Non           |
| `Aurevoir`            | `A bientôt`                                                        | **Oui**       |
| *(no match)*          | `Je n'ai pas compris votre question.`                              | Non           |

## 9.3 Exemple de session « JSON-like » (trace annotée)

Le protocole n'est pas JSON, mais voici la trace d'une session sous forme
d'événements structurés à titre illustratif :

```json
{
  "session_id": "2026-04-09T22:42:46Z",
  "peer": "127.0.0.1:54594",
  "events": [
    { "t": 0,    "dir": "client->server", "msg": "Comment allez-vous ?" },
    { "t": 2,    "dir": "server->client", "msg": "Je vais bien DIEU fait grâce" },
    { "t": 120,  "dir": "client->server", "msg": "Qui est le respo du master ?" },
    { "t": 122,  "dir": "server->client", "msg": "Dr. ATTA/Dr. KOURAOGO/Dr. EDJA" },
    { "t": 480,  "dir": "client->server", "msg": "Aurevoir" },
    { "t": 482,  "dir": "server->client", "msg": "A bientôt" },
    { "t": 483,  "event": "tcp_close", "initiator": "server" }
  ]
}
```

*Les timestamps sont en millisecondes relatifs au début de session.*

## 9.4 Codes d'erreur

Le protocole ne définit **aucun code d'erreur applicatif**. Les conditions
anormales sont gérées côté client GTK+ par des messages d'info :

- `connect() failed` -> `[Erreur] Connexion au serveur impossible`
- `write() < 0`      -> `[Erreur] échec d'écriture réseau`
- `read() <= 0`      -> `[Erreur] le serveur s'est déconnecté`

---

# 10. Observabilité

## 10.1 Logs

Le serveur écrit sur **stdout** avec un préfixe par acteur :

```
[serveur] PSR2102 Chat (UVCI) : demarrage…
[serveur] En écoute sur 0.0.0.0:9090 (BACKLOG=10)
[serveur] PID père = 78930 - En attente de connexions…
[serveur] Connexion acceptée depuis 127.0.0.1:54594 (sock=4)
[fils 79682] reçu  : "Comment allez-vous ?"
[fils 79682] envoi : "Je vais bien DIEU fait grâce"
[fils 79682] session terminée - exit(0)
```

### Redirection vers fichier

```bash
./build/serveur 2>&1 | tee /var/log/psr2102-serveur.log
```

### Parser les logs (exemple awk)

```bash
# Compter les connexions
awk '/Connexion acceptée/' /var/log/psr2102-serveur.log | wc -l

# Extraire les PIDs des fils
awk '/fils ([0-9]+)/ { match($0, /fils ([0-9]+)/, m); print m[1] }' \
    /var/log/psr2102-serveur.log | sort -u
```

## 10.2 Monitoring

```bash
# PID père
pgrep -f build/serveur

# Fils vivants
pgrep -P $(pgrep -f build/serveur) | wc -l

# Zombies (DOIT retourner 0)
ps -o pid,ppid,stat,command -ax | awk '$3 ~ /Z/'

# CPU & RAM
top -pid $(pgrep -f build/serveur) -l 1

# File descriptors ouverts
lsof -p $(pgrep -f build/serveur) 2>/dev/null | wc -l
```

## 10.3 Debugging

### GDB sur le serveur

```bash
gdb --args ./build/serveur
(gdb) catch fork
(gdb) run
# À chaque fork, gdb s'arrête - choisir père ou fils :
(gdb) set follow-fork-mode child
```

### Valgrind (fuites mémoire + FD)

```bash
valgrind --leak-check=full --track-fds=yes --show-leak-kinds=all \
    ./build/client_gtk
# Attendu : "definitely lost: 0 bytes" + "FILE DESCRIPTORS: 0 open at exit"
```

### strace (traces syscall Linux)

```bash
strace -f -e trace=network,process -p $(pgrep -f build/serveur)
```

---

# 11. Sécurité

## 11.1 Authentification et autorisation

**Aucune authentification** n'est implémentée. Le service est conçu pour un
usage **local** (loopback `127.0.0.1`) dans un contexte pédagogique.

Pour un usage en production, il faudrait ajouter :

- TLS via OpenSSL
- Jetons JWT ou session
- Rate limiting par IP

## 11.2 Gestion des accès

- Le serveur **doit être exécuté en utilisateur non privilégié** (jamais root).
- Le port 9090 est **non privilégié** (>1024), aucun `CAP_NET_BIND_SERVICE`
  n'est requis.
- Les processus fils **héritent** de l'UID/GID du père.

## 11.3 Risques couverts

| Risque                              | Contre-mesure                                | Code                |
|-------------------------------------|----------------------------------------------|---------------------|
| Injection via buffer non terminé    | `buf[n] = '\0'` systématique                  | `serveur.c`         |
| Buffer overflow                     | `read(sock, buf, BUFFER_SIZE - 1)`            | `serveur.c`         |
| CRLF injection                      | `buf[strcspn(buf, "\r\n")] = '\0'`            | `serveur.c`         |
| Double close()                      | `g_sock = -1` après close                     | `client_gtk.c`      |
| Handler async-unsafe                | Seul `waitpid()` + save/restore `errno`       | `serveur.c`         |
| Format string                       | Pas de `printf(buf)` avec input utilisateur   | *(audité)*          |
| Command injection                   | Aucun `system()`, `exec*()`, `popen()`        | *(audité)*          |

## 11.4 Risques acceptés

- **Déni de service par fork-flood** : limité par `ulimit -u` du système.
  Non critique en contexte local pédagogique.
- **Eavesdropping sur le loopback** : requiert un attaquant déjà root sur la
  machine, auquel cas le secret est déjà perdu.

---

# 12. Tests

## 12.1 Types de tests

| Type           | Scope                             | Script                       | Auto |
|----------------|-----------------------------------|------------------------------|------|
| Intégration    | 5 réponses imposées (Q/R + DEF)   | `tests/test_qr.sh`           | ✓    |
| Robustesse     | Anti-zombie après 5 déconnexions  | `tests/test_zombies.sh`      | ✓    |
| Concurrence    | 3 clients simultanés               | `tests/test_multiclient.sh` | ✓    |
| Compilation    | `-Wall -Wextra -Wpedantic`         | `make all`                   | ✓    |
| GUI manuel     | Interactions boutons / clavier     | `./build/client_gtk`         | ○    |
| Protocole CLI  | `netcat` interactif                | `nc 127.0.0.1 9090`          | ○    |

## 12.2 Exécution

```bash
make test                  # lance les 3 scripts automatisés
./tests/test_qr.sh         # Q/R uniquement
./tests/test_zombies.sh    # Zombies uniquement
./tests/test_multiclient.sh # Multi-client uniquement
```

## 12.3 Sortie attendue

```
[TEST] Q/R via netcat...
  ✓ Q1   : « Comment allez-vous ? » -> « Je vais bien DIEU fait grâce »
  ✓ Q2   : « Qui est le respo du master ? » -> « Dr. ATTA/Dr. KOURAOGO/Dr. EDJA »
  ✓ Q3   : « Les soutenances auront lieu ? » -> « C'est au directeur... »
  ✓ Q4   : « Aurevoir » -> « A bientôt »
  ✓ DEF  : « Bonjour le monde quoi » -> « Je n'ai pas compris votre question. »
[OK] 5/5 tests passés.

[TEST] Vérification zombies...
  Processus zombies détectés : 0
[OK] Conformité DC-12 - 0 zombie après 5 déconnexions.

[TEST] Multi-client simultané...
  ✓ /tmp/psr2102_mc_1.out contient « Je vais bien »
  ✓ /tmp/psr2102_mc_2.out contient « Dr. ATTA »
  ✓ /tmp/psr2102_mc_3.out contient « directeur de la pédagogie »
[OK] 3/3 clients ont reçu leur réponse correcte (DC-11).
```

## 12.4 Couverture

- **Tests automatisés** : 8/15 cas CDC (T-02..T-08, T-13) = **53 %**
- **Tests manuels** : 7/15 (T-01, T-09, T-10..T-12, T-14..T-15) = 47 %
- **Couverture de code** (gcov) : non mesurée (hors scope CDC)

---

# 13. Déploiement

## 13.1 Environnements

| Environnement | Plateforme         | Mode de déploiement                    |
|---------------|--------------------|----------------------------------------|
| Dev local     | macOS / Linux      | `make all` + binaires `build/`         |
| CI            | Ubuntu 22.04       | Docker `psr2102-ex2:latest`            |
| Soumission    | Ubuntu 20.04+      | Archive `.tar.gz` + `make`             |
| Production    | *(hors scope)*     | -                                      |

## 13.2 Docker

### Build de l'image

```bash
docker compose -f docker/docker-compose.yml build
```

### Run interactif (développement)

```bash
docker compose -f docker/docker-compose.yml up -d dev
docker compose -f docker/docker-compose.yml exec dev bash
> make all && make test
```

### Run serveur standalone

```bash
docker compose -f docker/docker-compose.yml up -d serveur
docker compose -f docker/docker-compose.yml logs -f serveur
```

### Configuration X11 (macOS)

```bash
brew install --cask xquartz
open -a XQuartz
xhost + 127.0.0.1
```

Puis lancer le client dans le conteneur - la fenêtre s'affiche via XQuartz.

## 13.3 CI/CD (template GitHub Actions)

```yaml
name: CI
on: [push, pull_request]
jobs:
  build:
    runs-on: ubuntu-22.04
    steps:
      - uses: actions/checkout@v4
      - name: Install deps
        run: |
          sudo apt-get update
          sudo apt-get install -y gcc make pkg-config libgtk2.0-dev \
                                   netcat-openbsd procps doxygen graphviz
      - name: Build
        run: make all
      - name: Tests
        run: make test
      - name: Documentation
        run: make docs
      - name: Static analysis
        run: gcc -fanalyzer -Wall -Wextra -D_POSIX_C_SOURCE=200809L \
                 -c src/serveur.c -o /dev/null
      - name: Upload artifacts
        uses: actions/upload-artifact@v4
        with:
          name: psr2102-binaries
          path: build/
```

## 13.4 Archive de soumission

```bash
make clean
tar czf PSR2102_Ex2_Chat_GTK.tar.gz \
    --exclude='build' --exclude='screenshots' --exclude='.git' \
    --exclude='*.pdf' --transform 's|^|PSR2102_Ex2_Chat_GTK/|' .
```

Contenu typique : 211 fichiers, ~2.7 MiB (dont docs HTML Doxygen).

---

# 14. Ressources visuelles

## 14.1 Capture - Session complète (10 messages)

@image html screenshot.png "Interface GTK+2 du client - session complète" width=600

*La capture démontre visuellement :*
- Header navy UVCI avec titre dynamique « PSR2102 Chat (UVCI) - 10 messages »
- Indicateur `● Connecté` vert (coin supérieur droit)
- Tag `info` gris italic pour le message de connexion
- Tag `question` bleu bold pour les messages utilisateur (`Vous :`)
- Tag `reponse` vert normal pour les réponses serveur (`Serveur :`)
- Les 4 boutons Q/R disposés en grille 2x2
- Zone de saisie libre + bouton « Envoyer »
- Bouton « Quitter » en bas

## 14.2 Capture - Vue initiale (connexion fraîche)

@image html screenshot_empty.png "Interface GTK+2 du client - vue initiale" width=600

## 14.3 Dashboards (hors scope, simulation)

Le projet **n'expose pas** de dashboard ni d'endpoint `/metrics`. Une
extension Prometheus serait envisageable (voir Roadmap dans `README.md`).

Exemple de métriques Grafana possibles :

```
psr2102_connections_total{peer="127.0.0.1"}       -> counter
psr2102_active_forks                               -> gauge
psr2102_responses_total{key="q1|q2|q3|q4|default"} -> counter
psr2102_read_latency_seconds                       -> histogram
psr2102_zombies_reaped_total                       -> counter
```

---

# 15. Bonnes pratiques

## 15.1 Conventions de code

| Élément              | Convention                       | Exemple                  |
|----------------------|----------------------------------|--------------------------|
| Indentation          | 4 espaces, jamais de tab         | `    for (i = 0; ...)`   |
| Nom de fonction      | `snake_case`                     | `traiter_client()`       |
| Variable globale     | `g_` préfixe                     | `g_sock`, `g_buffer`     |
| Constante / macro    | `UPPER_SNAKE_CASE`               | `BUFFER_SIZE`, `PORT`    |
| Type / struct        | `PascalCase` ou `UPPER`          | `QR`                     |
| Callback GTK         | `cb_` préfixe                    | `cb_question1`           |
| Commentaires Doxygen | `/** ... */` multi-lignes        | voir section 5           |
| Longueur de ligne    | 88 cols (souple)                 | -                        |
| Fichier header       | Aucun (tout inline `static`)     | -                        |

## 15.2 Organisation du projet

- **Séparation stricte** entre `src/` (sources), `build/` (artefacts),
  `docs/` (documentation), `tests/` (tests), `docker/` (conteneurisation).
- **Makefile** centralise toutes les tâches - aucun script shell ad-hoc à la racine.
- **`.gitignore`** exclut `build/`, `docs/html/`, `*.dSYM`, `.DS_Store`.
- **Doxygen** sur 100 % des symboles publics et statiques.
- **Tests avant feature** : chaque DC-xx du CDC est couvert par au moins un
  test shell ou une assertion de compilation.

## 15.3 Règles de contribution

- **Conventional Commits** : `feat(scope): ...`, `fix(scope): ...`.
- **Branches** : `feat/<nom>`, `fix/<nom>`, `docs/<nom>`.
- **PR checklist** : 0 warning + 13/13 tests + Doxygen à jour.
- **Review** : au moins un relecteur + conformité DC-11..DC-16.

---

# BONUS - Design Decisions

## B.1 Pourquoi `fork()` plutôt que `pthread` ?

**Contexte** : le CDC impose DC-11 = `fork()` par connexion (Leçon 2).

**Arguments en faveur de fork()** :

1. **Isolation totale** par espaces d'adressage - une corruption mémoire dans
   un fils ne peut affecter ni le père ni les autres fils.
2. **Absence de race conditions** - aucun mutex, sémaphore ou barrière à
   gérer, élimination structurelle d'une classe entière de bugs.
3. **Alignement pédagogique** - le projet cible la Leçon 2 (processus), pas
   la Leçon hors-périmètre sur les threads.
4. **Copy-on-write** - Linux/macOS évitent la copie physique de la mémoire
   tant qu'aucune écriture n'a lieu, rendant `fork()` quasi gratuit.

**Arguments contre** :

- Overhead de création légèrement supérieur (~250 µs vs ~20 µs pour `pthread`).
- Communication inter-processus plus complexe (pipes, sockets, shm).

**Verdict** : `fork()` est **le bon choix** pour cette application avec peu
d'état partagé et une priorité sur la robustesse.

## B.2 Pourquoi `strstr()` pour le routage Q/R ?

**Alternatives évaluées** :

| Option             | Complexité     | Robustesse | Retenue ? |
|--------------------|----------------|------------|-----------|
| `strstr()` sous-chaîne | O(n.m)      | ✓ (libre formulation) | **OUI** (DC-15) |
| `strcmp()` exact   | O(n)           | x (rigide) | NON |
| Parsing YACC/Flex  | O(n)           | ✓          | NON (over-engineering) |
| Regex POSIX        | O(n) + compile | ✓          | NON (dépendance inutile) |

**Verdict** : `strstr()` est simple, suffisant et permet au client de
formuler ses questions librement (`Bonjour, comment allez-vous ?`).

## B.3 Pourquoi GTK+2.0 plutôt que GTK+4 ?

**Contexte** : le CDC impose DC-16 = GTK+2.0 (`libgtk2.0-dev`).

**Arguments** :

1. **Imposé par le sujet** - non négociable.
2. **Footprint léger** - 3x plus petit que GTK+4 en RAM.
3. **API stable** depuis 2011 - aucun risque de breaking change.
4. **Disponibilité Ubuntu LTS** - présent par défaut.

## B.4 Pourquoi un protocole texte plutôt que JSON ?

**Arguments pour texte brut** :

1. **Débogable au `netcat`** - aucun parseur requis pour tester.
2. **Overhead minimal** - pas d'en-tête HTTP, pas de double-parsing.
3. **Alignement pédagogique** - met l'accent sur les primitives système,
   pas sur le parsing d'API.
4. **Conforme au CDC DC-14**.

---

# BONUS - Trade-offs

## T.1 Architecture synchrone client -> GUI figée pendant `read()`

**Trade-off** : l'appel `read(g_sock, ...)` dans `envoyer_message()` bloque
la boucle d'événements GTK+ jusqu'à la réception de la réponse. Sur
localhost, ce blocage est < 5 ms donc invisible à l'utilisateur.

**Accepté** car :
- CDC §2.4 mentionne explicitement « GUI bloquée pendant read() TCP -
  Architecture synchrone acceptable pour ce TP ».
- Simplifie drastiquement l'implémentation (pas de thread GLib).
- Mesures p99 < 5 ms sur localhost.

**Extension possible** : `g_thread_new()` + `g_idle_add()` pour dépaiser
la lecture dans un thread GLib dédié, avec callback UI-thread-safe.

## T.2 Table Q/R statique recompilée vs chargée depuis fichier

**Trade-off** : ajouter une entrée à `table_qr[]` nécessite une recompilation.

**Accepté** car :
- Conforme au CDC DC-15 (« table statique 4 entrées »).
- Simplicité maximale : zéro I/O, zéro dépendance de parsing.
- Les 4 entrées sont imposées et n'évoluent pas.

**Extension possible** : `-f qr.txt` pour charger depuis un fichier au
démarrage (voir Roadmap dans `README.md`).

## T.3 Stdout logs vs structured logs JSON

**Trade-off** : les logs sont non structurés (texte libre), rendant le
parsing automatique plus fragile.

**Accepté** car :
- Simplicité visuelle pour la démo de soutenance.
- Scripts `awk`/`grep` triviaux sur le format actuel.

**Extension possible** : format `[timestamp] [level] [pid] [component] msg`
ou JSON Lines pour ingestion ELK/Loki.

## T.4 Pas de limite de connexions simultanées

**Trade-off** : un attaquant peut épuiser la table des processus par
fork-flood.

**Accepté** car :
- Contexte **local** (loopback) - attaquant déjà privilégié.
- Limite naturelle via `ulimit -u` du système.
- Hors scope CDC.

---

# BONUS - Scalability Strategy

## S.1 Scalabilité verticale (single-host)

| Facteur             | Limite actuelle              | Contournement                                |
|---------------------|------------------------------|----------------------------------------------|
| Processus max       | ~32 768 (Linux `ulimit -u`)  | `ulimit -u unlimited` (admin)                |
| File descriptors    | ~1024 par défaut             | `ulimit -n 65535`                            |
| Mémoire par fils    | ~800 KiB RSS (COW)           | Négligeable                                   |
| CPU                 | 1 cœur par accept/fork        | Multi-process via `SO_REUSEPORT` (extension) |

**Capacité théorique estimée** : ~10 000 clients simultanés sur un serveur
4 cœurs / 8 Go RAM, bornée principalement par le nombre de FD ouverts.

## S.2 Scalabilité horizontale (multi-host)

**Non applicable** - l'architecture est mono-serveur par conception (DC-11).

**Extension future** : load balancer TCP (HAProxy, nginx stream) devant N
instances serveur partageant un backend commun (Redis pour session).

## S.3 Stratégies d'optimisation

1. **Pré-fork pool** (non implémenté) - créer N fils au démarrage et leur
   distribuer les connexions via un pipe.
2. **`epoll`/`kqueue`** (non implémenté, hors Leçon 6) - single-thread
   event-driven pour milliers de clients sur un seul processus.
3. **`SO_REUSEPORT`** (Linux 3.9+) - plusieurs processus accept() sur le
   même port, load balancing kernel.
4. **Zero-copy** via `sendfile()` - non applicable ici (payloads courts).

## S.4 Goulots d'étranglement identifiés

- **`fork()` syscall** - ~250 µs, dominé par l'allocation de la PCB noyau.
- **`accept()` single-thread** - un seul processus appelle `accept()`, ce
  qui sérialise les connexions entrantes.
- **Absence de connection pooling** - chaque client crée un socket, pas de
  réutilisation.

---

# BONUS - Failure Handling

## F.1 Taxonomie des pannes

| Catégorie          | Exemple                               | Détection                 | Action                                  |
|--------------------|---------------------------------------|---------------------------|-----------------------------------------|
| Réseau transitoire | Perte de paquet                       | TCP retransmet            | Automatique (kernel)                    |
| Client déco        | Fermeture socket par client           | `read() == 0`             | Fils `break` + `close` + `exit(0)`      |
| Erreur write       | `ECONNRESET`, `EPIPE`                 | `write() < 0`             | Fils `break` + `close` + `exit(0)`      |
| `accept()` EINTR   | Signal reçu pendant `accept()`         | `errno == EINTR`          | `continue` dans la boucle (SA_RESTART)  |
| `fork()` échoue    | `EAGAIN` (table pleine)               | `fork() == -1`            | `perror()` + `close(sock_service)` + continue |
| Segfault fils      | Corruption mémoire                     | Signal `SIGSEGV`           | Fils terminé, SIGCHLD -> reaper          |
| Serveur down       | Port non ouvert                        | `connect()` client fail    | Message UI `● Déconnecté`               |
| Zombie accumulation| `waitpid` non appelé                   | `ps aux \| grep Z`         | **Impossible par conception** (DC-12)   |
| Fuite FD père      | `close(sock_service)` oublié          | `lsof` croissant           | **Impossible par conception** (BNF-12)  |

## F.2 Mécanismes de récupération

### Côté serveur

```c
// accept() interrompu par SIGCHLD - reprise automatique via SA_RESTART
// Fallback explicite dans la boucle :
if (sock_service < 0) {
    if (errno == EINTR) continue;  // Signal reçu, on reprend
    perror("accept");
    continue;                       // Erreur transitoire, on reste en service
}
```

### Côté client

```c
// Erreur réseau -> mise à jour UI + fermeture propre
nr = read(g_sock, buf, BUFFER_SIZE - 1);
if (nr <= 0) {
    append_text("[Erreur]", "le serveur s'est déconnecté.", "info");
    update_status(FALSE);
    close(g_sock);
    g_sock = -1;
    return;
}
```

## F.3 Invariants garantis

| Invariant                           | Mécanisme                             | Vérification                  |
|-------------------------------------|---------------------------------------|-------------------------------|
| Aucun processus zombie                | `sigchld_handler` + `waitpid(WNOHANG)` | `tests/test_zombies.sh`      |
| Aucune fuite de descripteur de fichier | `close()` sur toutes les branches      | `lsof` monitoring            |
| Aucun buffer non null-terminé        | `buf[n] = '\0'` après `read()`         | Audit code + valgrind        |
| Aucun busy-wait                      | Primitives bloquantes uniquement       | `top` CPU 0 %                |
| Serveur relançable immédiatement     | `SO_REUSEADDR`                         | Stop/restart manuel          |

## F.4 Graceful degradation

- **Client démarré avant serveur** : `connect()` échoue -> UI affiche
  `● Déconnecté` + message d'erreur explicite. L'utilisateur peut toujours
  fermer proprement via le bouton Quitter.
- **Serveur tombé en cours de session** : `read()/write()` retourne -1 ->
  UI passe en `● Déconnecté`, l'utilisateur est informé.
- **Mémoire pleine** (OOM) : `fork()` retourne -1 -> le père reste en
  service, seule la nouvelle connexion est perdue.

## F.5 Runbook opérationnel

| Symptôme                    | Diagnostic                        | Action                                 |
|-----------------------------|-----------------------------------|----------------------------------------|
| `bind: Address already in use` | Port occupé par ancien serveur | `pkill -f build/serveur` puis relancer |
| Client ne se connecte pas      | Serveur non démarré            | Lancer `./build/serveur &` d'abord     |
| Fenêtre GTK+ ne s'affiche pas  | Pas de DISPLAY                 | `export DISPLAY=:0` ou lancer XQuartz  |
| `make: gtk+-2.0 not found`     | lib non installée              | `apt install libgtk2.0-dev`            |
| Zombies croissants             | Handler SIGCHLD cassé          | Vérifier `SA_RESTART` + reconstruire   |
| CPU 100 % au repos             | Busy-wait accidentel           | Profiling `perf top -p <pid>`          |

---

# Références

- **CDC** : `CDC_Exercice2_Chat_ClientServeur_GTK.pdf` - Cahier des charges UVCI/PSR2102/CDC-EX2/2026-002 v2.0 FINAL
- **Diagrammes** : `PSR2102_27_Diagrammes.pdf` - 27 diagrammes de conception (Mermaid + Lucid + Miro)
- **README** : Voir `README.md` à la racine du projet (production-ready, 22 sections)
- **Code source** : @ref serveur.c et @ref client_gtk.c
- **Structure centrale** : @ref QR

---

Version 2, Avril 2026, licence MIT
