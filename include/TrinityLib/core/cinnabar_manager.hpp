#ifndef CINNABAR_MANAGER_H
#define CINNABAR_MANAGER_H

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>

class QFile;
class QNetworkReply;

/**
 * Descarga, aísla y ejecuta Cinnabar (cliente Bedrock en Rust).
 *
 * No comparte rutas, APKs ni shims con mcpelauncher. Todo vive bajo
 * $XDG_DATA_HOME/trinity-launcher/engines/cinnabar, que dentro de Flatpak
 * resuelve a ~/.var/app/<app-id>/data/....
 */
class CinnabarManager : public QObject {
        Q_OBJECT

    public:
        explicit CinnabarManager(QObject *parent = nullptr);
        ~CinnabarManager() override;

        static bool isFlatpak();
        static QString dataRoot();
        static QString instanceRoot();
        static QString engineDir(const QString &channel);
        static QString appImagePath(const QString &channel);
        static QString extractDir(const QString &channel);
        static QString appRunPath(const QString &channel);
        static QString clientPath(const QString &channel);
        static QString corePath(const QString &channel);
        static QString dataHome();
        static QString configHome();
        static QString cacheHome();
        static QString tempDir();
        static QString modsDir();
        static QString authCachePath();

        static bool isValidChannel(const QString &channel);

        bool isInstalled(const QString &channel) const;
        bool isExtracted(const QString &channel) const;
        bool isGameRunning() const;
        bool isAuthenticating() const;

        QString installedVersion(const QString &channel) const;
        QString installedReleaseKey(const QString &channel) const;
        QString availableReleaseKey(const QString &channel) const;

        // Consulta la API de GitHub para el canal solicitado.
        void queryRelease(const QString &channel);
        // Descarga y extrae una sola vez el AppImage en el directorio persistente.
        void installRelease(const QString &channel);

        // Lanza el inicio de sesión de Microsoft usando el bedrock-core incluido
        // en el AppImage (mismo protocolo JSONL que usa Cinnabar).
        void startAuth(const QString &channel);
        void stopAuth();

        void play(const QString &channel, const QString &modPath = QString());
        void stopGame();

    signals:
        void statusMessage(const QString &message);
        void releaseFound(const QString &channel, const QString &tag, qint64 size);
        void installProgress(qint64 received, qint64 total);
        void installFinished(bool success, const QString &message);

        void authDeviceCode(const QString &verificationUri, const QString &userCode);
        void authAuthenticated();
        void authFailed(const QString &message);
        void authOutput(const QString &text);

        void gameOutput(const QString &text);
        void gameFinished(int exitCode, QProcess::ExitStatus exitStatus);
        void gameError(const QString &message);

    private slots:
        void onReleaseFinished();
        void onDownloadReadyRead();
        void onDownloadFinished();
        void onDownloadProgress(qint64 received, qint64 total);
        void onExtractFinished(int exitCode, QProcess::ExitStatus status);
        void onExtractError(QProcess::ProcessError error);
        void onAuthReadyRead();
        void onAuthFinished(int exitCode, QProcess::ExitStatus status);
        void onAuthError(QProcess::ProcessError error);
        void onGameReadyRead();
        void onGameFinished(int exitCode, QProcess::ExitStatus status);
        void onGameError(QProcess::ProcessError error);

    private:
        struct ReleaseInfo {
            QString tag;
            QString assetName;
            QString url;
            QString key;
            qint64 size = 0;
            bool valid = false;
        };

        enum class PendingAction { None, Auth, Play };

        static QString assetArchitecture();
        static bool validHttpsUri(const QString &uri);
        static bool validUserCode(const QString &code);

        void ensureDirectories() const;
        QProcessEnvironment childEnvironment() const;
        void writeInstalledRelease(const QString &channel, const ReleaseInfo &release);

        void ensureExtracted(const QString &channel, bool force);
        void handleExtractionDone(bool success, const QString &message);
        void dispatchPendingAction();
        void downloadRelease(const QString &channel);
        void finishInstallAfterExtract(const QString &channel, bool success, const QString &message);

        void spawnAuth(const QString &channel);
        void spawnGame(const QString &channel, const QString &modPath);
        void consumeAuthLine(const QByteArray &line);

        QNetworkAccessManager m_network;
        QNetworkReply *m_releaseReply = nullptr;
        QNetworkReply *m_downloadReply = nullptr;
        QHash<QString, ReleaseInfo> m_releases;
        QHash<QString, bool> m_installRequests;

        QProcess *m_extractProcess = nullptr;
        QProcess *m_authProcess = nullptr;
        QProcess *m_gameProcess = nullptr;
        QFile *m_downloadFile = nullptr;

        QString m_extractChannel;
        QString m_pendingChannel;
        QString m_pendingMod;
        PendingAction m_pendingAction = PendingAction::None;

        bool m_extractFailedHandled = false;
        bool m_installInProgress = false;
        QString m_installChannel;

        QByteArray m_authBuffer;
        bool m_authSucceeded = false;
        bool m_authCancelled = false;
        bool m_authFailureEmitted = false;
};

#endif // CINNABAR_MANAGER_H
