#include "griffon_updater.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>

namespace ManagementLayer {

namespace {
/**
 * @brief Fichier posé par le script de déploiement pendant la copie
 */
const QString kDeploymentInProgressFileName = QStringLiteral("deploiement-en-cours.txt");
} // namespace

QString GriffonUpdater::launcherFileName()
{
    return QStringLiteral("lanceur-griffon.exe");
}

int GriffonUpdater::deploymentNumber(const QString& _dirName)
{
    static const QRegularExpression kRx(QStringLiteral("^griffon-app(?:-(\\d{1,6}))?$"),
                                        QRegularExpression::CaseInsensitiveOption);
    const auto match = kRx.match(_dirName);
    if (!match.hasMatch()) {
        return -1;
    }
    if (match.captured(1).isEmpty()) {
        return 1;
    }
    return match.captured(1).toInt();
}

bool GriffonUpdater::isCompleteDeployment(const QString& _dirPath)
{
    const QDir dir(_dirPath);
    return QFileInfo(dir.filePath(QStringLiteral("griffon.exe"))).isFile()
        && QFileInfo(dir.filePath(QStringLiteral("corelib.dll"))).isFile()
        && QFileInfo(dir.filePath(QStringLiteral("plugins"))).isDir()
        && !QFileInfo::exists(dir.filePath(kDeploymentInProgressFileName));
}

QString GriffonUpdater::deploymentVersion(const QString& _dirPath)
{
    QFile file(QDir(_dirPath).filePath(QStringLiteral("griffon-version.txt")));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto version = QString::fromUtf8(file.read(64)).trimmed();
    static const QRegularExpression kRx(QStringLiteral("^[0-9][0-9A-Za-z.\\-]{0,30}$"));
    return kRx.match(version).hasMatch() ? version : QString();
}

GriffonUpdater::Update GriffonUpdater::findUpdate(const QString& _appDirPath)
{
    Update update;

    QDir appDir(_appDirPath);
    update.currentNumber = deploymentNumber(appDir.dirName());
    if (update.currentNumber < 0) {
        return update;
    }

    QDir rootDir(appDir);
    if (!rootDir.cdUp()) {
        return update;
    }

    const QFileInfo launcher(rootDir.filePath(launcherFileName()));
    if (!launcher.isFile()) {
        return update;
    }

    const auto dirs = rootDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto& dir : dirs) {
        const int number = deploymentNumber(dir.fileName());
        if (number <= update.currentNumber || number <= update.newNumber) {
            continue;
        }
        if (!isCompleteDeployment(dir.absoluteFilePath())) {
            continue;
        }
        update.newNumber = number;
        update.newDirPath = dir.absoluteFilePath();
    }

    update.isAvailable = update.newNumber > update.currentNumber;
    if (update.isAvailable) {
        update.newVersion = deploymentVersion(update.newDirPath);
        if (update.newVersion.isEmpty()) {
            update.newVersion = QStringLiteral("n° %1").arg(update.newNumber);
        }
    }
    update.launcherPath = launcher.absoluteFilePath();
    return update;
}

bool GriffonUpdater::startLauncher(const Update& _update, const QString& _projectPath)
{
    if (!_update.isAvailable || !QFileInfo(_update.launcherPath).isFile()) {
        return false;
    }

    QStringList arguments
        = { QStringLiteral("--attendre"), QString::number(QCoreApplication::applicationPid()) };
    if (!_projectPath.isEmpty()) {
        arguments.append(QDir::toNativeSeparators(_projectPath));
    }
    return QProcess::startDetached(_update.launcherPath, arguments,
                                   QFileInfo(_update.launcherPath).absolutePath());
}

} // namespace ManagementLayer
