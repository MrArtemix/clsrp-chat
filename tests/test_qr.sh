#!/usr/bin/env bash
# =============================================================================
# tests/test_qr.sh - Test des 4 questions/réponses imposées (CDC T-02..T-06)
# =============================================================================
# Dépendances : netcat (nc)
# Usage       : ./tests/test_qr.sh        (depuis la racine du projet)
# =============================================================================

set -u

# --- Configuration ----------------------------------------------------------
SRV_BIN="${SRV_BIN:-./build/serveur}"
PORT="${PORT:-9090}"
HOST="${HOST:-127.0.0.1}"

# --- Couleurs ANSI ----------------------------------------------------------
RED=$'\033[1;31m'
GREEN=$'\033[1;32m'
YELLOW=$'\033[1;33m'
RESET=$'\033[0m'

# --- Réponses attendues (CDC §4.1) ------------------------------------------
EXPECTED_Q1="Je vais bien DIEU fait grâce"
EXPECTED_Q2="Dr. ATTA/Dr. KOURAOGO/Dr. EDJA"
EXPECTED_Q3="C'est au directeur de la pédagogie d'en décider, aucune idée"
EXPECTED_Q4="A bientôt"
EXPECTED_DEF="Je n'ai pas compris votre question."

PASS=0
FAIL=0

# --- Fonctions utilitaires --------------------------------------------------

start_server() {
    if [[ ! -x "$SRV_BIN" ]]; then
        printf "${RED}[ERREUR]${RESET} Binaire introuvable : %s\n" "$SRV_BIN" >&2
        printf "         Lancez d'abord : make serveur\n" >&2
        exit 1
    fi
    # Nettoyage préventif : tuer tout serveur résiduel et attendre
    # la libération complète du port (TIME_WAIT + SO_REUSEADDR).
    pkill -9 -f "$SRV_BIN" 2>/dev/null || true
    sleep 0.5
    "$SRV_BIN" > /tmp/psr2102_test_qr_srv.log 2>&1 &
    SRV_PID=$!

    # Attente active : vérifier que le port répond effectivement.
    # Jusqu'à 20 tentatives (≈ 2 s) - évite les échecs de premiers nc.
    local ready=0
    for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
        if nc -z "$HOST" "$PORT" 2>/dev/null; then
            ready=1
            break
        fi
        sleep 0.1
    done

    if [[ $ready -eq 0 ]]; then
        printf "${RED}[ERREUR]${RESET} Le serveur n'écoute pas sur %s:%s après 2s.\n" "$HOST" "$PORT" >&2
        cat /tmp/psr2102_test_qr_srv.log >&2
        exit 1
    fi
    if ! kill -0 "$SRV_PID" 2>/dev/null; then
        printf "${RED}[ERREUR]${RESET} Le serveur n'est pas vivant.\n" >&2
        cat /tmp/psr2102_test_qr_srv.log >&2
        exit 1
    fi
}

stop_server() {
    if [[ -n "${SRV_PID:-}" ]]; then
        kill "$SRV_PID" 2>/dev/null || true
        wait "$SRV_PID" 2>/dev/null || true
    fi
}

trap stop_server EXIT INT TERM

assert_qr() {
    local label="$1"
    local question="$2"
    local expected="$3"

    local actual
    # `sleep 1.0` garde nc ouvert assez longtemps pour recevoir la réponse
    # avant que la fermeture de stdin ne le termine (BSD netcat sur macOS).
    # Délai conservateur : certaines machines sous charge nécessitent > 500ms.
    actual=$( (printf '%s\n' "$question"; sleep 1.0) | nc "$HOST" "$PORT" 2>/dev/null )

    if [[ "$actual" == *"$expected"* ]]; then
        printf "  ${GREEN}✓${RESET} %-12s : « %s » -> « %s »\n" "$label" "$question" "$expected"
        PASS=$((PASS+1))
    else
        printf "  ${RED}✗${RESET} %-12s : attendu «%s», reçu «%s»\n" "$label" "$expected" "$actual"
        FAIL=$((FAIL+1))
    fi
}

# --- Exécution des tests ----------------------------------------------------

printf "${YELLOW}=== Test Q/R PSR2102 (CDC T-02..T-06) ===${RESET}\n"

start_server

assert_qr "Q1"   "Comment allez-vous ?"             "$EXPECTED_Q1"
assert_qr "Q2"   "Qui est le respo du master ?"     "$EXPECTED_Q2"
assert_qr "Q3"   "Les soutenances auront lieu ?"    "$EXPECTED_Q3"
assert_qr "Q4"   "Aurevoir"                         "$EXPECTED_Q4"
assert_qr "DEF"  "Bonjour le monde quoi"            "$EXPECTED_DEF"

stop_server

printf "\n"
if [[ $FAIL -eq 0 ]]; then
    printf "${GREEN}[OK]${RESET} %d/%d tests passés.\n" "$PASS" "$((PASS+FAIL))"
    exit 0
else
    printf "${RED}[ECHEC]${RESET} %d/%d tests échoués.\n" "$FAIL" "$((PASS+FAIL))"
    exit 1
fi
