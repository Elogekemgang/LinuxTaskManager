#include "include/taches.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


//lit une ligne saisie au clavier
//retourne 1 lorsque la ligne est valide, -1 en fin d'entree ou
// -2 lorsque la saisie est plus longue que le tampon fourni

static int lireLigne(char *buffer, size_t taille)
{
    if (buffer == NULL || taille == 0U) {
        return -2;
    }

    if (fgets(buffer, (int)taille, stdin) == NULL) {
        buffer[0] = '\0';
        return -1;
    }

    char *fin = strchr(buffer, '\n');
    if (fin != NULL) {
        *fin = '\0';
        if (fin > buffer && fin[-1] == '\r') {
            fin[-1] = '\0';
        }
        return 1;
    }

    if (!feof(stdin)) {
        int caractere = fgetc(stdin);
        while (caractere != '\n' && caractere != EOF) {
            caractere = fgetc(stdin);
        }
        return -2;
    }

    return 1;
}

// Demande un identifiant positif a l'utilisateur

static int lireIdentifiant(uint64_t *id)
{
    char saisie[32];
    char *fin = NULL;

    printf("Identifiant : ");
    if (lireLigne(saisie, sizeof(saisie)) != 1) {
        printf("Saisie invalide.\n");
        return 0;
    }

    if (saisie[0] == '\0') {
        printf("L'identifiant ne peut pas etre vide.\n");
        return 0;
    }

    for (const char *c = saisie; *c != '\0'; ++c) {
        if (*c < '0' || *c > '9') {
            printf("Identifiant invalide.\n");
            return 0;
        }
    }

    unsigned long long valeur = strtoull(saisie, &fin, 10);
    if (fin == saisie || *fin != '\0' || valeur == 0ULL ||
        valeur > UINT64_MAX) {
        printf("Identifiant invalide.\n");
        return 0;
    }

    *id = (uint64_t)valeur;
    return 1;
}

//Realise une copie complete de la liste avant une mutation

static ResultatTaches copierListe(const ListeTaches *source,
                                  ListeTaches *copie)
{
    if (source == NULL || copie == NULL) {
        return TACHES_DONNEES_INVALIDES;
    }

    if (source->nombre > 0U) {
        Tache *tableau = malloc(source->nombre * sizeof(Tache));
        if (tableau == NULL) {
            return TACHES_ERREUR_MEMOIRE;
        }
        memcpy(tableau, source->taches, source->nombre * sizeof(Tache));
        copie->taches = tableau;
        copie->nombre = source->nombre;
        copie->capacite = source->nombre;
    } else {
        copie->taches = NULL;
        copie->nombre = 0U;
        copie->capacite = 0U;
    }
    copie->prochainId = source->prochainId;

    return TACHES_SUCCES;
}

//affiche les options disponibles dans le terminal

void afficherMenu(void)
{
    printf("\n===== Gestionnaire de taches =====\n");
    printf("1. Ajouter une tache\n");
    printf("2. Afficher toutes les taches\n");
    printf("3. Modifier une tache\n");
    printf("4. Supprimer une tache\n");
    printf("5. Rechercher une tache\n");
    printf("6. Trier par echeance\n");
    printf("7. Trier par priorite\n");
    printf("8. Filtrer par statut\n");
    printf("0. Quitter\n");
    printf("Votre choix : ");
}


// Execute un choix du menu
// Les consultations ne modifient pas le fichier. Les ajouts, modifications
// et suppressions utilisent une copie : l'ancienne liste n'est remplacee
// qu'apres une sauvegarde reussie

ResultatTaches executerChoix(int choix, ListeTaches *liste,
                             const char *chemin)
{
    if (liste == NULL || chemin == NULL) {
        return TACHES_DONNEES_INVALIDES;
    }

    if (choix == 0) {
        return TACHES_SUCCES;
    }

    if (choix == 2) {
        afficherTaches(liste);
        return TACHES_SUCCES;
    }

    if (choix == 5) {
        return rechercherTache(liste);
    }

    if (choix == 6) {
        trierParDate(liste);
        printf("Taches triees par echeance.\n");
        return TACHES_SUCCES;
    }

    if (choix == 7) {
        trierParPriorite(liste);
        printf("Taches triees par priorite.\n");
        return TACHES_SUCCES;
    }

    if (choix == 8) {
        char saisie[16];
        printf("Statut (0=A faire, 1=En cours, 2=Terminee) : ");

        if (lireLigne(saisie, sizeof(saisie)) != 1) {
            return TACHES_FIN_SAISIE;
        }

        char *fin = NULL;
        long statut = strtol(saisie, &fin, 10);
        if (fin == saisie || *fin != '\0' ||
            statut < STATUT_EN_ATTENTE || statut > STATUT_TERMINEE) {
            printf("Statut invalide.\n");
            return TACHES_DONNEES_INVALIDES;
        }

        filtrerParStatut(liste, (StatutTache)statut);
        return TACHES_SUCCES;
    }

    if (choix == 1) {
        ListeTaches copie;
        initialiserListeTaches(&copie);

        ResultatTaches resultat = copierListe(liste, &copie);
        if (resultat != TACHES_SUCCES) {
            return resultat;
        }

        resultat = ajouterTache(&copie);
        if (resultat != TACHES_SUCCES) {
            libererListeTaches(&copie);
            return resultat;
        }

        resultat = sauvegarderTaches(&copie, chemin);
        if (resultat == TACHES_SUCCES) {
            libererListeTaches(liste);
            *liste = copie;
            printf("Tache ajoutee et sauvegardee.\n");
            return TACHES_SUCCES;
        }

        libererListeTaches(&copie);
        if (resultat == TACHES_SAUVEGARDE_INCERTAINE) {
            chargerTaches(liste, chemin);
            printf("Sauvegarde incertaine : la liste a ete rechargee.\n");
        } else {
            printf("Echec de la sauvegarde : aucune modification appliquee.\n");
        }
        return resultat;
    }

    if (choix == 3 || choix == 4) {
        uint64_t id;
        if (!lireIdentifiant(&id)) {
            return TACHES_DONNEES_INVALIDES;
        }

        ListeTaches copie;
        initialiserListeTaches(&copie);
        ResultatTaches resultat = copierListe(liste, &copie);
        if (resultat != TACHES_SUCCES) {
            return resultat;
        }

        if (choix == 3) {
            resultat = modifierTache(&copie, id);
        } else {
            resultat = supprimerTache(&copie, id);
        }

        if (resultat != TACHES_SUCCES) {
            libererListeTaches(&copie);
            return resultat;
        }

        resultat = sauvegarderTaches(&copie, chemin);
        if (resultat == TACHES_SUCCES) {
            libererListeTaches(liste);
            *liste = copie;
            printf("Modification sauvegardee.\n");
            return TACHES_SUCCES;
        }

        libererListeTaches(&copie);
        if (resultat == TACHES_SAUVEGARDE_INCERTAINE) {
            chargerTaches(liste, chemin);
            printf("Sauvegarde incertaine : la liste a ete rechargee.\n");
        } else {
            printf("Echec de la sauvegarde : aucune modification appliquee.\n");
        }
        return resultat;
    }

    printf("Choix invalide.\n");
    return TACHES_DONNEES_INVALIDES;
}

int main(void)
{
    ListeTaches liste;
    initialiserListeTaches(&liste);

    ResultatTaches resultat = chargerTaches(&liste,
                                            FICHIER_TACHES_PAR_DEFAUT);
    if (resultat == TACHES_FICHIER_INVALIDE ||
        resultat == TACHES_ERREUR_FICHIER) {
        printf("Impossible de charger les donnees : %s\n",
               FICHIER_TACHES_PAR_DEFAUT);
        libererListeTaches(&liste);
        return EXIT_FAILURE;
    }

    int choix;
    for (;;) {
        afficherMenu();

        char saisie[16];
        if (lireLigne(saisie, sizeof(saisie)) != 1) {
            printf("\nFin de la saisie.\n");
            break;
        }

        char *fin = NULL;
        long valeur = strtol(saisie, &fin, 10);
        if (fin == saisie || *fin != '\0' || valeur < 0L || valeur > 8L) {
            printf("Choix invalide.\n");
            continue;
        }

        choix = (int)valeur;
        if (choix == 0) {
            printf("Au revoir.\n");
            break;
        }

        executerChoix(choix, &liste, FICHIER_TACHES_PAR_DEFAUT);
    }

    libererListeTaches(&liste);
    return EXIT_SUCCESS;
}