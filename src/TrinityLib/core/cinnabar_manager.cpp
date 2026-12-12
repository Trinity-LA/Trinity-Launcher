#include "TrinityLib/core/cinnabar_manager.hpp"
#include "TrinityLib/core/version_manager.hpp"

// Flatpak (rama flatpak-build): el manifiesto ya concede --device=dri,
// --socket=wayland, --socket=fallback-x11, --socket=pulseaudio y
// --share=network, además de los portales OpenURI/Desktop.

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
const char *kStable = "stable";
const char *kNightly = "nightly";
const char *kReleaseApi =
    "https://api.github.com/repos/cinnabar-mc/cinnabar/releases";
}

CinnabarManager::CinnabarManager(QObject *parent) : QObject(parent) {
    connect(&m_network, &QNetworkAccessManager::finished, this,
            [this](QNetworkReply *reply) {
                if (reply == m_releaseReply) {
                    onReleaseFinished();
                } else if (reply == m_downloadReply) {
                    onDownloadFinished();
                }
            });
}

CinnabarManager::~CinnabarManager() {
    stopAuth();
    stopGame();
    if (m_extractProcess && m_extractProcess->state() != QProcess::NotRunning)
        m_extractProcess->kill();
    if (m_downloadReply)
        m_downloadReply->abort();
    if (m_downloadFile) {
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

bool CinnabarManager::isFlatpak() {
    return QFileInfo::exists("/.flatpak-info")
        || !qEnvironmentVariableIsEmpty("FLATPAK_ID");
}

QString CinnabarManager::dataRoot() {
    QString base = qEnvironmentVariable("XDG_DATA_HOME");
    // /app es de solo lectura dentro de Flatpak. Caemos siempre a una ruta
    // escribible y persistente del usuario.
    if (base.isEmpty() || !QDir::isAbsolutePath(base)
        || QDir::cleanPath(base).startsWith("/app")) {
        const QString appId = qEnvironmentVariable("FLATPAK_ID");
        if (isFlatpak() && !appId.isEmpty())
            base = QDir::homePath() + "/.var/app/" + appId + "/data";
        else
            base = QDir::homePath() + "/.local/share";
    }
    return QDir::cleanPath(base)
        + "/trinity-launcher/engines/cinnabar";
}

QString CinnabarManager::instanceRoot() {
    return dataRoot() + "/instance";
}

QString CinnabarManager::engineDir(const QString &channel) {
    return dataRoot() + "/" + channel;
}

QString CinnabarManager::appImagePath(const QString &channel) {
    return engineDir(channel) + "/Cinnabar.AppImage";
}

QString CinnabarManager::extractDir(const QString &channel) {
    return engineDir(channel) + "/squashfs-root";
}

QString CinnabarManager::appRunPath(const QString &channel) {
    return extractDir(channel) + "/AppRun";
}

QString CinnabarManager::clientPath(const QString &channel) {
    // Los releases publican `usr/bin/cinnabar`; el árbol de desarrollo usa
    // `usr/bin/bedrock-client`. Aceptamos ambos.
    const QString packaged = extractDir(channel) + "/usr/bin/cinnabar";
    if (QFileInfo::exists(packaged))
        return packaged;
    return extractDir(channel) + "/usr/bin/bedrock-client";
}

QString CinnabarManager::corePath(const QString &channel) {
    return extractDir(channel) + "/usr/bin/bedrock-core";
}

QString CinnabarManager::dataHome() {
    return instanceRoot() + "/data";
}

QString CinnabarManager::configHome() {
    return instanceRoot() + "/config";
}

QString CinnabarManager::cacheHome() {
    return instanceRoot() + "/cache";
}

QString CinnabarManager::tempDir() {
    return instanceRoot() + "/tmp";
}

QString CinnabarManager::modsDir() {
    return instanceRoot() + "/mods";
}

QString CinnabarManager::authCachePath() {
    // InstallLayout::auth_cache() para Linux: <XDG_DATA_HOME>/cinnabar/auth/...
    return dataHome() + "/cinnabar/auth/microsoft-token.json";
}

bool CinnabarManager::isValidChannel(const QString &channel) {
    return channel == QLatin1String(kStable)
        || channel == QLatin1String(kNightly);
}

bool CinnabarManager::isInstalled(const QString &channel) const {
    QFileInfo image(appImagePath(channel));
    return image.isFile() && image.size() > 0;
}

bool CinnabarManager::isExtracted(const QString &channel) const {
    return QFileInfo::exists(appRunPath(channel))
        && QFileInfo::exists(clientPath(channel))
        && QFileInfo::exists(corePath(channel));
}

bool CinnabarManager::isGameRunning() const {
    return m_gameProcess
        && m_gameProcess->state() != QProcess::NotRunning;
}

bool CinnabarManager::isAuthenticating() const {
    return m_authProcess
        && m_authProcess->state() != QProcess::NotRunning;
}

QString CinnabarManager::installedVersion(const QString &channel) const {
    QFile file(engineDir(channel) + "/version.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    const QString first = QString::fromUtf8(file.readLine()).trimmed();
    return first;
}

QString CinnabarManager::installedReleaseKey(const QString &channel) const {
    QFile file(engineDir(channel) + "/version.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    file.readLine();
    return QString::fromUtf8(file.readLine()).trimmed();
}

QString CinnabarManager::availableReleaseKey(const QString &channel) const {
    const auto it = m_releases.constFind(channel);
    return it != m_releases.constEnd() ? it.value().key : QString();
}

QString CinnabarManager::assetArchitecture() {
    const QString arch = VersionManager::getHostArchitecture();
    if (arch == "x86_64")
        return "x86_64";
    if (arch == "arm64" || arch == "aarch64")
        return "aarch64";
    // x86 (32-bit), arm y riscv64 no tienen AppImage publicado por Cinnabar.
    return QString();
}

void CinnabarManager::ensureDirectories() const {
    const QStringList dirs = {
        dataRoot(),
        instanceRoot(),
        dataHome(),
        configHome(),
        cacheHome(),
        tempDir(),
        modsDir(),
        QFileInfo(authCachePath()).absolutePath(),
    };
    for (const QString &dir : dirs)
        QDir().mkpath(dir);

    // TMPDIR debe ser privado y ejecutable.
    QFile::setPermissions(tempDir(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner);
}

QProcessEnvironment CinnabarManager::childEnvironment() const {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("XDG_DATA_HOME", dataHome());
    env.insert("XDG_CONFIG_HOME", configHome());
    env.insert("XDG_CACHE_HOME", cacheHome());
    env.insert("TMPDIR", tempDir());
    env.insert("TMP", tempDir());
    env.insert("TEMP", tempDir());
    // En Flatpak no hay FUSE del host. Cinnabar debe extraerse o ejecutarse
    // desde una ruta escribible, nunca desde /app.
    env.insert("APPIMAGE_EXTRACT_AND_RUN", "1");
    // El primer arranque descarga el pack de muestra de Mojang y compila los
    // carriers. Sin superficie de diálogo (Flatpak/zenity ausente) Cinnabar
    // aborta salvo que el consentimiento venga por entorno.
    env.insert("CINNABAR_ACCEPT_MOJANG_EULA", "1");
    return env;
}

void CinnabarManager::queryRelease(const QString &channel) {
    if (!isValidChannel(channel)) {
        emit statusMessage(tr("Unknown Cinnabar channel."));
        return;
    }
    if (m_releaseReply) {
        emit statusMessage(tr("A Cinnabar release check is already running."));
        return;
    }

    const QString path = channel == QLatin1String(kNightly)
                             ? QStringLiteral("/tags/nightly")
                             : QStringLiteral("/latest");
    QNetworkRequest request(QUrl(QString::fromLatin1(kReleaseApi) + path));
    request.setRawHeader("User-Agent", "Trinity-Launcher");
    request.setRawHeader("Accept", "application/vnd.github+json");

    m_releaseReply = m_network.get(request);
    m_releaseReply->setProperty("channel", channel);
    emit statusMessage(tr("Checking the %1 channel...").arg(channel));
}

void CinnabarManager::onReleaseFinished() {
    QNetworkReply *reply = m_releaseReply;
    if (!reply)
        return;
    m_releaseReply = nullptr;
    const QString channel = reply->property("channel").toString();
    const bool ok = reply->error() == QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
    const QByteArray body = reply->readAll();
    const QString networkError = reply->errorString();
    reply->deleteLater();

    if (!ok) {
        emit statusMessage(tr("Could not check Cinnabar releases: %1")
                               .arg(networkError));
        m_installRequests.remove(channel);
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false, networkError);
        }
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit statusMessage(tr("Cinnabar returned an invalid release document."));
        m_installRequests.remove(channel);
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false, tr("Invalid release document."));
        }
        return;
    }

    const QJsonObject object = document.object();
    const QString arch = assetArchitecture();
    if (arch.isEmpty()) {
        const QString message =
            tr("Cinnabar does not publish an AppImage for this architecture.");
        emit statusMessage(message);
        m_installRequests.remove(channel);
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false, message);
        }
        return;
    }

    const QString wanted = QStringLiteral("Cinnabar-%1.AppImage").arg(arch);
    QJsonObject selected;
    const QJsonArray assets = object.value("assets").toArray();
    for (const QJsonValue &value : assets) {
        const QJsonObject asset = value.toObject();
        if (asset.value("name").toString() == wanted) {
            selected = asset;
            break;
        }
    }

    if (selected.isEmpty()) {
        const QString message =
            tr("The %1 release has no %2 asset.").arg(channel, wanted);
        emit statusMessage(message);
        m_installRequests.remove(channel);
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false, message);
        }
        return;
    }

    ReleaseInfo info;
    info.tag = object.value("tag_name").toString();
    if (info.tag.isEmpty())
        info.tag = channel;
    info.assetName = wanted;
    info.url = selected.value("browser_download_url").toString();
    info.size = static_cast<qint64>(selected.value("size").toDouble());
    info.key = QString::number(object.value("id").toVariant().toLongLong())
        + ":" + QString::number(selected.value("id").toVariant().toLongLong());
    info.valid = !info.url.isEmpty();
    if (!info.valid) {
        emit statusMessage(tr("Cinnabar returned an empty download URL."));
        m_installRequests.remove(channel);
        return;
    }

    m_releases.insert(channel, info);
    emit releaseFound(channel, info.tag, info.size);

    if (m_installRequests.remove(channel)) {
        downloadRelease(channel);
    }
}

void CinnabarManager::installRelease(const QString &channel) {
    if (!isValidChannel(channel)) {
        emit installFinished(false, tr("Unknown Cinnabar channel."));
        return;
    }
    if (m_installInProgress || m_downloadReply || m_extractProcess) {
        const QString message = tr("A Cinnabar install is already running.");
        emit statusMessage(message);
        emit installFinished(false, message);
        return;
    }

    ensureDirectories();
    m_installInProgress = true;
    m_installChannel = channel;

    const auto it = m_releases.constFind(channel);
    if (it == m_releases.constEnd()) {
        m_installRequests.insert(channel, true);
        queryRelease(channel);
        return;
    }

    const ReleaseInfo info = it.value();
    if (isInstalled(channel)
        && installedReleaseKey(channel) == info.key
        && isExtracted(channel)) {
        m_installInProgress = false;
        emit installFinished(true, tr("Cinnabar %1 is already up to date.")
                                       .arg(info.tag));
        return;
    }

    if (isInstalled(channel) && installedReleaseKey(channel) == info.key) {
        ensureExtracted(channel, false);
        return;
    }

    downloadRelease(channel);
}

void CinnabarManager::downloadRelease(const QString &channel) {
    const auto it = m_releases.constFind(channel);
    if (it == m_releases.constEnd() || !it.value().valid) {
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false, tr("No Cinnabar release is available."));
        }
        return;
    }

    ensureDirectories();
    QDir().mkpath(engineDir(channel));

    const QString partial = appImagePath(channel) + ".part";
    QFile::remove(partial);
    m_downloadFile = new QFile(partial, this);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        const QString message = tr("Could not write the Cinnabar download.");
        delete m_downloadFile;
        m_downloadFile = nullptr;
        m_installInProgress = false;
        emit installFinished(false, message);
        return;
    }

    QNetworkRequest request(QUrl(it.value().url));
    request.setRawHeader("User-Agent", "Trinity-Launcher");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    m_downloadReply = m_network.get(request);
    m_downloadReply->setProperty("channel", channel);
    connect(m_downloadReply, &QNetworkReply::readyRead, this,
            &CinnabarManager::onDownloadReadyRead);
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this,
            &CinnabarManager::onDownloadProgress);

    emit statusMessage(tr("Downloading Cinnabar %1 (%2 MB)...")
                           .arg(it.value().tag)
                           .arg(it.value().size / (1024 * 1024)));
}

void CinnabarManager::onDownloadProgress(qint64 received, qint64 total) {
    emit installProgress(received, total);
}

void CinnabarManager::onDownloadReadyRead() {
    if (!m_downloadReply || !m_downloadFile)
        return;
    const QByteArray chunk = m_downloadReply->readAll();
    if (!chunk.isEmpty())
        m_downloadFile->write(chunk);
}

void CinnabarManager::onDownloadFinished() {
    QNetworkReply *reply = m_downloadReply;
    if (!reply)
        return;
    m_downloadReply = nullptr;
    const QString channel = reply->property("channel").toString();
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

    const QString partial = appImagePath(channel) + ".part";
    if (!ok) {
        QFile::remove(partial);
        emit installProgress(0, 0);
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false, error);
        }
        return;
    }

    QFile::remove(appImagePath(channel));
    if (!QFile::rename(partial, appImagePath(channel))) {
        QFile::remove(partial);
        if (m_installInProgress && m_installChannel == channel) {
            m_installInProgress = false;
            emit installFinished(false,
                                 tr("Could not finalize the Cinnabar download."));
        }
        return;
    }

    QFile::setPermissions(appImagePath(channel),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                              | QFileDevice::ReadOther | QFileDevice::ExeGroup
                              | QFileDevice::ExeOther);

    const auto it = m_releases.constFind(channel);
    if (it != m_releases.constEnd())
        writeInstalledRelease(channel, it.value());

    emit installProgress(0, 0);
    emit statusMessage(tr("Cinnabar downloaded. Extracting for the first run..."));

    ensureExtracted(channel, true);
}

void CinnabarManager::writeInstalledRelease(const QString &channel,
                                            const ReleaseInfo &release) {
    QDir().mkpath(engineDir(channel));
    QFile file(engineDir(channel) + "/version.txt");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return;
    file.write(release.tag.toUtf8());
    file.write("\n");
    file.write(release.key.toUtf8());
    file.write("\n");
}

void CinnabarManager::ensureExtracted(const QString &channel, bool force) {
    if (m_extractProcess && m_extractProcess->state() != QProcess::NotRunning) {
        emit statusMessage(tr("Cinnabar is already being extracted."));
        return;
    }
    if (!isInstalled(channel)) {
        handleExtractionDone(false, tr("Cinnabar is not downloaded yet."));
        return;
    }

    if (!force && isExtracted(channel)) {
        handleExtractionDone(true, QString());
        return;
    }

    ensureDirectories();
    if (force)
        QDir(extractDir(channel)).removeRecursively();

    m_extractChannel = channel;
    m_extractFailedHandled = false;

    m_extractProcess = new QProcess(this);
    m_extractProcess->setWorkingDirectory(engineDir(channel));
    m_extractProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_extractProcess->setProcessEnvironment(childEnvironment());
    connect(m_extractProcess,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &CinnabarManager::onExtractFinished);
    connect(m_extractProcess, &QProcess::errorOccurred, this,
            &CinnabarManager::onExtractError);

    emit statusMessage(tr("Extracting Cinnabar into persistent storage..."));
    m_extractProcess->setProgram(appImagePath(channel));
    m_extractProcess->setArguments({QStringLiteral("--appimage-extract")});
    m_extractProcess->start();
}

void CinnabarManager::onExtractFinished(int exitCode,
                                        QProcess::ExitStatus status) {
    QProcess *process = m_extractProcess;
    m_extractProcess = nullptr;
    const QString channel = m_extractChannel;

    if (process) {
        process->deleteLater();
    }

    if (m_extractFailedHandled)
        return;

    if (status != QProcess::NormalExit || exitCode != 0) {
        handleExtractionDone(false, tr("Cinnabar extraction failed."));
        return;
    }

    if (!isExtracted(channel)) {
        handleExtractionDone(
            false, tr("Cinnabar extraction finished without AppRun."));
        return;
    }

    handleExtractionDone(true, QString());
}

void CinnabarManager::onExtractError(QProcess::ProcessError error) {
    Q_UNUSED(error);
    if (m_extractFailedHandled)
        return;
    m_extractFailedHandled = true;
    if (m_extractProcess) {
        m_extractProcess->deleteLater();
        m_extractProcess = nullptr;
    }
    handleExtractionDone(false, tr("Cinnabar could not be extracted."));
}

void CinnabarManager::handleExtractionDone(bool success,
                                           const QString &message) {
    const QString channel = m_extractChannel;

    if (m_installInProgress && m_installChannel == channel) {
        const PendingAction pending = m_pendingAction;
        const QString pendingChannel = m_pendingChannel;
        finishInstallAfterExtract(channel, success, message);
        if (success && pending != PendingAction::None
            && pendingChannel == channel) {
            dispatchPendingAction();
        }
        return;
    }

    if (!success) {
        if (!channel.isEmpty())
            QDir(extractDir(channel)).removeRecursively();
        if (m_pendingAction == PendingAction::Auth) {
            m_pendingAction = PendingAction::None;
            emit authFailed(message);
        } else if (m_pendingAction == PendingAction::Play) {
            m_pendingAction = PendingAction::None;
            emit gameError(message);
        } else {
            emit statusMessage(message);
        }
        return;
    }

    dispatchPendingAction();
}

void CinnabarManager::finishInstallAfterExtract(const QString &channel,
                                                bool success,
                                                const QString &message) {
    m_installInProgress = false;
    if (!success) {
        QDir(extractDir(channel)).removeRecursively();
        emit installFinished(false, message);
        return;
    }
    const auto it = m_releases.constFind(channel);
    const QString tag = it != m_releases.constEnd()
                            ? it.value().tag
                            : installedVersion(channel);
    emit installFinished(true,
                         tr("Cinnabar %1 is ready.").arg(tag.isEmpty()
                                                             ? channel
                                                             : tag));
}

void CinnabarManager::dispatchPendingAction() {
    const PendingAction action = m_pendingAction;
    const QString channel = m_pendingChannel;
    const QString modPath = m_pendingMod;
    m_pendingAction = PendingAction::None;
    m_pendingChannel.clear();
    m_pendingMod.clear();

    if (action == PendingAction::Auth)
        spawnAuth(channel);
    else if (action == PendingAction::Play)
        spawnGame(channel, modPath);
}

void CinnabarManager::startAuth(const QString &channel) {
    if (!isValidChannel(channel)) {
        emit authFailed(tr("Unknown Cinnabar channel."));
        return;
    }
    if (isAuthenticating()) {
        emit statusMessage(tr("Microsoft sign-in is already running."));
        return;
    }
    if (!isInstalled(channel)) {
        emit authFailed(tr("Download Cinnabar before signing in."));
        return;
    }

    ensureDirectories();
    m_authCancelled = false;
    m_authFailureEmitted = false;
    m_pendingAction = PendingAction::Auth;
    m_pendingChannel = channel;

    if (isExtracted(channel)) {
        m_pendingAction = PendingAction::None;
        m_pendingChannel.clear();
        spawnAuth(channel);
        return;
    }
    ensureExtracted(channel, false);
}

void CinnabarManager::spawnAuth(const QString &channel) {
    if (m_authProcess && m_authProcess->state() != QProcess::NotRunning)
        return;

    const QString core = corePath(channel);
    if (!QFileInfo::exists(core)) {
        emit authFailed(tr("Cinnabar's bedrock-core is missing from the AppImage."));
        return;
    }

    m_authBuffer.clear();
    m_authSucceeded = false;
    m_authCancelled = false;
    m_authFailureEmitted = false;

    m_authProcess = new QProcess(this);
    m_authProcess->setWorkingDirectory(instanceRoot());
    m_authProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_authProcess->setProcessEnvironment(childEnvironment());
    connect(m_authProcess, &QProcess::readyReadStandardOutput, this,
            &CinnabarManager::onAuthReadyRead);
    connect(m_authProcess,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &CinnabarManager::onAuthFinished);
    connect(m_authProcess, &QProcess::errorOccurred, this,
            &CinnabarManager::onAuthError);

    emit statusMessage(tr("Starting Microsoft device sign-in..."));
    m_authProcess->setProgram(core);
    m_authProcess->setArguments({QStringLiteral("-auth-events"),
                                 QStringLiteral("-auth-cache"),
                                 authCachePath()});
    m_authProcess->start();
}

void CinnabarManager::stopAuth() {
    if (!isAuthenticating())
        return;
    m_authCancelled = true;
    m_authProcess->kill();
}

void CinnabarManager::onAuthReadyRead() {
    if (!m_authProcess)
        return;
    m_authBuffer.append(m_authProcess->readAllStandardOutput());
    int newline = m_authBuffer.indexOf('\n');
    while (newline >= 0) {
        QByteArray line = m_authBuffer.left(newline);
        m_authBuffer.remove(0, newline + 1);
        if (line.endsWith('\r'))
            line.chop(1);
        consumeAuthLine(line);
        newline = m_authBuffer.indexOf('\n');
    }
}

void CinnabarManager::consumeAuthLine(const QByteArray &line) {
    if (line.trimmed().isEmpty())
        return;

    const QJsonDocument document = QJsonDocument::fromJson(line);
    if (!document.isObject()) {
        emit authOutput(QString::fromUtf8(line) + "\n");
        return;
    }

    const QJsonObject event = document.object();
    if (event.value("v").toInt() != 1)
        return;
    const QString kind = event.value("event").toString();

    if (kind == QLatin1String("checking_cache")) {
        emit statusMessage(tr("Checking the saved Microsoft session..."));
        return;
    }

    if (kind == QLatin1String("device_code")) {
        const QString uri = event.value("verification_uri").toString();
        const QString code = event.value("user_code").toString();
        if (!validHttpsUri(uri) || !validUserCode(code)) {
            if (!m_authFailureEmitted) {
                m_authFailureEmitted = true;
                emit authFailed(tr("Microsoft returned an unsafe sign-in prompt."));
            }
            return;
        }
        emit authDeviceCode(uri, code);
        return;
    }

    if (kind == QLatin1String("authenticated")) {
        m_authSucceeded = true;
        emit authAuthenticated();
        return;
    }

    if (kind == QLatin1String("error")) {
        m_authFailureEmitted = true;
        QString message = event.value("message").toString();
        if (message.isEmpty())
            message = tr("Microsoft sign-in failed. Try again.");
        emit authFailed(message);
    }
}

void CinnabarManager::onAuthFinished(int exitCode,
                                     QProcess::ExitStatus status) {
    QProcess *process = m_authProcess;
    m_authProcess = nullptr;
    if (process)
        process->deleteLater();

    // Procesa cualquier línea final sin salto de línea.
    if (!m_authBuffer.isEmpty()) {
        consumeAuthLine(m_authBuffer);
        m_authBuffer.clear();
    }

    if (m_authCancelled)
        return;
    if (m_authSucceeded)
        return;
    if (m_authFailureEmitted)
        return;
    Q_UNUSED(exitCode);
    Q_UNUSED(status);
    emit authFailed(tr("Sign-in stopped before authentication completed."));
}

void CinnabarManager::onAuthError(QProcess::ProcessError error) {
    Q_UNUSED(error);
    if (!m_authProcess)
        return;
    m_authProcess->deleteLater();
    m_authProcess = nullptr;
    if (!m_authCancelled && !m_authFailureEmitted) {
        m_authFailureEmitted = true;
        emit authFailed(tr("Could not start Cinnabar's sign-in helper."));
    }
}

void CinnabarManager::play(const QString &channel, const QString &modPath) {
    if (!isValidChannel(channel)) {
        emit gameError(tr("Unknown Cinnabar channel."));
        return;
    }
    if (isGameRunning()) {
        emit gameError(tr("Cinnabar is already running."));
        return;
    }
    if (!isInstalled(channel)) {
        emit gameError(tr("Download Cinnabar before playing."));
        return;
    }

    ensureDirectories();
    m_pendingChannel = channel;
    m_pendingMod = modPath;

    if (isExtracted(channel)) {
        m_pendingAction = PendingAction::None;
        spawnGame(channel, modPath);
        m_pendingChannel.clear();
        m_pendingMod.clear();
        return;
    }

    m_pendingAction = PendingAction::Play;
    ensureExtracted(channel, false);
}

void CinnabarManager::spawnGame(const QString &channel, const QString &modPath) {
    if (isGameRunning())
        return;

    QString program = appRunPath(channel);
    if (!QFileInfo::exists(program))
        program = appImagePath(channel);
    if (!QFileInfo::exists(program)) {
        emit gameError(tr("Cinnabar's executable is missing."));
        return;
    }

    m_gameProcess = new QProcess(this);
    m_gameProcess->setWorkingDirectory(instanceRoot());
    m_gameProcess->setProcessChannelMode(QProcess::MergedChannels);

    QProcessEnvironment env = childEnvironment();
    if (!modPath.isEmpty() && QFileInfo::exists(modPath))
        env.insert("CINNABAR_MOD_COMPONENT", modPath);
    m_gameProcess->setProcessEnvironment(env);

    connect(m_gameProcess, &QProcess::readyReadStandardOutput, this,
            &CinnabarManager::onGameReadyRead);
    connect(m_gameProcess,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &CinnabarManager::onGameFinished);
    connect(m_gameProcess, &QProcess::errorOccurred, this,
            &CinnabarManager::onGameError);

    emit statusMessage(tr("Launching Cinnabar..."));
    m_gameProcess->setProgram(program);
    m_gameProcess->setArguments({});
    m_gameProcess->start();
}

void CinnabarManager::onGameReadyRead() {
    if (!m_gameProcess)
        return;
    const QByteArray data = m_gameProcess->readAllStandardOutput();
    if (!data.isEmpty())
        emit gameOutput(QString::fromLocal8Bit(data));
}

void CinnabarManager::stopGame() {
    if (!isGameRunning())
        return;
    m_gameProcess->terminate();
    if (!m_gameProcess->waitForFinished(3000))
        m_gameProcess->kill();
}

void CinnabarManager::onGameFinished(int exitCode,
                                     QProcess::ExitStatus status) {
    QProcess *process = m_gameProcess;
    m_gameProcess = nullptr;
    if (process)
        process->deleteLater();
    emit gameFinished(exitCode, status);
}

void CinnabarManager::onGameError(QProcess::ProcessError error) {
    Q_UNUSED(error);
    if (!m_gameProcess)
        return;
    const QString message = tr("Cinnabar could not be started: %1")
                                .arg(m_gameProcess->errorString());
    m_gameProcess->deleteLater();
    m_gameProcess = nullptr;
    emit gameError(message);
}

bool CinnabarManager::validHttpsUri(const QString &uri) {
    const QUrl url(uri);
    return url.isValid() && url.scheme() == QLatin1String("https")
        && !url.host().isEmpty() && url.userInfo().isEmpty();
}

bool CinnabarManager::validUserCode(const QString &code) {
    if (code.isEmpty() || code.size() > 64)
        return false;
    for (const QChar character : code) {
        const ushort value = character.unicode();
        if (value < 0x21 || value > 0x7e)
            return false;
    }
    return true;
}
