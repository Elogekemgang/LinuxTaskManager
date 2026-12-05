#include "include/taches.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// compare deux identifiants sans possibilite de depassement

static int comparerId(uint64_t premier, uint64_t second){
    if (premier < second) {
        return -1;
    }
    if (premier > second) {
        return 1;
    }
    return 0;
}

// echeances presentes avant les echeances absentes

static int comparerDate(const void *premier, const void *second)
{
    const Tache *tacheA = (const Tache *)premier;
    const Tache *tacheB = (const Tache *)second;
    int aSansEcheance = tacheA->dateEcheance[0] == '\0';
    int bSansEcheance = tacheB->dateEcheance[0] == '\0';

    if (aSansEcheance != bSansEcheance) {
        return aSansEcheance ? 1 : -1;
    }
    if (!aSansEcheance) {
        int comparaison = strcmp(tacheA->dateEcheance,
                                 tacheB->dateEcheance);
        if (comparaison != 0) {
            return comparaison;
        }
    }

    return comparerId(tacheA->id, tacheB->id);
}

// Priorites decroissantes : elevee, moyenne, faible

static int comparerPriorite(const void *premier, const void *second)
{
    const Tache *tacheA = (const Tache *)premier;
    const Tache *tacheB = (const Tache *)second;

    if (tacheA->priorite != tacheB->priorite) {
        return tacheA->priorite > tacheB->priorite ? -1 : 1;
    }

    return comparerId(tacheA->id, tacheB->id);
}

// Trie les echeances croissantes et place les absences en dernier

void trierParDate(ListeTaches *liste)
{
    if (liste == NULL || liste->nombre < 2U || liste->taches == NULL) {
        return;
    }

    qsort(liste->taches, liste->nombre, sizeof(Tache), comparerDate);
}

// trie les priorites de la plus elevee a la plus faible

void trierParPriorite(ListeTaches *liste)
{
    if (liste == NULL || liste->nombre < 2U || liste->taches == NULL) {
        return;
    }

    qsort(liste->taches, liste->nombre, sizeof(Tache), comparerPriorite);
}

// retourne le libelle francais du statut demande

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

// retourne le libelle francais de la priorite

static const char *nomPriorite(Priorite priorite)
{
    switch (priorite) {
        case PRIORITE_FAIBLE:
            return "Faible";
        case PRIORITE_MOYENNE:
            return "Moyenne";
        case PRIORITE_ELEVEE:
            return "Elevee";
        default:
            return "Priorite invalide";
    }
}

// affiche uniquement les taches correspondant au statut demande 

void filtrerParStatut(const ListeTaches *liste, StatutTache statut)
{
    if (liste == NULL) {
        printf("Liste de taches invalide.\n");
        return;
    }

    if (statut != STATUT_EN_ATTENTE &&
        statut != STATUT_EN_COURS &&
        statut != STATUT_TERMINEE) {
        printf("Statut invalide.\n");
        return;
    }

    size_t nombreCorrespondances = 0U;
    printf("Taches ayant le statut \"%s\" :\n", nomStatut(statut));

    for (size_t i = 0U; i < liste->nombre; ++i) {
        const Tache *tache = &liste->taches[i];
        if (tache->statut != statut) {
            continue;
        }

        printf("ID : %llu\n", (unsigned long long)tache->id);
        printf("Titre : %s\n", tache->titre);
        printf("Priorite : %s\n", nomPriorite(tache->priorite));
        if (tache->dateEcheance[0] != '\0') {
            printf("Echeance : %s\n", tache->dateEcheance);
        } else {
            printf("Echeance : aucune\n");
        }
        printf("---\n");
        ++nombreCorrespondances;
    }

    if (nombreCorrespondances == 0U) {
        printf("Aucune tache ne correspond a ce statut.\n");
    }
}
