#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "taches.h"

typedef enum {
    LIGNE_OK,
    LIGNE_FIN,
    LIGNE_TROP_LONGUE
} EtatLigne;

static EtatLigne lireLigne(char *tampon, size_t taille)
{
    size_t n;
    int c;

    if (fgets(tampon, (int)taille, stdin) == NULL)
        return LIGNE_FIN;

    n = strlen(tampon);
    if (n > 0 && tampon[n - 1] == '\n') {
        tampon[--n] = '\0';
        if (n > 0 && tampon[n - 1] == '\r')
            tampon[n - 1] = '\0';
        return LIGNE_OK;
    }
    if (feof(stdin))
        return LIGNE_OK;

    while ((c = getchar()) != '\n' && c != EOF)
        ;
    return LIGNE_TROP_LONGUE;
}

static int reponseOui(const char *rep)
{
    return strcmp(rep, "o") == 0 || strcmp(rep, "O") == 0
        || strcmp(rep, "oui") == 0 || strcmp(rep, "OUI") == 0
        || strcmp(rep, "Oui") == 0;
}

ResultatTaches supprimerTache(ListeTaches *liste, uint64_t id)
{
    ptrdiff_t indice;
    size_t i;
    char reponse[16];
    EtatLigne etat;

    if (liste == NULL || (liste->nombre > 0 && liste->taches == NULL))
        return TACHES_DONNEES_INVALIDES;

    indice = trouverIndice(liste, id);
    if (indice < 0)
        return TACHES_INTROUVABLE;
    i = (size_t)indice;

    printf("Supprimer la tâche %" PRIu64 " \"%s\" ? (o/n) : ",
           liste->taches[i].id, liste->taches[i].titre);
    fflush(stdout);

    etat = lireLigne(reponse, sizeof reponse);
    if (etat == LIGNE_FIN)
        return TACHES_FIN_SAISIE;
    if (etat == LIGNE_TROP_LONGUE || !reponseOui(reponse))
        return TACHES_ANNULE;

    memmove(&liste->taches[i], &liste->taches[i + 1],
            (liste->nombre - i - 1) * sizeof(Tache));
    liste->nombre--;
    return TACHES_SUCCES;
}
