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

QWidget *LauncherWindow::createLauncherPage() {
    // === Page 0: Trinity (Launcher) — Background image + floating dock ===

    // Background container — uses a QLabel with scaled pixmap overlay via paintEvent.
    // We use a plain QWidget with a stylesheet border-image for the background.
    QWidget *launcherTab = new QWidget();
    launcherTab->setObjectName("LauncherTab");
    // Load saved custom wallpaper; fall back to the built-in resource.
    {
        QSettings bgCfg;
        QString savedBg = bgCfg.value("background/path", "").toString();
        if (!savedBg.isEmpty() && QFile::exists(savedBg)) {
            launcherTab->setStyleSheet(
                QString("QWidget#LauncherTab {"
                        "  border-image: url(\"%1\") 0 0 0 0 stretch stretch;"
                        "}").arg(savedBg));
        } else {
            launcherTab->setStyleSheet(
                "QWidget#LauncherTab {"
                "  border-image: url(:/branding/background) 0 0 0 0 stretch stretch;"
                "}");
        }
    }

    // Root layout for launcherTab — stacks content vertically:
    // [stretch] then [dock row] then [status label]
    QVBoxLayout *rootLayout = new QVBoxLayout(launcherTab);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Hidden version list — keeps all installed-version logic intact
    versionList = new QListWidget();
    versionList->setVisible(false);
    versionList->setIconSize(QSize(32, 32));

    // Logo overlay — top-right of the background image
    {
        QHBoxLayout *topLogoRow = new QHBoxLayout();
        topLogoRow->setContentsMargins(14, 10, 14, 0);

        QLabel *logoLabel = new QLabel();
        logoLabel->setFixedSize(38, 38);
        logoLabel->setStyleSheet(
            "border-image: url(:/branding/logo);"
            "border-radius: 0px;"
            "background: transparent;");
        topLogoRow->addStretch();
        topLogoRow->addWidget(logoLabel);
        rootLayout->addLayout(topLogoRow);
    }

    rootLayout->addStretch();

    // ── Launcher Brand Image ─────────────────────────────────────────────────────
    launcherTitle = new QLabel(launcherTab);
    launcherTitle->setObjectName("LauncherTitle");
    launcherTitle->setAlignment(Qt::AlignCenter);
    launcherTitle->setPixmap(QPixmap(":/branding/letter-brand")
        .scaled(400, 162, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    launcherTitle->setStyleSheet("background: transparent;");

    rootLayout->addWidget(launcherTitle, 0, Qt::AlignCenter);

    rootLayout->addStretch();

    // ── Floating dock ──────────────────────────────────────────────────────
    // A semi-transparent rounded bar at the bottom of the background area.
    QWidget *dock = new QWidget();
    dock->setObjectName("FloatingDock");
    // Dock style handled by applyTheme global stylesheet
    dock->setFixedHeight(72);

    QHBoxLayout *dockLayout = new QHBoxLayout(dock);
    dockLayout->setContentsMargins(10, 5, 10, 5);
    dockLayout->setSpacing(12);

    // Left: engine selector (Android / Rust / GDK)
    engineCombo = new QComboBox();
    engineCombo->setObjectName("DockCombo");
    engineCombo->setFixedWidth(200);
    engineCombo->setMinimumHeight(44);
    engineCombo->setCursor(Qt::PointingHandCursor);
    for (const EngineSpec &spec : engineSpecs()) {
        engineCombo->addItem(QIcon(spec.iconPath), tr(spec.label),
                             static_cast<int>(spec.engine));
    }
    {
        const QString savedEngine =
            QSettings().value("launcher/engine", "android").toString();
        int index = 0;
        for (const EngineSpec &spec : engineSpecs()) {
            if (savedEngine == QLatin1String(spec.settingsKey)) {
                index = engineCombo->findData(static_cast<int>(spec.engine));
                break;
            }
        }
        const QSignalBlocker blocker(engineCombo);
        engineCombo->setCurrentIndex(index >= 0 ? index : 0);
    }
    dockLayout->addWidget(engineCombo);

    dockLayout->addStretch();

    // Center: PLAY button
    playButton = new QPushButton(tr("PLAY"));
    playButton->setObjectName("ActionButton");
    playButton->setFixedWidth(100);
    playButton->setMinimumHeight(44);
    playButton->setEnabled(false);
    playButton->setCursor(Qt::PointingHandCursor);
    playButton->setStyleSheet(
        "QPushButton#ActionButton {"
        "  font-size: 14px;"
        "  font-weight: bold;"
        "  letter-spacing: 1px;"
        "}"
    );
    dockLayout->addWidget(playButton);

    dockLayout->addStretch();

    // Right: version combo (roller)
    versionCombo = new QComboBox();
    versionCombo->setFixedWidth(200);
    versionCombo->setMinimumHeight(44);
    versionCombo->setCursor(Qt::PointingHandCursor);
    versionCombo->setObjectName("DockCombo");
    dockLayout->addWidget(versionCombo);

    engineHintLabel = new QLabel(tr("Remember donate <3"));
    engineHintLabel->setObjectName("DockHint");
    engineHintLabel->setFixedWidth(200);
    engineHintLabel->setMinimumHeight(44);
    engineHintLabel->setAlignment(Qt::AlignCenter);
    engineHintLabel->setVisible(false);
    dockLayout->addWidget(engineHintLabel);

    // Wrap dock in a horizontal layout with margins so it floats above the bottom edge
    QHBoxLayout *dockRow = new QHBoxLayout();
    dockRow->setContentsMargins(24, 0, 24, 0);
    dockRow->addWidget(dock);
    rootLayout->addLayout(dockRow);

    // Status bar — small translucent label below the dock
    statusLabel = new QLabel(tr("Ready"));
    statusLabel->setObjectName("Status");
    statusLabel->setAlignment(Qt::AlignCenter);
    statusLabel->setStyleSheet(
        "QLabel#Status {"
        "  font-size: 12px;"
        "  color: rgba(148, 163, 184, 0.8);"
        "  background: transparent;"
        "  padding: 4px 0px 6px 0px;"
        "}"
    );
    statusLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    // Contenedor horizontal para forzar el centrado del statusLabel
    QHBoxLayout *statusRow = new QHBoxLayout();
    statusRow->setContentsMargins(0, 0, 0, 0);
    statusRow->addStretch();
    statusRow->addWidget(statusLabel);
    statusRow->addStretch();

    rootLayout->addLayout(statusRow);

    // Placeholder members that were used by old context panel — kept to avoid linker errors
    versionIconLabel  = new QLabel(); versionIconLabel->setVisible(false);  versionIconLabel->setParent(launcherTab);
    versionNameLabel  = new QLabel(); versionNameLabel->setVisible(false);  versionNameLabel->setParent(launcherTab);
    versionTypeLabel  = new QLabel(); versionTypeLabel->setVisible(false);  versionTypeLabel->setParent(launcherTab);
    contextPanel      = new QWidget(); contextPanel->setVisible(false);     contextPanel->setParent(launcherTab);
    shortcutButton    = new QPushButton(); shortcutButton->setVisible(false); shortcutButton->setParent(launcherTab);
    editButton        = new QPushButton(); editButton->setVisible(false);     editButton->setParent(launcherTab);
    exportButton      = new QPushButton(); exportButton->setVisible(false);   exportButton->setParent(launcherTab);
    deleteButton      = new QPushButton(); deleteButton->setVisible(false);   deleteButton->setParent(launcherTab);
    importButton      = new QPushButton(); importButton->setVisible(false);   importButton->setParent(launcherTab);

    // Add launcher page to stack
    return launcherTab;
}

QWidget *LauncherWindow::createDiscordPage() {
    // === Page 4: Discord ===
    QWidget *discordPage = new QWidget();
    QVBoxLayout *discordLayout = new QVBoxLayout(discordPage);
    discordLayout->setContentsMargins(40, 40, 40, 40);
    discordLayout->setSpacing(20);
    discordLayout->addStretch();

    // Discord icon
    QLabel *discordIcon = new QLabel();
    discordIcon->setFixedSize(64, 64);
    discordIcon->setPixmap(QPixmap(":/icons/discord").scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    discordIcon->setAlignment(Qt::AlignCenter);
    discordIcon->setStyleSheet("background: transparent;"); // keep transparent for icon overlay
    discordLayout->addWidget(discordIcon, 0, Qt::AlignCenter);

    QLabel *discordTitle = new QLabel(tr("Discord"));
    discordTitle->setObjectName("VersionName");
    discordTitle->setAlignment(Qt::AlignCenter);
    discordLayout->addWidget(discordTitle);

    QLabel *discordDesc = new QLabel(tr("Join our community on Discord"));
    discordDesc->setObjectName("VersionType");
    discordDesc->setAlignment(Qt::AlignCenter);
    discordLayout->addWidget(discordDesc);

    discordLayout->addSpacing(10);

    // Discord URL Box (Clickable via QPushButton)
    QPushButton *discordUrlBox = new QPushButton("https://discord.gg/8HvMHypRrP");
    discordUrlBox->setFlat(true);
    discordUrlBox->setObjectName("DiscordUrlBox");
    discordUrlBox->setMinimumHeight(40);
    discordUrlBox->setMaximumWidth(300);
    discordUrlBox->setCursor(Qt::PointingHandCursor);
    discordUrlBox->setToolTip(tr("Click to copy the link"));
    discordLayout->addWidget(discordUrlBox, 0, Qt::AlignCenter);

    connect(discordUrlBox, &QPushButton::clicked, this, [discordUrlBox]() {
        QApplication::clipboard()->setText("https://discord.gg/8HvMHypRrP");

        discordUrlBox->setText(tr("✓ Copied!"));
        discordUrlBox->setStyleSheet("color: #4ade80; border-color: #4ade80;");

        QTimer::singleShot(1500, discordUrlBox, [discordUrlBox]() {
            discordUrlBox->setText("https://discord.gg/8HvMHypRrP");
            discordUrlBox->setStyleSheet(""); // revert to theme default
        });
    });

    discordLayout->addSpacing(20);

    // Rich Presence toggle
    QHBoxLayout *toggleRow = new QHBoxLayout();
    toggleRow->setSpacing(12);
    QLabel *rpcLabel = new QLabel(tr("Discord Rich Presence"));
    rpcLabel->setStyleSheet("font-size: 16px; background: transparent;"); // keep font-size override
    QCheckBox *rpcToggle = new QCheckBox();
    rpcToggle->setChecked(DiscordManager::instance().isEnabled());
    rpcToggle->setObjectName("ThemeCheckBox");
    rpcToggle->setCursor(Qt::PointingHandCursor);
    toggleRow->addStretch();
    toggleRow->addWidget(rpcLabel);
    toggleRow->addWidget(rpcToggle);
    toggleRow->addStretch();
    discordLayout->addLayout(toggleRow);
    connect(rpcToggle, &QCheckBox::toggled, this, [this](bool checked) {
        DiscordManager::instance().setEnabled(checked);
        if (!checked) {
            QMessageBox::information(this, tr("Discord Rich Presence"),
                tr("Close and reopen the launcher to apply the configuration."));
        }
    });

    discordLayout->addStretch();
    return discordPage;
}

QWidget *LauncherWindow::createAboutPage() {
    // === Page 5: About ===
    QWidget *aboutPage = new QWidget();
    QVBoxLayout *aboutLayout = new QVBoxLayout(aboutPage);
    aboutLayout->setContentsMargins(0, 0, 0, 0);

    QScrollArea *scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setObjectName("AboutScroll");

    QWidget *scrollContent = new QWidget();
    scrollContent->setObjectName("AboutContent");
    QVBoxLayout *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setContentsMargins(40, 40, 40, 40);
    scrollLayout->setSpacing(20);

    QLabel *aboutTitle = new QLabel(tr("About Trinity Launcher"));
    aboutTitle->setObjectName("VersionName"); // Reusing style
    aboutTitle->setAlignment(Qt::AlignCenter);
    scrollLayout->addWidget(aboutTitle);

    QLabel *aboutDesc = new QLabel(tr("Trinity Launcher is an open-source, community-driven launcher for Minecraft Bedrock. "
                                      "Focused on user freedom and free redistribution, it provides a powerful interface to "
                                      "manage multiple instances, worlds, textures, and mods seamlessly."));
    aboutDesc->setWordWrap(true);
    aboutDesc->setObjectName("AboutText");
    aboutDesc->setAlignment(Qt::AlignJustify);
    scrollLayout->addWidget(aboutDesc);

    // Maintenance & donation section
    QFrame *donateSep = new QFrame();
    donateSep->setFrameShape(QFrame::HLine);
    scrollLayout->addWidget(donateSep);

    QLabel *maintenanceMsg = new QLabel(tr("This project is currently being maintained by a single developer. "
                                           "If you want to help or support, you can donate!"));
    maintenanceMsg->setWordWrap(true);
    maintenanceMsg->setObjectName("AboutText");
    maintenanceMsg->setAlignment(Qt::AlignCenter);
    scrollLayout->addWidget(maintenanceMsg);

    QPushButton *donateBtn = new QPushButton(tr("DONAR"));
    donateBtn->setObjectName("ActionButton");
    donateBtn->setMinimumHeight(40);
    donateBtn->setCursor(Qt::PointingHandCursor);
    scrollLayout->addWidget(donateBtn, 0, Qt::AlignCenter);

    connect(donateBtn, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl("https://linktr.ee/javiercplusx"));
    });

    QFrame *donateSep2 = new QFrame();
    donateSep2->setFrameShape(QFrame::HLine);
    scrollLayout->addWidget(donateSep2);

    QLabel *teamTitle = new QLabel(tr("Our Team"));
    teamTitle->setObjectName("VersionName");
    teamTitle->setObjectName("Title");
    scrollLayout->addWidget(teamTitle);

    QLabel *teamDesc = new QLabel(tr("Trinity is built by a dedicated group of developers, designers, and contributors:"));
    teamDesc->setWordWrap(true);
    teamDesc->setObjectName("AboutText");
    scrollLayout->addWidget(teamDesc);

    // Team list
    QStringList teamMembers = {
        tr("<b>Crow</b>: Project Creator & Visionary."),
        tr("<b>JavierC</b>: Co-Creator & Development Supervisor."),
        tr("<b>Orta</b>: Project Supervisor & Software Architect."),
        tr("<b>MrTanuk</b>: Core Developer."),
        tr("<b>Ezequiel</b>: Web Design & Frontend Developer."),
        tr("<b>KevinRunforrestt</b>: Documentation, Translation & Support."),
        tr("<b>IoselDev</b>: AUR Package Maintainer."),
        tr("<b>HylianSoul</b>: Catalan Translation & Community Support."),
        tr("<b>BrokenByteOfCode</b>: Ukrainian Translation"),
        tr("<b>Future Contributor</b>: This spot is reserved for you. Join us!")
    };

    for (const QString &member : teamMembers) {
        QLabel *memberLabel = new QLabel(member);
        memberLabel->setTextFormat(Qt::RichText);
        memberLabel->setWordWrap(true);
        memberLabel->setStyleSheet("font-size: 16px; background: transparent; margin-left: 10px;");
        scrollLayout->addWidget(memberLabel);
    }

    QLabel *thanksTitle = new QLabel(tr("Special Thanks"));
    thanksTitle->setObjectName("VersionName");
    thanksTitle->setObjectName("Title");
    scrollLayout->addWidget(thanksTitle);

    QLabel *thanksDesc = new QLabel(tr("We would like to express our sincere gratitude to the team behind the "
                                       "<b>Unofficial NIX Launcher for Minecraft</b>. Their work provides the essential runtime "
                                       "to run Minecraft, which has been fundamental to the development of this project."));
    thanksDesc->setTextFormat(Qt::RichText);
    thanksDesc->setWordWrap(true);
    thanksDesc->setStyleSheet("font-size: 16px; background: transparent;");
    thanksDesc->setAlignment(Qt::AlignJustify);
    scrollLayout->addWidget(thanksDesc);

    scrollLayout->addStretch();
    scrollArea->setWidget(scrollContent);
    aboutLayout->addWidget(scrollArea);

    return aboutPage;
}

QWidget *LauncherWindow::createLogPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *outerLayout = new QVBoxLayout(page);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    // Title
    QLabel *titleLabel = new QLabel(tr("Log Output"));
    titleLabel->setObjectName("VersionName");
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("padding: 16px;");
    outerLayout->addWidget(titleLabel);

    // Log text edit — read-only, selectable, monospace
    logTextEdit = new QTextEdit();
    logTextEdit->setReadOnly(true);
    logTextEdit->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    logTextEdit->setLineWrapMode(QTextEdit::NoWrap);
    logTextEdit->setFont(QFont("Monospace", 11));
    logTextEdit->setObjectName("LogTextEdit");
    outerLayout->addWidget(logTextEdit);

    return page;
}
