# =============================================================================
# Dockerfile - PSR2102 Exercice 2 : Chat Client/Serveur GTK+
# =============================================================================
# Image cible  : Ubuntu 22.04 LTS (conformité CDC §13.1 - prérequis)
# Contient    : gcc, make, libgtk2.0-dev, netcat, procps, valgrind, gdb
# Usage local :
#   docker build -f docker/Dockerfile -t psr2102-ex2 .
#   docker run --rm -it -v "$PWD:/workspace" psr2102-ex2
# =============================================================================

FROM ubuntu:22.04

LABEL maintainer="Étudiant M1 CIO&BC <etudiant@uvci.edu.ci>"
LABEL project="PSR2102 - Chat Client/Serveur GTK+"
LABEL version="2.0"

# --- Variables d'environnement -----------------------------------------------
ENV DEBIAN_FRONTEND=noninteractive
ENV TZ=Africa/Abidjan
ENV LANG=C.UTF-8
ENV LC_ALL=C.UTF-8

# --- Installation des paquets nécessaires ------------------------------------
# - build-essential : gcc, make, libc-dev (CDC §13.1)
# - libgtk2.0-dev   : toolkit GTK+ 2.0 (DC-16)
# - pkg-config      : flags GTK+ au build (CDC §11.1)
# - netcat-openbsd  : test Q/R serveur (CDC §11.2)
# - procps          : ps aux pour vérification zombies (CDC T-07)
# - valgrind, gdb   : debug fuites/fils (CDC §10 stack technique)
# - doxygen         : génération doc (CDC P7)
# - dbus-x11, libgl1: dépendances X11 GUI
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        gcc \
        make \
        pkg-config \
        libgtk2.0-dev \
        libgtk2.0-0 \
        netcat-openbsd \
        procps \
        valgrind \
        gdb \
        doxygen \
        graphviz \
        ca-certificates \
        dbus-x11 \
        libgl1-mesa-glx \
        libglib2.0-0 \
        nano \
        less \
    && rm -rf /var/lib/apt/lists/*

# --- Vérification des versions installées ------------------------------------
RUN gcc --version | head -1 && \
    pkg-config --modversion gtk+-2.0 && \
    nc -h 2>&1 | head -1 || true

# --- Création d'un utilisateur non-root pour le développement ----------------
ARG USER=dev
ARG UID=1000
ARG GID=1000
RUN groupadd -g $GID $USER && \
    useradd -u $UID -g $GID -m -s /bin/bash $USER

# --- Répertoire de travail (mounter le repo ici) -----------------------------
WORKDIR /workspace
RUN chown -R $USER:$USER /workspace

USER $USER

# --- Variables d'environnement utilisateur (X11) -----------------------------
ENV DISPLAY=host.docker.internal:0
ENV NO_AT_BRIDGE=1

# --- Commande par défaut : shell interactif ---------------------------------
CMD ["/bin/bash"]
