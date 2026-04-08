# =============================================================================
# Makefile — PSR2102 Exercice 2 : Chat Client/Serveur GTK+
# =============================================================================
# Cible        : Ubuntu 20.04/22.04 LTS (linux-gnu) + macOS Homebrew (darwin)
# Compilateur  : gcc >= 9.3.0 (clang accepté en fallback macOS)
# Toolkit GUI  : GTK+ 2.0 (libgtk2.0-dev / brew install gtk+)
# Conformité   : CDC §11.1 — Workflow de compilation
# =============================================================================

# --- Outils ------------------------------------------------------------------
CC          := gcc
PKG_CONFIG  := pkg-config

# --- Drapeaux de compilation -------------------------------------------------
CFLAGS_COMMON := -Wall -Wextra -Wpedantic -std=c99 -g -D_POSIX_C_SOURCE=200809L
CFLAGS_SERVER := $(CFLAGS_COMMON)
# -Wno-deprecated-declarations : silence les warnings provenant des en-têtes
# GTK+2 sur macOS/Homebrew (glib 2.88 marque GTimeVal/GTypeDebugFlags deprecated).
# Sur Ubuntu LTS (libgtk2.0-dev), ces warnings n'apparaissent pas.
CFLAGS_CLIENT := -Wall -Wextra -std=c99 -g -D_POSIX_C_SOURCE=200809L \
                 -Wno-deprecated-declarations \
                 $(shell $(PKG_CONFIG) --cflags gtk+-2.0 2>/dev/null)
LIBS_CLIENT   := $(shell $(PKG_CONFIG) --libs gtk+-2.0 2>/dev/null)

# --- Optimisation production (utiliser : make release) ----------------------
RELEASE_FLAGS := -O2 -DNDEBUG

# --- Arborescence ------------------------------------------------------------
SRC_DIR    := src
BUILD_DIR  := build
DOCS_DIR   := docs
TESTS_DIR  := tests

SRV_SRC    := $(SRC_DIR)/serveur.c
CLI_SRC    := $(SRC_DIR)/client_gtk.c
SRV_BIN    := $(BUILD_DIR)/serveur
CLI_BIN    := $(BUILD_DIR)/client_gtk

# --- Couleurs ANSI pour les messages -----------------------------------------
COLOR_RESET  := \033[0m
COLOR_GREEN  := \033[1;32m
COLOR_BLUE   := \033[1;34m
COLOR_YELLOW := \033[1;33m
COLOR_RED    := \033[1;31m

# =============================================================================
# Cibles principales
# =============================================================================

.PHONY: all serveur client release clean clean-all test test-nc test-zombies \
        test-multiclient docs install help check-gtk

## Cible par défaut : compile serveur ET client.
all: $(SRV_BIN) $(CLI_BIN)
	@printf "$(COLOR_GREEN)[OK]$(COLOR_RESET) Build complet : $(SRV_BIN) + $(CLI_BIN)\n"

## Compile uniquement le serveur (testable seul via netcat).
serveur: $(SRV_BIN)

## Compile uniquement le client GTK+.
client: $(CLI_BIN)

# --- Règles de build ---------------------------------------------------------

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(SRV_BIN): $(SRV_SRC) | $(BUILD_DIR)
	@printf "$(COLOR_BLUE)[CC]$(COLOR_RESET)  $(SRV_SRC) -> $(SRV_BIN)\n"
	$(CC) $(CFLAGS_SERVER) -o $(SRV_BIN) $(SRV_SRC)

$(CLI_BIN): $(CLI_SRC) | $(BUILD_DIR) check-gtk
	@printf "$(COLOR_BLUE)[CC]$(COLOR_RESET)  $(CLI_SRC) -> $(CLI_BIN)\n"
	$(CC) $(CFLAGS_CLIENT) -o $(CLI_BIN) $(CLI_SRC) $(LIBS_CLIENT)

## Build en mode RELEASE (-O2 -DNDEBUG).
release: CFLAGS_SERVER += $(RELEASE_FLAGS)
release: CFLAGS_CLIENT += $(RELEASE_FLAGS)
release: clean all
	@printf "$(COLOR_GREEN)[OK]$(COLOR_RESET) Build RELEASE terminé.\n"

# --- Vérifications de pré-requis ---------------------------------------------

## Vérifie que GTK+2.0 est installé via pkg-config.
check-gtk:
	@$(PKG_CONFIG) --exists gtk+-2.0 || ( \
		printf "$(COLOR_RED)[ERREUR]$(COLOR_RESET) gtk+-2.0 introuvable.\n"; \
		printf "  Ubuntu : sudo apt install libgtk2.0-dev\n"; \
		printf "  macOS  : brew install gtk+\n"; \
		exit 1 )
	@printf "$(COLOR_GREEN)[OK]$(COLOR_RESET) GTK+ "; \
		$(PKG_CONFIG) --modversion gtk+-2.0

# =============================================================================
# Tests automatisés
# =============================================================================

## Lance la suite de tests netcat (Q/R + zombies + multi-client).
test: test-nc test-zombies test-multiclient
	@printf "$(COLOR_GREEN)[OK]$(COLOR_RESET) Tous les tests passés.\n"

## Test des 4 questions/réponses imposées via netcat.
test-nc: $(SRV_BIN)
	@printf "$(COLOR_BLUE)[TEST]$(COLOR_RESET) Q/R via netcat...\n"
	@bash $(TESTS_DIR)/test_qr.sh

## Test de l'absence de processus zombies après déconnexion.
test-zombies: $(SRV_BIN)
	@printf "$(COLOR_BLUE)[TEST]$(COLOR_RESET) Vérification zombies...\n"
	@bash $(TESTS_DIR)/test_zombies.sh

## Test de connexions multi-client simultanées.
test-multiclient: $(SRV_BIN)
	@printf "$(COLOR_BLUE)[TEST]$(COLOR_RESET) Multi-client simultané...\n"
	@bash $(TESTS_DIR)/test_multiclient.sh

# =============================================================================
# Documentation Doxygen
# =============================================================================

## Génère la documentation HTML via Doxygen.
docs:
	@printf "$(COLOR_BLUE)[DOC]$(COLOR_RESET) Génération de la documentation...\n"
	@cd $(DOCS_DIR) && doxygen Doxyfile
	@printf "$(COLOR_GREEN)[OK]$(COLOR_RESET) Documentation : $(DOCS_DIR)/html/index.html\n"

# =============================================================================
# Installation système (optionnel)
# =============================================================================

PREFIX ?= /usr/local

## Installe les binaires dans $(PREFIX)/bin (par défaut /usr/local/bin).
install: all
	@printf "$(COLOR_BLUE)[INSTALL]$(COLOR_RESET) -> $(PREFIX)/bin\n"
	install -d $(PREFIX)/bin
	install -m 0755 $(SRV_BIN) $(PREFIX)/bin/psr2102-serveur
	install -m 0755 $(CLI_BIN) $(PREFIX)/bin/psr2102-client

# =============================================================================
# Nettoyage
# =============================================================================

## Supprime les binaires et objets de build.
clean:
	@printf "$(COLOR_YELLOW)[CLEAN]$(COLOR_RESET) Suppression de $(BUILD_DIR)/...\n"
	@rm -rf $(BUILD_DIR)
	@find . -name '*.o' -delete 2>/dev/null || true

## Suppression complète : build/ + docs générées + logs.
clean-all: clean
	@printf "$(COLOR_YELLOW)[CLEAN]$(COLOR_RESET) Suppression de docs/html, logs...\n"
	@rm -rf $(DOCS_DIR)/html $(DOCS_DIR)/latex $(DOCS_DIR)/xml
	@rm -f *.log $(TESTS_DIR)/*.log

# =============================================================================
# Aide
# =============================================================================

## Affiche cette aide.
help:
	@printf "\n$(COLOR_BLUE)PSR2102 Exercice 2 — Chat Client/Serveur GTK+$(COLOR_RESET)\n"
	@printf "================================================\n\n"
	@printf "Cibles disponibles :\n\n"
	@grep -E '^## ' Makefile | sed 's/## /  /'
	@printf "\n"
	@printf "Exemples :\n"
	@printf "  make all              # build serveur + client\n"
	@printf "  make serveur          # build serveur seulement\n"
	@printf "  make test             # lance tous les tests\n"
	@printf "  make release          # build optimisé -O2\n"
	@printf "  make docs             # génère la doc Doxygen\n"
	@printf "  make clean            # nettoie build/\n\n"
