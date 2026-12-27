#ifndef LAUNCHER_WINDOW_H
#define LAUNCHER_WINDOW_H

#include "TrinityLib/core/exporter.hpp"
#include "TrinityLib/core/game_launcher.hpp"
#include <QColorDialog>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>
#include <QMouseEvent>
#include <QStringList>
#include <QVector>

class CinnabarTab;
class GdkTab;

class LauncherWindow : public QWidget {
        Q_OBJECT

    public:
        enum class Engine { Android, Rust, Gdk };

        explicit LauncherWindow(QWidget *parent = nullptr);

    protected:
        void mousePressEvent(QMouseEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;


    public:
        /**
         * Carga las versiones instaladas desde el directorio mcpelauncher
         */
        void loadInstalledVersions();

        // Accessible by TrinitoWindow to sync version selection
        void selectVersion(const QString &version);
        QComboBox *versionCombo = nullptr; // dock version selector (public for cross-widget sync)

    signals:
        void versionsChanged();

    public slots:
        // Instance-action slots (also called from TrinitoWindow::Instancias tab)
        void onEditConfigClicked();
        void onExportClicked();
        void onDeleteClicked();
        void onImportClicked();
        void createDesktopShortcut();
        void onLanguageChanged(int index);
        void showExtractDialog();

    private slots:
        void onVersionSelected(QListWidgetItem *item);
        void onVersionComboChanged(int index);
        void onEngineChanged(int index);
        void launchGame();

    private:
        // Title Bar Variables
        QWidget *m_titleBar;

        // Layouts
        QHBoxLayout *mainLayout;
        QVBoxLayout *rightPanelLayout;

        // Left Side - Version List
        QListWidget *versionList;

        // Right Side - Context Panel
        QWidget *contextPanel;
        QLabel *versionIconLabel;
        QLabel *versionNameLabel;
        QLabel *versionTypeLabel;
        QPushButton *playButton;
        QPushButton *editButton;   // Placeholder for now
        QPushButton *exportButton; // Placeholder
        QPushButton *deleteButton; // Placeholder
        QPushButton *importButton; //
        // Dock
        QComboBox *engineCombo = nullptr;
        QLabel *engineHintLabel = nullptr;
        QStackedWidget *contentStack;
        QVBoxLayout *m_sidebarLayout = nullptr;
        QPushButton *sidebarTrinityBtn;
        QPushButton *sidebarContentBtn;
        QPushButton *sidebarCinnabarBtn;
        QPushButton *sidebarGdkBtn;
        QPushButton *sidebarDiscordBtn;
        QPushButton *sidebarAboutBtn;
        QPushButton *sidebarLogBtn;
        QPushButton *sidebarSettingsBtn;
        Exporter *exporter;
        // Status Bar
        QLabel *statusLabel;
        QLabel *launcherTitle; // Title label for glow effect
        QPushButton *shortcutButton;
        QComboBox *settingsLanguageCombo; // Language selector shown in Settings

        QTextEdit *logTextEdit;            // Log output display

        GameLauncher *m_gameLauncher;
        CinnabarTab *m_cinnabarTab = nullptr;
        GdkTab *m_gdkTab = nullptr;
        bool m_loadingVersions = false;

        struct EngineSpec {
            Engine engine;
            const char *settingsKey;
            const char *iconPath;
            const char *label;
            const char *statusText;
        };
        static const QVector<EngineSpec> &engineSpecs();
        static const EngineSpec *findEngineSpec(Engine engine);

        struct TabEntry {
            QString id;
            QPushButton *button;
            int pageIndex;
        };
        QVector<TabEntry> m_tabs;
        QStringList m_tabOrder;
        QString m_activeTabId;

        void registerTabs();
        void loadTabOrder();
        void applyTabOrder(const QStringList &order, bool persist);
        QStringList defaultTabOrder() const;
        void rebuildSidebarLayout();
        void activateTab(const QString &id);
        void showTabMenu(const QString &id, const QPoint &position);
        void moveTabBy(const QString &id, int delta);
        void moveTabTo(const QString &id, int index);
        int pageIndexForId(const QString &id) const;
        QPushButton *tabButtonForId(const QString &id) const;
        QString tabOrderSettingsPath() const;

        void setupUi();
        void setupConnections();
        Engine selectedEngine() const;
        void updateLaunchState();
        void updateContextPanel(const QString &versionName);
        void showOnboardingTour();
        bool copyDirectory(const QString &srcPath, const QString &dstPath);
        QWidget *createLauncherPage();
        QWidget *createDiscordPage();
        QWidget *createAboutPage();
        QWidget *createSettingsPage();
        QWidget *createLogPage();
        void applyTheme(const QString &accent, const QString &bg,
                        const QString &panel,  const QString &hover,
                        const QString &btnHover  = "#334155",
                        const QString &textMuted = "#94a3b8",
                        const QString &text = "#ffffff");
        void generateThemeFromWallpaper(const QString &wallpaperPath);
};

#endif // LAUNCHER_WINDOW_H
