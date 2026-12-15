#include <stdio.h>
#include <string.h>
#include "include/taches.h"

void lireTexte(char texte[], int taille) {
    fgets(texte, taille, stdin);
    texte[strcspn(texte, "\n")] = '\0';
}

void ajouterTache(void) {

    if (nbTaches >= MAX_TACHES) {
        printf("\nLa liste des taches est pleine !\n");
        return;
    }

    Tache nouvelleTache;

    printf("\n========== AJOUT D'UNE TACHE ==========\n");

    int maxId = 0;

    for (int i = 0; i < nbTaches; i++) {
        if (taches[i].id > maxId) {
            maxId = taches[i].id;
        }
    }

    nouvelleTache.id = maxId + 1;

    printf("Entrez le titre : ");
    lireTexte(nouvelleTache.titre,
              sizeof(nouvelleTache.titre));

    printf("Entrez la description : ");
    lireTexte(nouvelleTache.description,
              sizeof(nouvelleTache.description));

    printf("Entrez la date : ");
    lireTexte(nouvelleTache.date,
              sizeof(nouvelleTache.date));

    do {
        printf("Priorite (1-Faible, 2-Moyenne, 3-Haute) : ");

        if (scanf("%d", &nouvelleTache.priorite) != 1) {
            printf("Veuillez entrer un nombre.\n");
            while (getchar() != '\n');
            nouvelleTache.priorite = 0;
        } else {
            while (getchar() != '\n');
        }

    } while (nouvelleTache.priorite < 1 ||
             nouvelleTache.priorite > 3);

    do {
        printf("Statut (0-En attente, 1-En cours, 2-Terminee) : ");

        if (scanf("%d", &nouvelleTache.statut) != 1) {
            printf("Veuillez entrer un nombre.\n");
            while (getchar() != '\n');
            nouvelleTache.statut = -1;
        } else {
            while (getchar() != '\n');
        }

    } while (nouvelleTache.statut < 0 ||
             nouvelleTache.statut > 2);

    taches[nbTaches] = nouvelleTache;
    nbTaches++;

    printf("\nTache ajoutee avec succes !\n");
    printf("Identifiant attribue : %d\n",
           nouvelleTache.id);
}
