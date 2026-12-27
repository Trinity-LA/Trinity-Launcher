#ifndef GDK_TAB_H
#define GDK_TAB_H

#include <QWidget>

class GdkManager;
class QLabel;
class QProgressBar;
class QPushButton;
class QShowEvent;
class QTextEdit;

/**
 * Pestaña independiente para BedrockOnLinux (Minecraft Bedrock GDK de Windows
 * ejecutado mediante Wine/Proton). No comparte rutas con mcpelauncher ni
 * Cinnabar.
 */
class GdkTab : public QWidget {
        Q_OBJECT

    public:
        explicit GdkTab(QWidget *parent = nullptr);
        ~GdkTab() override;

        void requestOpen();

    protected:
        void showEvent(QShowEvent *event) override;

    private slots:
        void onOpenClicked();
        void onUpdateClicked();
        void onOpenDataFolder();
        void onInstallFinished(bool success, const QString &message);
        void onGameOutput(const QString &text);

    private:
        void refreshState();
        void updateControls();
        void appendConsole(const QString &text);
        void setBusy(bool busy);
        static QString formatSpeed(qint64 bytesPerSecond);

        GdkManager *m_manager = nullptr;

        QLabel *m_engineStateLabel = nullptr;
        QLabel *m_latestLabel = nullptr;
        QLabel *m_dataPathLabel = nullptr;
        QLabel *m_winePrefixLabel = nullptr;
        QLabel *m_statusLabel = nullptr;
        QProgressBar *m_progress = nullptr;
        QLabel *m_speedLabel = nullptr;

        QPushButton *m_openButton = nullptr;
        QPushButton *m_updateButton = nullptr;
        QPushButton *m_dataFolderButton = nullptr;
        QPushButton *m_consoleToggle = nullptr;
        QTextEdit *m_console = nullptr;

        bool m_busy = false;
        bool m_running = false;
        bool m_openAfterInstall = false;
        bool m_releaseChecked = false;
};

#endif // GDK_TAB_H
