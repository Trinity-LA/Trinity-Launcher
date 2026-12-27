#include "TrinityLib/ui/windows/launcher_window.hpp"
#include "TrinityLib/ui/windows/trinito_window.hpp"
#include "TrinityLib/core/color_extractor.hpp"
#include "TrinityLib/core/discord_manager.hpp"
#include "TrinityLib/core/version_config.hpp"
#include "TrinityLib/core/version_manager.hpp"
#include "TrinityLib/ui/dialogs/extract_dialog.hpp"
#include "TrinityLib/ui/windows/cinnabar_tab.hpp"
#include "TrinityLib/ui/windows/gdk_tab.hpp"

#include <QFont>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QSysInfo>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QStyle>
#include <QScreen>
#include <QWindow>
#include <QGraphicsDropShadowEffect>

#include <functional>

LauncherWindow::LauncherWindow(QWidget *parent)
    : QWidget(parent) {
    setupUi();
    setupConnections();
    loadInstalledVersions();
    exporter = new Exporter(this);

    m_gameLauncher = new GameLauncher(this);

    // Show one-time donation notice
    {
        QSettings settings;
        if (!settings.value("donation_notice_shown", false).toBool()) {
            QMessageBox::information(this, tr("Trinity Launcher"),
                tr("This project is currently being maintained by a single developer.\n\n"
                   "If you want to help or support, you can donate!"));
            settings.setValue("donation_notice_shown", true);
        }
    }

    if (!QSettings().value("onboarding/tour_v1_shown", false).toBool()) {
        QTimer::singleShot(400, this, [this]() { showOnboardingTour(); });
    }

    connect(m_gameLauncher, &GameLauncher::gameFinished, this,
            [this](int code, QProcess::ExitStatus status) {
                // 1. Volver a mostrar el launcher
                this->show();
                this->raise(); // Traer al frente
                this->activateWindow();

                // 2. Saltar a la pestaña de Logs
                activateTab(QStringLiteral("log"));
            });

    // Connect game output to log widget
    connect(m_gameLauncher, &GameLauncher::gameOutput, this,
            [this](const QString &text) {
                if (logTextEdit) {
                    logTextEdit->moveCursor(QTextCursor::End);
                    logTextEdit->insertPlainText(text);
                    logTextEdit->moveCursor(QTextCursor::End);
                }
            });
    // Conectar señales de exporter

    connect(exporter, &Exporter::exportFinished, this,
            [this](bool success, const QString &msg) {
                if (success) {
                    QMessageBox::information(this, "Éxito", msg);
                    statusLabel->setText(msg);
                } else {
                    QMessageBox::critical(this, "Error", msg);
                }
            });

    connect(exporter, &Exporter::importFinished, this,
            [this](bool success, const QString &msg) {
                if (success) {
                    QMessageBox::information(this, "Éxito", msg);
                    loadInstalledVersions(); // Recargar lista
                    statusLabel->setText(msg);
                } else {
                    QMessageBox::critical(this, "Error", msg);
                }
            });

    // Restaurar iconos personalizados al arranque
    {
        QSettings icfg;
        struct { QString key; QPushButton *btn; } iconMap[] = {
            { "icon/trinity", sidebarTrinityBtn },
            { "icon/content", sidebarContentBtn },
            { "icon/cinnabar", sidebarCinnabarBtn },
            { "icon/gdk",     sidebarGdkBtn     },
            { "icon/discord", sidebarDiscordBtn },
            { "icon/about",   sidebarAboutBtn   },
            { "icon/log",     sidebarLogBtn     },
            { "icon/settings",sidebarSettingsBtn },
        };
        for (auto &e : iconMap) {
            QString path = icfg.value(e.key, "").toString();
            if (!path.isEmpty() && QFile::exists(path))
                e.btn->setIcon(QIcon(path));
        }
    }
}



void LauncherWindow::setupUi() {
    setWindowTitle("");

    resize(960, 560);
    setMinimumSize(960, 560); // Tamaño mínimo
    setWindowFlags(Qt::FramelessWindowHint);


    // Apply theme from saved settings (or defaults if not set)
    {
        QSettings cfg;
        applyTheme(
            cfg.value("theme/accent",    "#8da079").toString(),
            cfg.value("theme/bg",        "#050605").toString(),
            cfg.value("theme/panel",     "#0f100e").toString(),
            cfg.value("theme/hover",     "#262824").toString(),
            cfg.value("theme/btnHover",  "#40423e").toString(),
            cfg.value("theme/textMuted", "#a6a8a4").toString(),
            cfg.value("theme/text",      "#ffffff").toString()
        );
    }

    // Window Root Layout
    QVBoxLayout *mainVLayout = new QVBoxLayout(this);
    mainVLayout->setContentsMargins(0, 0, 0, 0);
    mainVLayout->setSpacing(0);

    // Title Bar
    m_titleBar = new QWidget(this);
    m_titleBar->setObjectName("TitleBar");
    m_titleBar->setFixedHeight(32);
    QHBoxLayout *titleLayout = new QHBoxLayout(m_titleBar);
    titleLayout->setContentsMargins(12, 0, 0, 0);
    titleLayout->setSpacing(0);

    QLabel *titleLabel = new QLabel(tr(""), m_titleBar);
    titleLabel->setObjectName("TitleBarLabel");
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();

    QPushButton *minBtn = new QPushButton("_", m_titleBar);
    minBtn->setObjectName("TitleBarBtn");
    minBtn->setFixedSize(46, 32);
    minBtn->setCursor(Qt::PointingHandCursor);
    connect(minBtn, &QPushButton::clicked, this, &QWidget::showMinimized);

    QPushButton *maxBtn = new QPushButton(QString::fromUtf8("\xE2\x96\xA1"), m_titleBar); // Square symbol for maximize
    maxBtn->setObjectName("TitleBarBtn");
    maxBtn->setFixedSize(46, 32);
    maxBtn->setCursor(Qt::PointingHandCursor);
    connect(maxBtn, &QPushButton::clicked, this, [this]() {
        if (isMaximized()) showNormal();
        else showMaximized();
    });

    QPushButton *closeBtn = new QPushButton(QString::fromUtf8("x"), m_titleBar); // Cross symbol for close
    closeBtn->setObjectName("TitleBarCloseBtn");
    closeBtn->setFixedSize(46, 32);
    closeBtn->setCursor(Qt::PointingHandCursor);
    connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);

    titleLayout->addWidget(minBtn);
    titleLayout->addWidget(maxBtn);
    titleLayout->addWidget(closeBtn);

    mainVLayout->addWidget(m_titleBar);

    // Root: horizontal layout (sidebar | divider | content)
    QHBoxLayout *windowLayout = new QHBoxLayout();
    windowLayout->setContentsMargins(0, 0, 0, 0);
    windowLayout->setSpacing(0);
    mainVLayout->addLayout(windowLayout);

    // --- Sidebar ---
    QWidget *sidebar = new QWidget();
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(52);
    m_sidebarLayout = new QVBoxLayout(sidebar);
    m_sidebarLayout->setContentsMargins(0, 8, 0, 8);
    m_sidebarLayout->setSpacing(4);

    sidebarTrinityBtn = new QPushButton(QIcon(":/icons/cube-w"), "");
    sidebarTrinityBtn->setObjectName("SidebarBtnActive");
    sidebarTrinityBtn->setIconSize(QSize(26, 26));
    sidebarTrinityBtn->setFixedSize(52, 48);
    sidebarTrinityBtn->setCursor(Qt::PointingHandCursor);
    sidebarTrinityBtn->setToolTip(tr("Trinity"));

    sidebarContentBtn = new QPushButton(QIcon(":/icons/android"), "");
    sidebarContentBtn->setObjectName("SidebarBtn");
    sidebarContentBtn->setIconSize(QSize(26, 26));
    sidebarContentBtn->setFixedSize(52, 48);
    sidebarContentBtn->setCursor(Qt::PointingHandCursor);
    sidebarContentBtn->setToolTip(tr("Android"));

    sidebarCinnabarBtn = new QPushButton(QIcon(":/icons/rust"), "");
    sidebarCinnabarBtn->setObjectName("SidebarBtn");
    sidebarCinnabarBtn->setIconSize(QSize(26, 26));
    sidebarCinnabarBtn->setFixedSize(52, 48);
    sidebarCinnabarBtn->setCursor(Qt::PointingHandCursor);
    sidebarCinnabarBtn->setToolTip(tr("Cinnabar (Rust)"));

    sidebarGdkBtn = new QPushButton(QIcon(":/icons/wine"), "");
    sidebarGdkBtn->setObjectName("SidebarBtn");
    sidebarGdkBtn->setIconSize(QSize(26, 26));
    sidebarGdkBtn->setFixedSize(52, 48);
    sidebarGdkBtn->setCursor(Qt::PointingHandCursor);
    sidebarGdkBtn->setToolTip(tr("GDK (Windows)"));

    sidebarDiscordBtn = new QPushButton(QIcon(":/icons/discord"), "");
    sidebarDiscordBtn->setObjectName("SidebarBtn");
    sidebarDiscordBtn->setIconSize(QSize(26, 26));
    sidebarDiscordBtn->setFixedSize(52, 48);
    sidebarDiscordBtn->setCursor(Qt::PointingHandCursor);
    sidebarDiscordBtn->setToolTip(tr("Discord"));

    sidebarAboutBtn = new QPushButton(QIcon(":/icons/heart"), "");
    sidebarAboutBtn->setObjectName("SidebarBtn");
    sidebarAboutBtn->setIconSize(QSize(26, 26));
    sidebarAboutBtn->setFixedSize(52, 48);
    sidebarAboutBtn->setCursor(Qt::PointingHandCursor);
    sidebarAboutBtn->setToolTip(tr("About Trinity Launcher"));

    sidebarLogBtn = new QPushButton(QIcon(":/icons/warns"), "");
    sidebarLogBtn->setObjectName("SidebarBtn");
    sidebarLogBtn->setIconSize(QSize(26, 26));
    sidebarLogBtn->setFixedSize(52, 48);
    sidebarLogBtn->setCursor(Qt::PointingHandCursor);
    sidebarLogBtn->setToolTip(tr("Log"));

    sidebarSettingsBtn = new QPushButton(QIcon(":/icons/settings"), "");
    sidebarSettingsBtn->setObjectName("SidebarBtn");
    sidebarSettingsBtn->setIconSize(QSize(26, 26));
    sidebarSettingsBtn->setFixedSize(52, 48);
    sidebarSettingsBtn->setCursor(Qt::PointingHandCursor);
    sidebarSettingsBtn->setToolTip(tr("Settings"));

    m_sidebarLayout->addWidget(sidebarTrinityBtn);
    m_sidebarLayout->addWidget(sidebarCinnabarBtn);
    m_sidebarLayout->addWidget(sidebarContentBtn);
    m_sidebarLayout->addWidget(sidebarGdkBtn);
    m_sidebarLayout->addWidget(sidebarDiscordBtn);
    m_sidebarLayout->addWidget(sidebarAboutBtn);
    m_sidebarLayout->addWidget(sidebarLogBtn);
    m_sidebarLayout->addStretch();
    m_sidebarLayout->addWidget(sidebarSettingsBtn); // Settings al fondo
    windowLayout->addWidget(sidebar);

    // --- Vertical divider ---
    QFrame *divider = new QFrame();
    divider->setFrameShape(QFrame::VLine);
    divider->setObjectName("Divider");
    windowLayout->addWidget(divider);

    // --- Content stack ---
    contentStack = new QStackedWidget();
    windowLayout->addWidget(contentStack);

    // === Page 0: Trinity (Launcher) ===
    contentStack->addWidget(createLauncherPage());


    // === Page 1: Gestor de Contenido (Trinito) ===
    TrinitoWindow *contentManager = new TrinitoWindow(this, this);
    contentStack->addWidget(contentManager);

    // === Page 2: Cinnabar (Rust) ===
    m_cinnabarTab = new CinnabarTab(this);
    contentStack->addWidget(m_cinnabarTab);

    // === Page 3: GDK (Windows) ===
    m_gdkTab = new GdkTab(this);
    contentStack->addWidget(m_gdkTab);

    // === Page 4: Discord ===
    contentStack->addWidget(createDiscordPage());

    // === Page 5: About ===
    contentStack->addWidget(createAboutPage());

    // === Page 6: Log ===
    QWidget *logPage = createLogPage();
    contentStack->addWidget(logPage);

    // === Page 7: Settings ===
    contentStack->addWidget(createSettingsPage());

    registerTabs();
    loadTabOrder();
    activateTab(QStringLiteral("trinity"));

    // Center the window
    setGeometry(
        QStyle::alignedRect(
            Qt::LeftToRight,
            Qt::AlignCenter,
            size(),
            QGuiApplication::primaryScreen()->availableGeometry()
        )
    );
}

void LauncherWindow::registerTabs() {
    m_tabs = {
        {QStringLiteral("trinity"), sidebarTrinityBtn, 0},
        {QStringLiteral("cinnabar"), sidebarCinnabarBtn, 2},
        {QStringLiteral("content"), sidebarContentBtn, 1},
        {QStringLiteral("gdk"), sidebarGdkBtn, 3},
        {QStringLiteral("discord"), sidebarDiscordBtn, 4},
        {QStringLiteral("about"), sidebarAboutBtn, 5},
        {QStringLiteral("log"), sidebarLogBtn, 6},
        {QStringLiteral("settings"), sidebarSettingsBtn, 7},
    };

    for (const TabEntry &entry : m_tabs) {
        entry.button->setToolTip(
            entry.button->toolTip() + QLatin1Char('\n')
            + tr("Right-click to reorder tabs"));
        entry.button->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(entry.button, &QWidget::customContextMenuRequested, this,
                [this, id = entry.id](const QPoint &position) {
                    showTabMenu(id, position);
                });
        connect(entry.button, &QPushButton::clicked, this,
                [this, id = entry.id]() { activateTab(id); });
    }
}

QStringList LauncherWindow::defaultTabOrder() const {
    QStringList order;
    order.reserve(m_tabs.size());
    for (const TabEntry &entry : m_tabs)
        order.append(entry.id);
    return order;
}

QString LauncherWindow::tabOrderSettingsPath() const {
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty() || !QDir::isAbsolutePath(base)
        || QDir::cleanPath(base).startsWith("/app")) {
        const QString appId = qEnvironmentVariable("FLATPAK_ID");
        if (VersionManager::isFlatpak() && !appId.isEmpty())
            base = QDir::homePath() + "/.var/app/" + appId + "/config";
        else
            base = QDir::homePath() + "/.config";
    }
    return QDir::cleanPath(base) + "/trinity-launcher/tabs.ini";
}

void LauncherWindow::loadTabOrder() {
    QSettings settings(tabOrderSettingsPath(), QSettings::IniFormat);
    applyTabOrder(settings.value(QStringLiteral("tabs/order")).toStringList(),
                  false);
}

void LauncherWindow::applyTabOrder(const QStringList &order, bool persist) {
    QStringList clean;
    for (const QString &id : order) {
        if (tabButtonForId(id) && !clean.contains(id))
            clean.append(id);
    }
    for (const QString &id : defaultTabOrder()) {
        if (!clean.contains(id))
            clean.append(id);
    }

    m_tabOrder = clean;
    rebuildSidebarLayout();

    if (!persist)
        return;
    QDir().mkpath(QFileInfo(tabOrderSettingsPath()).absolutePath());
    QSettings settings(tabOrderSettingsPath(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("tabs/order"), m_tabOrder);
    settings.sync();
}

void LauncherWindow::rebuildSidebarLayout() {
    if (!m_sidebarLayout)
        return;

    while (QLayoutItem *item = m_sidebarLayout->takeAt(0))
        delete item;

    const bool pinSettingsAtBottom = !m_tabOrder.isEmpty()
        && m_tabOrder.last() == QLatin1String("settings");
    for (const QString &id : m_tabOrder) {
        if (pinSettingsAtBottom && id == QLatin1String("settings"))
            m_sidebarLayout->addStretch();
        if (QPushButton *button = tabButtonForId(id))
            m_sidebarLayout->addWidget(button);
    }
    if (!pinSettingsAtBottom)
        m_sidebarLayout->addStretch();
}

void LauncherWindow::activateTab(const QString &id) {
    const int page = pageIndexForId(id);
    if (page < 0)
        return;

    m_activeTabId = id;
    contentStack->setCurrentIndex(page);
    for (const TabEntry &entry : m_tabs) {
        entry.button->setObjectName(entry.id == id ? "SidebarBtnActive"
                                                   : "SidebarBtn");
        entry.button->style()->unpolish(entry.button);
        entry.button->style()->polish(entry.button);
    }
}

void LauncherWindow::showTabMenu(const QString &id, const QPoint &position) {
    QPushButton *button = tabButtonForId(id);
    if (!button)
        return;

    const int index = m_tabOrder.indexOf(id);
    const int last = m_tabOrder.size() - 1;

    QMenu menu(this);
    QAction *moveUp = menu.addAction(tr("Move up"));
    moveUp->setEnabled(index > 0);
    QAction *moveDown = menu.addAction(tr("Move down"));
    moveDown->setEnabled(index >= 0 && index < last);
    menu.addSeparator();
    QAction *moveStart = menu.addAction(tr("Move to start"));
    moveStart->setEnabled(index > 0);
    QAction *moveEnd = menu.addAction(tr("Move to end"));
    moveEnd->setEnabled(index >= 0 && index < last);
    menu.addSeparator();
    QAction *reset = menu.addAction(tr("Reset default order"));

    QAction *chosen = menu.exec(button->mapToGlobal(position));
    if (!chosen)
        return;

    struct ActionEntry {
        QAction *action;
        std::function<void()> run;
    };
    const ActionEntry actions[] = {
        {moveUp, [this, id]() { moveTabBy(id, -1); }},
        {moveDown, [this, id]() { moveTabBy(id, 1); }},
        {moveStart, [this, id]() { moveTabTo(id, 0); }},
        {moveEnd, [this, id, last]() { moveTabTo(id, last); }},
        {reset, [this]() {
             QSettings settings(tabOrderSettingsPath(), QSettings::IniFormat);
             settings.remove(QStringLiteral("tabs/order"));
             settings.sync();
             applyTabOrder(defaultTabOrder(), false);
             activateTab(m_activeTabId);
         }},
    };
    for (const ActionEntry &entry : actions) {
        if (chosen == entry.action) {
            entry.run();
            return;
        }
    }
}

void LauncherWindow::moveTabBy(const QString &id, int delta) {
    const int index = m_tabOrder.indexOf(id);
    if (index < 0)
        return;
    moveTabTo(id, index + delta);
}

void LauncherWindow::moveTabTo(const QString &id, int index) {
    const int current = m_tabOrder.indexOf(id);
    if (current < 0 || index < 0 || index >= m_tabOrder.size()
        || current == index)
        return;

    QStringList order = m_tabOrder;
    order.move(current, index);
    applyTabOrder(order, true);
    activateTab(m_activeTabId);
}

int LauncherWindow::pageIndexForId(const QString &id) const {
    for (const TabEntry &entry : m_tabs) {
        if (entry.id == id)
            return entry.pageIndex;
    }
    return -1;
}

QPushButton *LauncherWindow::tabButtonForId(const QString &id) const {
    for (const TabEntry &entry : m_tabs) {
        if (entry.id == id)
            return entry.button;
    }
    return nullptr;
}

void LauncherWindow::setupConnections() {
    connect(engineCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &LauncherWindow::onEngineChanged);

    connect(playButton, &QPushButton::clicked, this,
            &LauncherWindow::launchGame);
    connect(versionList, &QListWidget::itemClicked, this,
            &LauncherWindow::onVersionSelected);
    connect(versionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &LauncherWindow::onVersionComboChanged);
    connect(shortcutButton, &QPushButton::clicked, this,
            &LauncherWindow::createDesktopShortcut);
    // Conecta los nuevos botones
    connect(editButton, &QPushButton::clicked, this,
            &LauncherWindow::onEditConfigClicked);
    connect(exportButton, &QPushButton::clicked, this,
            &LauncherWindow::onExportClicked);
    connect(deleteButton, &QPushButton::clicked, this,
            &LauncherWindow::onDeleteClicked);
    connect(importButton, &QPushButton::clicked, this,
            &LauncherWindow::onImportClicked);
}

void LauncherWindow::loadInstalledVersions() {
    m_loadingVersions = true;
    versionList->clear();
    versionCombo->clear();
    VersionManager vm;
    QStringList versions = vm.getInstalledVersions();

    for (const QString &v : versions) {
        QListWidgetItem *item = new QListWidgetItem(v);
        item->setIcon(QIcon(":/icons/cube"));
        item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        versionList->addItem(item);
        versionCombo->addItem(v);
    }

    const QString savedVersion =
        QSettings().value("launcher/android_version").toString();
    int selectedIndex = savedVersion.isEmpty()
                            ? -1
                            : versionCombo->findText(savedVersion);
    if (selectedIndex < 0 && versionCombo->count() > 0)
        selectedIndex = 0;
    if (selectedIndex >= 0) {
        versionCombo->setCurrentIndex(selectedIndex);
        versionList->setCurrentRow(selectedIndex);
        const QString selected = versionCombo->currentText();
        if (!selected.isEmpty())
            QSettings().setValue("launcher/android_version", selected);
    }
    m_loadingVersions = false;
    updateLaunchState();

    emit versionsChanged();
}

void LauncherWindow::onVersionSelected(QListWidgetItem *item) {
    if (!item)
        return;
    // Sync versionCombo to match
    int idx = versionCombo->findText(item->text());
    if (idx != -1)
        versionCombo->setCurrentIndex(idx);
    updateLaunchState();
}

void LauncherWindow::onVersionComboChanged(int index) {
    if (index < 0)
        return;
    QString version = versionCombo->itemText(index);
    // Sync hidden versionList
    for (int i = 0; i < versionList->count(); ++i) {
        if (versionList->item(i)->text() == version) {
            versionList->setCurrentRow(i);
            break;
        }
    }
    if (!m_loadingVersions)
        QSettings().setValue("launcher/android_version", version);
    updateLaunchState();
}

const QVector<LauncherWindow::EngineSpec> &LauncherWindow::engineSpecs() {
    static const QVector<EngineSpec> specs = {
        {Engine::Android, "android", ":/icons/android",
         QT_TRANSLATE_NOOP("LauncherWindow", "Android"), nullptr},
        {Engine::Rust, "rust", ":/icons/rust",
         QT_TRANSLATE_NOOP("LauncherWindow", "Rust"),
         QT_TRANSLATE_NOOP("LauncherWindow",
                           "Ready to launch Cinnabar (Rust)")},
        {Engine::Gdk, "gdk", ":/icons/wine",
         QT_TRANSLATE_NOOP("LauncherWindow", "GDK"),
         QT_TRANSLATE_NOOP("LauncherWindow",
                           "Ready to launch GDK (Windows)")},
    };
    return specs;
}

const LauncherWindow::EngineSpec *LauncherWindow::findEngineSpec(Engine engine) {
    for (const EngineSpec &spec : engineSpecs()) {
        if (spec.engine == engine)
            return &spec;
    }
    return nullptr;
}

LauncherWindow::Engine LauncherWindow::selectedEngine() const {
    if (!engineCombo)
        return Engine::Android;
    return static_cast<Engine>(engineCombo->currentData().toInt());
}

void LauncherWindow::onEngineChanged(int index) {
    Q_UNUSED(index);
    if (const EngineSpec *spec = findEngineSpec(selectedEngine())) {
        QSettings().setValue("launcher/engine",
                             QLatin1String(spec->settingsKey));
    }
    updateLaunchState();
}

void LauncherWindow::updateLaunchState() {
    const Engine engine = selectedEngine();
    const bool android = engine == Engine::Android;
    const bool hasVersion = versionCombo && versionCombo->count() > 0
                            && !versionCombo->currentText().isEmpty();

    if (versionCombo) {
        versionCombo->setEnabled(android && hasVersion);
        versionCombo->setVisible(android);
    }
    if (engineHintLabel)
        engineHintLabel->setVisible(!android);
    if (playButton)
        playButton->setEnabled(android ? hasVersion : true);

    if (!android) {
        if (const EngineSpec *spec = findEngineSpec(engine))
            statusLabel->setText(tr(spec->statusText));
        return;
    }
    updateContextPanel(versionCombo ? versionCombo->currentText() : QString());
}

void LauncherWindow::updateContextPanel(const QString &versionName) {
    if (versionName.isEmpty()) {
        versionNameLabel->setText(tr("No versions"));
        versionTypeLabel->setText("");
        statusLabel->setText(tr("No versions installed."));
        return;
    }

    versionNameLabel->setText(versionName);
    versionTypeLabel->setText(tr("Bedrock Edition")); // Placeholder type

    // Update status bar with size info (mockup)
    VersionManager vm;
    QString path = vm.getVersionPath(versionName);
    statusLabel->setText(QString(tr("Selected: %1 | Path: %2"))
                             .arg(versionName)
                             .arg(path));
}

void LauncherWindow::showExtractDialog() {
    ExtractDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    QString apkPath = dialog.getApkPath();
    QString versionName = dialog.getVersionName();

    VersionManager vm;

    // Verificar compatibilidad de la APK con la arquitectura del procesador
    QString archError;
    if (!vm.isApkCompatible(apkPath, archError)) {
        QMessageBox::warning(this, tr("Incompatible APK"), archError);
        return;
    }

    // Verificar si ya existe la versión
    if (vm.getInstalledVersions().contains(versionName)) {
        int r = QMessageBox::warning(
            this, tr("Warning"),
            QString(tr("A version named '%1' already exists.\nReplace it?"))
                .arg(versionName),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;
    }

    // Crear diálogo de progreso
    QDialog progressDlg(this);
    progressDlg.setWindowTitle(tr("Extracting Version..."));
    progressDlg.setFixedSize(300, 100);

    auto *layout = new QVBoxLayout(&progressDlg);
    QLabel *label = new QLabel(tr("Extracting version..."));
    QProgressBar *progressBar = new QProgressBar();
    progressBar->setRange(0, 0); // Indefinido
    layout->addWidget(label);
    layout->addWidget(progressBar);

    progressDlg.show();
    QApplication::processEvents(); // Actualizar UI

    // Conectar signal de progreso (opcional)
    QObject::connect(&vm, &VersionManager::extractionProgress, &progressDlg,
                     [&label](const QString &msg) {
                         label->setText(msg);
                         QApplication::processEvents(); // Actualizar UI
                     });

    // Extraer versión
    QString errorMsg;
    bool success = vm.extractApk(apkPath, versionName, errorMsg);

    // Cerrar diálogo de progreso
    progressDlg.accept();

    if (!success) {
        QMessageBox::critical(this, tr("Error"),
                              tr("Extraction failed:\n") + errorMsg);
        return;
    }

    QMessageBox::information(this, tr("Success"),
                             tr("Version extracted successfully!"));
    loadInstalledVersions(); // Recargar lista.
}

void LauncherWindow::launchGame() {
    const Engine engine = selectedEngine();
    if (engine == Engine::Rust) {
        activateTab(QStringLiteral("cinnabar"));
        if (m_cinnabarTab)
            m_cinnabarTab->requestPlay();
        return;
    }
    if (engine == Engine::Gdk) {
        activateTab(QStringLiteral("gdk"));
        if (m_gdkTab)
            m_gdkTab->requestOpen();
        return;
    }

    QString selectedVersion = versionCombo->currentText();
    if (selectedVersion.isEmpty()) {
        QMessageBox::warning(this, tr("Warning"),
                             tr("No version selected."));
        return;
    }

    QString errorMsg;

    if (!m_gameLauncher->launchGame(selectedVersion, errorMsg)) {
        QMessageBox::critical(this, "Error", errorMsg);
        return;
    }
    this->hide();
}




void LauncherWindow::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && m_titleBar->geometry().contains(event->pos())) {
        // Use startSystemMove() so the compositor handles dragging natively.
        // This works correctly on both X11 and Wayland (where manual move() is ignored).
        if (windowHandle()) {
            windowHandle()->startSystemMove();
        }
        event->accept();
    } else {
        QWidget::mousePressEvent(event);
    }
}

void LauncherWindow::mouseMoveEvent(QMouseEvent *event) {
    // Movement is handled by the compositor via startSystemMove(); no manual tracking needed.
    QWidget::mouseMoveEvent(event);
}

