#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "taches.h"

static int lireLigne(char *buf, size_t taille)
{
    int c;

    if (fgets(buf, (int)taille, stdin) == NULL)
        return 0;
    if (strchr(buf, '\n') == NULL && !feof(stdin)) {
        while ((c = getchar()) != '\n' && c != EOF)
            ;
        return -1;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

static int sansControle(const char *s)
{
    for (; *s; s++)
        if ((unsigned char)*s < 0x20 || *s == 0x7F)
            return 0;
    return 1;
}

static int titreValide(const char *s)
{
    return sansControle(s) && s[strspn(s, " ")] != '\0';
}

static int prioriteValide(const char *s)
{
    return s[0] >= '1' && s[0] <= '3' && s[1] == '\0';
}

static int statutValide(const char *s)
{
    return s[0] >= '0' && s[0] <= '2' && s[1] == '\0';
}

static int dateValide(const char *d)
{
    static const int jours[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int a, m, j, n = 0, max;

    if (d[0] == '\0')
        return 1;
    if (strspn(d, "0123456789-") != 10 || d[10] != '\0'
        || sscanf(d, "%4d-%2d-%2d%n", &a, &m, &j, &n) != 3 || n != 10
        || a < 1970 || m < 1 || m > 12)
        return 0;
    max = jours[m - 1];
    if (m == 2 && ((a % 4 == 0 && a % 100 != 0) || a % 400 == 0))
        max = 29;
    return j >= 1 && j <= max;
}

static int saisir(const char *invite, char *dest, size_t max,
                  int (*valide)(const char *))
{
    char ligne[TACHE_DESCRIPTION_MAX + 2U];
    int etat;

    for (;;) {
        printf("%s (Entrée = garder) : ", invite);
        fflush(stdout);
        etat = lireLigne(ligne, max + 2U);
        if (etat == 0)
            return 0;
        if (etat < 0) {
            printf("Saisie trop longue.\n");
        } else if (ligne[0] == '\0') {
            return 1;
        } else if (strcmp(ligne, "-") == 0 && valide("")) {
            dest[0] = '\0';
            return 1;
        } else if (valide(ligne)) {
            strcpy(dest, ligne);
            return 1;
        } else {
            printf("Valeur invalide.\n");
        }
    }
}

ptrdiff_t trouverIndice(const ListeTaches *liste, uint64_t id)
{
    if (liste == NULL || liste->taches == NULL)
        return -1;
    for (size_t i = 0; i < liste->nombre; i++)
        if (liste->taches[i].id == id)
            return (ptrdiff_t)i;
    return -1;
}

ResultatTaches modifierTache(ListeTaches *liste, uint64_t id)
{
    ptrdiff_t indice;
    const Tache *cour;
    Tache copie;
    char p[2], s[2];

    if (liste == NULL || (liste->nombre > 0 && liste->taches == NULL))
        return TACHES_DONNEES_INVALIDES;
    indice = trouverIndice(liste, id);
    if (indice < 0)
        return TACHES_INTROUVABLE;

    cour = &liste->taches[indice];
    copie = *cour;
    p[0] = (char)('0' + copie.priorite);
    p[1] = '\0';
    s[0] = (char)('0' + copie.statut);
    s[1] = '\0';

    printf("\nTâche %" PRIu64 " : %s | %s | priorité %s | statut %s | échéance %s\n",
           cour->id, cour->titre, cour->description, p, s, cour->dateEcheance);

    if (!saisir("Titre", copie.titre, TACHE_TITRE_MAX, titreValide)
        || !saisir("Description, - = vider", copie.description,
                   TACHE_DESCRIPTION_MAX, sansControle)
        || !saisir("Priorité 1=faible 2=moyenne 3=élevée", p, 1, prioriteValide)
        || !saisir("Statut 0=en attente 1=en cours 2=terminée", s, 1, statutValide)
        || !saisir("Échéance AAAA-MM-JJ, - = aucune", copie.dateEcheance, 10,
                   dateValide))
        return TACHES_FIN_SAISIE;

    copie.priorite = (Priorite)(p[0] - '0');
    copie.statut = (StatutTache)(s[0] - '0');

    if (strcmp(copie.titre, cour->titre) == 0
        && strcmp(copie.description, cour->description) == 0
        && strcmp(copie.dateEcheance, cour->dateEcheance) == 0
        && copie.priorite == cour->priorite && copie.statut == cour->statut)
        return TACHES_SANS_CHANGEMENT;

    copie.dateModification = (int64_t)time(NULL);
    liste->taches[indice] = copie;
    return TACHES_SUCCES;
}
