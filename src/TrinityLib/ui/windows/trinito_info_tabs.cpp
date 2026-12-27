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

QWidget *TrinitoWindow::createDirectoryTab() {
    auto *widget = new QWidget();
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(40, 40, 40, 40);
    layout->setSpacing(20);

    // Título
    auto *titleLabel = new QLabel(tr("Data Directory"));
    titleLabel->setObjectName("Title");
    layout->addWidget(titleLabel);

    auto *descLabel = new QLabel(
        tr("This is where Minecraft Bedrock stores your worlds, packs, and other user data."));
    descLabel->setWordWrap(true);
    descLabel->setStyleSheet("font-size: 16px; background: transparent;");
    layout->addWidget(descLabel);

    // Detectar la ruta de datos según el tipo de instalación
    QString dataPath = VersionManager::getDataRoot();
    QString typeLabel;

    if (VersionManager::isFlatpak()) {
        typeLabel = tr("Flatpak installation");
    } else if (!qEnvironmentVariableIsEmpty("APPIMAGE")) {
        typeLabel = tr("AppImage installation");
    }
#ifdef Q_OS_MAC
    else {
        typeLabel = tr("macOS installation");
    }
#else
    else {
        typeLabel = tr("Native installation");
    }
#endif

    // Card de ruta
    auto *card = new QWidget();
    card->setObjectName("ContextPanel");
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 16, 20, 16);
    cardLayout->setSpacing(8);

    auto *typeLbl = new QLabel(typeLabel);
    typeLbl->setStyleSheet("font-size: 16px; font-weight: bold; "
                           "letter-spacing: 1px; text-transform: uppercase; background: transparent;");
    cardLayout->addWidget(typeLbl);

    auto *pathLbl = new QLabel(dataPath);
    pathLbl->setWordWrap(true);
    pathLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathLbl->setCursor(Qt::IBeamCursor);
    pathLbl->setStyleSheet(
        "font-size: 16px; font-family: monospace; background: transparent;");
    cardLayout->addWidget(pathLbl);

    layout->addWidget(card);

    // Botones
    auto *btnLayout = new QHBoxLayout();

    auto *openBtn = new QPushButton(tr("Open Location"));
    openBtn->setFixedHeight(38);
    openBtn->setCursor(Qt::PointingHandCursor);
    openBtn->setObjectName("ActionButton");
    connect(openBtn, &QPushButton::clicked, this, [dataPath]() {
        QDir dir(dataPath);
        if (!dir.exists()) {
            dir.mkpath(".");
        }
        // Inside Flatpak, QDesktopServices cannot open file managers directly.
        // Use flatpak-spawn --host to invoke xdg-open on the host.
        #ifdef Q_OS_LINUX
    if (VersionManager::isFlatpak()) {
                QProcess::startDetached("flatpak-spawn", {"--host", "xdg-open", dataPath});
                return;
            }
        #endif
        QDesktopServices::openUrl(QUrl::fromLocalFile(dataPath));
    });

    auto *copyBtn = new QPushButton(tr("Copy Path"));
    copyBtn->setFixedHeight(38);
    copyBtn->setCursor(Qt::PointingHandCursor);
    connect(copyBtn, &QPushButton::clicked, this, [dataPath, copyBtn]() {
        QApplication::clipboard()->setText(dataPath);
        copyBtn->setText(tr("✓ Copied!"));
        QTimer::singleShot(1500, copyBtn, [copyBtn]() {
            copyBtn->setText(tr("Copy Path"));
        });
    });

    btnLayout->addWidget(openBtn);
    btnLayout->addWidget(copyBtn);
    btnLayout->addStretch();
    layout->addLayout(btnLayout);

    layout->addStretch();
    return widget;
}

// ──────────────────────────────────────────────
// Tab: Support
// ──────────────────────────────────────────────

QWidget *TrinitoWindow::createSupportTab() {
    auto *widget = new QWidget();
    auto *outerLayout = new QVBoxLayout(widget);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    auto *content = new QWidget();
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(8);

    auto *sep = new QFrame();
    sep->setFrameShape(QFrame::HLine);
    sep->setObjectName("Divider");
    layout->addWidget(sep);

    QSettings settings;
    const QString textMuted =
        settings.value("theme/textMuted", "#a6a8a4").toString();

    // ── Black Screen Fix ───────────────────────────────────────
    {
        auto *card = new QWidget();
        card->setObjectName("ContextPanel");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 16, 20, 16);
        cardLayout->setSpacing(8);

        auto *radio = new QRadioButton(tr("Black Screen Fix"));
        radio->setAutoExclusive(false);
        radio->setChecked(settings.value("renderer/black_screen", false).toBool());
        cardLayout->addWidget(radio);

        auto *varLabel = new QLabel(QStringLiteral(
            "MESA_GL_VERSION_OVERRIDE=3.3\n"
            "MESA_GLES_VERSION_OVERRIDE=3.1\n"
            "allow_glsl_extension_directive_mid_module=true"));
        varLabel->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(varLabel);

        auto *hint = new QLabel(
            tr("Force newer GL/GLES versions and allow mid-module GLSL "
               "extensions to fix black screen issues."));
        hint->setWordWrap(true);
        hint->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(hint);

        layout->addWidget(card);

        connect(radio, &QRadioButton::toggled, this, [](bool checked) {
            QSettings s;
            s.setValue("renderer/black_screen", checked);
        });
    }

    // ── Forzar Vibrants ─────────────────────────────────────────
    {
        auto *card = new QWidget();
        card->setObjectName("ContextPanel");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 16, 20, 16);
        cardLayout->setSpacing(8);

        auto *radio = new QRadioButton(tr("Vibrants Fix"));
        radio->setAutoExclusive(false);
        radio->setChecked(settings.value("renderer/force_vibrants", false).toBool());
        cardLayout->addWidget(radio);

        auto *varLabel = new QLabel(QStringLiteral(
            "force_gl_renderer=\"Adreno (TM) 740\""));
        varLabel->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(varLabel);

        auto *hint = new QLabel(
            tr("Report the GPU as an Adreno 740 so vibrant shaders run."));
        hint->setWordWrap(true);
        hint->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(hint);

        layout->addWidget(card);

        connect(radio, &QRadioButton::toggled, this, [](bool checked) {
            QSettings s;
            s.setValue("renderer/force_vibrants", checked);
        });
    }

    // ── Old Intel ──────────────────────────────────────────────
    {
        auto *card = new QWidget();
        card->setObjectName("ContextPanel");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 16, 20, 16);
        cardLayout->setSpacing(8);

        auto *radio = new QRadioButton(tr("Old Intel"));
        radio->setAutoExclusive(false);
        radio->setChecked(settings.value("renderer/old_intel", false).toBool());
        cardLayout->addWidget(radio);

        auto *varLabel = new QLabel(QStringLiteral(
            "MESA_LOADER_DRIVER_OVERRIDE=i965\n"
            "MESA_NO_ERROR=1\n"
            "SDL_VIDEODRIVER=wayland (Wayland only)"));
        varLabel->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(varLabel);

        auto *hint = new QLabel(
            tr("Intel GPUs older than the 4th generation "
               "(Core i3/i5/i7 up to 3rd gen, Core 2, Pentium 4, etc.)."));
        hint->setWordWrap(true);
        hint->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(hint);

        layout->addWidget(card);

        connect(radio, &QRadioButton::toggled, this, [](bool checked) {
            QSettings s;
            s.setValue("renderer/old_intel", checked);
        });
    }

    // ── Nvidia ─────────────────────────────────────────────────
    {
        auto *card = new QWidget();
        card->setObjectName("ContextPanel");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 16, 20, 16);
        cardLayout->setSpacing(8);

        auto *radio = new QRadioButton(tr("Nvidia"));
        radio->setAutoExclusive(false);
        radio->setChecked(settings.value("renderer/nvidia", false).toBool());
        cardLayout->addWidget(radio);

        auto *varLabel = new QLabel(QStringLiteral(
            "__NV_PRIME_RENDER_OFFLOAD=1\n"
            "__VK_LAYER_NV_optimus=NVIDIA_only\n"
            "__GLX_VENDOR_LIBRARY_NAME=nvidia"));
        varLabel->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(varLabel);

        auto *hint = new QLabel(
            tr("Force NVIDIA GPU rendering via PRIME offload."));
        hint->setWordWrap(true);
        hint->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(hint);

        layout->addWidget(card);

        connect(radio, &QRadioButton::toggled, this, [](bool checked) {
            QSettings s;
            s.setValue("renderer/nvidia", checked);
        });
    }

    // ── Zink Vulkan ────────────────────────────────────────────
    {
        auto *card = new QWidget();
        card->setObjectName("ContextPanel");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 16, 20, 16);
        cardLayout->setSpacing(8);

        auto *radio = new QRadioButton(tr("Zink Vulkan"));
        radio->setAutoExclusive(false);
        radio->setChecked(settings.value("renderer/zink", false).toBool());
        cardLayout->addWidget(radio);

        auto *varLabel = new QLabel(QStringLiteral(
            "MESA_LOADER_DRIVER_OVERRIDE=zink\n"
            "GALLIUM_DRIVER=zink\n"
            "__GLX_VENDOR_LIBRARY_NAME=mesa"));
        varLabel->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(varLabel);

        auto *hint = new QLabel(
            tr("OpenGL-over-Vulkan driver via Zink (Mesa)."));
        hint->setWordWrap(true);
        hint->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(hint);

        layout->addWidget(card);

        connect(radio, &QRadioButton::toggled, this, [](bool checked) {
            QSettings s;
            s.setValue("renderer/zink", checked);
        });
    }

    // ── GL/VK +FPS ─────────────────────────────────────────────
    {
        auto *card = new QWidget();
        card->setObjectName("ContextPanel");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 16, 20, 16);
        cardLayout->setSpacing(8);

        auto *radio = new QRadioButton(tr("GL/VK Multi Thread"));
        radio->setAutoExclusive(false);
        radio->setChecked(settings.value("renderer/glvk_fps", false).toBool());
        cardLayout->addWidget(radio);

        auto *varLabel = new QLabel(QStringLiteral(
            "mesa_glthread=true\n"
            "ANV_SPARSE=1\n"
            "MESA_NO_ERROR=1"));
        varLabel->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(varLabel);

        auto *hint = new QLabel(
            tr("Enable threaded GL and ANV sparse resources for better FPS."));
        hint->setWordWrap(true);
        hint->setStyleSheet(
            QString("font-size: 12px; color: %1; background: transparent;")
                .arg(textMuted));
        cardLayout->addWidget(hint);

        layout->addWidget(card);

        connect(radio, &QRadioButton::toggled, this, [](bool checked) {
            QSettings s;
            s.setValue("renderer/glvk_fps", checked);
        });
    }

    layout->addStretch();
    scrollArea->setWidget(content);
    outerLayout->addWidget(scrollArea);

    return widget;
}
