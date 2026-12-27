#include "snapx/update/startupupdate.h"
#include "snapx/app/shellimagelaunch.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QStandardPaths>
#include <QScopeGuard>
#include <QTimer>

namespace snow_shot::update {
namespace {
constexpr auto kSkipStartupUpdate = "--skip-startup-update";
}

UpdateService::Options defaultUpdateServiceOptions() {
    UpdateService::Options options;
    options.applicationDirectory = QCoreApplication::applicationDirPath();
    options.root = QFileInfo(options.applicationDirectory).dir().absolutePath();
    const QString identity = QString::fromLatin1(
        QCryptographicHash::hash(options.root.toUtf8(), QCryptographicHash::Sha256)
            .toHex()
            .left(24));
    options.cacheDirectory = QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
                                 .filePath(QStringLiteral("updates/") + identity);
    return options;
}

bool isStartupUpdateRelaunch(const QStringList& arguments) {
    return arguments.contains(QString::fromLatin1(kSkipStartupUpdate));
}

bool startupUpdateMayDelayLaunch(const QStringList& arguments) {
    return !app::parseShellImageLaunchRequest(arguments).requested;
}

QStringList normalStartupArguments(QStringList arguments) {
    arguments.removeAll(QString::fromLatin1(kSkipStartupUpdate));
    return arguments;
}

QStringList startupUpdateRelaunchArguments(bool foregroundRequested,
                                           const QStringList& imagePaths) {
    QStringList arguments;
    if (foregroundRequested)
        arguments.append(QStringLiteral("--show-main-window"));
    else if (imagePaths.isEmpty())
        arguments.append(QStringLiteral("--autostart"));
    arguments.append(app::shellImageLaunchArguments(imagePaths));
    arguments.append(QString::fromLatin1(kSkipStartupUpdate));
    return arguments;
}

StartupUpdateResult runStartupUpdate(UpdateService& service, const std::function<bool()>& flush,
                                     const std::function<bool()>& foregroundRequested,
                                     std::chrono::milliseconds timeout,
                                     const std::function<QStringList()>& relaunchArguments) {
    Q_UNUSED(service);
    Q_UNUSED(flush);
    Q_UNUSED(foregroundRequested);
    Q_UNUSED(timeout);
    Q_UNUSED(relaunchArguments);
    return StartupUpdateResult::ContinueStartup;
}

} // namespace snow_shot::update
