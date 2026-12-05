#include "include/taches.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// lit une ligne sans conserver son caractere de fin.
//  1 : saisie lue, 0 : buffer invalide, -1 : fin d'entree, -2 : saisie trop longue.

static int lireLigne(char *buffer, size_t taille){
    if (taille == 0U) {
        return 0;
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
        if (caractere == '\n' || caractere == EOF) {
            return -2;
        }
    }

    return 1;
}

// ne convertit que les lettres ASCII majuscules en minuscules

static char asciiMinuscule(char caractere){
    if (caractere >= 'A' && caractere <= 'Z') {
        return (char)(caractere - 'A' + 'a');
    }
    return caractere;
}

//recherche une sous-chaine sans modifier les caracteres accentues

static int titreContient(const char *titre, const char *recherche)
{
    if (titre == NULL || recherche == NULL || recherche[0] == '\0') {
        return 0;
    }

    size_t longueurTitre = strlen(titre);
    size_t longueurRecherche = strlen(recherche);
    if (longueurRecherche > longueurTitre) {
        return 0;
    }

    for (size_t i = 0U; i <= longueurTitre - longueurRecherche; ++i) {
        size_t j;
        for (j = 0U; j < longueurRecherche; ++j) {
            if (asciiMinuscule(titre[i + j]) !=
                asciiMinuscule(recherche[j])) {
                break;
            }
        }
        if (j == longueurRecherche) {
            return 1;
        }
    }

    return 0;
}

// retourne le libelle l'affiche dans le terminal

static const char *nomStatut(StatutTache statut)
{
    switch (statut) {
        case STATUT_EN_ATTENTE:
            return "A faire";
        case STATUT_EN_COURS:
            return "En cours";
        case STATUT_TERMINEE:
            return "Terminee";
        default:
            return "Statut invalide";
    }
}

// affiche les informations utiles d'une tache trouvee

static void afficherCorrespondance(const Tache *tache)
{
    printf("ID : %llu\n", (unsigned long long)tache->id);
    printf("Titre : %s\n", tache->titre);
    if (tache->description[0] != '\0') {
        printf("Description : %s\n", tache->description);
    }
    printf("Statut : %s\n", nomStatut(tache->statut));
    printf("Priorite : %d\n", (int)tache->priorite);
    if (tache->dateEcheance[0] != '\0') {
        printf("Echeance : %s\n", tache->dateEcheance);
    }
    printf("---\n");
}

// propose une recherche par identifiant ou par sous-chaine du titre

ResultatTaches rechercherTache(const ListeTaches *liste)
{
    if (liste == NULL) {
        return TACHES_DONNEES_INVALIDES;
    }

    char choixTexte[16];

    printf("Rechercher une tache par :\n");
    printf("1. Identifiant\n");
    printf("2. Titre\n");
    printf("Votre choix : ");

    int lecture = lireLigne(choixTexte, sizeof(choixTexte));
    if (lecture < 0) {
        if (lecture == -2) {
            printf("Choix invalide.\n");
            return TACHES_DONNEES_INVALIDES;
        }
        return TACHES_FIN_SAISIE;
    }

    char *finConversion;
    long choix = strtol(choixTexte, &finConversion, 10);
    if (finConversion == choixTexte || *finConversion != '\0') {
        printf("Choix invalide.\n");
        return TACHES_DONNEES_INVALIDES;
    }

    if (choix == 1) {
        char idTexte[32];
        printf("Identifiant : ");
        lecture = lireLigne(idTexte, sizeof(idTexte));
        if (lecture < 0) {
            if (lecture == -2) {
                printf("Identifiant invalide.\n");
                return TACHES_DONNEES_INVALIDES;
            }
            return TACHES_FIN_SAISIE;
        }

        /// un identifiant valide est compose uniquement de chiffres positifs
        
        finConversion = NULL;
        int chiffresUniquement = idTexte[0] != '\0';
        for (const char *c = idTexte; *c != '\0'; ++c) {
            if (*c < '0' || *c > '9') {
                chiffresUniquement = 0;
                break;
            }
        }

        errno = 0;
        unsigned long long id = strtoull(idTexte, &finConversion, 10);
        if (!chiffresUniquement || errno == ERANGE ||
            finConversion == idTexte || *finConversion != '\0' ||
            id == 0ULL ||
            id > UINT64_MAX) {
            printf("Identifiant invalide.\n");
            return TACHES_DONNEES_INVALIDES;
        }

        for (size_t i = 0U; i < liste->nombre; ++i) {
            if (liste->taches[i].id == (uint64_t)id) {
                afficherCorrespondance(&liste->taches[i]);
                return TACHES_SUCCES;
            }
        }

        printf("Aucune tache ne correspond a cet identifiant.\n");
        return TACHES_INTROUVABLE;
    }

    if (choix == 2) {
        char texteRecherche[TACHE_TITRE_MAX + 1U];
        printf("Sous-chaine du titre : ");
        lecture = lireLigne(texteRecherche, sizeof(texteRecherche));
        if (lecture < 0) {
            if (lecture == -2) {
                printf("Le texte recherche est trop long.\n");
                return TACHES_DONNEES_INVALIDES;
            }
            return TACHES_FIN_SAISIE;
        }

        if (texteRecherche[0] == '\0') {
            printf("Le texte recherche ne peut pas etre vide.\n");
            return TACHES_DONNEES_INVALIDES;
        }

        size_t nombreCorrespondances = 0U;
        for (size_t i = 0U; i < liste->nombre; ++i) {
            if (titreContient(liste->taches[i].titre, texteRecherche)) {
                afficherCorrespondance(&liste->taches[i]);
                ++nombreCorrespondances;
            }
        }

        if (nombreCorrespondances == 0U) {
            printf("Aucune tache ne correspond a ce titre.\n");
            return TACHES_INTROUVABLE;
        }

        return TACHES_SUCCES;
    }

    printf("Choix invalide.\n");
    return TACHES_DONNEES_INVALIDES;
}