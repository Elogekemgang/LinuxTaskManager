#include <stdio.h>
#include "include/taches.h"

void afficherTaches(void) {

    if (nbTaches == 0) {
        printf("\nAucune tache n'est enregistree.\n");
        return;
    }

    printf("\n========== LISTE DES TACHES ==========\n");

    for (int i = 0; i < nbTaches; i++) {

        printf("\n--------------------------------------\n");

        printf("Identifiant : %d\n", taches[i].id);
        printf("Titre : %s\n", taches[i].titre);
        printf("Description : %s\n", taches[i].description);
        printf("Date : %s\n", taches[i].date);

        printf("Priorite : ");

        switch (taches[i].priorite) {
            case 1:
                printf("Faible\n");
                break;
            case 2:
                printf("Moyenne\n");
                break;
            case 3:
                printf("Haute\n");
                break;
            default:
                printf("Inconnue\n");
        }

        printf("Statut : ");

        switch (taches[i].statut) {
            case 0:
                printf("En attente\n");
                break;
            case 1:
                printf("En cours\n");
                break;
            case 2:
                printf("Terminee\n");
                break;
            default:
                printf("Inconnu\n");
        }
    }

    printf("\n--------------------------------------\n");
    printf("Nombre total de taches : %d\n", nbTaches);
}
