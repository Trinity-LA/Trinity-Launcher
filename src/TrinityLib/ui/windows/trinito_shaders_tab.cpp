#include "TrinityLib/ui/windows/trinito_window.hpp"
#include "TrinityLib/ui/windows/launcher_window.hpp"
#include "TrinityLib/core/pack_installer.hpp"
#include "TrinityLib/core/version_manager.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTabWidget>
#include <QVBoxLayout>

#include <QProgressDialog>
#include <QHBoxLayout>
#include <QRadioButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QUrl>
#include <QtConcurrent/QtConcurrent>

QString TrinitoWindow::getShadersDir() {
    return VersionManager::getDataRoot() + "/shaders";
}

QWidget *TrinitoWindow::createShadersModsTab() {
    auto *widget = new QWidget();
    auto *outerLayout = new QVBoxLayout(widget);
    outerLayout->setContentsMargins(12, 12, 12, 12);
    outerLayout->setSpacing(0);

    // Horizontal split: left = Shaders (50%), right = Libs (50%)
    auto *mainSplitLayout = new QHBoxLayout();
    mainSplitLayout->setSpacing(16);

    // ── LEFT: Shaders Section ─────────────────────────────────────────────
    auto *shadersSection = new QWidget();
    shadersSection->setObjectName("ContextPanel");
    auto *shadersLayout = new QVBoxLayout(shadersSection);
    shadersLayout->setContentsMargins(12, 12, 12, 12);
    shadersLayout->setSpacing(8);

    auto *shadersTitle = new QLabel(tr("Installed Shaders"));
    shadersTitle->setObjectName("Title");
    shadersLayout->addWidget(shadersTitle);

    auto *shadersSep = new QFrame();
    shadersSep->setFrameShape(QFrame::HLine);
    shadersSep->setObjectName("Divider");
    shadersLayout->addWidget(shadersSep);

    shadersList = new QListWidget();
    shadersLayout->addWidget(shadersList, 1); // stretch=1 → take available space

    // Shader buttons in column
    installShaderpackButton  = new QPushButton(tr("Install Shaderpack..."));
    installShaderpackButton->setObjectName("ActionButton");
    installShaderpackButton->setCursor(Qt::PointingHandCursor);
    installShaderpackButton->setMinimumHeight(36);

    removeShaderpackButton   = new QPushButton(tr("Delete all Shaders"));
    removeShaderpackButton->setCursor(Qt::PointingHandCursor);
    removeShaderpackButton->setMinimumHeight(36);

    refreshShaderListButton  = new QPushButton(tr("Refresh List"));
    refreshShaderListButton->setCursor(Qt::PointingHandCursor);
    refreshShaderListButton->setMinimumHeight(32);

    shadersLayout->addWidget(installShaderpackButton);
    shadersLayout->addWidget(removeShaderpackButton);
    shadersLayout->addWidget(refreshShaderListButton);

    mainSplitLayout->addWidget(shadersSection, 1); // 50%

    // ── RIGHT: Libs Section ───────────────────────────────────────────────
    auto *libsSection = new QWidget();
    libsSection->setObjectName("ContextPanel");
    auto *libsLayout = new QVBoxLayout(libsSection);
    libsLayout->setContentsMargins(12, 12, 12, 12);
    libsLayout->setSpacing(8);

    auto *libsTitle = new QLabel(tr("Manage Libs"));
    libsTitle->setObjectName("Title");
    libsLayout->addWidget(libsTitle);

    auto *libsSep = new QFrame();
    libsSep->setFrameShape(QFrame::HLine);
    libsSep->setObjectName("Divider");
    libsLayout->addWidget(libsSep);

    // Available Libs
    auto *availableLibsLabel = new QLabel(tr("Available libs:"));
    availableLibsLabel->setStyleSheet("font-size: 16px; background: transparent;");
    libsLayout->addWidget(availableLibsLabel);

    availableModsList = new QListWidget();
    libsLayout->addWidget(availableModsList, 1);

    downloadModButton = new QPushButton(tr("Download Selected Lib"));
    downloadModButton->setObjectName("ActionButton");
    downloadModButton->setCursor(Qt::PointingHandCursor);
    downloadModButton->setMinimumHeight(36);
    libsLayout->addWidget(downloadModButton);

    libsLayout->addSpacing(8);

    // Installed Libs
    auto *installedLibsLabel = new QLabel(tr("Installed libs (✓ = active):"));
    installedLibsLabel->setStyleSheet("font-size: 16px; background: transparent;");
    libsLayout->addWidget(installedLibsLabel);

    installedModsList = new QListWidget();
    libsLayout->addWidget(installedModsList, 1);

    removeInstalledModButton = new QPushButton(tr("Delete Selected Lib"));
    removeInstalledModButton->setCursor(Qt::PointingHandCursor);
    removeInstalledModButton->setMinimumHeight(36);
    libsLayout->addWidget(removeInstalledModButton);

    mainSplitLayout->addWidget(libsSection, 1); // 50%

    outerLayout->addLayout(mainSplitLayout);

    // Connect signals
    connect(installShaderpackButton,  &QPushButton::clicked, this,
            &TrinitoWindow::onInstallShaderpackClicked);
    connect(removeShaderpackButton,   &QPushButton::clicked, this,
            &TrinitoWindow::onRemoveShaderpackClicked);
    connect(refreshShaderListButton,  &QPushButton::clicked, this,
            &TrinitoWindow::onRefreshShaderListClicked);
    connect(downloadModButton,        &QPushButton::clicked, this,
            &TrinitoWindow::onDownloadModClicked);
    connect(removeInstalledModButton, &QPushButton::clicked, this,
            &TrinitoWindow::onRemoveInstalledModClicked);

    // Initialize data
    populateInstalledShaders();
    populateAvailableMods();
    populateInstalledMods();

    return widget;
}

void TrinitoWindow::populateInstalledShaders() {
    QString shadersDir = getShadersDir(); // Detect correct folder
    QDir dir(shadersDir);

    shadersList->clear();

    if (!dir.exists()) {
        shadersList->addItem("(0 shaders)");
        return;
    }

    QFileInfoList files =
        dir.entryInfoList(QStringList() << "*.material.bin", QDir::Files);
    for (const QFileInfo &file : files) {
        shadersList->addItem(file.fileName());
    }
}
// this part it use https://github.com/minecraft-linux/mcpelauncher-moddb
// content under license MIT credits to creators
void TrinitoWindow::populateAvailableMods() {
    // Libs without any that contains "arm" in the name
    QStringList availableMods = {
        "libmcpelaunchershadersmod.so",
        "libmcpelauncherdcblock.so",
        "libmcpelauncherlegacyx86_64.so",
        "libmcpelaunchernhc.so",
        "libmcpelauncherstrafesprintfix.so",
        "libmcpelauncherzoom.so",
        "libfullbright.so"
    };

    availableModsList->clear();

    for (const QString &mod : availableMods) {
        availableModsList->addItem(mod);
    }
}

void TrinitoWindow::populateInstalledMods() {
    QString modsDir = VersionManager::getDataRoot() + "/mods";
    QDir dir(modsDir);

    // Disconnect to avoid triggering while we fill the list
    installedModsList->blockSignals(true);
    installedModsList->clear();

    if (!dir.exists()) {
        auto *placeholder = new QListWidgetItem(tr("(0 libs installed)"));
        placeholder->setFlags(placeholder->flags() & ~Qt::ItemIsEnabled);
        installedModsList->addItem(placeholder);
        installedModsList->blockSignals(false);
        return;
    }

    QFileInfoList files = dir.entryInfoList(
        QStringList() << "*.so" << "*.so.disabled", QDir::Files);

    for (const QFileInfo &file : files) {
        bool enabled = !file.fileName().endsWith(".disabled");
        auto *item = new QListWidgetItem(file.fileName());
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);
        installedModsList->addItem(item);
    }

    installedModsList->blockSignals(false);

    // Connect the checkbox toggle (rename on disk)
    // Disconnect first if it was already connected to avoid duplicate connections
    disconnect(installedModsList, &QListWidget::itemChanged, nullptr, nullptr);
    connect(installedModsList, &QListWidget::itemChanged, this,
            [this, modsDir](QListWidgetItem *changedItem) {
        bool enable = (changedItem->checkState() == Qt::Checked);
        QString name = changedItem->text();
        QString oldPath = modsDir + "/" + name;
        QString newPath;

        if (enable && name.endsWith(".disabled")) {
            newPath = modsDir + "/" + name.chopped(9); // removes ".disabled"
        } else if (!enable && !name.endsWith(".disabled")) {
            newPath = modsDir + "/" + name + ".disabled";
        } else {
            return; // no change needed
        }

        if (QFile::rename(oldPath, newPath)) {
            // Update the item text without re-triggering signals
            installedModsList->blockSignals(true);
            changedItem->setText(QFileInfo(newPath).fileName());
            installedModsList->blockSignals(false);
        } else {
            // Revert the checkbox if rename failed
            installedModsList->blockSignals(true);
            changedItem->setCheckState(enable ? Qt::Unchecked : Qt::Checked);
            installedModsList->blockSignals(false);
            QMessageBox::critical(this, tr("Error"),
                tr("Could not change lib state: ") + name);
        }
    });
}

void TrinitoWindow::onInstallShaderpackClicked() {
    QFileDialog dialog(this);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setNameFilter("Minecraft Shaderpacks (*.mcpack)");
    dialog.setDirectory(QDir::homePath());

    if (dialog.exec()) {
        QString filePath = dialog.selectedFiles().first();

        if (filePath.isEmpty())
            return;

        QString shadersDir = getShadersDir(); // Detect correct folder
        QDir().mkpath(shadersDir);

        QString tempDirPath =
            QDir::tempPath() + "/shaderpack_extract_" +
            QString::number(QRandomGenerator::global()->bounded(INT_MAX));
        QDir().mkpath(tempDirPath);

        // Extract .mcpack with unzip
        QProcess process;
        process.start("unzip", QStringList()
                                   << filePath << "-d" << tempDirPath);
        process.waitForFinished();

        if (process.exitCode() != 0) {
            QMessageBox::critical(this, "Error",
                                  tr("Could not extract .mcpack file."));
            QDir(tempDirPath).removeRecursively(); // Limpiar
            return;
        }

        // Buscar recursivamente todos los .material.bin en la estructura
        QDirIterator it(tempDirPath, QStringList() << "*.material.bin",
                        QDir::Files, QDirIterator::Subdirectories);
        QStringList materialBins;

        while (it.hasNext()) {
            materialBins << it.next();
        }

        // Copiar cada .material.bin a la carpeta de shaders
        for (const QString &srcPath : materialBins) {
            QFileInfo fileInfo(srcPath);
            QString fileName = fileInfo.fileName();
            QString dstPath = shadersDir + "/" + fileName;

            // Si el archivo ya existe, no lo copiamos (o lo sobrescribimos)
            if (QFile::exists(dstPath)) {
                QFile::remove(dstPath);
            }

            QProcess process;
            process.start("cp", QStringList() << srcPath << dstPath);
            process.waitForFinished();

            if (process.exitCode() != 0) {
                // Verificar si el archivo se creó de todas formas
                if (!QFile::exists(dstPath)) {
                    QMessageBox::warning(
                        this, tr("Warning"),
                        tr("Could not copy ") + fileName + " (output: " +
                            QString::number(process.exitCode()) + ")");
                }
                // Si existe, ignoramos el error
            }
        }

        // Limpiar directorio temporal
        QDir(tempDirPath).removeRecursively();

        QMessageBox::information(this, tr("Success"),
                                 tr("Shaderpack installed successfully."));
        populateInstalledShaders(); // Actualizar lista
    }
}

void TrinitoWindow::onRemoveShaderpackClicked() {
    QString shadersDir = getShadersDir();
    QDir dir(shadersDir);

    if (!dir.exists()) {
        QMessageBox::information(this, tr("Info"),
                                 tr("No shaders installed."));
        return;
    }

    QFileInfoList files = dir.entryInfoList(
        QStringList() << "*.material.bin", QDir::Files);

    if (files.isEmpty()) {
        QMessageBox::information(this, tr("Info"),
                                 tr("No shaders installed."));
        return;
    }

    int r = QMessageBox::warning(
        this, tr("Confirm"),
        tr("Are you sure you want to delete ALL installed shaders (%1 files)?\n"
           "This action cannot be undone.").arg(files.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (r == QMessageBox::No)
        return;

    int removed = 0, failed = 0;
    for (const QFileInfo &fi : files) {
        if (QFile::remove(fi.absoluteFilePath()))
            ++removed;
        else
            ++failed;
    }

    if (failed == 0) {
        QMessageBox::information(this, tr("Success"),
            tr("%1 shader(s) deleted successfully.").arg(removed));
    } else {
        QMessageBox::warning(this, tr("Warning"),
            tr("%1 shader(s) deleted. %2 could not be deleted.").arg(removed).arg(failed));
    }
    populateInstalledShaders();
}

void TrinitoWindow::onRefreshShaderListClicked() { populateInstalledShaders(); }

void TrinitoWindow::onDownloadModClicked() {
    if (availableModsList->selectedItems().isEmpty()) {
        QMessageBox::warning(
            this, tr("Warning"),
            tr("Please select a lib to download."));
        return;
    }

    QString selected = availableModsList->selectedItems().first()->text();
    // Asegúrate de que la URL sea correcta
    QString url =
        "https://huggingface.co/datasets/coffeesweet/mods-mcpe/resolve/main/" +
        selected;

    QString modsDir = VersionManager::getDataRoot() + "/mods";
    QDir().mkpath(modsDir);

    QString destination = modsDir + "/" + selected;

    // Crear diálogo de progreso indeterminado
    QProgressDialog progress(tr("Downloading ") + selected, tr("Cancel"), 0,
                             0, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.show();

    // Descargar en hilo secundario
    QFuture<void> future = QtConcurrent::run([=]() {
        QProcess process;
        process.start("curl", QStringList()
                                  << "-L" << url << "-o" << destination);
        process.waitForFinished(-1);
    });

    // Esperar a que termine sin congelar la interfaz
    while (!future.isFinished()) {
        QCoreApplication::processEvents(); // Actualizar la interfaz
        QThread::msleep(100);              // Pausa breve
    }

    // Verificar si el archivo se descargó
    if (!QFile::exists(destination)) {
        QMessageBox::critical(this, "Error",
                              tr("Could not download the lib."));
        return;
    }

    progress.close();
    QMessageBox::information(this, tr("Success"),
                             tr("Lib installed successfully."));
    populateInstalledMods();
}

void TrinitoWindow::onRemoveInstalledModClicked() {
    if (installedModsList->selectedItems().isEmpty()) {
        QMessageBox::warning(this, tr("Warning"),
                             tr("Please select a lib to delete."));
        return;
    }

    QString selected = installedModsList->selectedItems().first()->text();
    QString modsDir = VersionManager::getDataRoot() + "/mods";
    QString filePath = modsDir + "/" + selected;

    QFile file(filePath);
    if (file.exists() && file.remove()) {
        QMessageBox::information(this, tr("Deleted"),
                                 selected + tr(" has been deleted."));
        populateInstalledMods();
    } else {
        QMessageBox::critical(this, "Error",
                              tr("Could not delete ") + selected);
    }
}

// ──────────────────────────────────────────────
// Tab: Directory
// ──────────────────────────────────────────────

