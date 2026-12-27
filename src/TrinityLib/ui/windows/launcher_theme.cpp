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

void LauncherWindow::applyTheme(const QString &accent,
                                const QString &bg,
                                const QString &panel,
                                const QString &hover,
                                const QString &btnHover,
                                const QString &textMuted,
                                const QString &text) {
    QString ss =
        QString(
            "QWidget { background-color: %2; color: %7; "
            "font-family: 'Roboto', sans-serif; }"
            "QListWidget { background-color: %3; border: 1px solid %4; "
            "border-radius: 0px; padding: 5px; outline: 0; }"
            "QListWidget::item { padding: 10px; border-radius: 0px; "
            "margin-bottom: 5px; border: none; }"
            "QListWidget::item:selected { background-color: %1; color: %7; }"
            "QListWidget::item:hover { background-color: %4; }"
            "QPushButton { background-color: %4; border: none; "
            "border-radius: 0px; padding: 8px 16px; color: %7; "
            "font-weight: bold; font-size: 14px; }"
            "QPushButton:hover { background-color: %5; }"
            "QPushButton:pressed { background-color: %2; }"
            "QPushButton#ActionButton { background-color: %1; color: %7; }"
            "QPushButton#ActionButton:hover { background-color: %1; opacity: 0.85; }"
            "QLabel#Title { font-size: 14px; font-weight: bold; color: %1; background: transparent; }"
            "QLabel#VersionName { font-size: 14px; font-weight: bold; background: transparent; }"
            "QLabel#VersionType { font-size: 14px; color: %6; background: transparent; }"
            "QLabel#Status { font-size: 4px; color: %6; padding: 5px; background: transparent; }"
            "QLabel#AboutText { font-size: 16px; background: transparent; }"
            "QWidget#ContextPanel { background-color: %3; border-radius: 0px; }"
            "QWidget#Sidebar { background-color: %2; }"
            "QPushButton#SidebarBtn { background: transparent; border: none; "
            "border-left: 3px solid transparent; border-radius: 0px; padding: 14px; }"
            "QPushButton#SidebarBtn:hover { background: %5; }"
            "QPushButton#SidebarBtnActive { background: transparent; border: none; "
            "border-left: 3px solid %1; border-radius: 0px; padding: 14px; }"
            "QWidget#TitleBar { background-color: %2; }"
            "QLabel#TitleBarLabel { color: %6; font-size: 14px; font-weight: bold; background: transparent; }"
            "QPushButton#TitleBarBtn { background: transparent; border: none; border-radius: 0px; padding: 0px; color: %6; font-size: 14px; }"
            "QPushButton#TitleBarBtn:hover { background-color: %5; color: %7; }"
            "QPushButton#TitleBarCloseBtn { background: transparent; border: none; border-radius: 0px; padding: 0px; color: %6; font-size: 14px; }"
            "QPushButton#TitleBarCloseBtn:hover { background-color: #e81123; color: %7; }"
            "QTabWidget::pane { border: 1px solid %4; background-color: %3; border-radius: 0px; top: -1px; }"
            "QTabBar::tab { background: %4; color: %6; padding: 10px 20px; "
            "border-top-left-radius: 0px; border-top-right-radius: 0px; margin-right: 4px; border: none; }"
            "QTabBar::tab:selected { background: %1; color: %7; }"
            "QTabBar::tab:hover { background: %5; }"
            // Divider
            "QFrame#Divider { color: %4; background-color: %4; max-width: 1px; }"
            // Floating dock
            "QWidget#FloatingDock { background-color: rgba(%8, %9, %10, 0.82); "
            "border-radius: 0px; border: 1px solid rgba(%11, %12, %13, 0.25); }"
            // Dock combo
            "QComboBox#DockCombo { background-color: %4; color: %7; border-radius: 0px; "
            "border: 1px solid %1; padding: 6px 12px; font-size: 14px; }"
            "QComboBox#DockCombo::drop-down { border: 0px; }"
            "QComboBox#DockCombo QAbstractItemView { background-color: %3; "
            "selection-background-color: %1; color: %7; border-radius: 0px; }"
            // Dock hint shown instead of the version selector for Rust/GDK
            "QLabel#DockHint { background-color: %4; color: %1; border-radius: 0px; "
            "border: 1px solid %1; padding: 6px 12px; font-size: 13px; "
            "font-weight: bold; }"
            // Generic ComboBox (settings, etc.)
            "QComboBox { background-color: %4; color: %7; border-radius: 0px; "
            "padding: 6px 10px; font-size: 14px; }"
            "QComboBox::drop-down { border: 0px; }"
            "QComboBox QAbstractItemView { background-color: %3; "
            "selection-background-color: %1; color: %7; }"
            // Discord URL box
            "QPushButton#DiscordUrlBox { background-color: %4; color: %1; "
            "border: 1px dashed %5; border-radius: 0px; padding: 8px; "
            "font-size: 14px; font-weight: bold; text-align: center; }"
            // Themed checkbox
            "QCheckBox#ThemeCheckBox::indicator { width: 22px; height: 22px; border-radius: 0px; "
            "background-color: %4; border: 2px solid %5; }"
            "QCheckBox#ThemeCheckBox::indicator:checked { background-color: %1; border-color: %1; }"
            // Themed radio button
            "QRadioButton { background: transparent; color: %7; font-size: 13px; spacing: 8px; }"
            "QRadioButton::indicator { width: 16px; height: 16px; border-radius: 0px; "
            "background-color: %3; border: 2px solid %5; }"
            "QRadioButton::indicator:hover { border-color: %1; }"
            "QRadioButton::indicator:checked { background-color: %1; border-color: %1; }"
            // Scroll area
            "QScrollArea { background: transparent; border: none; }"
            // Separator frames
            "QFrame[frameShape=\"4\"] { color: %4; }"
            "QFrame[frameShape=\"5\"] { color: %4; }"
        )
        .arg(accent)    // %1
        .arg(bg)        // %2
        .arg(panel)     // %3
        .arg(hover)     // %4
        .arg(btnHover)  // %5
        .arg(textMuted) // %6
        .arg(text);     // %7

    // Replace dock RGBA placeholders with actual panel color values
    {
        QColor panelC(panel);
        QColor accentC(accent);
        ss.replace(QString("%8"), QString::number(panelC.red()));
        ss.replace(QString("%9"), QString::number(panelC.green()));
        ss.replace(QString("%10"), QString::number(panelC.blue()));
        ss.replace(QString("%11"), QString::number(accentC.red()));
        ss.replace(QString("%12"), QString::number(accentC.green()));
        ss.replace(QString("%13"), QString::number(accentC.blue()));
    }

    qApp->setStyleSheet(ss);

    // Persistir
    QSettings settings;
    settings.setValue("theme/accent",    accent);
    settings.setValue("theme/bg",        bg);
    settings.setValue("theme/panel",     panel);
    settings.setValue("theme/hover",     hover);
    settings.setValue("theme/btnHover",  btnHover);
    settings.setValue("theme/textMuted", textMuted);
    settings.setValue("theme/text",      text);
}

void LauncherWindow::generateThemeFromWallpaper(const QString &wallpaperPath) {
    auto colors = ColorExtractor::extractColors(wallpaperPath, 6);
    if (colors.isEmpty()) {
        qWarning() << "[Theme] Could not extract colors from wallpaper";
        return;
    }

    // Calculate average brightness of the wallpaper to determine text color
    double totalLightness = 0;
    for (const auto &c : colors) {
        totalLightness += c.color.lightnessF();
    }
    double avgLightness = totalLightness / colors.size();

    // Find the most vibrant color (highest saturation) for accent
    int accentIdx = 0;
    double bestSat = 0;
    for (int i = 0; i < colors.size(); ++i) {
        double sat = colors[i].color.saturationF();
        double light = colors[i].color.lightnessF();
        // Prefer colors that are saturated and not too dark/light
        double score = sat * (1.0 - std::abs(light - 0.5) * 1.5);
        if (score > bestSat) {
            bestSat = score;
            accentIdx = i;
        }
    }

    QColor accentColor = colors[accentIdx].color;
    double hue = accentColor.hslHueF();
    double sat = accentColor.hslSaturationF();

    // Generate all 6 tokens from the accent hue
    QColor accent   = QColor::fromHslF(hue, qMin(sat * 1.1, 1.0), 0.55);
    QColor bg       = QColor::fromHslF(hue, sat * 0.6, 0.02);
    QColor panel    = QColor::fromHslF(hue, sat * 0.5, 0.06);
    QColor hover    = QColor::fromHslF(hue, sat * 0.3, 0.15);
    QColor btnHover = QColor::fromHslF(hue, sat * 0.2, 0.25);
    QColor muted    = QColor::fromHslF(hue, sat * 0.15, 0.65);

    // Text color based on wallpaper average brightness
    // If wallpaper is bright (avgLightness > 0.6), use dark text
    // If wallpaper is dark (avgLightness < 0.4), use light text
    // For mid-tone wallpapers, use the bg lightness as fallback
    QColor text;
    if (avgLightness > 0.6) {
        text = QColor("#0f172a");  // Dark text for bright wallpapers
    } else if (avgLightness < 0.4) {
        text = QColor("#ffffff");  // Light text for dark wallpapers
    } else {
        text = (bg.lightnessF() > 0.5) ? QColor("#0f172a") : QColor("#ffffff");
    }

    qDebug() << "[Theme] Generated from wallpaper:";
    qDebug() << "  avgLightness:" << avgLightness;
    qDebug() << "  accent:"   << accent.name();
    qDebug() << "  bg:"       << bg.name();
    qDebug() << "  panel:"    << panel.name();
    qDebug() << "  hover:"    << hover.name();
    qDebug() << "  btnHover:" << btnHover.name();
    qDebug() << "  muted:"    << muted.name();
    qDebug() << "  text:"     << text.name();

    applyTheme(accent.name(), bg.name(), panel.name(),
               hover.name(), btnHover.name(), muted.name(), text.name());
}

