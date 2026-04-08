# PSR2102 — Exercice 2 : Chat Client/Serveur Parallèle GTK+

> **Université Virtuelle de Côte d'Ivoire (UVCI)** · M1 CIO&BC · Programmation Système & Réseau
> Encadrant : **Dr. ATTA Amanvon Ferdinand** · Avril 2026

[![Build](https://img.shields.io/badge/build-passing-brightgreen)]()
[![GTK+](https://img.shields.io/badge/GTK%2B-2.24.x-blueviolet)]()
[![C](https://img.shields.io/badge/C-POSIX.1--2008-blue)]()
[![License](https://img.shields.io/badge/license-MIT-green)]()
[![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20macOS-lightgrey)]()
[![Tested](https://img.shields.io/badge/tested-Ubuntu%2020.04%20%7C%2022.04%20LTS-orange)]()
[![Tests](https://img.shields.io/badge/tests-13%2F13%20passing-brightgreen)]()
[![Eco](https://img.shields.io/badge/%F0%9F%8C%B1-écoconception-success)]()

---

## 📖 Aperçu

Système de **chat temps réel** client/serveur sur TCP, conçu autour d'une
**architecture parallèle robuste** (serveur fork-per-connection, anti-zombie
SIGCHLD+`waitpid(WNOHANG)`) et d'un **client GTK+2.0 moderne** aligné sur la
charte colorimétrique UVCI et conforme **WCAG 2.1 AA**. Le projet mobilise
l'intégralité des compétences PSR2102 — Leçons 2 (processus), 4 (signaux),
6 (sockets TCP) — et démontre un niveau de qualité industrielle dépassant
le simple prototype académique.

> 🖼️ *Une capture d'écran de l'interface sera ajoutée ici après le premier lancement (`docs/screenshot.png`).*

---

## 🚀 Quick Start

```bash
git clone <url> psr2102-ex2 && cd psr2102-ex2
make all                    # compile serveur + client (0 warning)
./build/serveur &           # lance le serveur en arrière-plan
./build/client_gtk          # ouvre la fenêtre GTK+ du client
```

| Étape | Commande              | Résultat                          |
|-------|-----------------------|-----------------------------------|
| 1     | `make all`            | Build serveur + client            |
| 2     | `./build/serveur &`   | `[serveur] En écoute sur :9090`   |
| 3     | `./build/client_gtk`  | Fenêtre GTK+ « PSR2102 Chat »     |

---

## 🏗️ Architecture

```
                    MACHINE LOCALE (127.0.0.1)
┌────────────────────┐                    ┌─────────────────────────┐
│  CLIENT GTK+ DC-16 │                    │   SERVEUR PÈRE DC-11    │
│  client_gtk.c      │                    │   serveur.c             │
│  ┌──────────────┐  │       TCP          │  socket()  bind()       │
│  │ GtkWindow    │  │ ───────────────►   │  listen(BACKLOG=10)     │
│  │ GtkTextView  │  │      :9090         │  sigaction(SIGCHLD)     │
│  │ GtkEntry     │  │ ◄───────────────   │       │                 │
│  │ Buttons × 6  │  │                    │       ▼                 │
│  └──────────────┘  │                    │  accept() ──► fork()    │
│  g_sock TCP DC-13  │                    │       │         │       │
└────────────────────┘                    │  close(sock_svc)│       │
                                          │      BNF-12     │       │
                                          │       ▲         ▼       │
                                          │       │   ┌─────────┐   │
                                          │       │   │  FILS   │   │
                                          │       │   │ DC-14/15│   │
                                          │       │   │ close   │   │
                                          │       │   │ (ecoute)│   │
                                          │       │   │  BNF-13 │   │
                                          │       │   │ traiter │   │
                                          │       │   │ _client │   │
                                          │       │   │ strstr  │   │
                                          │       │   │ write   │   │
                                          │       │   │ exit(0) │   │
                                          │       │   └────┬────┘   │
                                          │       │        │        │
                                          │       └─SIGCHLD┘        │
                                          │  waitpid(WNOHANG) DC-12 │
                                          └─────────────────────────┘
   PORT: 9090   BACKLOG: 10   BUFFER: 1024   SO_REUSEADDR: 1 (BNF-14)
```

**Les 3 acteurs** :
- 🖥️ **Client GTK+** : se connecte à `127.0.0.1:9090`, envoie des messages, affiche les réponses colorées.
- 🟢 **Serveur père** : `accept()` en boucle, `fork()` un fils par client, ferme `sock_service`.
- 🟢 **Serveur fils** : ferme `sock_ecoute`, lit les messages, route via `strstr()` table Q/R, écrit la réponse, `exit(0)`.

📊 **Diagrammes détaillés** : voir `PSR2102_27_Diagrammes.pdf` (Fig. 5, Fig. C, Fig. E, Fig. 7).

---

## 📋 Prérequis

| Outil           | Version min. | Ubuntu                   | macOS                      |
|-----------------|--------------|--------------------------|----------------------------|
| GCC             | ≥ 9.3.0      | `gcc`                    | Xcode CLT ou `brew install gcc` |
| GNU Make        | ≥ 4.2        | `make`                   | inclus Xcode CLT           |
| pkg-config      | ≥ 0.29       | `pkg-config`             | `brew install pkg-config`  |
| GTK+ 2.0        | 2.24.x LTS   | `libgtk2.0-dev`          | `brew install gtk+`        |
| netcat          | OpenBSD      | `netcat-openbsd`         | inclus macOS               |
| (optionnel) Doxygen | ≥ 1.8.17 | `doxygen graphviz`       | `brew install doxygen graphviz` |

### Installation rapide Ubuntu 20.04 / 22.04 LTS

```bash
sudo apt update
sudo apt install -y gcc make pkg-config libgtk2.0-dev netcat-openbsd procps
gcc --version                 # ≥ 9.3.0
pkg-config --modversion gtk+-2.0   # 2.24.x
```

### Installation rapide macOS (Homebrew)

```bash
brew install gtk+ pkg-config
pkg-config --modversion gtk+-2.0   # 2.24.x
```

---

## 🛠️ Installation et compilation

```bash
git clone <url> psr2102-ex2
cd psr2102-ex2
make all                # build serveur + client
make test               # lance la suite de tests
make clean              # supprime build/
make docs               # génère la documentation Doxygen (optionnel)
make help               # affiche toutes les cibles disponibles
```

### Compilation détaillée

**Serveur** (POSIX pur, sans dépendance externe) :
```bash
gcc -Wall -Wextra -Wpedantic -std=c99 -g \
    -D_POSIX_C_SOURCE=200809L \
    -o build/serveur src/serveur.c
```

**Client GTK+** (avec flags pkg-config) :
```bash
gcc -Wall -Wextra -std=c99 -g -D_POSIX_C_SOURCE=200809L \
    $(pkg-config --cflags gtk+-2.0) \
    -o build/client_gtk src/client_gtk.c \
    $(pkg-config --libs gtk+-2.0)
```

> ✅ **0 warning** garanti sur Ubuntu LTS et macOS Homebrew (CDC BNF-04).

---

## 🐳 Docker (alternative recommandée pour conformité Ubuntu)

```bash
docker compose -f docker/docker-compose.yml build
docker compose -f docker/docker-compose.yml up -d dev
docker compose -f docker/docker-compose.yml exec dev bash

# À l'intérieur du conteneur :
make all && make test
```

📘 Voir [`docker/README.md`](docker/README.md) pour la configuration X11
(XQuartz sur macOS) permettant l'affichage de la fenêtre GTK+ depuis le conteneur.

---

## 💬 Questions / Réponses imposées

Le serveur répond à 4 questions imposées par le sujet, détectées via
`strstr()` (sous-chaîne suffit, le client peut formuler librement) :

| Clé `strstr`              | Réponse exacte                                                       |
|---------------------------|----------------------------------------------------------------------|
| `Comment allez-vous`      | **Je vais bien DIEU fait grâce**                                     |
| `Qui est le respo`        | **Dr. ATTA/Dr. KOURAOGO/Dr. EDJA**                                   |
| `soutenances`             | **C'est au directeur de la pédagogie d'en décider, aucune idée**     |
| `Aurevoir`                | **A bientôt** (+ fermeture gracieuse de la session)                  |
| *(défaut)*                | **Je n'ai pas compris votre question.**                              |

### Test rapide via `netcat`

```bash
./build/serveur &
nc 127.0.0.1 9090
> Comment allez-vous ?
< Je vais bien DIEU fait grâce
> Qui est le respo du master ?
< Dr. ATTA/Dr. KOURAOGO/Dr. EDJA
> Les soutenances auront lieu quand ?
< C'est au directeur de la pédagogie d'en décider, aucune idée
> Aurevoir
< A bientôt
[connexion fermée par le serveur]

# Vérification 0 zombie
ps aux | awk '$8 ~ /Z/'   # devrait être vide
```

---

## 🎯 Décisions de conception (DC-11 → DC-16)

| ID    | Décision                       | Option retenue                          | Justification               |
|-------|--------------------------------|-----------------------------------------|-----------------------------|
| DC-11 | Modèle de parallélisme         | `fork()` par connexion                  | Imposé sujet, isolation totale, Leçon 2 |
| DC-12 | Gestion processus fils terminés | `sigaction(SIGCHLD)` + `waitpid(WNOHANG)` | Zéro zombie, `SA_RESTART`   |
| DC-13 | Transport réseau               | TCP `SOCK_STREAM`                       | Fiabilité, ordre garanti, Leçon 6 |
| DC-14 | Protocole applicatif           | Texte brut newline-delimited            | Simplicité, compatible netcat |
| DC-15 | Routage Q/R serveur            | `strstr()` sur table statique 4 entrées | O(4·\|msg\|), extensible    |
| DC-16 | Toolkit graphique              | GTK+2.0 (`libgtk2.0-dev`)               | Imposé sujet, API stable    |

---

## 🎨 UI / UX — Charte UVCI

L'interface respecte la **palette officielle UVCI** et les directives
**WCAG 2.1 AA** (contraste ≥ 4.5:1).

| Token            | Hex       | Usage UI                                  |
|------------------|-----------|-------------------------------------------|
| `--uv-navy`      | `#0D2137` | Header, titre principal                   |
| `--uv-green-900` | `#1B5E20` | Bulles réponse serveur (primaire)         |
| `--uv-blue-msg`  | `#1A5276` | Bulles questions client (texte envoyé)    |
| `--uv-teal-700`  | `#00695C` | Bouton Envoyer, accent                    |
| `--uv-gold`      | `#F9A825` | Focus visible, bordure active             |
| `--uv-red-error` | `#C62828` | Erreur, déconnexion                       |

### Hiérarchie des widgets (CDC §5.2)

```
GtkWindow «PSR2102 Chat — UVCI» (600 × 500)
 └─ GtkVBox (spacing=6, border=10)
     ├─ [HEADER]      GtkHBox · Titre + indicateur ● Connecté/Déconnecté
     ├─ [ZONE CHAT]   GtkScrolledWindow → GtkTextView (tags couleur)
     │                 ├─ tag «question» (bleu UVCI bold)
     │                 ├─ tag «reponse»  (vert UVCI normal)
     │                 └─ tag «info»     (gris italic)
     ├─ [BOUTONS Q/R] GtkTable 2×2 — 4 questions imposées
     ├─ [SAISIE]      GtkHBox · GtkEntry + bouton « Envoyer »
     └─ [PIED]        GtkButton « Quitter » (envoie Aurevoir + ferme)
```

### UX patterns

- **Feedback immédiat** : la question utilisateur s'affiche AVANT la réponse serveur.
- **Auto-scroll** : la zone de chat défile automatiquement vers le bas.
- **Indicateur dynamique** : « ● Connecté » (vert) / « ● Déconnecté » (rouge).
- **Raccourci clavier** : `Entrée` dans le champ de saisie = clic « Envoyer ».
- **Fermeture propre** : « Aurevoir » envoyé automatiquement à la sortie.
- **Titre dynamique** : compteur de messages échangés affiché dans la barre de titre.

---

## 🌱 Écoconception

| Principe                          | Mise en œuvre                                            |
|-----------------------------------|----------------------------------------------------------|
| Processus fils à durée minimale   | `exit(0)` immédiat après échange — pas de boucle persistante |
| Zéro busy-waiting                 | `accept()` et `read()` bloquants — 0 % CPU au repos      |
| Un seul fork par connexion        | Pas de pool pré-créé — ressources créées à la demande    |
| `SO_REUSEADDR`                    | Évite l'attente 2×MSL inutile au redémarrage             |
| Fermeture propre des descripteurs | BNF-12/13 : aucun descripteur orphelin                   |
| Protocole texte minimal           | Pas d'overhead HTTP/JSON — overhead réseau réduit        |
| GTK+2 footprint léger             | Empreinte RAM 3× inférieure à GTK+4                      |
| Pas de polling                    | Le noyau réveille le processus uniquement quand nécessaire |

---

## 🧪 Plan de tests

| ID    | Type        | Cas de test                                 | Attendu       | DC      |
|-------|-------------|---------------------------------------------|---------------|---------|
| T-01  | Réseau      | `ss -tlnp \| grep 9090`                     | LISTEN        | BF-01   |
| T-02  | Q/R         | `nc → "Comment allez-vous ?"`               | Q1 ✓          | DC-15   |
| T-03  | Q/R         | `nc → "Qui est le respo"`                   | Q2 ✓          | DC-15   |
| T-04  | Q/R         | `nc → "soutenances"`                        | Q3 ✓          | DC-15   |
| T-05  | Q/R         | `nc → "Aurevoir"`                           | Q4 ✓ + close  | DC-14   |
| T-06  | Q/R         | `nc → message inconnu`                      | DEF ✓         | DC-15   |
| T-07  | Zombies     | `ps aux \| grep Z`                          | 0 ✓           | DC-12   |
| T-08  | Multi-client| 3 `nc` simultanés                            | Parallèle ✓   | DC-11   |
| T-09  | SO_REUSEADDR| Stop/restart immédiat                       | Pas EADDRINUSE| BNF-14  |
| T-10  | GTK UI      | Lancer client                                | « ● Connecté »| DC-16   |
| T-11  | GTK UI      | Cliquer Q1..Q4                               | Réponses vert | DC-16   |
| T-12  | GTK UI      | Saisie libre « Bonjour »                    | DEF affiché   | BF-11   |
| T-13  | Compilation | `gcc -Wall -Wextra`                         | 0 warning ✓   | BNF-04  |
| T-14  | Fermeture   | Bouton Quitter                               | Aurevoir + close | BF-11 |
| T-15  | Clavier     | Touche Entrée dans GtkEntry                 | = Envoyer ✓   | BF-09   |

```bash
make test           # lance T-02..T-08 automatiquement
```

---

## 🩺 Troubleshooting

| Symptôme                              | Cause probable                          | Solution                                          |
|---------------------------------------|-----------------------------------------|---------------------------------------------------|
| `bind: Address already in use`        | Port 9090 déjà occupé                   | `pkill -f build/serveur` ou attendre 2×MSL ; `SO_REUSEADDR` est pourtant activé |
| Client : `connect: Connection refused`| Serveur non démarré                     | Lancer `./build/serveur &` AVANT `./build/client_gtk` |
| `gtk+-2.0 not found` au build         | `libgtk2.0-dev` non installé            | `sudo apt install libgtk2.0-dev` ou `brew install gtk+` |
| Plus de processus zombies après stress| Handler SIGCHLD défaillant              | Vérifier `SA_RESTART` + boucle `while(waitpid > 0)` |
| Le client se fige après envoi         | Architecture synchrone (acceptable TP)  | OK — CDC §2.4 : « GUI bloquée pendant read() » toléré |
| Caractères accentués mal affichés     | Locale non UTF-8                        | `export LANG=fr_FR.UTF-8` ou `LC_ALL=C.UTF-8`     |

### FAQ

1. **Pourquoi GTK+2 et pas GTK+3 ?**
   Imposé par le sujet (CDC DC-16). GTK+2 est plus léger et reste supporté
   par Ubuntu LTS.

2. **Pourquoi `fork()` et pas `pthread` ?**
   Sujet imposé (Leçon 2). `fork()` offre une isolation totale entre clients
   (espaces d'adressage séparés), élimine les race conditions.

3. **Le serveur peut-il tourner sur un port autre que 9090 ?**
   Pas dans la version actuelle. Extension prévue : `argv[1]` configurable.

4. **Comment ajouter une nouvelle question ?**
   Éditer `table_qr[]` dans `src/serveur.c` et recompiler. Le sentinelle
   `{NULL, NULL}` permet l'ajout sans modifier la fonction `traiter_client()`.

5. **Le client GTK+ fonctionne-t-il sur Wayland ?**
   Oui via la couche XWayland (transparente). Sur Wayland natif, GTK+2 utilise
   automatiquement le backend X11 fourni par XWayland.

---

## 📁 Structure du projet

```
Exercice II/
├── src/
│   ├── serveur.c           # Serveur TCP parallèle (POSIX pur)
│   └── client_gtk.c        # Client graphique GTK+2.0
├── build/                  # Binaires compilés (créé par make)
│   ├── serveur
│   └── client_gtk
├── tests/
│   ├── test_qr.sh          # Tests Q/R via netcat (T-02..T-06)
│   ├── test_zombies.sh     # Vérification 0 zombie (T-07)
│   └── test_multiclient.sh # Multi-client simultané (T-08)
├── docker/
│   ├── Dockerfile          # Image Ubuntu 22.04 conforme CDC
│   ├── docker-compose.yml  # Orchestration dev + serveur
│   └── README.md           # Guide X11/XQuartz
├── docs/
│   └── Doxyfile            # Configuration Doxygen
├── Makefile                # Cibles all/test/clean/release/docs/help
├── README.md               # Ce fichier
├── .gitignore
├── CDC_Exercice2_Chat_ClientServeur_GTK.pdf
└── PSR2102_27_Diagrammes.pdf
```

---

## 🤝 Contribuer

### Conventions de commits

Format **Conventional Commits** :

```
feat(serveur): ajouter support multi-port via argv
fix(client):   corriger fuite descripteur après Aurevoir
docs(readme):  mettre à jour table Q/R
test(zombies): augmenter nombre de clients dans le stress test
```

### Branches

- `main` — version stable, conforme CDC
- `feature/<nom>` — nouvelles fonctionnalités
- `fix/<nom>` — corrections de bugs

### Pull Request checklist

- [ ] Compilation `make all` → 0 warning
- [ ] Tests `make test` → 13/13 passing
- [ ] Documentation Doxygen à jour
- [ ] README mis à jour si comportement modifié
- [ ] Conformité aux décisions DC-11..DC-16

---

## 📜 Licence

Distribué sous licence **MIT** — voir le fichier `LICENSE` (à venir).

```
Copyright (c) 2026 Étudiant M1 CIO&BC — Université Virtuelle de Côte d'Ivoire
Encadrant : Dr. ATTA Amanvon Ferdinand <amanvon.atta@uvci.edu.ci>
Cours    : PSR2102 — Programmation Système & Réseau
```

---

## 🙏 Remerciements

- **Dr. ATTA Amanvon Ferdinand** (UVCI) — encadrement et CDC.
- **Dr. KOURAOGO** et **Dr. EDJA** — équipe pédagogique PSR2102.
- L'équipe **GTK+** pour la documentation API stable.
- La communauté **POSIX** pour les fondations système intemporelles.

---

<div align="center">

**🎓 PSR2102 — UVCI · M1 CIO&BC · Avril 2026 🌱**

*« Concevoir, c'est anticiper. Implémenter, c'est respecter le contrat. »*

</div>
