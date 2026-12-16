#define _POSIX_C_SOURCE 200809L

/* Membre 5 : persistance POSIX/Linux au format LTM1 (TSV UTF-8). */

#include "taches.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LTM_ENTETE_FORMAT "LTM1"
#define LTM_FICHIER_MAX (32U * 1024U * 1024U)
#define LTM_BLOC_IO 4096U
#define LTM_ESSAIS_TEMP 100U

typedef struct {
    char *donnees;
    size_t taille;
    size_t capacite;
} TamponTexte;

static void signalerErreurSysteme(const char *operation, const char *cible, int err)
{
    fprintf(stderr, "Erreur fichiers (%s sur \"%s\") : %s\n",
            operation, cible, strerror(err));
}

static void viderListe(ListeTaches *liste)
{
    free(liste->taches);
    liste->taches = NULL;
    liste->nombre = 0U;
    liste->capacite = 0U;
    liste->prochainId = 1U;
}

static int chaineBornee(const char *s, size_t capacite)
{
    return s != NULL && memchr(s, '\0', capacite) != NULL;
}

static int estBissextile(int annee)
{
    return (annee % 4 == 0 && annee % 100 != 0) || (annee % 400 == 0);
}

static int dateValide(const char *d)
{
    static const int joursMois[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int annee = 0;
    int mois = 0;
    int jour = 0;
    int maxJour;

    if (d == NULL) {
        return 0;
    }
    if (d[0] == '\0') {
        return 1;
    }
    for (size_t i = 0U; i < 10U; ++i) {
        if (i == 4U || i == 7U) {
            if (d[i] != '-') {
                return 0;
            }
        } else if (d[i] < '0' || d[i] > '9') {
            return 0;
        }
    }
    if (d[10] != '\0') {
        return 0;
    }

    annee = (d[0] - '0') * 1000 + (d[1] - '0') * 100 + (d[2] - '0') * 10 + (d[3] - '0');
    mois = (d[5] - '0') * 10 + (d[6] - '0');
    jour = (d[8] - '0') * 10 + (d[9] - '0');

    if (annee < 1970 || annee > 9999 || mois < 1 || mois > 12) {
        return 0;
    }
    maxJour = joursMois[mois - 1];
    if (mois == 2 && estBissextile(annee)) {
        maxJour = 29;
    }
    return jour >= 1 && jour <= maxJour;
}

static int utf8EtSansControle(const char *s, size_t maxLen, int exigerVisible)
{
    size_t i = 0U;
    int visible = 0;

    if (s == NULL) {
        return 0;
    }

    while (s[i] != '\0') {
        unsigned char b1 = (unsigned char)s[i];

        if (b1 < 0x20U || b1 == 0x7FU) {
            return 0;
        }
        if (b1 <= 0x7FU) {
            if (b1 != ' ') {
                visible = 1;
            }
            i += 1U;
        } else if ((b1 & 0xE0U) == 0xC0U) {
            unsigned char b2 = (unsigned char)s[i + 1U];
            if (b1 < 0xC2U || (b2 & 0xC0U) != 0x80U) {
                return 0;
            }
            visible = 1;
            i += 2U;
        } else if ((b1 & 0xF0U) == 0xE0U) {
            unsigned char b2 = (unsigned char)s[i + 1U];
            unsigned char b3;
            if ((b2 & 0xC0U) != 0x80U) {
                return 0;
            }
            b3 = (unsigned char)s[i + 2U];
            if ((b3 & 0xC0U) != 0x80U) {
                return 0;
            }
            if (b1 == 0xE0U && b2 < 0xA0U) {
                return 0;
            }
            if (b1 == 0xEDU && b2 >= 0xA0U) {
                return 0;
            }
            visible = 1;
            i += 3U;
        } else if ((b1 & 0xF8U) == 0xF0U) {
            unsigned char b2 = (unsigned char)s[i + 1U];
            unsigned char b3;
            unsigned char b4;
            if (b1 > 0xF4U || (b2 & 0xC0U) != 0x80U) {
                return 0;
            }
            b3 = (unsigned char)s[i + 2U];
            if ((b3 & 0xC0U) != 0x80U) {
                return 0;
            }
            b4 = (unsigned char)s[i + 3U];
            if ((b4 & 0xC0U) != 0x80U) {
                return 0;
            }
            if (b1 == 0xF0U && b2 < 0x90U) {
                return 0;
            }
            if (b1 == 0xF4U && b2 > 0x8FU) {
                return 0;
            }
            visible = 1;
            i += 4U;
        } else {
            return 0;
        }

        if (i > maxLen) {
            return 0;
        }
    }

    if (exigerVisible && !visible) {
        return 0;
    }
    return 1;
}

static int prioriteValide(Priorite p)
{
    return p == PRIORITE_FAIBLE || p == PRIORITE_MOYENNE || p == PRIORITE_ELEVEE;
}

static int statutValide(StatutTache s)
{
    return s == STATUT_EN_ATTENTE || s == STATUT_EN_COURS || s == STATUT_TERMINEE;
}

static int tacheValide(const Tache *t, uint64_t prochainId)
{
    if (t == NULL) {
        return 0;
    }
    if (t->id == 0U || t->id >= prochainId) {
        return 0;
    }
    if (!prioriteValide(t->priorite) || !statutValide(t->statut)) {
        return 0;
    }
    if (!chaineBornee(t->dateEcheance, sizeof t->dateEcheance)
        || !dateValide(t->dateEcheance)) {
        return 0;
    }
    if (!chaineBornee(t->titre, sizeof t->titre)
        || !utf8EtSansControle(t->titre, TACHE_TITRE_MAX, 1)) {
        return 0;
    }
    if (!chaineBornee(t->description, sizeof t->description)
        || !utf8EtSansControle(t->description, TACHE_DESCRIPTION_MAX, 0)) {
        return 0;
    }
    return 1;
}

static int listeStructureValide(const ListeTaches *liste)
{
    if (liste == NULL) {
        return 0;
    }
    if ((liste->taches == NULL) != (liste->capacite == 0U)) {
        return 0;
    }
    if (liste->nombre > liste->capacite || liste->nombre > TACHES_MAX) {
        return 0;
    }
    if (liste->prochainId == 0U) {
        return 0;
    }
    return 1;
}

static int comparerU64(const void *a, const void *b)
{
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;

    if (va < vb) {
        return -1;
    }
    if (va > vb) {
        return 1;
    }
    return 0;
}

static ResultatTaches verifierIdsUniques(const Tache *taches, size_t nombre)
{
    uint64_t *ids;

    if (nombre < 2U) {
        return TACHES_SUCCES;
    }
    if (nombre > SIZE_MAX / sizeof *ids) {
        return TACHES_ERREUR_MEMOIRE;
    }

    ids = malloc(nombre * sizeof *ids);
    if (ids == NULL) {
        return TACHES_ERREUR_MEMOIRE;
    }

    for (size_t i = 0U; i < nombre; ++i) {
        ids[i] = taches[i].id;
    }
    qsort(ids, nombre, sizeof *ids, comparerU64);

    for (size_t i = 1U; i < nombre; ++i) {
        if (ids[i] == ids[i - 1U]) {
            free(ids);
            return TACHES_DONNEES_INVALIDES;
        }
    }

    free(ids);
    return TACHES_SUCCES;
}

static ResultatTaches validerListePourSauvegarde(const ListeTaches *liste)
{
    if (!listeStructureValide(liste)) {
        return TACHES_DONNEES_INVALIDES;
    }
    for (size_t i = 0U; i < liste->nombre; ++i) {
        if (!tacheValide(&liste->taches[i], liste->prochainId)) {
            return TACHES_DONNEES_INVALIDES;
        }
    }
    return verifierIdsUniques(liste->taches, liste->nombre);
}

static int tamponAjouter(TamponTexte *buf, const char *donnees, size_t n)
{
    size_t besoin;

    if (n == 0U) {
        return 1;
    }
    if (n > SIZE_MAX - buf->taille) {
        return 0;
    }
    besoin = buf->taille + n;

    if (besoin > buf->capacite) {
        size_t nouvelleCap = buf->capacite == 0U ? 1024U : buf->capacite;
        char *nouveau;

        while (nouvelleCap < besoin) {
            if (nouvelleCap > SIZE_MAX / 2U) {
                nouvelleCap = besoin;
                break;
            }
            nouvelleCap *= 2U;
        }

        nouveau = realloc(buf->donnees, nouvelleCap);
        if (nouveau == NULL) {
            return 0;
        }
        buf->donnees = nouveau;
        buf->capacite = nouvelleCap;
    }

    memcpy(buf->donnees + buf->taille, donnees, n);
    buf->taille += n;
    return 1;
}

static ResultatTaches serialiserListe(const ListeTaches *liste, TamponTexte *buf)
{
    char prefixe[256];
    int len;

    len = snprintf(prefixe, sizeof prefixe, "%s\t%" PRIu64 "\t%zu\n",
                   LTM_ENTETE_FORMAT, liste->prochainId, liste->nombre);
    if (len < 0 || (size_t)len >= sizeof prefixe) {
        return TACHES_ERREUR_MEMOIRE;
    }
    if (!tamponAjouter(buf, prefixe, (size_t)len)) {
        return TACHES_ERREUR_MEMOIRE;
    }

    for (size_t i = 0U; i < liste->nombre; ++i) {
        const Tache *t = &liste->taches[i];
        size_t titreLen = strlen(t->titre);
        size_t descLen = strlen(t->description);

        len = snprintf(prefixe, sizeof prefixe,
                       "%" PRIu64 "\t%" PRId64 "\t%" PRId64 "\t%d\t%d\t%s\t",
                       t->id, t->dateCreation, t->dateModification,
                       (int)t->priorite, (int)t->statut, t->dateEcheance);
        if (len < 0 || (size_t)len >= sizeof prefixe) {
            return TACHES_ERREUR_MEMOIRE;
        }
        if (!tamponAjouter(buf, prefixe, (size_t)len)
            || !tamponAjouter(buf, t->titre, titreLen)
            || !tamponAjouter(buf, "\t", 1U)
            || !tamponAjouter(buf, t->description, descLen)
            || !tamponAjouter(buf, "\n", 1U)) {
            return TACHES_ERREUR_MEMOIRE;
        }
    }

    return TACHES_SUCCES;
}

static int parserU64(const char *deb, const char *fin, uint64_t *out)
{
    uint64_t val = 0U;

    if (deb >= fin) {
        return 0;
    }
    for (const char *p = deb; p < fin; ++p) {
        uint64_t chiffre;
        if (*p < '0' || *p > '9') {
            return 0;
        }
        chiffre = (uint64_t)(*p - '0');
        if (val > (UINT64_MAX - chiffre) / 10U) {
            return 0;
        }
        val = val * 10U + chiffre;
    }
    *out = val;
    return 1;
}

static int parserI64(const char *deb, const char *fin, int64_t *out)
{
    int negatif = 0;
    uint64_t val = 0U;
    uint64_t limite;
    const char *p = deb;

    if (p >= fin) {
        return 0;
    }
    if (*p == '-') {
        negatif = 1;
        ++p;
        if (p >= fin) {
            return 0;
        }
        limite = (uint64_t)INT64_MAX + 1ULL;
    } else {
        limite = (uint64_t)INT64_MAX;
    }

    for (; p < fin; ++p) {
        uint64_t chiffre;
        if (*p < '0' || *p > '9') {
            return 0;
        }
        chiffre = (uint64_t)(*p - '0');
        if (val > (limite - chiffre) / 10U) {
            return 0;
        }
        val = val * 10U + chiffre;
    }

    if (negatif) {
        if (val == (uint64_t)INT64_MAX + 1ULL) {
            *out = INT64_MIN;
        } else {
            *out = -(int64_t)val;
        }
    } else {
        *out = (int64_t)val;
    }
    return 1;
}

static int extraireChamp(const char **curseur, const char *finLigne,
                         const char **debOut, const char **finOut, int dernier)
{
    const char *deb = *curseur;
    size_t restant = (size_t)(finLigne - deb);
    const char *tab = memchr(deb, '\t', restant);

    if (!dernier) {
        if (tab == NULL) {
            return 0;
        }
        *debOut = deb;
        *finOut = tab;
        *curseur = tab + 1;
        return 1;
    }

    if (tab != NULL) {
        return 0;
    }
    *debOut = deb;
    *finOut = finLigne;
    *curseur = finLigne;
    return 1;
}

static int copierChamp(const char *deb, const char *fin, char *dest, size_t maxLen)
{
    size_t n = (size_t)(fin - deb);

    if (n > maxLen) {
        return 0;
    }
    if (n > 0U) {
        memcpy(dest, deb, n);
    }
    dest[n] = '\0';
    return 1;
}

static ResultatTaches parserLigneTache(const char *debLigne, const char *finLigne,
                                      uint64_t prochainId, Tache *tache)
{
    const char *curseur = debLigne;
    const char *deb;
    const char *fin;
    uint64_t prioU64 = 0U;
    uint64_t statU64 = 0U;

    memset(tache, 0, sizeof *tache);

    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !parserU64(deb, fin, &tache->id)) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !parserI64(deb, fin, &tache->dateCreation)) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !parserI64(deb, fin, &tache->dateModification)) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !parserU64(deb, fin, &prioU64)
        || prioU64 < (uint64_t)PRIORITE_FAIBLE
        || prioU64 > (uint64_t)PRIORITE_ELEVEE) {
        return TACHES_FICHIER_INVALIDE;
    }
    tache->priorite = (Priorite)prioU64;

    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !parserU64(deb, fin, &statU64)
        || statU64 > (uint64_t)STATUT_TERMINEE) {
        return TACHES_FICHIER_INVALIDE;
    }
    tache->statut = (StatutTache)statU64;

    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !copierChamp(deb, fin, tache->dateEcheance, TACHE_DATE_TAILLE - 1U)) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !copierChamp(deb, fin, tache->titre, TACHE_TITRE_MAX)) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 1)
        || !copierChamp(deb, fin, tache->description, TACHE_DESCRIPTION_MAX)) {
        return TACHES_FICHIER_INVALIDE;
    }

    if (!tacheValide(tache, prochainId)) {
        return TACHES_FICHIER_INVALIDE;
    }
    return TACHES_SUCCES;
}

static ResultatTaches parserContenu(const char *donnees, size_t taille, ListeTaches *out)
{
    const char *curseur = donnees;
    const char *finDonnees = donnees + taille;
    const char *finLigne;
    const char *deb;
    const char *fin;
    uint64_t prochainId = 0U;
    uint64_t nombreU64 = 0U;
    size_t nombre;
    ResultatTaches res;

    out->taches = NULL;
    out->nombre = 0U;
    out->capacite = 0U;
    out->prochainId = 1U;

    if (taille == 0U || memchr(donnees, '\0', taille) != NULL) {
        return TACHES_FICHIER_INVALIDE;
    }

    finLigne = memchr(curseur, '\n', (size_t)(finDonnees - curseur));
    if (finLigne == NULL) {
        return TACHES_FICHIER_INVALIDE;
    }

    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || (size_t)(fin - deb) != strlen(LTM_ENTETE_FORMAT)
        || memcmp(deb, LTM_ENTETE_FORMAT, strlen(LTM_ENTETE_FORMAT)) != 0) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 0)
        || !parserU64(deb, fin, &prochainId) || prochainId == 0U) {
        return TACHES_FICHIER_INVALIDE;
    }
    if (!extraireChamp(&curseur, finLigne, &deb, &fin, 1)
        || !parserU64(deb, fin, &nombreU64) || nombreU64 > (uint64_t)TACHES_MAX) {
        return TACHES_FICHIER_INVALIDE;
    }

    curseur = finLigne + 1;
    nombre = (size_t)nombreU64;
    out->prochainId = prochainId;

    if (nombre > 0U) {
        if (nombre > SIZE_MAX / sizeof *out->taches) {
            return TACHES_ERREUR_MEMOIRE;
        }
        out->taches = calloc(nombre, sizeof *out->taches);
        if (out->taches == NULL) {
            return TACHES_ERREUR_MEMOIRE;
        }
        out->capacite = nombre;
    }

    for (size_t i = 0U; i < nombre; ++i) {
        if (curseur >= finDonnees) {
            viderListe(out);
            return TACHES_FICHIER_INVALIDE;
        }
        finLigne = memchr(curseur, '\n', (size_t)(finDonnees - curseur));
        if (finLigne == NULL) {
            viderListe(out);
            return TACHES_FICHIER_INVALIDE;
        }
        res = parserLigneTache(curseur, finLigne, prochainId, &out->taches[i]);
        if (res != TACHES_SUCCES) {
            viderListe(out);
            return res;
        }
        out->nombre = i + 1U;
        curseur = finLigne + 1;
    }

    if (curseur != finDonnees) {
        viderListe(out);
        return TACHES_FICHIER_INVALIDE;
    }

    res = verifierIdsUniques(out->taches, out->nombre);
    if (res != TACHES_SUCCES) {
        viderListe(out);
        return TACHES_FICHIER_INVALIDE;
    }

    return TACHES_SUCCES;
}

static int decouperChemin(const char *chemin, char **dossierOut, char **baseOut)
{
    size_t len;
    const char *slash;
    char *dossier;
    char *base;

    *dossierOut = NULL;
    *baseOut = NULL;

    if (chemin == NULL || chemin[0] == '\0') {
        return 0;
    }
    len = strlen(chemin);
    if (chemin[len - 1U] == '/') {
        return 0;
    }

    slash = strrchr(chemin, '/');
    if (slash == NULL) {
        dossier = malloc(2U);
        base = malloc(len + 1U);
        if (dossier == NULL || base == NULL) {
            free(dossier);
            free(base);
            return -1;
        }
        memcpy(dossier, ".", 2U);
        memcpy(base, chemin, len + 1U);
    } else {
        size_t dirLen = (size_t)(slash - chemin);
        size_t baseLen = len - dirLen - 1U;

        if (dirLen == 0U) {
            dossier = malloc(2U);
            if (dossier == NULL) {
                return -1;
            }
            memcpy(dossier, "/", 2U);
        } else {
            while (dirLen > 1U && chemin[dirLen - 1U] == '/') {
                --dirLen;
            }
            dossier = malloc(dirLen + 1U);
            if (dossier == NULL) {
                return -1;
            }
            memcpy(dossier, chemin, dirLen);
            dossier[dirLen] = '\0';
        }

        base = malloc(baseLen + 1U);
        if (base == NULL) {
            free(dossier);
            return -1;
        }
        memcpy(base, slash + 1, baseLen + 1U);
    }

    if (base[0] == '\0' || strcmp(base, ".") == 0 || strcmp(base, "..") == 0) {
        free(dossier);
        free(base);
        return 0;
    }

    *dossierOut = dossier;
    *baseOut = base;
    return 1;
}

static int creerDossiers(const char *dossier)
{
    size_t len;
    char *copie;

    if (strcmp(dossier, ".") == 0 || strcmp(dossier, "/") == 0) {
        return 0;
    }

    len = strlen(dossier);
    copie = malloc(len + 1U);
    if (copie == NULL) {
        return -1;
    }
    memcpy(copie, dossier, len + 1U);

    for (size_t i = 1U; i <= len; ++i) {
        if (copie[i] == '/' || copie[i] == '\0') {
            char sauvegarde = copie[i];
            copie[i] = '\0';

            if (mkdir(copie, 0755) != 0) {
                if (errno == EEXIST) {
                    struct stat st;
                    if (stat(copie, &st) != 0) {
                        signalerErreurSysteme("stat", copie, errno);
                        free(copie);
                        return -1;
                    }
                    if (!S_ISDIR(st.st_mode)) {
                        errno = ENOTDIR;
                        signalerErreurSysteme("mkdir", copie, errno);
                        free(copie);
                        return -1;
                    }
                } else {
                    signalerErreurSysteme("mkdir", copie, errno);
                    free(copie);
                    return -1;
                }
            }

            copie[i] = sauvegarde;
            if (sauvegarde == '\0') {
                break;
            }
            while (copie[i + 1U] == '/') {
                ++i;
            }
        }
    }

    free(copie);
    return 0;
}

static char *construireNomLock(const char *base)
{
    static const char suffixe[] = ".lock";
    size_t baseLen = strlen(base);
    size_t sufLen = sizeof suffixe;
    char *nom;

    if (baseLen > SIZE_MAX - sufLen) {
        return NULL;
    }
    nom = malloc(baseLen + sufLen);
    if (nom == NULL) {
        return NULL;
    }
    memcpy(nom, base, baseLen);
    memcpy(nom + baseLen, suffixe, sufLen);
    return nom;
}

static char *construireNomTemp(const char *base, unsigned int essai)
{
    unsigned long pid = (unsigned long)getpid();
    size_t taille = strlen(base) + 64U;
    char *nom = malloc(taille);
    int n;

    if (nom == NULL) {
        return NULL;
    }
    n = snprintf(nom, taille, ".%s.tmp.%lu.%u", base, pid, essai);
    if (n < 0 || (size_t)n >= taille) {
        free(nom);
        return NULL;
    }
    return nom;
}

static int verrouillerFd(int fd, short type)
{
    struct flock fl;

    memset(&fl, 0, sizeof fl);
    fl.l_type = type;
    fl.l_whence = SEEK_SET;
    fl.l_start = 0;
    fl.l_len = 0;

    while (fcntl(fd, F_SETLKW, &fl) != 0) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}

static int deverrouillerEtFermer(int fd, const char *nom)
{
    int err = 0;

    if (fd < 0) {
        return 0;
    }
    if (verrouillerFd(fd, F_UNLCK) != 0) {
        err = errno;
        signalerErreurSysteme("fcntl(F_UNLCK)", nom, err);
    }
    if (close(fd) != 0 && err == 0) {
        err = errno;
        signalerErreurSysteme("close", nom, err);
    }
    return err == 0 ? 0 : -1;
}

static int ecrireTout(int fd, const char *donnees, size_t taille)
{
    size_t ecrits = 0U;

    while (ecrits < taille) {
        ssize_t n = write(fd, donnees + ecrits, taille - ecrits);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            errno = EIO;
            return -1;
        }
        ecrits += (size_t)n;
    }
    return 0;
}

static int verifierRelecture(int fd, const char *attendu, size_t taille)
{
    struct stat st;
    char bloc[LTM_BLOC_IO];
    size_t lusTotal = 0U;

    if (fstat(fd, &st) != 0) {
        return -1;
    }
    if (st.st_size < 0 || (uintmax_t)st.st_size != (uintmax_t)taille) {
        errno = EIO;
        return -1;
    }
    if (lseek(fd, 0, SEEK_SET) == (off_t)-1) {
        return -1;
    }

    while (lusTotal < taille) {
        size_t aLire = taille - lusTotal;
        ssize_t n;

        if (aLire > sizeof bloc) {
            aLire = sizeof bloc;
        }
        n = read(fd, bloc, aLire);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            errno = EIO;
            return -1;
        }
        if (memcmp(bloc, attendu + lusTotal, (size_t)n) != 0) {
            errno = EIO;
            return -1;
        }
        lusTotal += (size_t)n;
    }

    for (;;) {
        ssize_t extra = read(fd, bloc, 1U);
        if (extra < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (extra == 0) {
            break;
        }
        errno = EIO;
        return -1;
    }

    return 0;
}

static ResultatTaches lireFichierComplet(int fd, const char *nom,
                                        char **donneesOut, size_t *tailleOut)
{
    struct stat st;
    char *donnees = NULL;
    size_t capacite;
    size_t taille = 0U;

    *donneesOut = NULL;
    *tailleOut = 0U;

    if (fstat(fd, &st) != 0) {
        signalerErreurSysteme("fstat", nom, errno);
        return TACHES_ERREUR_FICHIER;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "Erreur fichiers : \"%s\" n'est pas un fichier regulier.\n", nom);
        return TACHES_FICHIER_INVALIDE;
    }
    if (st.st_size <= 0) {
        return TACHES_FICHIER_INVALIDE;
    }
    if ((uintmax_t)st.st_size > (uintmax_t)LTM_FICHIER_MAX) {
        fprintf(stderr, "Erreur fichiers : \"%s\" depasse la taille maximale autorisee.\n", nom);
        return TACHES_FICHIER_INVALIDE;
    }
    if (lseek(fd, 0, SEEK_SET) == (off_t)-1) {
        signalerErreurSysteme("lseek", nom, errno);
        return TACHES_ERREUR_FICHIER;
    }

    capacite = (size_t)st.st_size + 1U;
    donnees = malloc(capacite);
    if (donnees == NULL) {
        return TACHES_ERREUR_MEMOIRE;
    }

    for (;;) {
        ssize_t n;

        if (taille == capacite) {
            size_t nouvelleCap;
            char *nouveau;

            if (taille >= LTM_FICHIER_MAX) {
                free(donnees);
                return TACHES_FICHIER_INVALIDE;
            }
            nouvelleCap = capacite <= (LTM_FICHIER_MAX + 1U) / 2U
                              ? capacite * 2U
                              : LTM_FICHIER_MAX + 1U;
            nouveau = realloc(donnees, nouvelleCap);
            if (nouveau == NULL) {
                free(donnees);
                return TACHES_ERREUR_MEMOIRE;
            }
            donnees = nouveau;
            capacite = nouvelleCap;
        }

        n = read(fd, donnees + taille, capacite - taille);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            signalerErreurSysteme("read", nom, errno);
            free(donnees);
            return TACHES_ERREUR_FICHIER;
        }
        if (n == 0) {
            break;
        }
        taille += (size_t)n;
        if (taille > LTM_FICHIER_MAX) {
            free(donnees);
            return TACHES_FICHIER_INVALIDE;
        }
    }

    *donneesOut = donnees;
    *tailleOut = taille;
    return TACHES_SUCCES;
}

ResultatTaches sauvegarderTaches(const ListeTaches *liste, const char *chemin)
{
    TamponTexte buf = {NULL, 0U, 0U};
    char *dossier = NULL;
    char *base = NULL;
    char *nomLock = NULL;
    char *nomTemp = NULL;
    int dirfd = -1;
    int lockFd = -1;
    int tmpFd = -1;
    int tmpCree = 0;
    int publies = 0;
    int decoupage;
    ResultatTaches res;

    res = validerListePourSauvegarde(liste);
    if (res != TACHES_SUCCES) {
        return res;
    }

    decoupage = decouperChemin(chemin, &dossier, &base);
    if (decoupage < 0) {
        return TACHES_ERREUR_MEMOIRE;
    }
    if (decoupage == 0) {
        return TACHES_DONNEES_INVALIDES;
    }

    res = serialiserListe(liste, &buf);
    if (res != TACHES_SUCCES) {
        goto nettoyage;
    }

    if (creerDossiers(dossier) != 0) {
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    dirfd = open(dossier, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd < 0) {
        signalerErreurSysteme("open(dir)", dossier, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    nomLock = construireNomLock(base);
    if (nomLock == NULL) {
        res = TACHES_ERREUR_MEMOIRE;
        goto nettoyage;
    }

    lockFd = openat(dirfd, nomLock, O_CREAT | O_RDWR | O_CLOEXEC, 0644);
    if (lockFd < 0) {
        signalerErreurSysteme("openat(lock)", nomLock, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    if (verrouillerFd(lockFd, F_WRLCK) != 0) {
        signalerErreurSysteme("fcntl(F_WRLCK)", nomLock, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    for (unsigned int essai = 0U; essai < LTM_ESSAIS_TEMP; ++essai) {
        nomTemp = construireNomTemp(base, essai);
        if (nomTemp == NULL) {
            res = TACHES_ERREUR_MEMOIRE;
            goto nettoyage;
        }
        tmpFd = openat(dirfd, nomTemp, O_CREAT | O_EXCL | O_RDWR | O_CLOEXEC, 0600);
        if (tmpFd >= 0) {
            tmpCree = 1;
            break;
        }
        if (errno != EEXIST) {
            signalerErreurSysteme("openat(temp)", nomTemp, errno);
            res = TACHES_ERREUR_FICHIER;
            goto nettoyage;
        }
        free(nomTemp);
        nomTemp = NULL;
    }

    if (!tmpCree) {
        fprintf(stderr, "Erreur fichiers : impossible de creer un fichier temporaire pour \"%s\".\n",
                chemin);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    if (ecrireTout(tmpFd, buf.donnees, buf.taille) != 0) {
        signalerErreurSysteme("write", nomTemp, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    if (fsync(tmpFd) != 0) {
        signalerErreurSysteme("fsync(temp)", nomTemp, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    if (verifierRelecture(tmpFd, buf.donnees, buf.taille) != 0) {
        signalerErreurSysteme("relecture", nomTemp, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    if (close(tmpFd) != 0) {
        tmpFd = -1;
        signalerErreurSysteme("close(temp)", nomTemp, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    tmpFd = -1;

    if (renameat(dirfd, nomTemp, dirfd, base) != 0) {
        signalerErreurSysteme("renameat", chemin, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    tmpCree = 0;
    publies = 1;

    if (fsync(dirfd) != 0) {
        signalerErreurSysteme("fsync(dir)", dossier, errno);
        res = TACHES_SAUVEGARDE_INCERTAINE;
        goto nettoyage;
    }

    res = TACHES_SUCCES;

nettoyage:
    if (tmpFd >= 0) {
        if (close(tmpFd) != 0 && res == TACHES_SUCCES) {
            signalerErreurSysteme("close(temp)", nomTemp != NULL ? nomTemp : chemin, errno);
            res = TACHES_ERREUR_FICHIER;
        }
    }
    if (tmpCree && dirfd >= 0 && nomTemp != NULL) {
        if (unlinkat(dirfd, nomTemp, 0) != 0) {
            signalerErreurSysteme("unlinkat(temp)", nomTemp, errno);
        }
    }
    if (lockFd >= 0) {
        if (deverrouillerEtFermer(lockFd, nomLock != NULL ? nomLock : chemin) != 0) {
            if (publies && res == TACHES_SUCCES) {
                res = TACHES_SAUVEGARDE_INCERTAINE;
            } else if (res == TACHES_SUCCES) {
                res = TACHES_ERREUR_FICHIER;
            }
        }
    }
    if (dirfd >= 0) {
        if (close(dirfd) != 0) {
            signalerErreurSysteme("close(dir)", dossier, errno);
            if (publies && res == TACHES_SUCCES) {
                res = TACHES_SAUVEGARDE_INCERTAINE;
            } else if (res == TACHES_SUCCES) {
                res = TACHES_ERREUR_FICHIER;
            }
        }
    }

    free(nomTemp);
    free(nomLock);
    free(base);
    free(dossier);
    free(buf.donnees);
    return res;
}

ResultatTaches chargerTaches(ListeTaches *liste, const char *chemin)
{
    ListeTaches nouvelle = {NULL, 0U, 0U, 1U};
    char *dossier = NULL;
    char *base = NULL;
    char *nomLock = NULL;
    char *donnees = NULL;
    size_t taille = 0U;
    int dirfd = -1;
    int lockFd = -1;
    int verrouille = 0;
    int readFd = -1;
    int decoupage;
    ResultatTaches res;

    if (!listeStructureValide(liste)) {
        return TACHES_DONNEES_INVALIDES;
    }

    decoupage = decouperChemin(chemin, &dossier, &base);
    if (decoupage < 0) {
        return TACHES_ERREUR_MEMOIRE;
    }
    if (decoupage == 0) {
        return TACHES_DONNEES_INVALIDES;
    }

    dirfd = open(dossier, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd < 0) {
        if (errno == ENOENT) {
            viderListe(liste);
            res = TACHES_SUCCES;
            goto nettoyage;
        }
        signalerErreurSysteme("open(dir)", dossier, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    nomLock = construireNomLock(base);
    if (nomLock == NULL) {
        res = TACHES_ERREUR_MEMOIRE;
        goto nettoyage;
    }

    lockFd = openat(dirfd, nomLock, O_RDONLY | O_CLOEXEC);
    if (lockFd >= 0) {
        if (verrouillerFd(lockFd, F_RDLCK) != 0) {
            signalerErreurSysteme("fcntl(F_RDLCK)", nomLock, errno);
            res = TACHES_ERREUR_FICHIER;
            goto nettoyage;
        }
        verrouille = 1;
    } else if (errno != ENOENT) {
        signalerErreurSysteme("openat(lock)", nomLock, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    readFd = openat(dirfd, base, O_RDONLY | O_CLOEXEC);
    if (readFd < 0) {
        if (errno == ENOENT) {
            viderListe(liste);
            res = TACHES_SUCCES;
            goto nettoyage;
        }
        signalerErreurSysteme("openat(read)", chemin, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }

    res = lireFichierComplet(readFd, chemin, &donnees, &taille);
    if (res != TACHES_SUCCES) {
        goto nettoyage;
    }

    res = parserContenu(donnees, taille, &nouvelle);
    if (res != TACHES_SUCCES) {
        fprintf(stderr, "Erreur fichiers : format invalide dans \"%s\".\n", chemin);
        goto nettoyage;
    }

    if (close(readFd) != 0) {
        readFd = -1;
        signalerErreurSysteme("close(read)", chemin, errno);
        res = TACHES_ERREUR_FICHIER;
        goto nettoyage;
    }
    readFd = -1;

    free(liste->taches);
    *liste = nouvelle;
    nouvelle.taches = NULL;
    res = TACHES_SUCCES;

nettoyage:
    free(nouvelle.taches);
    free(donnees);
    if (readFd >= 0 && close(readFd) != 0) {
        signalerErreurSysteme("close(read)", chemin, errno);
    }
    if (lockFd >= 0) {
        if (verrouille) {
            (void)deverrouillerEtFermer(lockFd, nomLock);
        } else if (close(lockFd) != 0) {
            signalerErreurSysteme("close(lock)", nomLock, errno);
        }
    }
    if (dirfd >= 0 && close(dirfd) != 0) {
        signalerErreurSysteme("close(dir)", dossier, errno);
    }

    free(nomLock);
    free(base);
    free(dossier);
    return res;
}
