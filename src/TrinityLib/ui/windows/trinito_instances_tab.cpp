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

static QString shortenGpuName(const QString &name) {
    QString n = name;
    n.remove(QRegularExpression("\\s*\\(rev\\s*\\d+\\)$"));
    n.replace(QRegularExpression("^Advanced Micro Devices, Inc\\.\\s*\\[AMD/ATI\\]\\s*"), "AMD ");
    n.replace(QRegularExpression("^NVIDIA Corporation\\s*"), "NVIDIA ");
    n.replace(QRegularExpression("^Intel Corporation\\s*"), "Intel ");
    n = n.trimmed();
    if (n.length() > 42)
        n = n.left(39).trimmed() + "…";
    return n;
}

// Detect the installed GPUs via lspci and return [integrated, discrete] names
// (empty strings when unknown or lspci is not available).
static QStringList detectGpuNames() {
    QStringList result{"", ""};

    // Inside Flatpak, read the PCI devices from the host via flatpak-spawn.
    const bool inFlatpak = VersionManager::isFlatpak();
    QStringList args;
    if (inFlatpak)
        args << "--host" << "lspci";

    QProcess proc;
    proc.start(inFlatpak ? "flatpak-spawn" : "lspci", args);
    if (!proc.waitForStarted(1000))
        return result;
    proc.waitForFinished(3000);
    const QStringList lines =
        QString::fromLocal8Bit(proc.readAllStandardOutput())
            .split('\n', Qt::SkipEmptyParts);

    for (const QString &line : lines) {
        if (!line.contains("VGA") && !line.contains("3D controller"))
            continue;
        const int colon = line.indexOf(':');
        const QString name =
            colon >= 0 ? line.mid(colon + 1).trimmed() : line.trimmed();
        if (name.isEmpty())
            continue;
        if (name.contains("Intel", Qt::CaseInsensitive)) {
            if (result[0].isEmpty())
                result[0] = shortenGpuName(name);
        } else {
            if (result[1].isEmpty())
                result[1] = shortenGpuName(name);
        }
    }
    return result;
}

QWidget *TrinitoWindow::createInstancesTab() {
    auto *widget = new QWidget();
    auto *outerLayout = new QVBoxLayout(widget);
    outerLayout->setContentsMargins(16, 12, 16, 12);
    outerLayout->setSpacing(8);

    // ── Shared column header row (same height, same visual level) ─────────
    auto *headerRow = new QHBoxLayout();
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->setSpacing(16);

    QLabel *listLabel = new QLabel(tr("Installed versions:"));
    listLabel->setStyleSheet("font-size: 16px; background: transparent;");
    headerRow->addWidget(listLabel, 3);

    QLabel *actionsLabel = new QLabel(tr("Actions"));
    actionsLabel->setStyleSheet("font-size: 16px; background: transparent;");
    headerRow->addWidget(actionsLabel, 2);

    outerLayout->addLayout(headerRow);

    // ── Thin separator below headers ──────────────────────────────────────
    auto *sep = new QFrame();
    sep->setFrameShape(QFrame::HLine);
    sep->setObjectName("Divider");
    outerLayout->addWidget(sep);

    // ── Split: [version list] | [action panel] ────────────────────────────
    auto *splitLayout = new QHBoxLayout();
    splitLayout->setSpacing(16);

    // LEFT: installed versions
    auto *leftWidget = new QWidget();
    auto *leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(6);

    auto *versionsList = new QListWidget();
    versionsList->setIconSize(QSize(20, 20));
    // ListWidget style handled by applyTheme global stylesheet

    // Refresh function for instances list
    auto refreshInstancesList = [this, versionsList]() {
        versionsList->clear();
        if (m_launcher) {
            VersionManager vm;
            for (const QString &v : vm.getInstalledVersions()) {
                auto *item = new QListWidgetItem(QIcon(":/icons/cube"), v);
                item->setSizeHint(QSize(0, 44));
                versionsList->addItem(item);

                QWidget* rowWidget = new QWidget(versionsList);
                rowWidget->setStyleSheet("background: transparent;");
                auto* rowLayout = new QHBoxLayout(rowWidget);
                rowLayout->setContentsMargins(0, 0, 8, 0);
                rowLayout->addStretch();

                auto* delBtn = new QPushButton();
                delBtn->setIcon(QIcon(":/icons/trash"));
                delBtn->setIconSize(QSize(14, 14));
                delBtn->setFixedSize(20, 20);
                delBtn->setCursor(Qt::PointingHandCursor);
                delBtn->setStyleSheet("QPushButton { border: none; background: transparent; }");

                rowLayout->addWidget(delBtn);
                versionsList->setItemWidget(item, rowWidget);

                connect(delBtn, &QPushButton::clicked, this, [this, v, versionsList, item]() {
                    VersionManager vm;
                    QString errorMsg;
                    if (!vm.deleteVersion(v, errorMsg)) {
                        QMessageBox::critical(this, tr("Error"), tr("Could not delete version:\n") + errorMsg);
                    } else {
                        delete versionsList->takeItem(versionsList->row(item));
                        if (m_launcher) {
                            m_launcher->loadInstalledVersions();
                        }
                    }
                });
            }
        }
    };

    // Populate from VersionManager
    if (m_launcher) {
        refreshInstancesList();
        if (versionsList->count() > 0)
            versionsList->setCurrentRow(0);
    }
    leftLayout->addWidget(versionsList);

    splitLayout->addWidget(leftWidget, 3); // takes 3/5 of space

    // RIGHT: action buttons panel
    auto *rightWidget = new QWidget();
    rightWidget->setObjectName("ContextPanel");
    auto *rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(16, 8, 16, 16);
    rightLayout->setSpacing(10);

    // Helper: makes a full-width button with tooltip
    auto makeBtn = [&](const QString &label, const QString &tip) -> QPushButton* {
        auto *btn = new QPushButton(label);
        btn->setObjectName("ActionButton");
        btn->setMinimumHeight(40);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        btn->setEnabled(false); // enabled when a version is selected below
        rightLayout->addWidget(btn);
        return btn;
    };

    auto *shortcutBtn = makeBtn(tr("Create shortcut"),
        tr("Creates a .desktop shortcut in Downloads for the selected version."));
    auto *envBtn      = makeBtn(tr("Environment Parameters"),
        tr("Edit launch arguments and environment variables."));
    auto *extractBtn  = makeBtn(tr("Extract APK/TMC..."),
        tr("Extract an installed Minecraft APK/TMC package."));
    extractBtn->setEnabled(m_launcher != nullptr);

    // Mini section separator: Backups group
    auto *backupsSep = new QFrame();
    backupsSep->setFrameShape(QFrame::HLine);
    backupsSep->setObjectName("Divider");
    rightLayout->addWidget(backupsSep);

    auto *backupsTitle = new QLabel(tr("Backups"));
    backupsTitle->setStyleSheet(
        QString("font-size: 13px; font-weight: bold; color: %1; "
                "background: transparent;")
            .arg(QSettings().value("theme/textMuted", "#a6a8a4").toString()));
    rightLayout->addWidget(backupsTitle);

    auto *importBtn   = makeBtn(tr("Import"),
        tr("Import a previously exported version archive."));
    auto *exportBtn   = makeBtn(tr("Export"),
        tr("Export the selected version as an archive."));

    auto *gpuLabel = new QLabel(tr("GPU for this version:"));
    gpuLabel->setStyleSheet(QString(
        "font-size: 12px; color: %1; background: transparent;").arg(
            QSettings().value("theme/textMuted", "#a6a8a4").toString()));
    rightLayout->addWidget(gpuLabel);

    auto *gpuCombo = new QComboBox();
    gpuCombo->setCursor(Qt::PointingHandCursor);
    gpuCombo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    gpuCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    gpuCombo->setMinimumContentsLength(26);
    const QStringList gpuNames = detectGpuNames();
    gpuCombo->addItem(tr("Default"), "auto");
    gpuCombo->addItem(
        gpuNames[0].isEmpty()
            ? tr("iGPU : GPU integrada")
            : tr("iGPU : ") + gpuNames[0],
        "igpu");
    gpuCombo->addItem(
        gpuNames[1].isEmpty()
            ? tr("dGPU : GPU dedicada")
            : tr("dGPU : ") + gpuNames[1],
        "dgpu");
    gpuCombo->setEnabled(false);
    rightLayout->addWidget(gpuCombo);

    rightLayout->addStretch();
    splitLayout->addWidget(rightWidget, 2); // takes 2/5 of space

    outerLayout->addLayout(splitLayout);

    // ── Wire buttons only when launcher available ──────────────────────────
    if (m_launcher) {
        connect(m_launcher, &LauncherWindow::versionsChanged, this, [this, versionsList, refreshInstancesList]() {
            const QString selectedVersion =
                m_launcher->versionCombo ? m_launcher->versionCombo->currentText()
                                         : QString();
            refreshInstancesList();
            if (versionsList->count() > 0) {
                const QList<QListWidgetItem *> matches =
                    versionsList->findItems(selectedVersion, Qt::MatchExactly);
                versionsList->setCurrentRow(matches.isEmpty()
                                                ? 0
                                                : versionsList->row(matches.first()));
            }
        });

        connect(shortcutBtn, &QPushButton::clicked, m_launcher, &LauncherWindow::createDesktopShortcut);
        connect(envBtn,      &QPushButton::clicked, m_launcher, &LauncherWindow::onEditConfigClicked);
        connect(extractBtn,  &QPushButton::clicked, m_launcher, &LauncherWindow::showExtractDialog);
        connect(importBtn,   &QPushButton::clicked, m_launcher, &LauncherWindow::onImportClicked);
        connect(exportBtn,   &QPushButton::clicked, m_launcher, &LauncherWindow::onExportClicked);

        // Enable/disable action buttons based on list selection,
        // and sync selection back to the launcher's versionCombo.
        connect(versionsList, &QListWidget::currentTextChanged, m_launcher,
            [this, shortcutBtn, envBtn, exportBtn, gpuCombo](const QString &version) {
                bool valid = !version.isEmpty();
                shortcutBtn->setEnabled(valid);
                envBtn->setEnabled(valid);
                exportBtn->setEnabled(valid);
                gpuCombo->setEnabled(valid);
                if (valid) {
                    const QString choice =
                        QSettings().value("gpu/choice/" + version, "auto").toString();
                    const int idx = gpuCombo->findData(choice);
                    const QSignalBlocker blocker(gpuCombo);
                    gpuCombo->setCurrentIndex(idx >= 0 ? idx : 0);
                }
                // Sync the launcher's version combo to match
                if (m_launcher)
                    m_launcher->versionCombo->setCurrentText(version);
            });

        // Persist the GPU choice for the selected version
        connect(gpuCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this, gpuCombo, versionsList](int index) {
                const QString version = versionsList->currentItem()
                                             ? versionsList->currentItem()->text()
                                             : QString();
                if (version.isEmpty())
                    return;
                QSettings s;
                s.setValue("gpu/choice/" + version,
                           gpuCombo->itemData(index).toString());
            });

        // Import doesn't depend on a selected version
        importBtn->setEnabled(true);

        // Enable buttons for initial selection if any
        refreshInstancesList();
        if (versionsList->count() > 0) {
            shortcutBtn->setEnabled(true);
            envBtn->setEnabled(true);
            exportBtn->setEnabled(true);
            gpuCombo->setEnabled(true);
            QListWidgetItem *cur = versionsList->currentItem();
            if (cur) {
                const QString choice = QSettings().value(
                    "gpu/choice/" + cur->text(), "auto")
                                           .toString();
                const int idx = gpuCombo->findData(choice);
                gpuCombo->setCurrentIndex(idx >= 0 ? idx : 0);
            }
        }
    }

    return widget;
}



QWidget *TrinitoWindow::createManageTab(const QString &packType,
                                        const QString &displayName) {
    auto *widget = new QWidget();
    auto *layout = new QVBoxLayout(widget);

    QLabel *label = new QLabel(tr("List of installed %1:").arg(displayName));
    layout->addWidget(label);

    QListWidget *listWidget = new QListWidget();
    layout->addWidget(listWidget);

    // Assign the list to the corresponding member variable to use it in loadPacks
    if (QListWidget **slot = packListSlot(packType))
        *slot = listWidget;

    // Load packs when showing the tab (optional, or upon construction)
    loadPacks(packType, listWidget);

    // Button to reload the list
    QPushButton *refreshButton = new QPushButton(tr("Refresh List"));
    connect(refreshButton, &QPushButton::clicked, this,
            [=]() { loadPacks(packType, listWidget); });
    layout->addWidget(refreshButton);

    return widget;
}

