#pragma once

#include <QString>

namespace ManagementLayer {

/**
 * @brief GRIFFON : détection d'une version plus récente de Griffon déposée à côté de la version
 *        en cours, et lancement de la mise à jour.
 *
 * Organisation sur le disque (exemple sous I:\GRIFFON) :
 *   lanceur-griffon.exe   lanceur stable (le raccourci pointe dessus, il ne change jamais)
 *   griffon-app-6\        une version de Griffon (griffon.exe, corelib.dll, plugins...)
 *   griffon-app-7\        la version suivante, déposée par deployer_griffon.bat
 *
 * Le lanceur démarre toujours la version au numéro le plus élevé. Mettre à jour revient donc à :
 * enregistrer, lancer « lanceur-griffon.exe --attendre <pid> <projet> », puis fermer Griffon.
 * Aucun fichier n'est écrasé : l'ancienne version reste en place (retour arrière possible).
 */
class GriffonUpdater
{
public:
    /**
     * @brief Nom du lanceur stable, rangé dans le dossier parent des versions
     */
    static QString launcherFileName();

    /**
     * @brief Numéro de version d'un dossier de déploiement :
     *        « griffon-app » = 1, « griffon-app-7 » = 7, autre nom = -1
     */
    static int deploymentNumber(const QString& _dirName);

    /**
     * @brief Le dossier contient-il une version complète et prête de Griffon ?
     */
    static bool isCompleteDeployment(const QString& _dirPath);

    /**
     * @brief Version de Griffon déposée dans un dossier (fichier griffon-version.txt écrit par
     *        deployer_griffon.ps1), vide si inconnue
     */
    static QString deploymentVersion(const QString& _dirPath);

    /**
     * @brief Information sur une mise à jour disponible
     */
    struct Update {
        bool isAvailable = false;
        int currentNumber = -1;
        int newNumber = -1;
        QString newDirPath;
        QString newVersion; // lu dans griffon-version.txt, sinon « n° <N> »
        QString launcherPath;
    };

    /**
     * @brief Chercher une version plus récente que celle installée dans _appDirPath.
     *        Ne trouve rien si Griffon ne tourne pas depuis un dossier griffon-app[-N]
     *        (par exemple depuis le dossier de compilation) ou si le lanceur est absent.
     */
    static Update findUpdate(const QString& _appDirPath);

    /**
     * @brief Démarrer le lanceur, qui attendra la fermeture de ce processus puis ouvrira la
     *        nouvelle version (avec le projet _projectPath s'il n'est pas vide)
     */
    static bool startLauncher(const Update& _update, const QString& _projectPath);
};

} // namespace ManagementLayer
