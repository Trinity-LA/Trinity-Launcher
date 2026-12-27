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

void TrinitoWindow::loadPacks(const QString &packType,
                              QListWidget *listWidget) {
    listWidget->clear(); // Clear current list

    QString baseDataDir = VersionManager::getDataRoot() + "/games/com.mojang";
    QString packDirPath = baseDataDir + "/" + packType;

    QDir packDir(packDirPath);
    if (!packDir.exists()) {
        // QMessageBox::information(this, "Info", "No " +
        // packType + " found.");
        return; // Exit if the folder doesn't exist
    }

    QStringList entries =
        packDir.entryList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot);

    for (const QString &entry : entries) {
        QFileInfo info(packDirPath + "/" + entry);
        bool isEnabled = true;

        // Check if it is disabled (renamed)
        if (entry.endsWith(".disabled")) {
            isEnabled = false;
        }

        // Create list item
        QListWidgetItem *item = new QListWidgetItem();
        item->setCheckState(isEnabled ? Qt::Checked : Qt::Unchecked);
        item->setText(entry); // Show original name or with .disabled

        listWidget->addItem(item);
    }

    // Connect the itemChanged signal of the QListWidget to detect changes in the checkboxes
    connect(listWidget, &QListWidget::itemChanged, this,
            [=](QListWidgetItem *changedItem) {
                // Get the current state of the checkbox
                Qt::CheckState state = changedItem->checkState();
                bool newState = (state == Qt::Checked);

                // Get the pack name
                QString packName = changedItem->text();

                // Call togglePack to rename
                togglePack(packType, packName, newState);

                // Optional: Update the displayed name if state changes
                QString newName = packName;
                if (newState) {
                    // If enabled and the name ends in .disabled, remove it
                    if (packName.endsWith(".disabled")) {
                        newName = packName.chopped(9); // .disabled.length() = 9
                    }
                } else {
                    // If disabled and the name doesn't end in .disabled, add it
                    if (!packName.endsWith(".disabled")) {
                        newName = packName + ".disabled";
                    }
                }
                // Update the item text (this could trigger another itemChanged if not handled carefully)
                // Compare newName with the current text before changing it to avoid loops
                if (changedItem->text() != newName) {
                    changedItem->setText(newName);
                }
            });
}

void TrinitoWindow::togglePack(const QString &packType, const QString &packName,
                               bool enable) {
    QString baseDataDir = VersionManager::getDataRoot() + "/games/com.mojang";
    QString packDirPath = baseDataDir + "/" + packType;

    QString oldPath = packDirPath + "/" + packName;
    QString newPath = oldPath;

    if (enable) {
        // Enable: decompress the .disabled file
        if (packName.endsWith(".disabled")) {
            // The newPath is the original name (without .disabled)
            newPath = oldPath.chopped(9); // Removes ".disabled" (length 9)

            // Command: tar -xzf <compressed_file> -C <destination_directory>
            QProcess process;
            process.start("tar", {"-xzf", oldPath, "-C", packDirPath});
            process.waitForFinished(-1);

            if (process.exitCode() == 0) {
                // Delete the .disabled file after decompressing
                QFile::remove(oldPath);
                // QMessageBox::information(this, "Success", QString("Pack '%1'
                // enabled.").arg(packName));
            } else {
                QString err = process.readAllStandardError();
                QMessageBox::critical(
                    this, "Error",
                    QString("Could not enable the pack '%1'.\nError while "
                            "decompressing:\n%2")
                        .arg(packName)
                        .arg(err.isEmpty() ? "Unknown Error." : err));
                return;
            }
        }
        // If it doesn't end in .disabled, do nothing (it's already enabled)
    } else {
        // Disable: compress to .disabled
        if (!packName.endsWith(".disabled")) {
            // The newPath is the original name + .disabled
            newPath = oldPath + ".disabled";

            // Command: tar -czf <output_file> -C <parent_directory>
            // <folder_or_file_name> Example: tar -czf
            // pack1.mcpack.disabled.tar.gz -C /container/path pack1.mcpack
            QFileInfo fileInfo(oldPath);
            QString parentDir =
                fileInfo.absolutePath(); // Parent directory of the pack
            QString baseName =
                fileInfo.fileName(); // Name of the pack (file or folder)

            QProcess process;
            process.start("tar", {"-czf", newPath, "-C", parentDir, baseName});
            process.waitForFinished(-1);

            if (process.exitCode() == 0) {
                // Delete the original file/folder after compressing
                if (QDir(oldPath).exists()) {
                    QDir(oldPath).removeRecursively();
                } else {
                    QFile::remove(oldPath);
                }
                // QMessageBox::information(this, "Success", QString("Pack '%1'
                // disabled.").arg(packName));
            } else {
                QString err = process.readAllStandardError();
                QMessageBox::critical(
                    this, "Error",
                    QString("Could not disable the pack '%1'.\nError while "
                            "compressing:\n%2")
                        .arg(packName)
                        .arg(err.isEmpty() ? "Unknown Error." : err));
                return;
            }
        }
        // If it already ends in .disabled, do nothing (already disabled)
    }

    // Optional: Update the packs list in the UI if you are on the
    // corresponding tab. For example, if you are on the "Manage Mods" tab:
    // if (currentTab == "Manage Mods") {
    //     loadPacks("behavior_packs", modsList);
    // }
    // Or just show a general success message here if you prefer not to constantly reload.
}

// ... rest of the code (createPackTab, createDevTab, createWorldTab,
// installItem) ...

QWidget *TrinitoWindow::createPackTab(const QString &targetSubdir,
                                      const QString &labelText) {
    auto *widget = new QWidget();
    auto *layout = new QVBoxLayout(widget);

    // Title
    QLabel *titleLabel = new QLabel(labelText);
    titleLabel->setObjectName("Title");
    layout->addWidget(titleLabel);

    // Installation section
    QLabel *installLabel = new QLabel(tr("Install new ") + labelText + ":");
    layout->addWidget(installLabel);

    auto *installButton = new QPushButton(tr("Select file..."));
    layout->addWidget(installButton);

    connect(installButton, &QPushButton::clicked, this, [=, this]() {
        QString path = QFileDialog::getOpenFileName(
            this, tr("Select pack"), QDir::homePath(),
            tr("Archivos compatibles (*.zip *.mcpack);;Todos los archivos "
               "(*)"));
        if (!path.isEmpty()) {
            installItem(path, targetSubdir);
        }
    });

    layout->addSpacing(15);

    // Management section
    QLabel *manageLabel =
        new QLabel(tr("Manage ") + labelText + tr(" installed:"));
    layout->addWidget(manageLabel);

    QListWidget *listWidget = new QListWidget();
    layout->addWidget(listWidget);

    // Assign the list to the corresponding member variable to use it in loadPacks
    if (QListWidget **slot = packListSlot(targetSubdir))
        *slot = listWidget;

    // Load packs when showing the tab
    loadPacks(targetSubdir, listWidget);

    // Button to reload the list
    QPushButton *refreshButton = new QPushButton(tr("Refresh List"));
    connect(refreshButton, &QPushButton::clicked, this,
            [=]() { loadPacks(targetSubdir, listWidget); });
    layout->addWidget(refreshButton);

    // Button to delete selected
    QPushButton *deleteButton = new QPushButton(tr("Delete Selected"));
    connect(deleteButton, &QPushButton::clicked, this, [=]() {
        if (listWidget->selectedItems().isEmpty()) {
            QMessageBox::warning(this, tr("Warning"),
                                 tr("No element selected."));
            return;
        }

        QString selectedEntry = listWidget->selectedItems().first()->text();
        int r = QMessageBox::warning(
            this, tr("Warning"),
            QString(tr("Are you sure you want to delete '%1'?\n"
"This action " "cannot be undone."))
                .arg(selectedEntry),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;

        // Delete the file/folder
        QString baseDataDir = VersionManager::getDataRoot() + "/games/com.mojang";
        QString fullPath =
            baseDataDir + "/" + targetSubdir + "/" + selectedEntry;

        QFileInfo info(fullPath);
        bool success = false;
        if (info.isDir()) {
            success = QDir(fullPath).removeRecursively();
        } else {
            success = QFile::remove(fullPath);
        }

        if (success) {
            QMessageBox::information(
                this, tr("Success"),
                QString(tr("'%1' deleted successfully."))
                    .arg(selectedEntry));
            // Reload the list
            loadPacks(targetSubdir, listWidget);
        } else {
            QMessageBox::critical(
                this, "Error",
                QString("No se pudo eliminar '%1'.").arg(selectedEntry));
        }
    });
    layout->addWidget(deleteButton);

    return widget;
}

QWidget *TrinitoWindow::createDevTab() {
    auto *widget = new QWidget();
    auto *layout = new QVBoxLayout(widget);

    // Title
    QLabel *titleLabel = new QLabel(tr("Development Packs"));
    titleLabel->setObjectName("Title");
    layout->addWidget(titleLabel);

    // Horizontal container for the two installation buttons
    auto *buttonLayout = new QHBoxLayout();

    // Button for Development Behavior Pack
    auto *behButton =
        new QPushButton(tr("Add Development Behavior Pack (file)..."));
    connect(behButton, &QPushButton::clicked, this, [=, this]() {
        QString path = QFileDialog::getOpenFileName(
            this, tr("Add Development Behavior Pack"), QDir::homePath(),
            tr("Archivos compatibles (*.zip *.mcpack);;Todos los archivos "
               "(*)"));
        if (!path.isEmpty()) {
            installItem(path, "development_behavior_packs");
        }
    });
    buttonLayout->addWidget(behButton);

    // Button for Development Resource Pack
    auto *resButton =
        new QPushButton(tr("Add Development Resource Pack (file)..."));
    connect(resButton, &QPushButton::clicked, this, [=]() {
        QString path = QFileDialog::getOpenFileName(
            this, tr("Add Development Resource Pack"), QDir::homePath(),
            tr("Archivos compatibles (*.zip *.mcpack);;Todos los archivos "
               "(*)"));
        if (!path.isEmpty()) {
            installItem(path, "development_resource_packs");
        }
    });
    buttonLayout->addWidget(resButton);

    layout->addLayout(buttonLayout);

    layout->addSpacing(15);

    // Management section
    QLabel *manageLabel = new QLabel(tr("Manage Development Packs:"));
    // Uses default label color
    layout->addWidget(manageLabel);

    // Create a container for the two lists
    auto *devLayout = new QHBoxLayout();

    // List of Development Behavior Packs
    auto *behListWidget = new QListWidget();
    devLayout->addWidget(behListWidget);
    // Assign to member variable if you need to reload it
    // Not necessary if not reloading here, but for consistency:
    // developmentBehaviorList = behListWidget;

    // List of Development Resource Packs
    auto *resListWidget = new QListWidget();
    devLayout->addWidget(resListWidget);
    // developmentResourceList = resListWidget;

    layout->addLayout(devLayout);

    // Load packs when showing the tab
    loadPacks("development_behavior_packs", behListWidget);
    loadPacks("development_resource_packs", resListWidget);

    // Button to reload the list
    QPushButton *refreshButton = new QPushButton(tr("Refresh Lists"));
    connect(refreshButton, &QPushButton::clicked, this, [=, this]() {
        loadPacks("development_behavior_packs", behListWidget);
        loadPacks("development_resource_packs", resListWidget);
    });
    layout->addWidget(refreshButton);

    // Horizontal container for the two delete buttons
    auto *deleteLayout = new QHBoxLayout();

    // Button to delete a selected pack in the Behavior Packs list
    QPushButton *deleteBehButton =
        new QPushButton(tr("Delete Selected Behavior Pack"));
    connect(deleteBehButton, &QPushButton::clicked, this, [=]() {
        if (behListWidget->selectedItems().isEmpty()) {
            QMessageBox::warning(
                this, tr("Warning"),
                tr("No Behavior Pack selected."));
            return;
        }

        QString selectedEntry = behListWidget->selectedItems().first()->text();
        int r = QMessageBox::warning(
            this, tr("Warning"),
            QString(tr("Are you sure you want to delete Behavior Pack '%1'?\n"
"This " "action cannot be undone."))
                .arg(selectedEntry),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;

        // Eliminar el archivo/carpeta
        QString baseDataDir = VersionManager::getDataRoot() + "/games/com.mojang";
        QString fullPath =
            baseDataDir + "/development_behavior_packs/" + selectedEntry;

        QFileInfo info(fullPath);
        bool success = false;
        if (info.isDir()) {
            success = QDir(fullPath).removeRecursively();
        } else {
            success = QFile::remove(fullPath);
        }

        if (success) {
            QMessageBox::information(
                this, tr("Success"),
                QString(tr("'%1' deleted successfully.")).arg(selectedEntry));
            // Reload the list
            loadPacks("development_behavior_packs", behListWidget);
        } else {
            QMessageBox::critical(
                this, tr("Error"),
                QString(tr("Could not delete '%1'.")).arg(selectedEntry));
        }
    });
    deleteLayout->addWidget(deleteBehButton);

    // Button to delete a selected pack in the Resource Packs list
    QPushButton *deleteResButton =
        new QPushButton(tr("Delete Selected Resource Pack"));
    connect(deleteResButton, &QPushButton::clicked, this, [=]() {
        if (resListWidget->selectedItems().isEmpty()) {
            QMessageBox::warning(
                this, tr("Warning"),
                tr("No Resource Pack selected."));
            return;
        }

        QString selectedEntry = resListWidget->selectedItems().first()->text();
        int r = QMessageBox::warning(
            this, tr("Warning"),
            QString(tr("Are you sure you want to delete Resource Pack '%1'?\n"
"This " "action cannot be undone."))
                .arg(selectedEntry),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;

        // Eliminar el archivo/carpeta
        QString baseDataDir = VersionManager::getDataRoot() + "/games/com.mojang";
        QString fullPath =
            baseDataDir + "/development_resource_packs/" + selectedEntry;

        QFileInfo info(fullPath);
        bool success = false;
        if (info.isDir()) {
            success = QDir(fullPath).removeRecursively();
        } else {
            success = QFile::remove(fullPath);
        }

        if (success) {
            QMessageBox::information(
                this, tr("Success"),
                QString(tr("'%1' deleted successfully.")).arg(selectedEntry));
            // Reload the list
            loadPacks("development_resource_packs", resListWidget);
        } else {
            QMessageBox::critical(
                this, tr("Error"),
                QString(tr("Could not delete Resource Pack '%1'.")).arg(selectedEntry));
        }
    });
    deleteLayout->addWidget(deleteResButton);

    layout->addLayout(deleteLayout);

    return widget;
}

QWidget *TrinitoWindow::createWorldTab() {
    auto *widget = new QWidget();
    auto *layout = new QVBoxLayout(widget);

    // Title
    QLabel *titleLabel = new QLabel(tr("Saved Worlds"));
    titleLabel->setObjectName("Title");
    layout->addWidget(titleLabel);

    // Button to select world folder
    auto *button = new QPushButton(tr("Add world folder..."));
    layout->addWidget(button);

    connect(button, &QPushButton::clicked, this, [=, this]() {
        QString path = QFileDialog::getExistingDirectory(
            this, tr("Select world folder"), QDir::homePath());
        if (!path.isEmpty()) {
            installItem(path, "minecraftWorlds");
        }
    });

    layout->addSpacing(15);

    // Management section
    QLabel *manageLabel = new QLabel(tr("Manage Worlds:"));
    // Uses default label color
    layout->addWidget(manageLabel);

    QListWidget *listWidget = new QListWidget();
    layout->addWidget(listWidget);

    // Assign to member variable
    mapsList = listWidget;

    // Load worlds when showing the tab
    loadPacks("minecraftWorlds", listWidget);

    // Button to reload the list
    QPushButton *refreshButton = new QPushButton(tr("Refresh List"));
    connect(refreshButton, &QPushButton::clicked, this,
            [=]() { loadPacks("minecraftWorlds", listWidget); });
    layout->addWidget(refreshButton);

    // Button to delete a selected world
    QPushButton *deleteButton =
        new QPushButton(tr("Delete Selected World"));
    connect(deleteButton, &QPushButton::clicked, this, [=]() {
        if (listWidget->selectedItems().isEmpty()) {
            QMessageBox::warning(this, tr("Warning"),
                                 tr("No world selected."));
            return;
        }

        QString selectedWorld = listWidget->selectedItems().first()->text();
        int r = QMessageBox::warning(
            this, tr("Warning"),
            QString(tr("Are you sure you want to delete world '%1'?\n"
"This action " "cannot be undone."))
                .arg(selectedWorld),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;

        // Delete the world
        QString baseDataDir = VersionManager::getDataRoot() + "/games/com.mojang";
        QString worldPath = baseDataDir + "/minecraftWorlds/" + selectedWorld;

        if (QDir(worldPath).removeRecursively()) {
            QMessageBox::information(this, tr("Success"),
                                     tr("World deleted successfully."));
            // Update the list
            loadPacks("minecraftWorlds", listWidget);
        } else {
            QMessageBox::critical(this, "Error",
                                  "Could not delete the world.");
        }
    });
    layout->addWidget(deleteButton);

    return widget;
}

void TrinitoWindow::installItem(const QString &sourcePath,
                                const QString &targetSubdir) {
    PackInstaller installer;

    if (installer.itemExists(sourcePath, targetSubdir)) {
        int r = QMessageBox::warning(
            this, tr("Warning"),
            QString(tr("An item named:\n%1\nalready exists.\n\nReplace it?"))
                .arg(installer.getTargetName(sourcePath)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::No)
            return;
    }

    QString errorMsg;
    // We pass true for forceOverwrite because we already asked the user if it
    // existed. If it didn't exist, forceOverwrite=true is fine (it just
    // copies). Wait, my PackInstaller logic: if exists and !force, return
    // error. If exists and force, delete and copy. So passing true is correct
    // here after user confirmation.

    if (installer.installItem(sourcePath, targetSubdir, true, errorMsg)) {
        QMessageBox::information(
            this, tr("Success"),
            QString(tr("%1 installed successfully in:\n%2"))
                .arg(installer.getTargetName(sourcePath))
                .arg(targetSubdir));
    } else {
        QMessageBox::critical(this, "Error",
                              tr("Installation failed:\n") + errorMsg);
    }
}

// --- NEW FUNCTIONS FOR SHADERS/MODS ---

// Helper function to get shaders directory
