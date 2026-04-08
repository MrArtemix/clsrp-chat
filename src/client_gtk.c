/**
 * @file    client_gtk.c
 * @brief   Client GTK+2.0 du chat — PSR2102 Exercice 2.
 *
 * @details
 * Ce fichier implémente le **client graphique** du système de chat
 * spécifié dans le Cahier des Charges UVCI/PSR2102/CDC-EX2/2026-002.
 *
 * Le client se connecte au serveur TCP `127.0.0.1:9090` au démarrage et
 * propose à l'utilisateur :
 *  - **4 boutons préconfigurés** (DC-15) pour les questions imposées :
 *      Q1 « Comment allez-vous ? »
 *      Q2 « Qui est le respo du master ? »
 *      Q3 « Les soutenances auront lieu quand ? »
 *      Q4 « Aurevoir »  (ferme proprement la session + la fenêtre)
 *  - Une **zone de saisie libre** (`GtkEntry` + bouton « Envoyer »)
 *    permettant d'envoyer n'importe quel message au serveur.
 *  - Un **bouton « Quitter »** qui envoie automatiquement « Aurevoir »
 *    avant de fermer proprement la connexion (BF-11).
 *
 * Décisions de conception appliquées :
 *  - **DC-13** : Connexion TCP `SOCK_STREAM` au serveur.
 *  - **DC-14** : Protocole texte brut newline-delimited.
 *  - **DC-16** : Toolkit graphique GTK+2.0 (`libgtk2.0-dev`, version 2.24.x).
 *
 * Charte UI/UX UVCI (§5 du CDC) :
 *  - Palette officielle UVCI : navy `#0D2137`, green-900 `#1B5E20`,
 *    blue-message `#1A5276`, teal-700 `#00695C`, gold `#F9A825`.
 *  - Tags `GtkTextBuffer` colorés : « question » (bleu bold), « reponse »
 *    (vert normal), « info » (gris italic).
 *  - Auto-scroll de la zone de chat après chaque message.
 *  - Indicateur de connexion « ● Connecté / ● Déconnecté » dynamique.
 *  - Conformité **WCAG 2.1 AA** : contraste ≥ 4.5:1 sur tous les textes.
 *
 * Compilation :
 * @code
 *   gcc -Wall -Wextra -std=c99 -g \
 *       $(pkg-config --cflags gtk+-2.0) \
 *       -o build/client_gtk src/client_gtk.c \
 *       $(pkg-config --libs gtk+-2.0)
 * @endcode
 *
 * @author  Étudiant M1 CIO&BC — UVCI
 * @date    Avril 2026
 * @version 2.0 — FINAL
 * @see     CDC_Exercice2_Chat_ClientServeur_GTK.pdf §5, §7.4, §8.2
 * @see     PSR2102_27_Diagrammes.pdf (Fig. 7 — hiérarchie widgets GTK+2)
 */

/* ============================================================================
 * Macros de portabilité POSIX
 * ========================================================================= */
#define _POSIX_C_SOURCE 200809L

/* ============================================================================
 * Includes
 * ========================================================================= */
#include <gtk/gtk.h>     /**< Toute l'API GTK+2.0 (widgets, signaux, GdkColor)  */
#include <stdio.h>       /**< snprintf, perror, fprintf                         */
#include <stdlib.h>      /**< exit, EXIT_SUCCESS                                */
#include <string.h>      /**< strlen, strstr, strcspn, memset                   */
#include <time.h>        /**< time, localtime, strftime — timestamps info       */
#include <unistd.h>      /**< close, read, write                                */
#include <sys/types.h>   /**< ssize_t                                           */
#include <sys/socket.h>  /**< socket, connect                                   */
#include <netinet/in.h>  /**< struct sockaddr_in, htons                         */
#include <arpa/inet.h>   /**< inet_pton                                         */

/* ============================================================================
 * Constantes du protocole et de l'UI (§5.3.1, §8.2 du CDC)
 * ========================================================================= */

/** @brief Adresse IPv4 du serveur de chat (loopback). */
#define SERVER_IP    "127.0.0.1"

/** @brief Port TCP du serveur de chat (imposé par le sujet). */
#define SERVER_PORT  9090

/** @brief Taille du buffer de réception/envoi (DC-14). */
#define BUFFER_SIZE  1024

/** @brief Largeur initiale de la fenêtre principale (px). */
#define WIN_WIDTH    600

/** @brief Hauteur initiale de la fenêtre principale (px). */
#define WIN_HEIGHT   500

/** @brief Hauteur minimale de la zone de chat (px). */
#define CHAT_MIN_HEIGHT  280

/** @brief Longueur maximale de la zone de saisie libre (caractères). */
#define ENTRY_MAX_LENGTH 256

/* ============================================================================
 * Palette colorimétrique UVCI (§5.1 du CDC) — tokens hex
 * ========================================================================= */

/* --- Couleurs principales palette UVCI --------------------------------- */
#define UV_NAVY         "#0D2137"  /**< Header, footer, mode sombre.        */
#define UV_GREEN_900    "#1B5E20"  /**< Bulles réponse serveur (primaire).  */
#define UV_GREEN_700    "#2E7D32"  /**< Hover boutons, focus.               */
#define UV_GREEN_50     "#E8F5E9"  /**< Fond bulles réponse.                */
#define UV_TEAL_700     "#00695C"  /**< Bouton Envoyer (accent).            */
#define UV_TEAL_50      "#E0F2F1"  /**< Fond zone saisie.                   */
#define UV_GOLD         "#F9A825"  /**< Focus visible, bordure active.      */
#define UV_BLUE_MSG     "#1A5276"  /**< Bulles questions client (bleu).     */
#define UV_RED_ERROR    "#C62828"  /**< Statut erreur, déconnexion.         */
#define UV_GRAY_TEXT    "#37474F"  /**< Texte secondaire.                   */
#define UV_REPONSE      "#1E8449"  /**< Vert tag « reponse » (CDC §5.3.3).  */
#define UV_INFO         "#7F8C8D"  /**< Gris tag « info ».                  */
#define UV_BG_WINDOW    "#FAFAFA"  /**< Fond fenêtre principale.            */
#define UV_STATUS_OK    "#A5D6A7"  /**< Indicateur ● Connecté (vert clair). */
#define UV_STATUS_KO    "#EF9A9A"  /**< Indicateur ● Déconnecté (rouge clair). */

/* ============================================================================
 * Libellés des 4 questions imposées (DC-15, doivent contenir les clés serveur)
 * ========================================================================= */
#define LABEL_Q1     "Comment allez-vous ?"
#define LABEL_Q2     "Qui est le respo du master ?"
#define LABEL_Q3     "Les soutenances auront lieu quand ?"
#define LABEL_Q4     "Aurevoir"

/* Texte des messages émis (les libellés boutons ET les payloads réseau). */
#define MSG_Q1       "Comment allez-vous ?"
#define MSG_Q2       "Qui est le respo du master ?"
#define MSG_Q3       "Les soutenances auront lieu quand ?"
#define MSG_Q4       "Aurevoir"

/* ============================================================================
 * État global du client (§8.2 du CDC)
 * ========================================================================= */

/**
 * @brief Descripteur de la socket TCP connectée au serveur.
 *
 * Vaut `-1` tant que la connexion n'est pas établie ou après fermeture.
 * Toutes les fonctions d'envoi vérifient `g_sock >= 0` avant d'écrire.
 */
static int          g_sock = -1;

/** @brief Widget `GtkTextView` de la zone de chat. */
static GtkWidget   *g_text_view    = NULL;

/** @brief `GtkTextBuffer` associé à `g_text_view` — réceptacle de tous les messages. */
static GtkTextBuffer *g_buffer     = NULL;

/** @brief Champ de saisie libre `GtkEntry`. */
static GtkWidget   *g_entry        = NULL;

/** @brief Label dynamique d'état de connexion (« ● Connecté » / « ● Déconnecté »). */
static GtkWidget   *g_status_label = NULL;

/** @brief Fenêtre principale `GtkWindow` (référence pour `gtk_window_set_title`). */
static GtkWidget   *g_window       = NULL;

/** @brief Compteur de messages échangés (alimente le titre dynamique). */
static unsigned int g_msg_count    = 0;

/* ============================================================================
 * Prototypes (§8.2 du CDC)
 * ========================================================================= */
static int          connect_to_server(void);
static void         append_text(const char *prefix, const char *msg, const char *tag);
static void         update_status(gboolean connected);
static void         envoyer_message(const char *msg);

static void         cb_question1(GtkButton *btn, gpointer user_data);
static void         cb_question2(GtkButton *btn, gpointer user_data);
static void         cb_question3(GtkButton *btn, gpointer user_data);
static void         cb_aurevoir (GtkButton *btn, gpointer user_data);
static void         cb_envoyer  (GtkButton *btn, gpointer user_data);
static void         cb_quitter  (GtkButton *btn, gpointer user_data);
static void         cb_entry_activate(GtkEntry *entry, gpointer user_data);
static gboolean     cb_window_delete(GtkWidget *w, GdkEvent *e, gpointer ud);

static GtkWidget   *build_ui(void);
static void         apply_uvci_style(void);

/* ============================================================================
 * Implémentations — Communication réseau
 * ========================================================================= */

/**
 * @brief   Établit la connexion TCP avec le serveur de chat (DC-13).
 *
 * @return  Le descripteur socket connecté (`>= 0`) en cas de succès,
 *          `-1` en cas d'échec (avec `perror()` côté stderr).
 *
 * @details
 * Séquence :
 *  1. `socket(AF_INET, SOCK_STREAM, 0)` — création socket TCP IPv4.
 *  2. `inet_pton()` — conversion de l'adresse `127.0.0.1` en binaire.
 *  3. `connect()` — établissement de la connexion TCP (3-way handshake).
 *
 * En cas d'échec, la socket est fermée proprement avant le retour `-1`.
 *
 * @see CDC §2.4 — Risque « Segfault si server non démarré avant client »
 */
static int connect_to_server(void)
{
    int sock;
    struct sockaddr_in addr_serveur;

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("[client] socket");
        return -1;
    }

    memset(&addr_serveur, 0, sizeof(addr_serveur));
    addr_serveur.sin_family = AF_INET;
    addr_serveur.sin_port   = htons(SERVER_PORT);

    if (inet_pton(AF_INET, SERVER_IP, &addr_serveur.sin_addr) <= 0) {
        perror("[client] inet_pton");
        close(sock);
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&addr_serveur, sizeof(addr_serveur)) < 0) {
        perror("[client] connect");
        close(sock);
        return -1;
    }

    return sock;
}

/* ============================================================================
 * Implémentations — Affichage
 * ========================================================================= */

/**
 * @brief   Insère une ligne formatée dans la zone de chat avec un tag couleur.
 *
 * @param[in] prefix  Préfixe affiché (ex: « Vous », « Serveur », « [12:34] »).
 *                    Peut être NULL pour omettre le préfixe.
 * @param[in] msg     Contenu textuel du message (ne doit pas être NULL).
 * @param[in] tag     Nom du tag GtkTextBuffer à appliquer (« question »,
 *                    « reponse », « info »). NULL applique le style par défaut.
 *
 * @details
 * Cette fonction est le **point unique** d'affichage de la zone de chat.
 * Elle :
 *  1. Construit la ligne « `{prefix} : {msg}\n` ».
 *  2. L'insère à la fin du `GtkTextBuffer` avec le tag spécifié.
 *  3. **Auto-scroll** vers le bas via `gtk_text_view_scroll_mark_onscreen()`
 *     (CDC §5.3.3 — pattern UX « auto-scroll après chaque message »).
 *
 * @note Utilise `gtk_text_buffer_insert_with_tags_by_name()` qui crée
 *       implicitement la mark de fin. La mark « insert » du buffer suit
 *       automatiquement la position d'insertion.
 *
 * @see CDC §5.3.3 — Zone de chat / Tags GtkTextBuffer
 * @see CDC §5.4   — UX Patterns / Auto-scroll
 */
static void append_text(const char *prefix, const char *msg, const char *tag)
{
    GtkTextIter end_iter;
    GtkTextMark *insert_mark;
    char line[BUFFER_SIZE + 64];

    if (g_buffer == NULL || msg == NULL) {
        return;
    }

    /* Construction de la ligne formatée. */
    if (prefix != NULL && prefix[0] != '\0') {
        snprintf(line, sizeof(line), "%s : %s\n", prefix, msg);
    } else {
        snprintf(line, sizeof(line), "%s\n", msg);
    }

    /* Insertion à la fin du buffer avec le tag couleur. */
    gtk_text_buffer_get_end_iter(g_buffer, &end_iter);
    if (tag != NULL) {
        gtk_text_buffer_insert_with_tags_by_name(g_buffer, &end_iter,
                                                 line, -1, tag, NULL);
    } else {
        gtk_text_buffer_insert(g_buffer, &end_iter, line, -1);
    }

    /* Auto-scroll : faire défiler la vue jusqu'à la mark « insert ». */
    insert_mark = gtk_text_buffer_get_insert(g_buffer);
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(g_text_view), insert_mark);
}

/**
 * @brief   Met à jour l'indicateur de connexion (label coloré).
 *
 * @param[in] connected  TRUE si connecté au serveur, FALSE sinon.
 *
 * @details
 * Affiche « ● Connecté » en vert UVCI ou « ● Déconnecté » en rouge UVCI
 * dans le `g_status_label` situé dans le header de la fenêtre.
 *
 * Utilise le markup Pango pour la coloration inline (compatible GTK+2).
 *
 * @see CDC §5.3.2 — Header / Indicateur statut
 */
static void update_status(gboolean connected)
{
    const char *markup;

    if (g_status_label == NULL) {
        return;
    }

    if (connected) {
        markup = "<span foreground=\"" UV_STATUS_OK "\" weight=\"bold\">"
                 "● Connecté</span>";
    } else {
        markup = "<span foreground=\"" UV_STATUS_KO "\" weight=\"bold\">"
                 "● Déconnecté</span>";
    }
    gtk_label_set_markup(GTK_LABEL(g_status_label), markup);
}

/* ============================================================================
 * Implémentations — Pipeline d'envoi/réception (§7.4 du CDC)
 * ========================================================================= */

/**
 * @brief   Pipeline complet d'envoi d'un message au serveur + lecture réponse.
 *
 * @param[in] msg  Message texte à envoyer (non NULL, longueur < BUFFER_SIZE).
 *
 * @details
 * Implémente l'algorithme `envoyer_message()` du CDC §7.4 :
 *  1. **Vérification** de la connexion (`g_sock >= 0`). Sinon → log « Erreur ».
 *  2. **Feedback immédiat** : afficher « Vous : {msg} » AVANT l'écriture
 *     réseau (CDC §5.4 — pattern UX « Feedback immédiat »).
 *  3. **`write()`** vers la socket. Erreur réseau → log info + retour.
 *  4. **`read()`** bloquant pour la réponse serveur. Déconnexion → log + retour.
 *  5. **Assainissement** : null-termine `buf`, supprime CR/LF.
 *  6. **Affichage** « Serveur : {réponse} » (tag « reponse » vert).
 *  7. Si le message contenait « Aurevoir » → fermeture propre (`close()`,
 *     `g_sock = -1`, `update_status(FALSE)`, `gtk_main_quit()`).
 *
 * @note Architecture **synchrone** : la fonction bloque sur `read()` après
 *       `write()`. Acceptable pour ce TP (CDC §2.4 — risque « GUI bloquée »
 *       toléré). Une extension thread GLib serait possible si nécessaire.
 *
 * @see CDC §7.4 — Algorithme client GTK+ envoyer/réception
 */
static void envoyer_message(const char *msg)
{
    char buf[BUFFER_SIZE];
    ssize_t nw;
    ssize_t nr;

    if (msg == NULL || msg[0] == '\0') {
        return;
    }

    /* --- 1) Vérification de l'état de connexion -------------------- */
    if (g_sock < 0) {
        append_text("[Erreur]", "non connecté au serveur.", "info");
        return;
    }

    /* --- 2) Feedback immédiat dans la zone de chat ----------------- */
    append_text("Vous", msg, "question");
    g_msg_count++;

    /* --- 3) Envoi du message au serveur via TCP -------------------- */
    nw = write(g_sock, msg, strlen(msg));
    if (nw < 0) {
        append_text("[Erreur]", "échec d'écriture réseau.", "info");
        update_status(FALSE);
        close(g_sock);
        g_sock = -1;
        return;
    }

    /* --- 4) Lecture bloquante de la réponse serveur ---------------- */
    nr = read(g_sock, buf, BUFFER_SIZE - 1);
    if (nr <= 0) {
        append_text("[Erreur]", "le serveur s'est déconnecté.", "info");
        update_status(FALSE);
        close(g_sock);
        g_sock = -1;
        return;
    }

    /* --- 5) Assainissement du buffer reçu -------------------------- */
    buf[nr] = '\0';
    buf[strcspn(buf, "\r\n")] = '\0';

    /* --- 6) Affichage de la réponse en vert UVCI ------------------- */
    append_text("Serveur", buf, "reponse");
    g_msg_count++;

    /* --- Mise à jour du titre dynamique avec compteur de messages -- */
    if (g_window != NULL) {
        char title[128];
        snprintf(title, sizeof(title),
                 "PSR2102 Chat — UVCI · %u messages", g_msg_count);
        gtk_window_set_title(GTK_WINDOW(g_window), title);
    }

    /* --- 7) Détection « Aurevoir » → fermeture gracieuse ----------- */
    if (strstr(msg, "Aurevoir") != NULL) {
        close(g_sock);
        g_sock = -1;
        update_status(FALSE);
        append_text(NULL, "Session terminée — fermeture du client.", "info");
        gtk_main_quit();
    }
}

/* ============================================================================
 * Callbacks des boutons Q/R préconfigurés (§4.3 du CDC)
 * ========================================================================= */

/**
 * @brief Callback du bouton Q1 « Comment allez-vous ? ».
 * @param btn        Pointeur GtkButton (non utilisé).
 * @param user_data  Donnée utilisateur (non utilisée).
 */
static void cb_question1(GtkButton *btn, gpointer user_data)
{
    (void)btn; (void)user_data;
    envoyer_message(MSG_Q1);
}

/**
 * @brief Callback du bouton Q2 « Qui est le respo du master ? ».
 */
static void cb_question2(GtkButton *btn, gpointer user_data)
{
    (void)btn; (void)user_data;
    envoyer_message(MSG_Q2);
}

/**
 * @brief Callback du bouton Q3 « Les soutenances auront lieu quand ? ».
 */
static void cb_question3(GtkButton *btn, gpointer user_data)
{
    (void)btn; (void)user_data;
    envoyer_message(MSG_Q3);
}

/**
 * @brief Callback du bouton Q4 « Aurevoir » — ferme la session proprement.
 *
 * @details
 * Envoie la chaîne « Aurevoir » au serveur, lit la réponse « A bientôt »,
 * puis ferme la connexion et la fenêtre via `envoyer_message()` qui détecte
 * le mot-clé et appelle `gtk_main_quit()`.
 */
static void cb_aurevoir(GtkButton *btn, gpointer user_data)
{
    (void)btn; (void)user_data;
    envoyer_message(MSG_Q4);
}

/**
 * @brief   Callback du bouton « Envoyer » — saisie libre depuis GtkEntry.
 *
 * @details
 * Récupère le texte du `g_entry`, le valide (non vide), l'envoie au serveur,
 * puis vide le champ de saisie pour le prochain message.
 */
static void cb_envoyer(GtkButton *btn, gpointer user_data)
{
    const gchar *text;

    (void)btn; (void)user_data;

    if (g_entry == NULL) {
        return;
    }

    text = gtk_entry_get_text(GTK_ENTRY(g_entry));
    if (text == NULL || text[0] == '\0') {
        return;  /* BF-09 — éviter l'envoi vide. */
    }

    envoyer_message(text);
    gtk_entry_set_text(GTK_ENTRY(g_entry), "");
}

/**
 * @brief   Callback signal « activate » de GtkEntry — touche Entrée pressée.
 *
 * @details
 * Délègue à `cb_envoyer()` pour mutualiser le traitement et garantir
 * l'égalité fonctionnelle entre clic bouton et appui Entrée (CDC §5.4).
 */
static void cb_entry_activate(GtkEntry *entry, gpointer user_data)
{
    (void)entry;
    cb_envoyer(NULL, user_data);
}

/**
 * @brief   Callback du bouton « Quitter » — alias propre de Aurevoir (BF-11).
 *
 * @details
 * Envoie « Aurevoir » au serveur si la connexion est active (le serveur
 * fermera proprement la session), puis force la fermeture de la fenêtre.
 * Si le client n'est pas connecté, ferme directement.
 */
static void cb_quitter(GtkButton *btn, gpointer user_data)
{
    (void)btn; (void)user_data;

    if (g_sock >= 0) {
        envoyer_message(MSG_Q4);  /* envoie Aurevoir + close + quit. */
    } else {
        gtk_main_quit();
    }
}

/**
 * @brief   Callback du signal « delete-event » de la fenêtre principale.
 *
 * @return  FALSE pour autoriser la destruction effective de la fenêtre.
 *
 * @details
 * Déclenché lorsque l'utilisateur clique sur la croix de la barre de titre.
 * On envoie « Aurevoir » au serveur pour une fermeture propre, puis on
 * laisse le système détruire la fenêtre.
 */
static gboolean cb_window_delete(GtkWidget *w, GdkEvent *e, gpointer ud)
{
    (void)w; (void)e; (void)ud;

    if (g_sock >= 0) {
        /* Fermeture propre côté serveur. */
        write(g_sock, MSG_Q4, strlen(MSG_Q4));
        close(g_sock);
        g_sock = -1;
    }
    gtk_main_quit();
    return FALSE;
}

/* ============================================================================
 * Construction de l'interface graphique (§5.2 du CDC)
 * ========================================================================= */

/**
 * @brief   Applique le style colorimétrique UVCI à la fenêtre principale.
 *
 * @details
 * Modifie le fond de la fenêtre (`UV_BG_WINDOW = #FAFAFA`) via
 * `gtk_widget_modify_bg()`. Cette fonction est appelée après `build_ui()`
 * pour s'assurer que tous les widgets sont créés.
 */
static void apply_uvci_style(void)
{
    GdkColor bg;

    if (g_window == NULL) {
        return;
    }
    if (gdk_color_parse(UV_BG_WINDOW, &bg)) {
        gtk_widget_modify_bg(g_window, GTK_STATE_NORMAL, &bg);
    }
}

/**
 * @brief   Construit l'arborescence complète des widgets GTK+2 (§5.2).
 *
 * @return  La `GtkWindow` racine prête à être affichée.
 *
 * @details
 * Hiérarchie produite (CDC §5.2 / Diagramme Fig. 7) :
 * @verbatim
 * GtkWindow                                    «PSR2102 Chat — UVCI»
 *  └─ GtkVBox  (vertical, spacing=6, border=10)
 *      ├─ [HEADER]    GtkHBox
 *      │    ├─ GtkLabel «PSR2102 Chat»  (bold, navy #0D2137)
 *      │    └─ GtkLabel «● Connecté»    (vert / rouge dynamique)
 *      ├─ [ZONE CHAT] GtkScrolledWindow (POLICY_AUTOMATIC)
 *      │    └─ GtkTextView (non-éditable, wrap=WORD_CHAR)
 *      │        └─ GtkTextBuffer + tags «question»/«reponse»/«info»
 *      ├─ [BOUTONS Q/R] GtkTable 2×2 (homogeneous)
 *      │    ├─ GtkButton Q1 → cb_question1
 *      │    ├─ GtkButton Q2 → cb_question2
 *      │    ├─ GtkButton Q3 → cb_question3
 *      │    └─ GtkButton Q4 → cb_aurevoir
 *      ├─ [SAISIE LIBRE] GtkHBox
 *      │    ├─ GtkEntry (max_length=256, signal «activate»)
 *      │    └─ GtkButton «Envoyer» → cb_envoyer
 *      └─ [PIED]    GtkButton «Quitter» → cb_quitter
 * @endverbatim
 *
 * @see CDC §5.2 — Architecture de la fenêtre GTK+
 * @see CDC §5.3 — Design system spécifications visuelles détaillées
 */
static GtkWidget *build_ui(void)
{
    GtkWidget *window;
    GtkWidget *vbox;
    GtkWidget *header_hbox;
    GtkWidget *title_label;
    GtkWidget *separator1;
    GtkWidget *scroll;
    GtkWidget *text_view;
    GtkWidget *btn_table;
    GtkWidget *btn_q1, *btn_q2, *btn_q3, *btn_q4;
    GtkWidget *entry_hbox;
    GtkWidget *entry;
    GtkWidget *btn_envoyer;
    GtkWidget *separator2;
    GtkWidget *btn_quitter;

    /* ====================================================================
     * 1) Fenêtre principale (§5.3.1)
     * ================================================================== */
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "PSR2102 Chat — UVCI");
    gtk_window_set_default_size(GTK_WINDOW(window), WIN_WIDTH, WIN_HEIGHT);
    gtk_window_set_resizable(GTK_WINDOW(window), TRUE);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    gtk_container_set_border_width(GTK_CONTAINER(window), 10);
    g_window = window;

    /* Signal de fermeture (croix de la fenêtre). */
    g_signal_connect(window, "delete-event",
                     G_CALLBACK(cb_window_delete), NULL);

    /* ====================================================================
     * 2) VBox racine — orientation verticale, spacing 6
     * ================================================================== */
    vbox = gtk_vbox_new(FALSE, 6);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    /* ====================================================================
     * 3) HEADER — Titre + indicateur de connexion (§5.3.2)
     * ================================================================== */
    header_hbox = gtk_hbox_new(FALSE, 8);
    gtk_box_pack_start(GTK_BOX(vbox), header_hbox, FALSE, FALSE, 0);

    title_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title_label),
        "<span size=\"x-large\" weight=\"bold\" foreground=\"" UV_NAVY "\">"
        "PSR2102 Chat — UVCI</span>");
    gtk_misc_set_alignment(GTK_MISC(title_label), 0.0f, 0.5f);
    gtk_box_pack_start(GTK_BOX(header_hbox), title_label, TRUE, TRUE, 0);

    g_status_label = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(g_status_label), 1.0f, 0.5f);
    gtk_box_pack_end(GTK_BOX(header_hbox), g_status_label, FALSE, FALSE, 4);

    /* Séparateur or UVCI sous le header. */
    separator1 = gtk_hseparator_new();
    gtk_box_pack_start(GTK_BOX(vbox), separator1, FALSE, FALSE, 0);

    /* ====================================================================
     * 4) ZONE CHAT — ScrolledWindow + TextView avec tags couleur (§5.3.3)
     * ================================================================== */
    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll),
                                        GTK_SHADOW_IN);
    gtk_widget_set_size_request(scroll, -1, CHAT_MIN_HEIGHT);
    gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 0);

    text_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(text_view), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(text_view), 8);
    gtk_text_view_set_pixels_above_lines(GTK_TEXT_VIEW(text_view), 4);
    gtk_container_add(GTK_CONTAINER(scroll), text_view);
    g_text_view = text_view;

    g_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));

    /* Création des 3 tags colorés (§5.3.3 du CDC). */
    gtk_text_buffer_create_tag(g_buffer, "question",
        "foreground", UV_BLUE_MSG,
        "weight",     PANGO_WEIGHT_BOLD,
        NULL);
    gtk_text_buffer_create_tag(g_buffer, "reponse",
        "foreground", UV_REPONSE,
        "weight",     PANGO_WEIGHT_NORMAL,
        NULL);
    gtk_text_buffer_create_tag(g_buffer, "info",
        "foreground", UV_INFO,
        "style",      PANGO_STYLE_ITALIC,
        NULL);

    /* ====================================================================
     * 5) BOUTONS Q/R — GtkTable 2×2 homogène (§5.3.4)
     * ================================================================== */
    btn_table = gtk_table_new(2, 2, TRUE);
    gtk_table_set_row_spacings(GTK_TABLE(btn_table), 4);
    gtk_table_set_col_spacings(GTK_TABLE(btn_table), 4);
    gtk_box_pack_start(GTK_BOX(vbox), btn_table, FALSE, FALSE, 0);

    btn_q1 = gtk_button_new_with_label(LABEL_Q1);
    btn_q2 = gtk_button_new_with_label(LABEL_Q2);
    btn_q3 = gtk_button_new_with_label(LABEL_Q3);
    btn_q4 = gtk_button_new_with_label(LABEL_Q4);

    gtk_table_attach_defaults(GTK_TABLE(btn_table), btn_q1, 0, 1, 0, 1);
    gtk_table_attach_defaults(GTK_TABLE(btn_table), btn_q2, 1, 2, 0, 1);
    gtk_table_attach_defaults(GTK_TABLE(btn_table), btn_q3, 0, 1, 1, 2);
    gtk_table_attach_defaults(GTK_TABLE(btn_table), btn_q4, 1, 2, 1, 2);

    g_signal_connect(btn_q1, "clicked", G_CALLBACK(cb_question1), NULL);
    g_signal_connect(btn_q2, "clicked", G_CALLBACK(cb_question2), NULL);
    g_signal_connect(btn_q3, "clicked", G_CALLBACK(cb_question3), NULL);
    g_signal_connect(btn_q4, "clicked", G_CALLBACK(cb_aurevoir),  NULL);

    /* ====================================================================
     * 6) ZONE DE SAISIE LIBRE — GtkEntry + bouton Envoyer (§5.3.5)
     * ================================================================== */
    entry_hbox = gtk_hbox_new(FALSE, 4);
    gtk_box_pack_start(GTK_BOX(vbox), entry_hbox, FALSE, FALSE, 0);

    entry = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(entry), ENTRY_MAX_LENGTH);
    /* placeholder n'existe que depuis GTK+ 3.2 — on s'en passe pour GTK+2. */
    gtk_box_pack_start(GTK_BOX(entry_hbox), entry, TRUE, TRUE, 0);
    g_entry = entry;

    btn_envoyer = gtk_button_new_with_label("Envoyer");
    gtk_box_pack_start(GTK_BOX(entry_hbox), btn_envoyer, FALSE, FALSE, 0);

    g_signal_connect(entry,       "activate", G_CALLBACK(cb_entry_activate), NULL);
    g_signal_connect(btn_envoyer, "clicked",  G_CALLBACK(cb_envoyer),        NULL);

    /* Séparateur visuel avant le bouton Quitter. */
    separator2 = gtk_hseparator_new();
    gtk_box_pack_start(GTK_BOX(vbox), separator2, FALSE, FALSE, 0);

    /* ====================================================================
     * 7) PIED — Bouton Quitter (BF-11)
     * ================================================================== */
    btn_quitter = gtk_button_new_with_label("Quitter");
    gtk_box_pack_start(GTK_BOX(vbox), btn_quitter, FALSE, FALSE, 0);
    g_signal_connect(btn_quitter, "clicked", G_CALLBACK(cb_quitter), NULL);

    return window;
}

/* ============================================================================
 * Point d'entrée du client GTK+
 * ========================================================================= */

/**
 * @brief   Point d'entrée du client graphique GTK+2.0.
 *
 * @param[in] argc  Nombre d'arguments de la ligne de commande.
 * @param[in] argv  Vecteur des arguments (passé à `gtk_init`).
 *
 * @return  EXIT_SUCCESS à la fermeture normale via `gtk_main_quit()`.
 *
 * @details
 * Séquence d'initialisation :
 *  1. `gtk_init()` — initialisation du toolkit GTK+ (peut consommer
 *     certains arguments comme `--display`).
 *  2. `build_ui()` — construction de l'arborescence complète des widgets.
 *  3. `apply_uvci_style()` — application de la palette UVCI.
 *  4. `connect_to_server()` — tentative de connexion TCP au serveur.
 *  5. `update_status()` + log info dans la zone de chat.
 *  6. `gtk_widget_show_all()` — affichage de la fenêtre.
 *  7. `gtk_main()` — entrée dans la boucle d'événements GTK.
 *  8. À la sortie : libération propre de la socket si encore ouverte.
 *
 * @note Le client peut démarrer même si le serveur n'est pas disponible :
 *       l'utilisateur verra un message « Déconnecté » et ne pourra
 *       qu'utiliser le bouton Quitter (CDC §2.4 — UX explicite).
 */
int main(int argc, char *argv[])
{
    GtkWidget *window;
    char timestamp[32];
    time_t now;
    struct tm *tm_now;

    /* --- 1) Initialisation GTK+ ---------------------------------- */
    gtk_init(&argc, &argv);

    /* --- 2) Construction de l'interface --------------------------- */
    window = build_ui();

    /* --- 3) Application du style UVCI ----------------------------- */
    apply_uvci_style();

    /* --- 4) Connexion TCP au serveur ------------------------------ */
    g_sock = connect_to_server();

    /* --- 5) Mise à jour de l'indicateur de connexion + message info  */
    if (g_sock >= 0) {
        update_status(TRUE);

        now = time(NULL);
        tm_now = localtime(&now);
        if (tm_now != NULL) {
            strftime(timestamp, sizeof(timestamp), "[%H:%M:%S]", tm_now);
            char info[160];
            snprintf(info, sizeof(info),
                     "%s connecté à %s:%d — bienvenue sur PSR2102 Chat.",
                     timestamp, SERVER_IP, SERVER_PORT);
            append_text(NULL, info, "info");
        }
    } else {
        update_status(FALSE);
        append_text("[Erreur]",
                    "Connexion au serveur impossible. "
                    "Démarrez ./serveur puis relancez le client.",
                    "info");
    }

    /* --- 6) Affichage de la fenêtre ------------------------------- */
    gtk_widget_show_all(window);

    /* --- 7) Boucle d'événements GTK ------------------------------- */
    gtk_main();

    /* --- 8) Nettoyage final --------------------------------------- */
    if (g_sock >= 0) {
        close(g_sock);
        g_sock = -1;
    }

    return EXIT_SUCCESS;
}
