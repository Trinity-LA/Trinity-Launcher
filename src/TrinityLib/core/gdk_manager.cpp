#include "TrinityLib/core/gdk_manager.hpp"
#include "TrinityLib/core/version_manager.hpp"

// Flatpak (rama flatpak-build): el manifiesto ya concede --device=all,
// --device=dri, --socket=wayland, --socket=fallback-x11, --socket=pulseaudio,
// --share=network y --allow=multiarch, que cubre Wine/Proton y GameInput.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {
const char *kApiLatest =
    "https://api.github.com/repos/Wyze3306/BedrockOnLinux/releases/latest";
const char *kFallbackUrl =
    "https://github.com/Wyze3306/BedrockOnLinux/releases/download/v3.0.2/"
    "BedrockOnLinux-3.0.2-x86_64.AppImage";
const char *kFallbackTag = "v3.0.2";
constexpr qint64 kFallbackSize = 176294392;
}

GdkManager::GdkManager(QObject *parent) : QObject(parent) {}

GdkManager::~GdkManager() {
    stop();
    if (m_releaseReply)
        m_releaseReply->abort();
    if (m_downloadReply)
        m_downloadReply->abort();
    if (m_extractProcess && m_extractProcess->state() != QProcess::NotRunning)
        m_extractProcess->kill();
    if (m_downloadFile) {
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

bool GdkManager::isFlatpak() {
    return QFileInfo::exists("/.flatpak-info")
        || !qEnvironmentVariableIsEmpty("FLATPAK_ID");
}

QString GdkManager::dataRoot() {
    QString base = qEnvironmentVariable("XDG_DATA_HOME");
    if (base.isEmpty() || !QDir::isAbsolutePath(base)
        || QDir::cleanPath(base).startsWith("/app")) {
        const QString appId = qEnvironmentVariable("FLATPAK_ID");
        if (isFlatpak() && !appId.isEmpty())
            base = QDir::homePath() + "/.var/app/" + appId + "/data";
        else
            base = QDir::homePath() + "/.local/share";
    }
    return QDir::cleanPath(base) + "/trinity-launcher/engines/gdk";
}

QString GdkManager::homeDir() {
    return dataRoot() + "/home";
}

QString GdkManager::bolHome() {
    return homeDir() + "/bedrock-on-linux";
}

QString GdkManager::winePrefixPath() {
    return bolHome() + "/compatdata/pfx";
}

QString GdkManager::appImagePath() {
    return dataRoot() + "/BedrockOnLinux.AppImage";
}

QString GdkManager::extractedDir() {
    return dataRoot() + "/extracted";
}

QString GdkManager::appRunPath() {
    return extractedDir() + "/AppRun";
}

QString GdkManager::tempDir() {
    return dataRoot() + "/tmp";
}

QString GdkManager::versionFile() {
    return dataRoot() + "/version.txt";
}

bool GdkManager::isInstalled() const {
    const QFileInfo image(appImagePath());
    return image.isFile() && image.size() > 0;
}

bool GdkManager::isExtracted() const {
    return QFileInfo::exists(appRunPath());
}

bool GdkManager::isRunning() const {
    return m_gameProcess
        && m_gameProcess->state() != QProcess::NotRunning;
}

bool GdkManager::isBusy() const {
    return m_installInProgress || m_releaseReply || m_downloadReply
        || m_extractProcess;
}

QString GdkManager::installedVersion() const {
    QFile file(versionFile());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readLine()).trimmed();
}

void GdkManager::ensureDirectories() const {
    const QStringList dirs = {
        dataRoot(),
        homeDir(),
        homeDir() + "/.local/share",
        homeDir() + "/.local/state",
        homeDir() + "/.config",
        homeDir() + "/.cache",
        bolHome(),
        tempDir(),
    };
    for (const QString &dir : dirs)
        QDir().mkpath(dir);
    QFile::setPermissions(tempDir(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner);
}

QProcessEnvironment GdkManager::childEnvironment() const {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // BOL_HOME es la fuente de verdad de BedrockOnLinux; HOME/XDG mantienen
    // Wine, Python y sus cachés dentro de la misma instancia.
    env.insert("HOME", homeDir());
    env.insert("XDG_DATA_HOME", homeDir() + "/.local/share");
    env.insert("XDG_CONFIG_HOME", homeDir() + "/.config");
    env.insert("XDG_CACHE_HOME", homeDir() + "/.cache");
    env.insert("XDG_STATE_HOME", homeDir() + "/.local/state");
    env.insert("BOL_HOME", bolHome());
    env.insert("TMPDIR", tempDir());
    env.insert("TMP", tempDir());
    env.insert("TEMP", tempDir());
    // Respaldo si se ejecuta el AppImage sin extraer.
    env.insert("APPIMAGE_EXTRACT_AND_RUN", "1");
    // No tocar XDG_RUNTIME_DIR: ahí vive el socket Wayland del usuario.
    return env;
}

GdkManager::ReleaseInfo GdkManager::fallbackRelease() const {
    ReleaseInfo info;
    info.tag = QString::fromLatin1(kFallbackTag);
    info.assetName = QStringLiteral("BedrockOnLinux-3.0.2-x86_64.AppImage");
    info.url = QString::fromLatin1(kFallbackUrl);
    info.size = kFallbackSize;
    info.valid = true;
    return info;
}

void GdkManager::queryLatest() {
    if (m_releaseReply) {
        emit statusMessage(tr("A BedrockOnLinux release check is already running."));
        return;
    }

    QNetworkRequest request(QUrl(QString::fromLatin1(kApiLatest)));
    request.setRawHeader("User-Agent", "Trinity-Launcher");
    request.setRawHeader("Accept", "application/vnd.github+json");

    m_releaseReply = m_network.get(request);
    connect(m_releaseReply, &QNetworkReply::finished, this,
            &GdkManager::onReleaseFinished);
    emit statusMessage(tr("Checking the latest BedrockOnLinux release..."));
}

void GdkManager::onReleaseFinished() {
    QNetworkReply *reply = m_releaseReply;
    if (!reply)
        return;
    m_releaseReply = nullptr;

    const bool ok = reply->error() == QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
    const QByteArray body = reply->readAll();
    const QString networkError = reply->errorString();
    reply->deleteLater();

    ReleaseInfo info;
    if (ok) {
        QJsonParseError parseError{};
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error == QJsonParseError::NoError && document.isObject()) {
            const QJsonObject object = document.object();
            info.tag = object.value("tag_name").toString();
            const QString arch = VersionManager::getHostArchitecture();
            if (info.tag.isEmpty() || arch != "x86_64") {
                info = ReleaseInfo{};
            } else {
                const QJsonArray assets = object.value("assets").toArray();
                for (const QJsonValue &value : assets) {
                    const QJsonObject asset = value.toObject();
                    const QString name = asset.value("name").toString();
                    if (name.endsWith("-x86_64.AppImage", Qt::CaseInsensitive)) {
                        info.assetName = name;
                        info.url = asset.value("browser_download_url").toString();
                        info.size = static_cast<qint64>(
                            asset.value("size").toDouble());
                        info.valid = !info.url.isEmpty();
                        break;
                    }
                }
            }
        }
    }

    if (!info.valid) {
        if (m_installRequested) {
            emit statusMessage(
                tr("GitHub lookup failed (%1). Using the v3.0.2 fallback.")
                    .arg(networkError));
        } else {
            emit statusMessage(
                tr("Could not check BedrockOnLinux releases: %1")
                    .arg(networkError));
            return;
        }
        info = fallbackRelease();
    }

    acceptRelease(info);
}

void GdkManager::acceptRelease(const ReleaseInfo &release) {
    m_release = release;
    emit latestFound(release.tag);

    if (m_installRequested) {
        m_installRequested = false;
        downloadRelease();
    }
}

void GdkManager::installRelease(bool forceReinstall) {
    if (m_installInProgress || m_downloadReply || m_extractProcess) {
        const QString message = tr("A BedrockOnLinux install is already running.");
        emit statusMessage(message);
        emit installFinished(false, message);
        return;
    }

    ensureDirectories();
    m_installInProgress = true;
    m_forceReinstall = forceReinstall;

    if (!m_release.valid) {
        m_installRequested = true;
        queryLatest();
        return;
    }

    if (!m_forceReinstall && isInstalled()
        && installedVersion() == m_release.tag && isExtracted()) {
        finishInstall(true, tr("BedrockOnLinux %1 is already up to date.")
                               .arg(m_release.tag));
        return;
    }

    downloadRelease();
}

void GdkManager::downloadRelease() {
    if (!m_release.valid) {
        finishInstall(false, tr("No BedrockOnLinux release is available."));
        return;
    }

    ensureDirectories();
    const QString partial = appImagePath() + ".part";
    QFile::remove(partial);
    m_downloadFile = new QFile(partial, this);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        delete m_downloadFile;
        m_downloadFile = nullptr;
        finishInstall(false, tr("Could not write the BedrockOnLinux download."));
        return;
    }

    QNetworkRequest request(QUrl(m_release.url));
    request.setRawHeader("User-Agent", "Trinity-Launcher");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    m_downloadReply = m_network.get(request);
    connect(m_downloadReply, &QNetworkReply::readyRead, this,
            &GdkManager::onDownloadReadyRead);
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this,
            &GdkManager::onDownloadProgress);
    connect(m_downloadReply, &QNetworkReply::finished, this,
            &GdkManager::onDownloadFinished);

    m_downloadTimer.start();
    m_lastReceived = 0;
    m_lastElapsedMs = 0;
    emit installProgress(0, m_release.size, 0);
    emit statusMessage(tr("Downloading BedrockOnLinux %1 (%2 MB)...")
                           .arg(m_release.tag)
                           .arg(m_release.size / (1024 * 1024)));
}

void GdkManager::onDownloadProgress(qint64 received, qint64 total) {
    const qint64 elapsed = m_downloadTimer.elapsed();
    if (m_lastElapsedMs == 0 || elapsed - m_lastElapsedMs >= 300
        || (total > 0 && received >= total)) {
        const qint64 span = elapsed - m_lastElapsedMs;
        const qint64 speed = span > 0
                                 ? ((received - m_lastReceived) * 1000) / span
                                 : 0;
        m_lastReceived = received;
        m_lastElapsedMs = elapsed;
        emit installProgress(received, total, speed);
    }
}

void GdkManager::onDownloadReadyRead() {
    if (!m_downloadReply || !m_downloadFile)
        return;
    const QByteArray chunk = m_downloadReply->readAll();
    if (!chunk.isEmpty())
        m_downloadFile->write(chunk);
}

void GdkManager::onDownloadFinished() {
    QNetworkReply *reply = m_downloadReply;
    if (!reply)
        return;
    m_downloadReply = nullptr;

    const bool ok = reply->error() == QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
    const QString error = reply->errorString();

    if (m_downloadFile) {
        if (ok)
            m_downloadFile->write(reply->readAll());
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
    reply->deleteLater();

    const QString partial = appImagePath() + ".part";
    if (!ok) {
        QFile::remove(partial);
        emit installProgress(0, 0, 0);
        finishInstall(false, error);
        return;
    }

    QFile::remove(appImagePath());
    if (!QFile::rename(partial, appImagePath())) {
        QFile::remove(partial);
        finishInstall(false, tr("Could not finalize the BedrockOnLinux download."));
        return;
    }

    QFile::setPermissions(appImagePath(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                              | QFileDevice::ReadOther | QFileDevice::ExeGroup
                              | QFileDevice::ExeOther);

    QFile file(versionFile());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        file.write(m_release.tag.toUtf8());
        file.write("\n");
        file.write(m_release.url.toUtf8());
        file.write("\n");
    }

    emit installProgress(0, 0, 0);
    emit statusMessage(tr("BedrockOnLinux downloaded. Extracting..."));
    extractRelease();
}

void GdkManager::extractRelease() {
    if (!isInstalled()) {
        finishInstall(false, tr("BedrockOnLinux is not downloaded yet."));
        return;
    }
    if (m_extractProcess && m_extractProcess->state() != QProcess::NotRunning)
        return;

    ensureDirectories();
    QDir(dataRoot() + "/squashfs-root").removeRecursively();
    QDir(extractedDir()).removeRecursively();
    m_extractFailedHandled = false;

    m_extractProcess = new QProcess(this);
    m_extractProcess->setWorkingDirectory(dataRoot());
    m_extractProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_extractProcess->setProcessEnvironment(childEnvironment());
    connect(m_extractProcess,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &GdkManager::onExtractFinished);
    connect(m_extractProcess, &QProcess::errorOccurred, this,
            &GdkManager::onExtractError);

    emit statusMessage(tr("Extracting BedrockOnLinux for Flatpak/native use..."));
    m_extractProcess->setProgram(appImagePath());
    m_extractProcess->setArguments({QStringLiteral("--appimage-extract")});
    m_extractProcess->start();
}

void GdkManager::onExtractFinished(int exitCode,
                                   QProcess::ExitStatus status) {
    QProcess *process = m_extractProcess;
    m_extractProcess = nullptr;
    if (process)
        process->deleteLater();
    if (m_extractFailedHandled)
        return;

    const QString squash = dataRoot() + "/squashfs-root";
    if (status != QProcess::NormalExit || exitCode != 0
        || !QFileInfo::exists(squash + "/AppRun")) {
        QDir(squash).removeRecursively();
        QDir(extractedDir()).removeRecursively();
        finishInstall(false, tr("BedrockOnLinux could not be extracted."));
        return;
    }

    QDir base(dataRoot());
    if (!base.rename(QStringLiteral("squashfs-root"),
                     QStringLiteral("extracted"))
        || !isExtracted()) {
        QDir(squash).removeRecursively();
        QDir(extractedDir()).removeRecursively();
        finishInstall(false, tr("BedrockOnLinux extracted without AppRun."));
        return;
    }

    finishInstall(true, tr("BedrockOnLinux %1 is ready.").arg(
                           installedVersion().isEmpty() ? m_release.tag
                                                        : installedVersion()));
}

void GdkManager::onExtractError(QProcess::ProcessError error) {
    Q_UNUSED(error);
    if (m_extractFailedHandled)
        return;
    m_extractFailedHandled = true;
    if (m_extractProcess) {
        m_extractProcess->deleteLater();
        m_extractProcess = nullptr;
    }
    QDir(dataRoot() + "/squashfs-root").removeRecursively();
    QDir(extractedDir()).removeRecursively();
    finishInstall(false, tr("BedrockOnLinux extraction could not start."));
}

void GdkManager::finishInstall(bool success, const QString &message) {
    m_installInProgress = false;
    m_installRequested = false;
    m_forceReinstall = false;
    emit installFinished(success, message);
}

void GdkManager::open() {
    if (isRunning()) {
        emit gameError(tr("BedrockOnLinux is already running."));
        return;
    }
    if (!isInstalled()) {
        emit gameError(tr("Download BedrockOnLinux before opening it."));
        return;
    }
    if (!isExtracted()) {
        finishInstall(false, tr("BedrockOnLinux is not extracted yet."));
        return;
    }

    ensureDirectories();
    QString program = appRunPath();
    if (!QFileInfo::exists(program))
        program = appImagePath();

    m_gameProcess = new QProcess(this);
    m_gameProcess->setWorkingDirectory(bolHome());
    m_gameProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_gameProcess->setProcessEnvironment(childEnvironment());
    connect(m_gameProcess, &QProcess::readyReadStandardOutput, this,
            &GdkManager::onGameReadyRead);
    connect(m_gameProcess,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &GdkManager::onGameFinished);
    connect(m_gameProcess, &QProcess::errorOccurred, this,
            &GdkManager::onGameError);

    emit statusMessage(tr("Starting BedrockOnLinux..."));
    m_gameProcess->setProgram(program);
    m_gameProcess->setArguments({});
    m_gameProcess->start();
}

void GdkManager::onGameReadyRead() {
    if (!m_gameProcess)
        return;
    const QByteArray data = m_gameProcess->readAllStandardOutput();
    if (!data.isEmpty())
        emit gameOutput(QString::fromLocal8Bit(data));
}

void GdkManager::stop() {
    if (!isRunning())
        return;
    m_gameProcess->terminate();
    if (!m_gameProcess->waitForFinished(3000))
        m_gameProcess->kill();
}

void GdkManager::onGameFinished(int exitCode, QProcess::ExitStatus status) {
    QProcess *process = m_gameProcess;
    m_gameProcess = nullptr;
    if (process)
        process->deleteLater();
    emit gameFinished(exitCode, status);
}

void GdkManager::onGameError(QProcess::ProcessError error) {
    Q_UNUSED(error);
    if (!m_gameProcess)
        return;
    const QString message = tr("BedrockOnLinux could not be started: %1")
                                .arg(m_gameProcess->errorString());
    m_gameProcess->deleteLater();
    m_gameProcess = nullptr;
    emit gameError(message);
}
