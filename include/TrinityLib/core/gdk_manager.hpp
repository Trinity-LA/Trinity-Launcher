#ifndef GDK_MANAGER_H
#define GDK_MANAGER_H

#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>

class QFile;
class QNetworkReply;

/**
 * Descarga, extrae y ejecuta BedrockOnLinux (GDK para Windows vía Wine/Proton).
 *
 * Todo vive bajo $XDG_DATA_HOME/trinity-launcher/engines/gdk y no comparte
 * rutas con mcpelauncher ni con Cinnabar.
 */
class GdkManager : public QObject {
        Q_OBJECT

    public:
        explicit GdkManager(QObject *parent = nullptr);
        ~GdkManager() override;

        static bool isFlatpak();
        static QString dataRoot();
        static QString homeDir();
        static QString bolHome();
        static QString winePrefixPath();
        static QString appImagePath();
        static QString extractedDir();
        static QString appRunPath();
        static QString tempDir();
        static QString versionFile();

        bool isInstalled() const;
        bool isExtracted() const;
        bool isRunning() const;
        bool isBusy() const;

        QString installedVersion() const;

        void queryLatest();
        void installRelease(bool forceReinstall = false);
        void open();
        void stop();

    signals:
        void statusMessage(const QString &message);
        void latestFound(const QString &tag);
        void installProgress(qint64 received, qint64 total, qint64 bytesPerSecond);
        void installFinished(bool success, const QString &message);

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
        void onGameReadyRead();
        void onGameFinished(int exitCode, QProcess::ExitStatus exitStatus);
        void onGameError(QProcess::ProcessError error);

    private:
        struct ReleaseInfo {
            QString tag;
            QString assetName;
            QString url;
            qint64 size = 0;
            bool valid = false;
        };

        void ensureDirectories() const;
        QProcessEnvironment childEnvironment() const;
        ReleaseInfo fallbackRelease() const;
        void acceptRelease(const ReleaseInfo &release);
        void downloadRelease();
        void extractRelease();
        void finishInstall(bool success, const QString &message);

        QNetworkAccessManager m_network;
        QNetworkReply *m_releaseReply = nullptr;
        QNetworkReply *m_downloadReply = nullptr;
        QFile *m_downloadFile = nullptr;
        QProcess *m_extractProcess = nullptr;
        QProcess *m_gameProcess = nullptr;

        ReleaseInfo m_release;
        bool m_installInProgress = false;
        bool m_installRequested = false;
        bool m_forceReinstall = false;
        bool m_extractFailedHandled = false;

        QElapsedTimer m_downloadTimer;
        qint64 m_lastReceived = 0;
        qint64 m_lastElapsedMs = 0;
};

#endif // GDK_MANAGER_H
