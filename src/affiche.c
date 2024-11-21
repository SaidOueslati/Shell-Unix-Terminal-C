#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

char *get_affiche(int last_exit_status) {
    char cwd[PATH_MAX]; // stocke le chemin de repertoire courant
    getcwd(cwd, sizeof(cwd)); // obtenir le répertoire de travail actuel

    // définissez la couleur en fonction de l'etat de la dernière commande, 0 (succès) est vert, succes est rouge
    char *prompt = malloc(PATH_MAX + 50);
    snprintf(prompt, PATH_MAX + 50, "\001\033[%sm\002[%d]\001\033[34m\002%s\001\033[00m\002$ ",
            last_exit_status == 0 ? "32" : "91", // succes est vert, l echec est rouge
            last_exit_status, cwd);

    return prompt; // Renvoie la chaîne d'invite formatée
}
