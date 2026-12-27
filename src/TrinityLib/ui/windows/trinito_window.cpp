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

TrinitoWindow::TrinitoWindow(QWidget *parent, LauncherWindow *launcher)
    : QWidget(parent), m_launcher(launcher) {
    setWindowTitle(tr("Android — Content Manager for Bedrock"));
    resize(820, 500);

    auto *layout = new QVBoxLayout(this);

    QTabWidget *tabs = new QTabWidget();
    layout->addWidget(tabs);

    // First tab: Instances
    tabs->addTab(createInstancesTab(), tr("Instances"));

    // Installation tabs (as before)
    tabs->addTab(createPackTab("behavior_packs", tr("Behavior Pack (mods)")),
                 tr("Mods"));
    tabs->addTab(createPackTab("resource_packs", tr("Resource Pack")),
                 tr("Textures"));
    tabs->addTab(createDevTab(), tr("Development"));
    tabs->addTab(createWorldTab(), tr("Worlds"));
    // Add the new Shaders/Libs tab
    tabs->addTab(createShadersModsTab(), tr("Shaders/Libs"));
    // Data directory tab
    tabs->addTab(createDirectoryTab(), tr("Directory"));
    // Support / compatibility tab
    tabs->addTab(createSupportTab(), tr("Fixes"));
}

QListWidget **TrinitoWindow::packListSlot(const QString &packType) {
    struct Entry {
        const char *type;
        QListWidget *TrinitoWindow::*member;
    };
    static const Entry entries[] = {
        {"behavior_packs", &TrinitoWindow::modsList},
        {"resource_packs", &TrinitoWindow::resourcesList},
        {"minecraftWorlds", &TrinitoWindow::mapsList},
    };
    for (const Entry &entry : entries) {
        if (packType == QLatin1String(entry.type))
            return &(this->*entry.member);
    }
    return nullptr;
}

