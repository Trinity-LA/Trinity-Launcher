#include "TrinityLib/ui/windows/cinnabar_tab.hpp"
#include "TrinityLib/core/cinnabar_manager.hpp"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShowEvent>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

CinnabarTab::CinnabarTab(QWidget *parent) : QWidget(parent) {
    m_manager = new CinnabarManager(this);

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
    const QString accent =
        QSettings().value("theme/accent", "#8da079").toString();

    auto *title = new QLabel(tr("Cinnabar (Rust)"));
    title->setObjectName("VersionName");
    layout->addWidget(title);

    auto *warning = new QLabel(
        tr("Independent Rust reimplementation of the Bedrock client. "
           "It is not affiliated with Mojang or Microsoft and may trigger "
           "anticheats on public servers. The first launch downloads Mojang's "
           "sample resource pack and accepts the Minecraft EULA."));
    warning->setWordWrap(true);
    warning->setStyleSheet(QString("font-size: 13px; color: %1; "
                                   "background: transparent;")
                               .arg(textMuted));
    layout->addWidget(warning);

    auto *firstSeparator = new QFrame();
    firstSeparator->setFrameShape(QFrame::HLine);
    layout->addWidget(firstSeparator);

    auto *engineTitle = new QLabel(tr("Engine"));
    engineTitle->setStyleSheet(QString("font-size: 16px; font-weight: bold; "
                                       "color: %1; background: transparent;")
                                   .arg(textMuted));
    layout->addWidget(engineTitle);

    auto *engineRow = new QHBoxLayout();
    engineRow->setSpacing(10);
    auto *channelLabel = new QLabel(tr("Channel:"));
    m_channelCombo = new QComboBox();
    m_channelCombo->addItem(tr("Stable"), QStringLiteral("stable"));
    m_channelCombo->addItem(tr("Nightly"), QStringLiteral("nightly"));
    m_channelCombo->setMinimumWidth(130);
    m_versionLabel = new QLabel(tr("Not installed"));
    m_versionLabel->setObjectName("VersionType");
    m_installButton = new QPushButton(tr("Download / Update"));
    m_installButton->setObjectName("ActionButton");
    m_installButton->setCursor(Qt::PointingHandCursor);
    m_installButton->setMinimumHeight(36);
    engineRow->addWidget(channelLabel);
    engineRow->addWidget(m_channelCombo);
    engineRow->addWidget(m_versionLabel, 1);
    engineRow->addWidget(m_installButton);
    layout->addLayout(engineRow);

    m_progress = new QProgressBar();
    m_progress->setTextVisible(true);
    m_progress->setVisible(false);
    layout->addWidget(m_progress);

    m_statusLabel = new QLabel(tr("Ready"));
    m_statusLabel->setObjectName("VersionType");
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);

    auto *secondSeparator = new QFrame();
    secondSeparator->setFrameShape(QFrame::HLine);
    layout->addWidget(secondSeparator);

    auto *accountTitle = new QLabel(tr("Microsoft account"));
    accountTitle->setStyleSheet(QString("font-size: 16px; font-weight: bold; "
                                        "color: %1; background: transparent;")
                                    .arg(textMuted));
    layout->addWidget(accountTitle);

    auto *accountRow = new QHBoxLayout();
    accountRow->setSpacing(10);
    m_signInButton = new QPushButton(tr("Sign in with Microsoft"));
    m_signInButton->setObjectName("ActionButton");
    m_signInButton->setCursor(Qt::PointingHandCursor);
    m_signInButton->setMinimumHeight(36);
    m_sessionLabel = new QLabel(tr("Checking session..."));
    m_sessionLabel->setObjectName("VersionType");
    accountRow->addWidget(m_signInButton);
    accountRow->addWidget(m_sessionLabel, 1);
    layout->addLayout(accountRow);

    m_authBlock = new QWidget();
    m_authBlock->setObjectName("ContextPanel");
    m_authBlock->setVisible(false);
    auto *authLayout = new QVBoxLayout(m_authBlock);
    authLayout->setContentsMargins(16, 12, 16, 12);
    authLayout->setSpacing(6);

    auto *authHint = new QLabel(
        tr("Open Microsoft's sign-in page and enter this code:"));
    authHint->setWordWrap(true);
    authHint->setStyleSheet(
        QString("font-size: 13px; color: %1; background: transparent;")
            .arg(textMuted));
    authLayout->addWidget(authHint);

    m_authCodeLabel = new QLabel();
    m_authCodeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_authCodeLabel->setStyleSheet(
        QString("font-family: 'Monospace', monospace; font-size: 28px; "
                "font-weight: bold; color: %1; background: transparent; "
                "letter-spacing: 3px;")
            .arg(accent));
    authLayout->addWidget(m_authCodeLabel);

    m_authWaitLabel = new QLabel(tr("Waiting for Microsoft to confirm..."));
    m_authWaitLabel->setWordWrap(true);
    m_authWaitLabel->setObjectName("VersionType");
    authLayout->addWidget(m_authWaitLabel);

    m_copyOpenButton = new QPushButton(tr("Copy code and open browser"));
    m_copyOpenButton->setObjectName("ActionButton");
    m_copyOpenButton->setCursor(Qt::PointingHandCursor);
    m_copyOpenButton->setMinimumHeight(34);
    authLayout->addWidget(m_copyOpenButton, 0, Qt::AlignLeft);

    layout->addWidget(m_authBlock);

    auto *thirdSeparator = new QFrame();
    thirdSeparator->setFrameShape(QFrame::HLine);
    layout->addWidget(thirdSeparator);

    auto *modsTitle = new QLabel(tr("Mods (.wasm)"));
    modsTitle->setStyleSheet(QString("font-size: 16px; font-weight: bold; "
                                     "color: %1; background: transparent;")
                                 .arg(textMuted));
    layout->addWidget(modsTitle);

    auto *modsHint = new QLabel(
        tr("Cinnabar loads one WebAssembly component per session. "
           "The selected mod is passed as CINNABAR_MOD_COMPONENT."));
    modsHint->setWordWrap(true);
    modsHint->setStyleSheet(
        QString("font-size: 13px; color: %1; background: transparent;")
            .arg(textMuted));
    layout->addWidget(modsHint);

    m_modsList = new QListWidget();
    m_modsList->setMinimumHeight(96);
    m_modsList->setMaximumHeight(160);
    layout->addWidget(m_modsList);

    auto *modsRow = new QHBoxLayout();
    modsRow->setSpacing(10);
    m_importModsButton = new QPushButton(tr("Import mods..."));
    m_importModsButton->setCursor(Qt::PointingHandCursor);
    m_deleteModButton = new QPushButton(tr("Delete selected"));
    m_deleteModButton->setCursor(Qt::PointingHandCursor);
    modsRow->addWidget(m_importModsButton);
    modsRow->addWidget(m_deleteModButton);
    modsRow->addStretch();
    layout->addLayout(modsRow);

    auto *fourthSeparator = new QFrame();
    fourthSeparator->setFrameShape(QFrame::HLine);
    layout->addWidget(fourthSeparator);

    m_playButton = new QPushButton(tr("Play with Cinnabar"));
    m_playButton->setObjectName("ActionButton");
    m_playButton->setCursor(Qt::PointingHandCursor);
    m_playButton->setMinimumHeight(46);
    m_playButton->setStyleSheet(
        "QPushButton#ActionButton { font-size: 15px; font-weight: bold; "
        "letter-spacing: 1px; }");
    layout->addWidget(m_playButton);

    m_consoleToggle = new QPushButton(tr("Show console"));
    m_consoleToggle->setCheckable(true);
    m_consoleToggle->setCursor(Qt::PointingHandCursor);
    layout->addWidget(m_consoleToggle);

    m_console = new QTextEdit();
    m_console->setReadOnly(true);
    m_console->setLineWrapMode(QTextEdit::NoWrap);
    m_console->setFont(QFont("Monospace", 10));
    m_console->setMinimumHeight(150);
    m_console->setVisible(false);
    m_console->document()->setMaximumBlockCount(4000);
    layout->addWidget(m_console);

    layout->addStretch();

    // Restaurar el canal elegido.
    const QString savedChannel =
        QSettings().value("cinnabar/channel", "stable").toString();
    const int savedIndex = m_channelCombo->findData(savedChannel);
    if (savedIndex >= 0)
        m_channelCombo->setCurrentIndex(savedIndex);

    connect(m_channelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CinnabarTab::onChannelChanged);
    connect(m_installButton, &QPushButton::clicked, this,
            &CinnabarTab::onInstallClicked);
    connect(m_signInButton, &QPushButton::clicked, this,
            &CinnabarTab::onSignInClicked);
    connect(m_playButton, &QPushButton::clicked, this,
            &CinnabarTab::onPlayClicked);
    connect(m_copyOpenButton, &QPushButton::clicked, this,
            &CinnabarTab::onCopyCodeAndOpen);
    connect(m_importModsButton, &QPushButton::clicked, this,
            &CinnabarTab::onImportModsClicked);
    connect(m_deleteModButton, &QPushButton::clicked, this,
            &CinnabarTab::onDeleteModClicked);
    connect(m_consoleToggle, &QPushButton::toggled, this, [this](bool checked) {
        m_console->setVisible(checked);
        m_consoleToggle->setText(checked ? tr("Hide console")
                                         : tr("Show console"));
    });

    connect(m_manager, &CinnabarManager::statusMessage, this,
            [this](const QString &message) {
                m_statusLabel->setText(message);
            });
    connect(m_manager, &CinnabarManager::releaseFound, this,
            [this](const QString &channel, const QString &tag, qint64 size) {
                m_statusLabel->setText(
                    tr("%1 %2 available (%3 MB).")
                        .arg(channel, tag)
                        .arg(size / (1024 * 1024)));
            });
    connect(m_manager, &CinnabarManager::installProgress, this,
            [this](qint64 received, qint64 total) {
                if (total <= 0) {
                    m_progress->setRange(0, 0);
                    m_progress->setVisible(received > 0);
                    return;
                }
                m_progress->setVisible(true);
                m_progress->setRange(0, 100);
                m_progress->setValue(
                    static_cast<int>((received * 100) / total));
            });
    connect(m_manager, &CinnabarManager::installFinished, this,
            &CinnabarTab::onInstallFinished);
    connect(m_manager, &CinnabarManager::authDeviceCode, this,
            &CinnabarTab::onAuthDeviceCode);
    connect(m_manager, &CinnabarManager::authAuthenticated, this,
            &CinnabarTab::onAuthAuthenticated);
    connect(m_manager, &CinnabarManager::authFailed, this,
            &CinnabarTab::onAuthFailed);
    connect(m_manager, &CinnabarManager::authOutput, this,
            &CinnabarTab::appendConsole);
    connect(m_manager, &CinnabarManager::gameOutput, this,
            &CinnabarTab::onGameOutput);
    connect(m_manager, &CinnabarManager::gameFinished, this,
            [this](int exitCode, QProcess::ExitStatus) {
                m_statusLabel->setText(
                    tr("Cinnabar exited with code %1.").arg(exitCode));
                m_playButton->setEnabled(true);
                m_installButton->setEnabled(true);
                m_channelCombo->setEnabled(true);
                m_busy = false;
            });
    connect(m_manager, &CinnabarManager::gameError, this,
            [this](const QString &message) {
                m_statusLabel->setText(message);
                appendConsole(message + "\n");
                setBusy(false);
                refreshInstallState();
            });

    setBusy(false);
    refreshInstallState();
    refreshSessionState();
    refreshMods();
}

CinnabarTab::~CinnabarTab() = default;

void CinnabarTab::requestPlay() {
    onPlayClicked();
}

void CinnabarTab::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (m_releaseChecked)
        return;
    m_releaseChecked = true;
    m_manager->queryRelease(currentChannel());
}

QString CinnabarTab::currentChannel() const {
    return m_channelCombo->currentData().toString();
}

void CinnabarTab::onChannelChanged(int index) {
    Q_UNUSED(index);
    QSettings().setValue("cinnabar/channel", currentChannel());
    refreshInstallState();
    refreshSessionState();
    m_releaseChecked = true;
    m_manager->queryRelease(currentChannel());
}

void CinnabarTab::onInstallClicked() {
    if (m_busy)
        return;
    m_playAfterInstall = false;
    setBusy(true);
    m_progress->setVisible(true);
    m_progress->setRange(0, 0);
    m_manager->installRelease(currentChannel());
}

void CinnabarTab::onSignInClicked() {
    if (m_busy)
        return;
    const QString channel = currentChannel();
    if (!m_manager->isInstalled(channel)) {
        m_signInAfterInstall = true;
        m_playAfterInstall = false;
        m_launchAfterAuth = false;
        m_authUri.clear();
        m_authCodeLabel->clear();
        m_authWaitLabel->setText(tr("Downloading Cinnabar before sign-in..."));
        m_copyOpenButton->setVisible(false);
        m_authBlock->setVisible(true);
        setBusy(true);
        m_progress->setVisible(true);
        m_progress->setRange(0, 0);
        m_manager->installRelease(channel);
        return;
    }
    m_launchAfterAuth = false;
    beginSignIn();
}

void CinnabarTab::beginSignIn() {
    m_authUri.clear();
    m_authCodeLabel->clear();
    m_authWaitLabel->setText(tr("Starting Microsoft sign-in..."));
    m_copyOpenButton->setVisible(false);
    m_authBlock->setVisible(true);
    m_manager->startAuth(currentChannel());
}

void CinnabarTab::onPlayClicked() {
    if (m_busy || m_manager->isGameRunning())
        return;

    const QString channel = currentChannel();
    if (!m_manager->isInstalled(channel)) {
        m_playAfterInstall = true;
        setBusy(true);
        m_progress->setVisible(true);
        m_progress->setRange(0, 0);
        m_manager->installRelease(channel);
        return;
    }

    if (!QFileInfo::exists(CinnabarManager::authCachePath())) {
        m_launchAfterAuth = true;
        beginSignIn();
        return;
    }

    const QString available = m_manager->availableReleaseKey(channel);
    if (!available.isEmpty()
        && m_manager->installedReleaseKey(channel) != available) {
        m_playAfterInstall = true;
        setBusy(true);
        m_progress->setVisible(true);
        m_progress->setRange(0, 0);
        m_manager->installRelease(channel);
        return;
    }

    setBusy(true);
    m_consoleToggle->setChecked(true);
    m_manager->play(channel, selectedModPath());
}

void CinnabarTab::launchOrSignIn() {
    const QString channel = currentChannel();
    if (!m_manager->isInstalled(channel)) {
        m_playAfterInstall = true;
        setBusy(true);
        m_progress->setVisible(true);
        m_progress->setRange(0, 0);
        m_manager->installRelease(channel);
        return;
    }
    if (!QFileInfo::exists(CinnabarManager::authCachePath())) {
        m_launchAfterAuth = true;
        beginSignIn();
        return;
    }
    setBusy(true);
    m_consoleToggle->setChecked(true);
    m_manager->play(channel, selectedModPath());
}

void CinnabarTab::onCopyCodeAndOpen() {
    if (m_authCodeLabel->text().isEmpty())
        return;
    QApplication::clipboard()->setText(m_authCodeLabel->text());
    m_statusLabel->setText(tr("Code copied. Complete the sign-in in your browser."));
    if (!m_authUri.isEmpty())
        QDesktopServices::openUrl(QUrl(m_authUri));
}

void CinnabarTab::onAuthDeviceCode(const QString &verificationUri,
                                   const QString &userCode) {
    m_authUri = verificationUri;
    m_authCodeLabel->setText(userCode);
    m_authWaitLabel->setText(tr("Waiting for Microsoft to confirm..."));
    m_copyOpenButton->setVisible(true);
    m_authBlock->setVisible(true);
    m_statusLabel->setText(
        tr("Enter the code at %1 to sign in.").arg(verificationUri));
}

void CinnabarTab::onAuthAuthenticated() {
    m_authCodeLabel->setText(tr("Signed in"));
    m_authWaitLabel->setText(
        tr("Microsoft session saved in the isolated Cinnabar instance."));
    m_copyOpenButton->setVisible(false);
    m_sessionLabel->setText(tr("Session: signed in"));
    m_statusLabel->setText(tr("Microsoft sign-in completed."));
    if (m_launchAfterAuth) {
        m_launchAfterAuth = false;
        // El helper de auth persiste el token y sale; esperamos un instante a que
        // libere el lock del cache antes de arrancar el cliente.
        QTimer::singleShot(500, this, [this]() { launchOrSignIn(); });
    }
}

void CinnabarTab::onAuthFailed(const QString &message) {
    m_launchAfterAuth = false;
    m_authWaitLabel->setText(message);
    m_statusLabel->setText(message);
    m_authBlock->setVisible(true);
}

void CinnabarTab::onInstallFinished(bool success, const QString &message) {
    setBusy(false);
    m_progress->setVisible(false);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_statusLabel->setText(message);
    refreshInstallState();
    refreshSessionState();

    if (success && m_signInAfterInstall) {
        m_signInAfterInstall = false;
        m_launchAfterAuth = false;
        beginSignIn();
    } else if (success && m_playAfterInstall) {
        m_playAfterInstall = false;
        launchOrSignIn();
    } else if (!success) {
        m_playAfterInstall = false;
        m_signInAfterInstall = false;
    }
}

void CinnabarTab::onGameOutput(const QString &text) {
    appendConsole(text);
}

void CinnabarTab::appendConsole(const QString &text) {
    if (text.isEmpty())
        return;
    m_console->moveCursor(QTextCursor::End);
    m_console->insertPlainText(text);
    m_console->moveCursor(QTextCursor::End);
}

void CinnabarTab::setBusy(bool busy) {
    m_busy = busy;
    m_installButton->setEnabled(!busy);
    m_playButton->setEnabled(!busy);
    m_channelCombo->setEnabled(!busy);
    m_signInButton->setEnabled(!busy);
}

void CinnabarTab::refreshInstallState() {
    const QString channel = currentChannel();
    if (!m_manager->isInstalled(channel)) {
        m_versionLabel->setText(tr("Not installed"));
        m_playButton->setEnabled(!m_busy);
        return;
    }

    QString version = m_manager->installedVersion(channel);
    if (version.isEmpty())
        version = channel;
    m_versionLabel->setText(
        m_manager->isExtracted(channel)
            ? tr("Installed: %1").arg(version)
            : tr("Downloaded: %1 (pending extraction)").arg(version));
    if (!m_busy)
        m_playButton->setEnabled(true);
}

void CinnabarTab::refreshSessionState() {
    if (QFileInfo::exists(CinnabarManager::authCachePath()))
        m_sessionLabel->setText(tr("Session: saved"));
    else
        m_sessionLabel->setText(tr("Session: not signed in"));
}

void CinnabarTab::refreshMods() {
    m_modsList->clear();
    QDir dir(CinnabarManager::modsDir());
    if (!dir.exists())
        return;
    const QFileInfoList files = dir.entryInfoList(
        {QStringLiteral("*.wasm")}, QDir::Files, QDir::Name);
    for (const QFileInfo &file : files) {
        auto *item = new QListWidgetItem(file.fileName(), m_modsList);
        item->setData(Qt::UserRole, file.absoluteFilePath());
    }
    if (m_modsList->count() > 0)
        m_modsList->setCurrentRow(0);
}

QString CinnabarTab::selectedModPath() const {
    const QListWidgetItem *item = m_modsList->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void CinnabarTab::onImportModsClicked() {
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("Import Cinnabar mods"), QDir::homePath(),
        tr("WebAssembly components (*.wasm);;All files (*)"));
    if (files.isEmpty())
        return;

    QDir().mkpath(CinnabarManager::modsDir());
    int copied = 0;
    for (const QString &source : files) {
        const QFileInfo info(source);
        const QString target =
            CinnabarManager::modsDir() + "/" + info.fileName();
        if (QFileInfo::exists(target)) {
            const int answer = QMessageBox::question(
                this, tr("Replace mod"),
                tr("'%1' already exists. Replace it?").arg(info.fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes)
                continue;
            QFile::remove(target);
        }
        if (QFile::copy(source, target))
            ++copied;
    }

    refreshMods();
    m_statusLabel->setText(
        tr("%1 mod(s) imported.").arg(copied));
}

void CinnabarTab::onDeleteModClicked() {
    const QListWidgetItem *item = m_modsList->currentItem();
    if (!item)
        return;

    const QString path = item->data(Qt::UserRole).toString();
    const int answer = QMessageBox::question(
        this, tr("Delete mod"),
        tr("Delete '%1' from the Cinnabar instance?").arg(item->text()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    if (!QFile::remove(path)) {
        QMessageBox::critical(this, tr("Error"),
                              tr("Could not delete the selected mod."));
        return;
    }
    refreshMods();
    m_statusLabel->setText(tr("Mod deleted."));
}
