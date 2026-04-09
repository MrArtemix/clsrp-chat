#!/usr/bin/env bash
# =============================================================================
# tests/test_zombies.sh - Vérification 0 zombie après déconnexion (CDC T-07)
# =============================================================================
# Conformité : CDC §2.4 (DC-12) - sigaction(SIGCHLD) + waitpid(WNOHANG)
# Cible BNF-02 : 0 processus zombie après déconnexion client
# =============================================================================

set -u

SRV_BIN="${SRV_BIN:-./build/serveur}"
PORT="${PORT:-9090}"
HOST="${HOST:-127.0.0.1}"
N_CLIENTS="${N_CLIENTS:-5}"

RED=$'\033[1;31m'
GREEN=$'\033[1;32m'
YELLOW=$'\033[1;33m'
RESET=$'\033[0m'

printf "${YELLOW}=== Test 0 zombie (CDC T-07) ===${RESET}\n"

if [[ ! -x "$SRV_BIN" ]]; then
    printf "${RED}[ERREUR]${RESET} Binaire introuvable : %s\n" "$SRV_BIN" >&2
    exit 1
fi

# --- Démarre le serveur -----------------------------------------------------
pkill -9 -f "$SRV_BIN" 2>/dev/null || true
sleep 0.5
"$SRV_BIN" > /tmp/psr2102_test_zombies_srv.log 2>&1 &
SRV_PID=$!

# Attente active de la disponibilité effective du port.
for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
    if nc -z "$HOST" "$PORT" 2>/dev/null; then break; fi
    sleep 0.1
done

cleanup() {
    kill "$SRV_PID" 2>/dev/null || true
    wait "$SRV_PID" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

if ! kill -0 "$SRV_PID" 2>/dev/null; then
    printf "${RED}[ERREUR]${RESET} Le serveur n'a pas démarré.\n" >&2
    exit 1
fi

# --- Lance N clients qui se connectent et envoient Aurevoir -----------------
printf "  Lancement de %d clients consécutifs...\n" "$N_CLIENTS"
for i in $(seq 1 "$N_CLIENTS"); do
    (printf 'Comment allez-vous ?\nAurevoir\n'; sleep 0.2) | \
        nc "$HOST" "$PORT" >/dev/null 2>&1
done

# --- Délai pour permettre au handler SIGCHLD de récolter les fils -----------
sleep 0.5

# --- Vérification : combien de zombies sous le PID parent ? -----------------
ZOMBIE_COUNT=$(ps -o pid,ppid,stat,command -ax 2>/dev/null | \
               awk -v ppid="$SRV_PID" '$2 == ppid && $3 ~ /Z/' | wc -l | tr -d ' ')

printf "  Processus zombies détectés : ${YELLOW}%s${RESET}\n" "$ZOMBIE_COUNT"

if [[ "$ZOMBIE_COUNT" == "0" ]]; then
    printf "${GREEN}[OK]${RESET} Conformité DC-12 - 0 zombie après %d déconnexions.\n" "$N_CLIENTS"
    exit 0
else
    printf "${RED}[ECHEC]${RESET} %s zombie(s) détecté(s) - DC-12 violé.\n" "$ZOMBIE_COUNT"
    ps -o pid,ppid,stat,command -ax | awk -v ppid="$SRV_PID" '$2 == ppid && $3 ~ /Z/'
    exit 1
fi
