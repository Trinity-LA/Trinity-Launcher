#include "TrinityLib/ui/windows/gdk_tab.hpp"
#include "TrinityLib/core/gdk_manager.hpp"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShowEvent>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>

GdkTab::GdkTab(QWidget *parent) : QWidget(parent) {
    m_manager = new GdkManager(this);

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outerLayout->addWidget(scroll);

    auto *content = new QWidget();
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(12);
    scroll->setWidget(content);

    const QString textMuted =
        QSettings().value("theme/textMuted", "#a6a8a4").toString();

    auto *title = new QLabel(tr("GDK (Windows)"));
    title->setObjectName("VersionName");
    layout->addWidget(title);

    auto *note = new QLabel(
        tr("Runs the official Minecraft Bedrock GDK build for Windows through "
           "Wine/Proton using BedrockOnLinux. It is independent from the "
           "Android and Cinnabar engines."));
    note->setWordWrap(true);
    note->setStyleSheet(QString("font-size: 13px; color: %1; "
                                "background: transparent;")
                            .arg(textMuted));
    layout->addWidget(note);

    auto *separator = new QFrame();
    separator->setFrameShape(QFrame::HLine);
    layout->addWidget(separator);

    auto *card = new QWidget();
    card->setObjectName("ContextPanel");
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 12, 16, 12);
    cardLayout->setSpacing(8);

    auto *cardTitle = new QLabel(tr("Engine status"));
    cardTitle->setStyleSheet(
        QString("font-size: 16px; font-weight: bold; color: %1; "
                "background: transparent;")
            .arg(textMuted));
    cardLayout->addWidget(cardTitle);

    m_engineStateLabel = new QLabel(tr("Not installed"));
    m_engineStateLabel->setObjectName("VersionName");
    cardLayout->addWidget(m_engineStateLabel);

    m_latestLabel = new QLabel(tr("Latest release: not checked"));
    m_latestLabel->setObjectName("VersionType");
    cardLayout->addWidget(m_latestLabel);

    m_dataPathLabel = new QLabel();
    m_dataPathLabel->setWordWrap(true);
    m_dataPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_dataPathLabel->setObjectName("VersionType");
    cardLayout->addWidget(m_dataPathLabel);

    m_winePrefixLabel = new QLabel();
    m_winePrefixLabel->setWordWrap(true);
    m_winePrefixLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_winePrefixLabel->setObjectName("VersionType");
    cardLayout->addWidget(m_winePrefixLabel);

    layout->addWidget(card);

    m_progress = new QProgressBar();
    m_progress->setTextVisible(true);
    m_progress->setVisible(false);
    layout->addWidget(m_progress);

    m_speedLabel = new QLabel();
    m_speedLabel->setObjectName("VersionType");
    m_speedLabel->setVisible(false);
    layout->addWidget(m_speedLabel);

    m_statusLabel = new QLabel(tr("Ready"));
    m_statusLabel->setObjectName("VersionType");
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);

    auto *buttonsRow = new QHBoxLayout();
    buttonsRow->setSpacing(10);
    m_openButton = new QPushButton(tr("Open BedrockOnLinux (GDK)"));
    m_openButton->setObjectName("ActionButton");
    m_openButton->setCursor(Qt::PointingHandCursor);
    m_openButton->setMinimumHeight(46);
    m_openButton->setStyleSheet(
        "QPushButton#ActionButton { font-size: 15px; font-weight: bold; "
        "letter-spacing: 1px; }");
    m_updateButton = new QPushButton(tr("Check updates / Reinstall"));
    m_updateButton->setCursor(Qt::PointingHandCursor);
    m_updateButton->setMinimumHeight(36);
    m_dataFolderButton = new QPushButton(tr("Open GDK data folder"));
    m_dataFolderButton->setCursor(Qt::PointingHandCursor);
    m_dataFolderButton->setMinimumHeight(36);
    buttonsRow->addWidget(m_openButton, 1);
    buttonsRow->addWidget(m_updateButton);
    buttonsRow->addWidget(m_dataFolderButton);
    layout->addLayout(buttonsRow);

    m_consoleToggle = new QPushButton(tr("Show console"));
    m_consoleToggle->setCheckable(true);
    m_consoleToggle->setCursor(Qt::PointingHandCursor);
    layout->addWidget(m_consoleToggle);

    m_console = new QTextEdit();
    m_console->setReadOnly(true);
    m_console->setLineWrapMode(QTextEdit::NoWrap);
    m_console->setFont(QFont("Monospace", 10));
    m_console->setMinimumHeight(180);
    m_console->setVisible(false);
    m_console->document()->setMaximumBlockCount(4000);
    layout->addWidget(m_console);

    layout->addStretch();

    connect(m_openButton, &QPushButton::clicked, this, &GdkTab::onOpenClicked);
    connect(m_updateButton, &QPushButton::clicked, this,
            &GdkTab::onUpdateClicked);
    connect(m_dataFolderButton, &QPushButton::clicked, this,
            &GdkTab::onOpenDataFolder);
    connect(m_consoleToggle, &QPushButton::toggled, this, [this](bool checked) {
        m_console->setVisible(checked);
        m_consoleToggle->setText(checked ? tr("Hide console")
                                         : tr("Show console"));
    });

    connect(m_manager, &GdkManager::statusMessage, this,
            [this](const QString &message) {
                m_statusLabel->setText(message);
            });
    connect(m_manager, &GdkManager::latestFound, this,
            [this](const QString &tag) {
                m_latestLabel->setText(tr("Latest release: %1").arg(tag));
            });
    connect(m_manager, &GdkManager::installProgress, this,
            [this](qint64 received, qint64 total, qint64 speed) {
                if (total <= 0) {
                    m_progress->setRange(0, 0);
                    m_speedLabel->setVisible(false);
                    return;
                }
                m_progress->setVisible(true);
                m_speedLabel->setVisible(true);
                m_progress->setRange(0, 100);
                m_progress->setValue(
                    static_cast<int>((received * 100) / total));
                m_speedLabel->setText(
                    tr("%1 of %2 MB — %3")
                        .arg(received / (1024 * 1024))
                        .arg(total / (1024 * 1024))
                        .arg(formatSpeed(speed)));
            });
    connect(m_manager, &GdkManager::installFinished, this,
            &GdkTab::onInstallFinished);
    connect(m_manager, &GdkManager::gameOutput, this,
            &GdkTab::onGameOutput);
    connect(m_manager, &GdkManager::gameFinished, this,
            [this](int exitCode, QProcess::ExitStatus) {
                m_running = false;
                setBusy(false);
                m_statusLabel->setText(
                    tr("BedrockOnLinux exited with code %1.").arg(exitCode));
                updateControls();
                refreshState();
            });
    connect(m_manager, &GdkManager::gameError, this,
            [this](const QString &message) {
                m_running = false;
                setBusy(false);
                m_statusLabel->setText(message);
                appendConsole(message + "\n");
                updateControls();
            });

    setBusy(false);
    refreshState();
}

GdkTab::~GdkTab() = default;

void GdkTab::requestOpen() {
    onOpenClicked();
}

void GdkTab::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (m_releaseChecked)
        return;
    m_releaseChecked = true;
    m_manager->queryLatest();
}

void GdkTab::onOpenClicked() {
    if (m_busy || m_running)
        return;

    if (!m_manager->isInstalled() || !m_manager->isExtracted()) {
        m_openAfterInstall = true;
        setBusy(true);
        m_progress->setVisible(true);
        m_progress->setRange(0, 0);
        m_speedLabel->setVisible(false);
        m_manager->installRelease(false);
        return;
    }

    m_consoleToggle->setChecked(true);
    m_manager->open();
    m_running = true;
    m_statusLabel->setText(tr("Starting BedrockOnLinux..."));
    updateControls();
}

void GdkTab::onUpdateClicked() {
    if (m_busy || m_running)
        return;
    m_openAfterInstall = false;
    setBusy(true);
    m_progress->setVisible(true);
    m_progress->setRange(0, 0);
    m_speedLabel->setVisible(false);
    m_manager->installRelease(true);
}

void GdkTab::onOpenDataFolder() {
    QDir().mkpath(GdkManager::bolHome());
    m_statusLabel->setText(tr("Opening GDK data folder..."));
    QDesktopServices::openUrl(
        QUrl::fromLocalFile(GdkManager::bolHome()));
}

void GdkTab::onInstallFinished(bool success, const QString &message) {
    setBusy(false);
    m_progress->setVisible(false);
    m_speedLabel->setVisible(false);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_statusLabel->setText(message);
    refreshState();

    if (success && m_openAfterInstall) {
        m_openAfterInstall = false;
        onOpenClicked();
    } else if (!success) {
        m_openAfterInstall = false;
    }
}

void GdkTab::onGameOutput(const QString &text) {
    appendConsole(text);
}

void GdkTab::appendConsole(const QString &text) {
    if (text.isEmpty())
        return;
    m_console->moveCursor(QTextCursor::End);
    m_console->insertPlainText(text);
    m_console->moveCursor(QTextCursor::End);
}

void GdkTab::setBusy(bool busy) {
    m_busy = busy;
    updateControls();
}

void GdkTab::updateControls() {
    const bool canAct = !m_busy && !m_running;
    m_openButton->setEnabled(canAct);
    m_updateButton->setEnabled(canAct);
    m_dataFolderButton->setEnabled(!m_busy);
    m_openButton->setText(m_running
                              ? tr("Running...")
                              : tr("Open BedrockOnLinux (GDK)"));
}

void GdkTab::refreshState() {
    const QString version = m_manager->installedVersion();
    if (!m_manager->isInstalled()) {
        m_engineStateLabel->setText(tr("Not installed"));
    } else if (!m_manager->isExtracted()) {
        m_engineStateLabel->setText(
            tr("Downloaded: %1 (pending extraction)")
                .arg(version.isEmpty() ? tr("unknown") : version));
    } else {
        m_engineStateLabel->setText(
            tr("Installed: %1")
                .arg(version.isEmpty() ? tr("unknown") : version));
    }

    m_dataPathLabel->setText(
        tr("GDK data: %1").arg(GdkManager::bolHome()));
    m_winePrefixLabel->setText(
        tr("Wine prefix: %1").arg(GdkManager::winePrefixPath()));
    updateControls();
}

QString GdkTab::formatSpeed(qint64 bytesPerSecond) {
    const double bytes = static_cast<double>(bytesPerSecond);
    if (bytes >= 1024.0 * 1024.0 * 1024.0)
        return QStringLiteral("%1 GB/s").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 1);
    if (bytes >= 1024.0 * 1024.0)
        return QStringLiteral("%1 MB/s").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
    if (bytes >= 1024.0)
        return QStringLiteral("%1 KB/s").arg(bytes / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 B/s").arg(bytesPerSecond);
}
