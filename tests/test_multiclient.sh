#!/usr/bin/env bash
# =============================================================================
# tests/test_multiclient.sh - Test multi-client simultané (CDC T-08)
# =============================================================================
# Conformité : DC-11 - fork() par connexion, parallélisme N clients
# =============================================================================

set -u

SRV_BIN="${SRV_BIN:-./build/serveur}"
PORT="${PORT:-9090}"
HOST="${HOST:-127.0.0.1}"

RED=$'\033[1;31m'
GREEN=$'\033[1;32m'
YELLOW=$'\033[1;33m'
RESET=$'\033[0m'

printf "${YELLOW}=== Test multi-client simultané (CDC T-08) ===${RESET}\n"

if [[ ! -x "$SRV_BIN" ]]; then
    printf "${RED}[ERREUR]${RESET} Binaire introuvable : %s\n" "$SRV_BIN" >&2
    exit 1
fi

pkill -9 -f "$SRV_BIN" 2>/dev/null || true
sleep 0.5
"$SRV_BIN" > /tmp/psr2102_test_mc_srv.log 2>&1 &
SRV_PID=$!

# Attente active de la disponibilité effective du port.
for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
    if nc -z "$HOST" "$PORT" 2>/dev/null; then break; fi
    sleep 0.1
done

cleanup() {
    kill "$SRV_PID" 2>/dev/null || true
    wait "$SRV_PID" 2>/dev/null || true
    rm -f /tmp/psr2102_mc_*.out
}
trap cleanup EXIT INT TERM

# --- Lance 3 clients en parallèle, chacun pose une question différente ------
printf "  Lancement de 3 clients en parallèle...\n"

(printf 'Comment allez-vous ?\nAurevoir\n'; sleep 0.4) | \
    nc "$HOST" "$PORT" > /tmp/psr2102_mc_1.out 2>&1 &
PID1=$!

(printf 'Qui est le respo du master ?\nAurevoir\n'; sleep 0.4) | \
    nc "$HOST" "$PORT" > /tmp/psr2102_mc_2.out 2>&1 &
PID2=$!

(printf 'Les soutenances ?\nAurevoir\n'; sleep 0.4) | \
    nc "$HOST" "$PORT" > /tmp/psr2102_mc_3.out 2>&1 &
PID3=$!

wait $PID1 $PID2 $PID3

# --- Vérification des réponses individuelles --------------------------------
PASS=0
FAIL=0

check() {
    local file="$1"
    local needle="$2"
    if grep -q "$needle" "$file"; then
        printf "  ${GREEN}✓${RESET} %s contient « %s »\n" "$file" "$needle"
        PASS=$((PASS+1))
    else
        printf "  ${RED}✗${RESET} %s ne contient PAS « %s »\n" "$file" "$needle"
        printf "      Contenu : "
        cat "$file"
        printf "\n"
        FAIL=$((FAIL+1))
    fi
}

check /tmp/psr2102_mc_1.out "Je vais bien"
check /tmp/psr2102_mc_2.out "Dr. ATTA"
check /tmp/psr2102_mc_3.out "directeur de la pédagogie"

printf "\n"
if [[ $FAIL -eq 0 ]]; then
    printf "${GREEN}[OK]${RESET} %d/3 clients ont reçu leur réponse correcte (DC-11).\n" "$PASS"
    exit 0
else
    printf "${RED}[ECHEC]${RESET} %d/3 clients ont échoué.\n" "$FAIL"
    exit 1
fi
