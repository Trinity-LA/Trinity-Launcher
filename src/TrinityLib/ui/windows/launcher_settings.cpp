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

void LauncherWindow::onLanguageChanged(int index) {
    // Guardamos el índice anterior (el último válido en QSettings)
    QSettings settings;
    QString currentSavedLang = settings.value("language",
        QLocale::system().name().split('_').first()).toString();
    int prevIndex = settingsLanguageCombo->findData(currentSavedLang);
    if (prevIndex == -1) prevIndex = 0;

    // Si el usuario seleccionó el mismo idioma que ya estaba guardado, ignorar
    QString newLangCode = settingsLanguageCombo->itemData(index).toString();
    if (newLangCode == currentSavedLang)
        return;

    int r = QMessageBox::question(
        this, tr("Restart required"),
        tr("The language will change to '%1'.\nDo you want to restart the application now "
           "to apply the changes?")
            .arg(settingsLanguageCombo->currentText()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);

    if (r == QMessageBox::Yes) {
        settings.setValue("language", newLangCode);
        settings.sync();
        QString program = QCoreApplication::applicationFilePath();
        QStringList arguments = QCoreApplication::arguments();
        QStringList args = arguments.mid(1);
        QProcess::startDetached(program, args);
        QApplication::quit();
    } else {
        // Revertir el combo al idioma guardado sin disparar de nuevo esta señal
        settingsLanguageCombo->blockSignals(true);
        settingsLanguageCombo->setCurrentIndex(prevIndex);
        settingsLanguageCombo->blockSignals(false);
    }
}

// ──────────────────────────────────────────────
// Settings Page
// ──────────────────────────────────────────────

QWidget *LauncherWindow::createSettingsPage() {
    // Defaults - Vibrant pink/purple theme
    const QString DEF_ACCENT    = "#8da079";
    const QString DEF_BG        = "#050605";
    const QString DEF_PANEL     = "#0f100e";
    const QString DEF_HOVER     = "#262824";
    const QString DEF_BTNHOVER  = "#40423e";
    const QString DEF_TEXTMUTED = "#a6a8a4";
    const QString DEF_TEXT      = "#ffffff";

    QSettings cfg;
    QString accent    = cfg.value("theme/accent",    DEF_ACCENT).toString();
    QString bg        = cfg.value("theme/bg",        DEF_BG).toString();
    QString panel     = cfg.value("theme/panel",     DEF_PANEL).toString();
    QString hover     = cfg.value("theme/hover",     DEF_HOVER).toString();
    QString btnHover  = cfg.value("theme/btnHover",  DEF_BTNHOVER).toString();
    QString textMuted = cfg.value("theme/textMuted", DEF_TEXTMUTED).toString();
    QString textColor = cfg.value("theme/text",      DEF_TEXT).toString();

    auto *page = new QWidget();
    auto *outerLayout = new QVBoxLayout(page);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    auto *content = new QWidget();
    auto *layout  = new QVBoxLayout(content);
    layout->setContentsMargins(40, 30, 40, 30);
    layout->setSpacing(24);

    // ── Título ──
    auto *titleLabel = new QLabel(tr("Settings"));
    titleLabel->setObjectName("VersionName");
    titleLabel->setAlignment(Qt::AlignLeft);
    layout->addWidget(titleLabel);

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    // SECCIÓN: Idioma / Language
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    auto *langSection = new QLabel(tr("Language"));
    langSection->setStyleSheet(QString("font-size: 16px; font-weight: bold; color: %1;").arg(textMuted));
    layout->addWidget(langSection);

    auto *langSeparator = new QFrame();
    langSeparator->setFrameShape(QFrame::HLine);
    langSeparator->setStyleSheet(QString("color: %1;").arg(hover));
    layout->addWidget(langSeparator);

    {
        auto *langRow = new QHBoxLayout();
        auto *langLabel = new QLabel(tr("Interface language:"));
        langLabel->setStyleSheet("font-size: 16px;");
        langLabel->setMinimumWidth(180);

        settingsLanguageCombo = new QComboBox();
        settingsLanguageCombo->setFixedWidth(180);
        // Explicit styles for AppImage compatibility
        settingsLanguageCombo->setStyleSheet(
            QString(
                "QComboBox {"
                "    background-color: %1;"
                "    color: %2;"
                "    border: 1px solid %3;"
                "    border-radius: 0px;"
                "    padding: 4px 8px;"
                "    font-size: 14px;"
                "}"
                "QComboBox:hover {"
                "    background-color: %4;"
                "    border-color: %3;"
                "}"
                "QComboBox::drop-down {"
                "    border: none;"
                "    width: 20px;"
                "}"
                "QComboBox::down-arrow {"
                "    image: none;"
                "    border-left: 5px solid transparent;"
                "    border-right: 5px solid transparent;"
                "    border-top: 6px solid %5;"
                "    margin-right: 8px;"
                "}"
                "QComboBox QAbstractItemView {"
                "    background-color: %1;"
                "    color: %2;"
                "    border: 1px solid %3;"
                "    selection-background-color: %4;"
                "    selection-color: %2;"
                "    outline: none;"
                "    padding: 4px;"
                "}"
                "QComboBox QAbstractItemView::item {"
                "    min-height: 30px;"
                "    padding: 4px 8px;"
                "}"
                "QComboBox QAbstractItemView::item:hover {"
                "    background-color: %4;"
                "}"
                "QComboBox QAbstractItemView::item:selected {"
                "    background-color: %4;"
                "    color: %2;"
                "}"
            ).arg(panel, textColor, hover, btnHover, textMuted)
        );

        // Available languages (explicit list for AppImage compatibility)
        // Format: { language code, native name }
        const QStringList availableLanguages = {
            "es",     // Español (always available)
            "pt_BR",  // Português (Brasil) (always available)
            "en",     // English
            "ca",     // Català
            "uk"      // Українська
        };

        // Add default languages
        settingsLanguageCombo->addItem("Español", "es");
        settingsLanguageCombo->addItem("Português (Brasil)", "pt_BR");

        // Add other available languages
        for (const QString &code : availableLanguages) {
            if (code == "es" || code == "pt_BR")
                continue;
            // Check if translation file exists
            if (!QFile::exists(":/i18n/trinity_" + code + ".qm"))
                continue;
            QLocale loc(code);
            QString nativeName = loc.nativeLanguageName();
            if (!nativeName.isEmpty())
                nativeName[0] = nativeName[0].toUpper();
            else
                nativeName = code;
            settingsLanguageCombo->addItem(nativeName, code);
        }

        QSettings settings;
        QString systemLang = QLocale::system().name().split('_').first();
        if (!QFile::exists(":/i18n/trinity_" + systemLang + ".qm") && systemLang != "es")
            systemLang = "es";
        QString currentLang = settings.value("language", systemLang).toString();
        int langIdx = settingsLanguageCombo->findData(currentLang);
        if (langIdx != -1)
            settingsLanguageCombo->setCurrentIndex(langIdx);

        connect(settingsLanguageCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &LauncherWindow::onLanguageChanged);

        langRow->addWidget(langLabel);
        langRow->addWidget(settingsLanguageCombo);
        langRow->addStretch();
        layout->addLayout(langRow);
    }

    layout->addSpacing(12);

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    // SECCIÓN: Colores del tema
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    auto *colorSection = new QLabel(tr("UI Colors"));
    colorSection->setStyleSheet(QString("font-size: 16px; font-weight: bold; color: %1;").arg(textMuted));
    layout->addWidget(colorSection);

    auto *colorsSeparator = new QFrame();
    colorsSeparator->setFrameShape(QFrame::HLine);
    colorsSeparator->setStyleSheet(QString("color: %1;").arg(hover));
    layout->addWidget(colorsSeparator);

    // Helper to create a color-picker row
    struct ColorRow {
        QString label;
        QString *value;
        QString settingKey;
    };

    auto *accentVal    = new QString(accent);
    auto *bgVal        = new QString(bg);
    auto *panelVal     = new QString(panel);
    auto *hoverVal     = new QString(hover);
    auto *btnHoverVal  = new QString(btnHover);
    auto *textMutedVal = new QString(textMuted);
    auto *textVal      = new QString(textColor);

    auto makeColorRow = [&](const QString &labelText, QString *colorRef,
                            const QString &settingKey) {
        auto *row = new QHBoxLayout();
        auto *lbl = new QLabel(labelText);
        lbl->setStyleSheet("font-size: 16px;");
        lbl->setMinimumWidth(180);

        auto *preview = new QPushButton();
        preview->setFixedSize(36, 36);
        preview->setStyleSheet(
            QString("background-color: %1; border-radius: 0px; border: 2px solid %2;")
                .arg(*colorRef, hover));
        preview->setCursor(Qt::PointingHandCursor);
        preview->setToolTip(tr("Click to change color"));

        auto *hexLabel = new QLabel(*colorRef);
        hexLabel->setStyleSheet(QString("font-size: 16px; color: %1; font-family: monospace;").arg(textMuted));
        hexLabel->setMinimumWidth(80);

        connect(preview, &QPushButton::clicked, this,
                [this, preview, hexLabel, colorRef,
                 accentVal, bgVal, panelVal, hoverVal, btnHoverVal, textMutedVal, textVal]() {
                    QColor initial(*colorRef);
                    QColor chosen = QColorDialog::getColor(initial, this, tr("Select Color"));
                    if (!chosen.isValid()) return;
                    *colorRef = chosen.name();
                    preview->setStyleSheet(
                        QString("background-color: %1; border: 1px solid %2;")
                            .arg(*colorRef, *hoverVal));
                    hexLabel->setText(*colorRef);
                    applyTheme(*accentVal, *bgVal, *panelVal, *hoverVal, *btnHoverVal, *textMutedVal, *textVal);
                });

        row->addWidget(lbl);
        row->addWidget(preview);
        row->addWidget(hexLabel);
        row->addStretch();
        layout->addLayout(row);
    };

    makeColorRow(tr("Accent color"),        accentVal,    "theme/accent");
    makeColorRow(tr("Background color"),    bgVal,        "theme/bg");
    makeColorRow(tr("Panel color"),         panelVal,     "theme/panel");
    makeColorRow(tr("Hover / border color"),hoverVal,     "theme/hover");
    makeColorRow(tr("Button hover color"),  btnHoverVal,  "theme/btnHover");
    makeColorRow(tr("Muted text color"),    textMutedVal, "theme/textMuted");
    makeColorRow(tr("Text color"),          textVal,      "theme/text");



    // Botón Reset de colores
    auto *resetColorsBtn = new QPushButton(tr("Reset Colors to Default"));
    resetColorsBtn->setObjectName("ActionButton");
    connect(resetColorsBtn, &QPushButton::clicked, this,
            [this, accentVal, bgVal, panelVal, hoverVal, btnHoverVal, textMutedVal, textVal,
             DEF_ACCENT, DEF_BG, DEF_PANEL, DEF_HOVER, DEF_BTNHOVER, DEF_TEXTMUTED, DEF_TEXT]() {
                *accentVal    = DEF_ACCENT;
                *bgVal        = DEF_BG;
                *panelVal     = DEF_PANEL;
                *hoverVal     = DEF_HOVER;
                *btnHoverVal  = DEF_BTNHOVER;
                *textMutedVal = DEF_TEXTMUTED;
                applyTheme(DEF_ACCENT, DEF_BG, DEF_PANEL, DEF_HOVER, DEF_BTNHOVER, DEF_TEXTMUTED, DEF_TEXT);
                QMessageBox::information(this, tr("Settings"),
                    tr("Colors reset to default. Reopen Settings to see the updated previews."));
            });
    auto *resetColRow = new QHBoxLayout();
    resetColRow->addWidget(resetColorsBtn);
    resetColRow->addStretch();
    layout->addLayout(resetColRow);

    layout->addSpacing(12);

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    // Wallpaper / Background
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    auto *wallpaperSection = new QLabel(tr("Wallpaper"));
    wallpaperSection->setStyleSheet(QString("font-size: 16px; font-weight: bold; color: %1;").arg(textMuted));
    layout->addWidget(wallpaperSection);

    auto *wallpaperSep = new QFrame();
    wallpaperSep->setFrameShape(QFrame::HLine);
    wallpaperSep->setStyleSheet(QString("color: %1;").arg(hover));
    layout->addWidget(wallpaperSep);

    {
        auto *wpRow = new QHBoxLayout();

        // Current background preview
        auto *wpPreview = new QLabel();
        wpPreview->setFixedSize(120, 68);
        wpPreview->setAlignment(Qt::AlignCenter);
        wpPreview->setStyleSheet(
            QString("border-radius: 0px; border: 2px solid %1; background: %2;").arg(hover, panel));
        wpPreview->setScaledContents(true);

        // Load currently set background
        QSettings bgCfg;
        QString savedBg = bgCfg.value("background/path", "").toString();
        if (!savedBg.isEmpty() && QFile::exists(savedBg))
            wpPreview->setPixmap(QPixmap(savedBg).scaled(120, 68, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        else
            wpPreview->setPixmap(QPixmap(":/branding/background").scaled(120, 68, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));

        auto *wpInfoLayout = new QVBoxLayout();
        auto *wpPathLabel = new QLabel(savedBg.isEmpty() ? tr("Default background") : QFileInfo(savedBg).fileName());
        wpPathLabel->setStyleSheet(QString("font-size: 16px; color: %1;").arg(textMuted));
        wpPathLabel->setWordWrap(true);
        wpInfoLayout->addWidget(wpPathLabel);

        auto *wpBtnRow = new QHBoxLayout();

        auto *wpChangeBtn = new QPushButton(tr("Change..."));
        wpChangeBtn->setObjectName("ActionButton");
        wpChangeBtn->setCursor(Qt::PointingHandCursor);

        auto *wpResetBtn = new QPushButton(tr("Reset"));
        wpResetBtn->setObjectName("ActionButton");
        wpResetBtn->setCursor(Qt::PointingHandCursor);

        wpBtnRow->addWidget(wpChangeBtn);
        wpBtnRow->addWidget(wpResetBtn);
        wpBtnRow->addStretch();
        wpInfoLayout->addLayout(wpBtnRow);
        wpInfoLayout->addStretch();

        wpRow->addWidget(wpPreview);
        wpRow->addSpacing(16);
        wpRow->addLayout(wpInfoLayout);
        wpRow->addStretch();
        layout->addLayout(wpRow);

        // Change button: pick image file, save path, update preview & home tab
        connect(wpChangeBtn, &QPushButton::clicked, this,
            [this, wpPreview, wpPathLabel]() {
                QString path = QFileDialog::getOpenFileName(
                    this, tr("Select background image"), QDir::homePath(),
                    tr("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All files (*)"));
                if (path.isEmpty()) return;

                QSettings bgCfg;
                bgCfg.setValue("background/path", path);
                bgCfg.sync();

                wpPreview->setPixmap(QPixmap(path).scaled(120, 68, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
                wpPathLabel->setText(QFileInfo(path).fileName());

                // Apply immediately: find the LauncherTab widget and update its style
                QWidget *launcherTab = contentStack->widget(0);
                if (launcherTab) {
                    launcherTab->setStyleSheet(
                        QString("QWidget#LauncherTab {"
                                "  border-image: url(\"%1\") 0 0 0 0 stretch stretch;"
                                "}").arg(path));
                }

                // Auto-generate theme colors from the new wallpaper
                generateThemeFromWallpaper(path);
            });

        // Reset button: clear saved path, revert to built-in background
        connect(wpResetBtn, &QPushButton::clicked, this,
            [this, wpPreview, wpPathLabel]() {
                QSettings bgCfg;
                bgCfg.remove("background/path");
                bgCfg.sync();

                wpPreview->setPixmap(QPixmap(":/branding/background").scaled(120, 68, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
                wpPathLabel->setText(tr("Default background"));

                QWidget *launcherTab = contentStack->widget(0);
                if (launcherTab) {
                    launcherTab->setStyleSheet(
                        "QWidget#LauncherTab {"
                        "  border-image: url(:/branding/background) 0 0 0 0 stretch stretch;"
                        "}");
                }
            });
    }

    layout->addSpacing(12);

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    // SECCIÓN: Iconos del sidebar
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    auto *iconSection = new QLabel(tr("Sidebar Icons"));
    iconSection->setStyleSheet(QString("font-size: 16px; font-weight: bold; color: %1;").arg(textMuted));
    layout->addWidget(iconSection);

    auto *iconSeparator = new QFrame();
    iconSeparator->setFrameShape(QFrame::HLine);
    iconSeparator->setStyleSheet(QString("color: %1;").arg(hover));
    layout->addWidget(iconSeparator);

    auto *iconNote = new QLabel(tr("You can customize the sidebar icons. The app logo is fixed and cannot be changed."));
    iconNote->setWordWrap(true);
    iconNote->setStyleSheet(QString("font-size: 16px; color: %1;").arg(textMuted));
    layout->addWidget(iconNote);

    // Datos de iconos cambiables
    struct IconEntry {
        QString name;        // Nombre legible
        QString settingKey;  // Clave en QSettings
        QString defaultRes;  // Recurso por defecto (:/icons/...)
        QPushButton *btn;    // Botón del sidebar a actualizar
    };

    QList<IconEntry> icons = {
        { tr("Trinity (Home)"),   "icon/trinity",  ":/icons/cube-w",  sidebarTrinityBtn },
        { tr("Content Manager"),  "icon/content",  ":/icons/config",  sidebarContentBtn },
        { tr("Cinnabar (Rust)"),  "icon/cinnabar", ":/icons/rust",    sidebarCinnabarBtn },
        { tr("GDK (Windows)"),    "icon/gdk",      ":/icons/wine",    sidebarGdkBtn     },
        { tr("Discord"),          "icon/discord",  ":/icons/discord", sidebarDiscordBtn },
        { tr("About"),            "icon/about",    ":/icons/heart",   sidebarAboutBtn   },
        { tr("Log"),              "icon/log",      ":/icons/warns",   sidebarLogBtn     },
        { tr("Settings"),         "icon/settings", ":/icons/settings",sidebarSettingsBtn},
    };

    for (const auto &entry : icons) {
        auto *row = new QHBoxLayout();

        // Preview del icono actual
        QSettings icfg;
        QString customPath = icfg.value(entry.settingKey, "").toString();
        QIcon currentIcon = customPath.isEmpty()
            ? QIcon(entry.defaultRes)
            : QIcon(customPath);

        auto *iconPreview = new QLabel();
        iconPreview->setFixedSize(36, 36);
        iconPreview->setPixmap(currentIcon.pixmap(32, 32));
        iconPreview->setStyleSheet(QString("background: %1; border-radius: 0px; padding: 2px;").arg(panel));
        iconPreview->setAlignment(Qt::AlignCenter);

        auto *nameLbl = new QLabel(entry.name);
        nameLbl->setStyleSheet("font-size: 16px;");
        nameLbl->setMinimumWidth(180);

        auto *changeBtn = new QPushButton(tr("Change..."));
        changeBtn->setObjectName("ActionButton");
        changeBtn->setCursor(Qt::PointingHandCursor);

        // Captura por valor para la lambda
        QPushButton *sideBtn = entry.btn;
        QString settingKey   = entry.settingKey;
        QString defaultRes   = entry.defaultRes;

        connect(changeBtn, &QPushButton::clicked, this,
                [this, iconPreview, sideBtn, settingKey]() {
                    QString path = QFileDialog::getOpenFileName(
                        this, tr("Select Icon"), QDir::homePath(),
                        tr("Images (*.png *.svg *.ico *.jpg);;All files (*)"));
                    if (path.isEmpty()) return;

                    // Copiar al directorio de config del usuario
                    QString configDir = QStandardPaths::writableLocation(
                                            QStandardPaths::AppConfigLocation)
                                        + "/icons";
                    QDir().mkpath(configDir);
                    QFileInfo fi(path);
                    QString dest = configDir + "/" + fi.fileName();
                    if (QFile::exists(dest)) QFile::remove(dest);
                    QFile::copy(path, dest);

                    QSettings icfg;
                    icfg.setValue(settingKey, dest);

                    QIcon newIcon(dest);
                    iconPreview->setPixmap(newIcon.pixmap(32, 32));
                    sideBtn->setIcon(newIcon);
                });

        row->addWidget(iconPreview);
        row->addWidget(nameLbl);
        row->addStretch();
        row->addWidget(changeBtn);
        layout->addLayout(row);
    }

    layout->addSpacing(8);

    // Botón Reset de iconos
    auto *resetIconsBtn = new QPushButton(tr("Reset Icons to Default"));
    resetIconsBtn->setObjectName("ActionButton");
    connect(resetIconsBtn, &QPushButton::clicked, this,
            [this, icons]() {
                QSettings icfg;
                for (const auto &entry : icons) {
                    icfg.remove(entry.settingKey);
                    entry.btn->setIcon(QIcon(entry.defaultRes));
                }
                QMessageBox::information(this, tr("Settings"),
                    tr("Icons reset to default. Reopen Settings to see the updated previews."));
            });
    auto *resetIconRow = new QHBoxLayout();
    resetIconRow->addWidget(resetIconsBtn);
    resetIconRow->addStretch();
    layout->addLayout(resetIconRow);

    layout->addStretch();
    scrollArea->setWidget(content);
    outerLayout->addWidget(scrollArea);

    return page;
}

