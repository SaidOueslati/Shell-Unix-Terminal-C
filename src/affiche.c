#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/*
* Génère le prompt du shell avec le statut et le chemin courant
* 
* Logique:
* - Récupère le répertoire courant avec getcwd()
* - Gère deux formats de prompt:
*   1. Normal: [code_retour]...chemin$
*   2. Signal: [SIG]...chemin$ 
* - Tronque le chemin si nécessaire pour respecter la longueur maximale
* - Ajoute des couleurs:
*   - Vert: pour statut 0 (succès)
*   - Rouge: pour statut non-0 (échec) ou [SIG]
*   - Bleu: pour le chemin
* 
* Paramètres:
* - last_exit_status: code de retour de la dernière commande
* - signal_interrupted: indique si la commande a été interrompue par un signal
* 
* Retourne:
* - Une chaîne malloc() contenant le prompt formaté
* 
* Format du prompt:
* - Longueur max totale: 30 caractères
* - Structure: [status]...chemin$ ou [SIG]...chemin$
* - Le chemin est tronqué si nécessaire, en gardant la fin
*/
char *get_affiche(int last_exit_status, int signal_interrupted) {
    char cwd[PATH_MAX]; // répertoire de travail actuel
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd failed");
        exit(EXIT_FAILURE);
    }

    // longueur max affichée (hors caractères de contrôle de couleur)
    const size_t max_display_length = 30;
    const int color_length = 14; // longueur des caractères de contrôle de couleur
    char display_path[max_display_length + 1];  // stocke le chemin tronqué
    size_t cwd_len = strlen(cwd);

    // Calculer dynamiquement la longueur de caractère occupée par l'état de sortie
    char status[16];
    snprintf(status, sizeof(status), "%d", last_exit_status); // Convertir le statut de sortie en chaîne
    size_t status_length = strlen(status); // Calculer la longeur du statut de sortie

    // Ajuster dynamiquement la longueur des parties du chemin
    size_t available_length = max_display_length - 2 - status_length; // moins le statut de sortie et "[ ]"
    if (signal_interrupted) {
        // Pour [SIG], on a besoin de 5 caractères (3 pour SIG + 2 pour [])
        available_length = max_display_length - 5;
    } else {
        // Pour [status], calculer la longueur du status
        char status[16];
        snprintf(status, sizeof(status), "%d", last_exit_status);
        size_t status_length = strlen(status);
        available_length = max_display_length - 2 - status_length;
    }
    
    if (cwd_len > available_length) {
        snprintf(display_path, sizeof(display_path), "...%s", cwd + cwd_len - available_length + 5);
    } else {
        snprintf(display_path, sizeof(display_path), "%s", cwd);
    }

    size_t prompt_size = strlen(display_path) + color_length + 20;
    char *prompt = malloc(prompt_size);
    if (prompt == NULL) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    if (signal_interrupted ) {
        snprintf(prompt, prompt_size,
                "\001\033[91m\002[SIG]\001\033[34m\002%s\001\033[00m\002$ ",
                display_path);
    } else {
        snprintf(prompt, prompt_size,
                "\001\033[%sm\002[%d]\001\033[34m\002%s\001\033[00m\002$ ",
                last_exit_status == 0 ? "32" : "91",
                last_exit_status,
                display_path);
    }


    return prompt;
}
