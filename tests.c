#include "include/taches.h"

#include <stdio.h>
#include <string.h>

// compteur global utilise pour afficher un bilan simple des tests

static int nombreTests = 0;
static int nombreEchecs = 0;


// verifie une condition. Si elle est fausse, le test est compte comme un
//echec mais l'execution se poursuit pour tester les autres cas
static void verifier(int condition, const char *description)
{
    ++nombreTests;

    if (condition) {
        printf("[OK] %s\n", description);
    } else {
        ++nombreEchecs;
        printf("[ECHEC] %s\n", description);
    }
}

//Cree une tache minimale pour preparer les tableaux de test
static Tache creerTache(uint64_t id, Priorite priorite,
                        const char *echeance)
{
    Tache tache;
    memset(&tache, 0, sizeof(tache));

    tache.id = id;
    tache.priorite = priorite;
    tache.statut = STATUT_EN_ATTENTE;

    if (echeance != NULL) {
        strncpy(tache.dateEcheance, echeance,
                sizeof(tache.dateEcheance) - 1U);
    }

    snprintf(tache.titre, sizeof(tache.titre), "Tache %llu",
             (unsigned long long)id);

    return tache;
}


 //Teste le tri par echeance
 //Les dates doivent etre croissantes et les echeances absentes en dernier
static void testerTriParDate(void)
{
    ListeTaches liste;
    Tache taches[4];

    taches[0] = creerTache(3U, PRIORITE_MOYENNE, "");
    taches[1] = creerTache(2U, PRIORITE_FAIBLE, "2026-12-20");
    taches[2] = creerTache(1U, PRIORITE_ELEVEE, "2026-12-17");
    taches[3] = creerTache(4U, PRIORITE_MOYENNE, "2026-12-17");

    liste.taches = taches;
    liste.nombre = 4U;
    liste.capacite = 4U;
    liste.prochainId = 5U;

    trierParDate(&liste);

    verifier(liste.taches[0].id == 1U,
             "Le tri place la premiere echeance en premiere position");
    verifier(liste.taches[1].id == 4U,
             "Les memes echeances sont triees par identifiant croissant");
    verifier(liste.taches[2].id == 2U,
             "La seconde date est placee avant les echeances absentes");
    verifier(liste.taches[3].id == 3U,
             "Une echeance absente est placee en derniere position");
}

// Teste le tri decroissant des priorites.
static void testerTriParPriorite(void)
{
    ListeTaches liste;
    Tache taches[5];

    taches[0] = creerTache(5U, PRIORITE_FAIBLE, "");
    taches[1] = creerTache(3U, PRIORITE_ELEVEE, "");
    taches[2] = creerTache(4U, PRIORITE_MOYENNE, "");
    taches[3] = creerTache(1U, PRIORITE_ELEVEE, "");
    taches[4] = creerTache(2U, PRIORITE_MOYENNE, "");

    liste.taches = taches;
    liste.nombre = 5U;
    liste.capacite = 5U;
    liste.prochainId = 6U;

    trierParPriorite(&liste);

    verifier(liste.taches[0].id == 1U &&
             liste.taches[1].id == 3U,
             "Les taches elevees sont triees avant les autres priorites");
    verifier(liste.taches[2].id == 2U &&
             liste.taches[3].id == 4U,
             "Les taches moyennes sont triees par identifiant croissant");
    verifier(liste.taches[4].id == 5U,
             "La tache de priorite faible est triee en derniere position");
}

// Verifie que les fonctions de tri acceptent les listes neutres.
static void testerTrisSurListeVide(void)
{
    ListeTaches liste;
    liste.taches = NULL;
    liste.nombre = 0U;
    liste.capacite = 0U;
    liste.prochainId = 1U;

    trierParDate(&liste);
    trierParPriorite(&liste);

    verifier(liste.nombre == 0U,
             "Le tri ne modifie pas une liste vide");
}

// Verifie les valeurs definies pour les priorites et les statuts.
static void testerConstantes(void)
{
    verifier(PRIORITE_FAIBLE == 1 &&
             PRIORITE_MOYENNE == 2 &&
             PRIORITE_ELEVEE == 3,
             "Les trois niveaux de priorite utilisent les valeurs communes");
    verifier(STATUT_EN_ATTENTE == 0 &&
             STATUT_EN_COURS == 1 &&
             STATUT_TERMINEE == 2,
             "Les trois statuts utilisent les valeurs communes");
}

int main(void)
{
    printf("Execution des tests de LinuxTaskManager\n");
    printf("--------------------------------------\n");

    testerConstantes();
    testerTriParDate();
    testerTriParPriorite();
    testerTrisSurListeVide();

    printf("--------------------------------------\n");
    printf("Tests executes : %d\n", nombreTests);
    printf("Tests reussis : %d\n", nombreTests - nombreEchecs);
    printf("Tests echoues : %d\n", nombreEchecs);

    // Le code 0 indique que tous les tests ont reussi.
    return nombreEchecs == 0 ? 0 : 1;
}