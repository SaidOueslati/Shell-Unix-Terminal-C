#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

char *get_affiche(int last_exit_status) {
    char cwd[PATH_MAX]; // répertoire de travail actuel
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd failed");
        exit(EXIT_FAILURE);
    }

    // longueur max affichée (hors caractères de contrôle de couleur)
    const size_t max_display_length = 30;
    const int color_length = 14; // longueur des caractères de contrôle de couleur, comme \001\033[32m\002

    char display_path[max_display_length + 1]; // stocke le chemin tronqué
    size_t cwd_len = strlen(cwd);

    if (cwd_len > max_display_length - 3) {
        snprintf(display_path, sizeof(display_path), "...%s", cwd + cwd_len - (max_display_length - 8));
    } else {
        snprintf(display_path, sizeof(display_path), "%s", cwd);
    }

    // allocation mémoire : longueur du chemin affiché + longueur de l'état + longueur des caractères de contrôle + espace supplémentaire pour la sécurité
    size_t prompt_size = strlen(display_path) + color_length + 20;
    char *prompt = malloc(prompt_size);
    if (prompt == NULL) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    // formate le prompt, incluant les couleurs et l'état
    snprintf(prompt, prompt_size,
             "\001\033[%sm\002[%d]\001\033[34m\002%s\001\033[00m\002$ ",
             last_exit_status == 0 ? "32" : "91", // Vert pour succès, rouge pour échec
             last_exit_status, display_path);

    return prompt;
}
