#ifndef CINNABAR_TAB_H
#define CINNABAR_TAB_H

#include <QWidget>

class CinnabarManager;
class QComboBox;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QShowEvent;
class QTextEdit;

/**
 * Pestaña independiente para Cinnabar (Rust). No toca APKs, shims ni el
 * motor mcpelauncher.
 */
class CinnabarTab : public QWidget {
        Q_OBJECT

    public:
        explicit CinnabarTab(QWidget *parent = nullptr);
        ~CinnabarTab() override;

        void requestPlay();

    protected:
        void showEvent(QShowEvent *event) override;

    private slots:
        void onChannelChanged(int index);
        void onInstallClicked();
        void onSignInClicked();
        void onPlayClicked();
        void onCopyCodeAndOpen();
        void onImportModsClicked();
        void onDeleteModClicked();
        void onAuthDeviceCode(const QString &verificationUri,
                              const QString &userCode);
        void onAuthAuthenticated();
        void onAuthFailed(const QString &message);
        void onInstallFinished(bool success, const QString &message);
        void onGameOutput(const QString &text);

    private:
        QString currentChannel() const;
        QString selectedModPath() const;
        void refreshMods();
        void refreshInstallState();
        void refreshSessionState();
        void appendConsole(const QString &text);
        void beginSignIn();
        void setBusy(bool busy);
        void launchOrSignIn();

        CinnabarManager *m_manager = nullptr;

        QComboBox *m_channelCombo = nullptr;
        QLabel *m_versionLabel = nullptr;
        QLabel *m_statusLabel = nullptr;
        QProgressBar *m_progress = nullptr;
        QPushButton *m_installButton = nullptr;
        QPushButton *m_signInButton = nullptr;
        QPushButton *m_playButton = nullptr;
        QLabel *m_sessionLabel = nullptr;

        QWidget *m_authBlock = nullptr;
        QLabel *m_authCodeLabel = nullptr;
        QLabel *m_authWaitLabel = nullptr;
        QPushButton *m_copyOpenButton = nullptr;
        QString m_authUri;

        QListWidget *m_modsList = nullptr;
        QPushButton *m_importModsButton = nullptr;
        QPushButton *m_deleteModButton = nullptr;

        QPushButton *m_consoleToggle = nullptr;
        QTextEdit *m_console = nullptr;

        bool m_launchAfterAuth = false;
        bool m_playAfterInstall = false;
        bool m_signInAfterInstall = false;
        bool m_releaseChecked = false;
        bool m_busy = false;
};

#endif // CINNABAR_TAB_H
