# Docker - PSR2102 Exercice 2

Conteneurisation Ubuntu 22.04 LTS pour développement et test conformes au CDC.

## 1. Build de l'image

```bash
cd "Exercice II"
docker compose -f docker/docker-compose.yml build
```

## 2. Lancement du conteneur de développement

```bash
docker compose -f docker/docker-compose.yml up -d dev
docker compose -f docker/docker-compose.yml exec dev bash
```

À l'intérieur du conteneur :

```bash
make all              # build serveur + client
make test             # lance les tests netcat
./build/serveur &     # serveur en arrière-plan
./build/client_gtk    # client GTK+ (nécessite X11)
```

## 3. Configuration X11 pour la GUI sur macOS

Le client GTK+ nécessite un serveur X11 sur l'hôte. Sur macOS :

### Installation de XQuartz (une seule fois)

```bash
brew install --cask xquartz
```

Puis dans **XQuartz -> Preferences -> Security**, cocher :
- ✅ « Authenticate connections »
- ✅ « Allow connections from network clients »

Redémarrer XQuartz.

### Avant chaque session

```bash
open -a XQuartz
xhost + 127.0.0.1
```

Puis lancer le conteneur - la fenêtre GTK+ devrait s'afficher via XQuartz.

## 4. Test du serveur seul (sans GUI)

```bash
docker compose -f docker/docker-compose.yml run --rm dev bash -c \
    "make serveur && ./build/serveur"
```

Dans un autre terminal :

```bash
docker compose -f docker/docker-compose.yml exec dev bash -c \
    "echo 'Comment allez-vous ?' | nc 127.0.0.1 9090"
```

## 5. Vérification 0 zombie (CDC T-07)

```bash
docker compose -f docker/docker-compose.yml exec dev bash -c \
    "ps aux | awk '\$8 ~ /Z/'"
```

## 6. Nettoyage

```bash
docker compose -f docker/docker-compose.yml down
docker rmi psr2102-ex2:latest
```
