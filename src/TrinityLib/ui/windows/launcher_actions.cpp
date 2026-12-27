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

void LauncherWindow::onEditConfigClicked() {
    QString selectedVersion = versionCombo->currentText();
    if (selectedVersion.isEmpty()) {
        QMessageBox::warning(this, tr("Warning"),
                             tr("No version selected."));
        return;
    }

    // Read active theme colors (same defaults used at startup)
    QSettings cfg;
    const QString accent    = cfg.value("theme/accent",    "#8da079").toString();
    const QString bg        = cfg.value("theme/bg",        "#050605").toString();
    const QString panel     = cfg.value("theme/panel",     "#0f100e").toString();
    const QString hover     = cfg.value("theme/hover",     "#262824").toString();
    const QString btnHover  = cfg.value("theme/btnHover",  "#40423e").toString();
    const QString textMuted = cfg.value("theme/textMuted", "#a6a8a4").toString();
    const QString text      = cfg.value("theme/text",      "#ffffff").toString();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Environment Parameters — ") + selectedVersion);
    dialog.setFixedWidth(500);

    // Dialog background matches app bg
    dialog.setStyleSheet(QString(
        "QDialog { background-color: %1; }"
        "QLabel  { background: transparent; color: %2; font-size: 13px; }"
        "QPushButton { background-color: %3; border: none; border-radius: 0px; "
        "              padding: 8px 20px; color: %2; font-weight: bold; font-size: 13px; }"
        "QPushButton:hover  { background-color: %4; }"
        "QPushButton:pressed{ background-color: %1; }"
        "QPushButton#OkBtn  { background-color: %5; color: %2; }"
        "QPushButton#OkBtn:hover { background-color: %5; opacity: 0.85; }"
    ).arg(bg, text, hover, btnHover, accent));

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(10);

    // Title label
    QLabel *titleLabel = new QLabel(tr("Environment Variables"));
    titleLabel->setStyleSheet(QString(
        "font-size: 15px; font-weight: bold; color: %1; background: transparent;")
        .arg(text));
    layout->addWidget(titleLabel);

    // Hint label
    QLabel *hintLabel = new QLabel(
        tr("One variable per line, or space-separated. Example:"));
    hintLabel->setStyleSheet(QString(
        "font-size: 12px; color: %1; background: transparent;").arg(textMuted));
    layout->addWidget(hintLabel);

    // Example label (monospace, accent colored)
    QLabel *exampleLabel = new QLabel("DRI_PRIME=1   vblank_mode=0   MESA_LOADER_DRIVER_OVERRIDE=zink");
    exampleLabel->setStyleSheet(QString(
        "font-family: 'Monospace', monospace; font-size: 11px; "
        "color: %1; background: transparent; padding: 2px 0;").arg(accent));
    exampleLabel->setWordWrap(true);
    layout->addWidget(exampleLabel);

    layout->addSpacing(4);

    // Obtain current args
    VersionConfig config(selectedVersion);
    QString currentArgs = config.getLaunchArgs();

    // Styled QTextEdit — visually distinct from the dialog background
    QTextEdit *argsEdit = new QTextEdit();
    argsEdit->setPlainText(currentArgs);
    argsEdit->setPlaceholderText("DRI_PRIME=1\nvblank_mode=0\nMESA_LOADER_DRIVER_OVERRIDE=zink");
    argsEdit->setAcceptRichText(false);
    argsEdit->setFixedHeight(130);
    argsEdit->setStyleSheet(QString(
        "QTextEdit {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: 1px solid %3;"
        "  border-radius: 0px;"
        "  padding: 10px;"
        "  font-family: 'Monospace', monospace;"
        "  font-size: 13px;"
        "  selection-background-color: %4;"
        "}"
        "QTextEdit:focus {"
        "  border: 1.5px solid %4;"
        "}"
        "QScrollBar:vertical {"
        "  background: %1; width: 6px; border-radius: 0px;"
        "}"
        "QScrollBar::handle:vertical {"
        "  background: %3; border-radius: 0px;"
        "}"
    ).arg(panel, text, hover, accent));
    layout->addWidget(argsEdit);

    layout->addSpacing(6);

    // Button row
    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);
    auto *cancelBtn = new QPushButton(tr("Cancel"));
    auto *okBtn     = new QPushButton(tr("Save"));
    okBtn->setObjectName("OkBtn");
    okBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setCursor(Qt::PointingHandCursor);
    btnRow->addStretch();
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(okBtn);
    layout->addLayout(btnRow);

    dialog.adjustSize();

    connect(okBtn, &QPushButton::clicked, &dialog, [&]() {
        QString newArgs = argsEdit->toPlainText().trimmed();
        config.setLaunchArgs(newArgs);

        VersionManager vm;
        QString errorMsg;
        if (!vm.editVersion(selectedVersion, newArgs, errorMsg)) {
            QMessageBox::critical(&dialog, "Error",
                                  tr("Could not save configuration:\n") + errorMsg);
        } else {
            dialog.accept();
        }
    });
    connect(cancelBtn, &QPushButton::clicked, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        statusLabel->setText(QString(tr("Configuration of %1 updated."))
                                 .arg(selectedVersion));
    }
}


void LauncherWindow::onExportClicked() {
    QString selectedVersion = versionCombo->currentText();
    if (selectedVersion.isEmpty()) {
        QMessageBox::warning(this, tr("Warning"),
                              tr("No version selected."));
        return;
    }

    exporter->exportVersion(selectedVersion);
}

void LauncherWindow::onDeleteClicked() {
    QString selectedVersion = versionCombo->currentText();
    if (selectedVersion.isEmpty()) {
        QMessageBox::warning(this, tr("Warning"),
                              tr("No version selected."));
        return;
    }

    int r = QMessageBox::warning(
        this, tr("Warning"),
        QString(tr("Are you sure you want to delete version '%1'?\nThis action "
                   "cannot be undone.")
                    .arg(selectedVersion)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (r == QMessageBox::No)
        return;

    // Eliminar versión
    VersionManager vm;
    QString errorMsg;
    if (!vm.deleteVersion(selectedVersion, errorMsg)) {
        QMessageBox::critical(this, tr("Error"),
                              tr("Could not delete version:\n") +
                                  errorMsg);
        return;
    }

    QMessageBox::information(this, tr("Success"),
                             tr("Version deleted successfully."));
    loadInstalledVersions(); // Recargar lista
    statusLabel->setText(
        QString(tr("Version %1 deleted.")).arg(selectedVersion));
}

bool LauncherWindow::copyDirectory(const QString &srcPath,
                                   const QString &dstPath) {
    QDir srcDir(srcPath);
    if (!srcDir.exists())
        return false;
    if (!QDir().mkpath(dstPath))
        return false;

    for (const QFileInfo &info : srcDir.entryInfoList(QDir::Dirs | QDir::Files |
                                                      QDir::NoDotAndDotDot)) {
        QString srcItem = srcPath + "/" + info.fileName();
        QString dstItem = dstPath + "/" + info.fileName();

        if (info.isDir()) {
            if (!copyDirectory(srcItem, dstItem))
                return false;
        } else {
            if (!QFile::copy(srcItem, dstItem))
                return false;
        }
    }
    return true;
}

void LauncherWindow::selectVersion(const QString &version) {
    if (versionCombo)
        versionCombo->setCurrentText(version);
}

void LauncherWindow::onImportClicked() { exporter->importVersion(); }

void LauncherWindow::createDesktopShortcut() {
    QString selectedVersion = versionCombo->currentText();
    if (selectedVersion.isEmpty()) {
        QMessageBox::warning(this, tr("Warning"),
                             tr("No version selected."));
        return;
    }

    // Obtener la ruta de la versión
    VersionManager vm;
    QString versionPath = vm.getVersionPath(selectedVersion);

    if (!vm.isVersionValid(selectedVersion)) {
        QMessageBox::critical(
            this, "Error",
            QString(tr("Version '%1' is not valid or complete."))
                .arg(selectedVersion));
        return;
    }

    // Ruta de la carpeta Downloads (segura para Flatpak)
    QString downloadsDir =
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QString shortcutPath =
        downloadsDir + "/Minecraft " + selectedVersion + ".desktop";

    // Verificar si ya existe
    if (QFile::exists(shortcutPath)) {
        int r = QMessageBox::question(
            this, tr("Confirm"),
            QString(
                tr("A shortcut for '%1' already exists.\nReplace it?"))
                .arg(selectedVersion),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;
    }

    // Determine the mcpelauncher data directory
    QString mcpelauncherDataDir = VersionManager::getDataRoot();

    // Check if the version has /lib/x86 folder (32-bit version)
    QString libX86Path = versionPath + "/lib/x86";
    bool isX86Version = QFileInfo::exists(libX86Path);
    QString clientBaseName = isX86Version ? "mcpelauncher-client86" : "mcpelauncher-client";

    // Construir el comando para el .desktop
    QString execCmd;
#ifdef Q_OS_LINUX
    if (VersionManager::isFlatpak()) {
        execCmd = "flatpak run --command=" + clientBaseName + " "
                  "com.trench.trinity.launcher -dg \"" +
                  versionPath + "\" -dd \"" + mcpelauncherDataDir + "\"";
    } else {
        execCmd = clientBaseName + " -dg \"" + versionPath
                  + "\" -dd \"" + mcpelauncherDataDir + "\"";
    }
#else
    execCmd = clientBaseName + " -dg \"" + versionPath
              + "\" -dd \"" + mcpelauncherDataDir + "\"";
#endif

    // Usar un icono genérico de juego
    QString iconIdentifier =
        "applications-games"; // O puedes probar con "minecraft"

    // Crear contenido del archivo .desktop
    QString desktopContent =
        QString("[Desktop Entry]\n"
                "Type=Application\n"
                "Name=Minecraft %1\n" // %1 es el nombre de la versión
                "Exec=%2\n"           // %2 es el comando exec
                "Icon=%3\n" // %3 es el identificador del icono genérico
                "Terminal=false\n"
                "Categories=Game;\n"
                "Comment=Jugar a Minecraft %1 desde Trinity Launcher\n"
                "StartupNotify=true\n")
            .arg(selectedVersion, execCmd, iconIdentifier);

    QFile desktopFile(shortcutPath);
    if (!desktopFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(
            this, "Error",
            tr("No se pudo crear el archivo de acceso directo en:\n") +
                shortcutPath);
        return;
    }

    QTextStream out(&desktopFile);
    out << desktopContent;
    desktopFile.close();

    // Mensaje de éxito
    QMessageBox::information(
        this, tr("Success"),
        QString(tr("Shortcut created in Downloads folder: %1")
                    .arg(shortcutPath)));
}

