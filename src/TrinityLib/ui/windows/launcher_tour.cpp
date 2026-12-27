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
#include <QKeyEvent>
#include <QPen>

#include <functional>

namespace {

class TourOverlay : public QWidget {
    public:
        TourOverlay(QWidget *parent, QVector<QWidget *> targets,
                    QStringList titles, QStringList texts,
                    const QString &nextLabel, const QString &finishLabel,
                    const QString &skipLabel, std::function<void()> done)
            : QWidget(parent), m_targets(std::move(targets)),
              m_titles(std::move(titles)), m_texts(std::move(texts)),
              m_nextLabel(nextLabel), m_finishLabel(finishLabel),
              m_done(std::move(done)) {
            setObjectName("TourOverlay");
            setStyleSheet(
                "QWidget#TourOverlay { background-color: transparent; "
                "border: none; }");
            setGeometry(parent->rect());
            setFocusPolicy(Qt::StrongFocus);
            setAttribute(Qt::WA_TranslucentBackground, true);
            setAttribute(Qt::WA_NoSystemBackground, true);
            setAutoFillBackground(false);

            const QString accent =
                QSettings().value("theme/accent", "#8da079").toString();
            const QString panel =
                QSettings().value("theme/panel", "#0f100e").toString();
            const QString hover =
                QSettings().value("theme/hover", "#262824").toString();
            const QString text =
                QSettings().value("theme/text", "#ffffff").toString();
            const QString muted =
                QSettings().value("theme/textMuted", "#a6a8a4").toString();

            m_card = new QWidget(this);
            m_card->setObjectName("TourCard");
            m_card->setStyleSheet(QString(
                "QWidget#TourCard { background-color: %1; border: 1px solid %2; }"
                "QLabel { background: transparent; color: %3; }"
                "QLabel#TourTitle { font-size: 16px; font-weight: bold; color: %2; }"
                "QLabel#TourText { font-size: 13px; color: %4; }"
                "QPushButton { background-color: %5; color: %3; border: none; "
                "padding: 8px 14px; font-weight: bold; }"
                "QPushButton:hover { background-color: %6; }")
                .arg(panel, accent, text, muted, hover, accent));

            auto *cardLayout = new QVBoxLayout(m_card);
            cardLayout->setContentsMargins(16, 14, 16, 14);
            cardLayout->setSpacing(10);

            m_title = new QLabel(m_card);
            m_title->setObjectName("TourTitle");
            cardLayout->addWidget(m_title);

            m_text = new QLabel(m_card);
            m_text->setObjectName("TourText");
            m_text->setWordWrap(true);
            cardLayout->addWidget(m_text);

            auto *buttonRow = new QHBoxLayout();
            auto *skip = new QPushButton(skipLabel, m_card);
            skip->setCursor(Qt::PointingHandCursor);
            m_next = new QPushButton(nextLabel, m_card);
            m_next->setCursor(Qt::PointingHandCursor);
            buttonRow->addWidget(skip);
            buttonRow->addStretch();
            buttonRow->addWidget(m_next);
            cardLayout->addLayout(buttonRow);

            connect(skip, &QPushButton::clicked, this,
                    [this]() { finish(); });
            connect(m_next, &QPushButton::clicked, this,
                    [this]() { advance(); });

            raise();
            show();
            setFocus();
            updateStep();
        }

    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter painter(this);
            const QColor dim(0, 0, 0, 130);
            if (!m_highlight.isValid()) {
                painter.fillRect(rect(), dim);
                return;
            }

            const QRect full = rect();
            const QRect h = m_highlight.intersected(full);
            painter.fillRect(QRect(full.left(), full.top(), full.width(),
                                   h.top() - full.top()), dim);
            painter.fillRect(QRect(full.left(), h.bottom() + 1, full.width(),
                                   full.bottom() - h.bottom()), dim);
            painter.fillRect(QRect(full.left(), h.top(), h.left() - full.left(),
                                   h.height()), dim);
            painter.fillRect(QRect(h.right() + 1, h.top(),
                                   full.right() - h.right(), h.height()), dim);

            const QString accent =
                QSettings().value("theme/accent", "#8da079").toString();
            painter.setPen(QPen(QColor(accent), 2));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(h.adjusted(0, 0, -1, -1));
        }

        void resizeEvent(QResizeEvent *event) override {
            QWidget::resizeEvent(event);
            if (parentWidget())
                setGeometry(parentWidget()->rect());
            updateStep();
        }

        void keyPressEvent(QKeyEvent *event) override {
            if (event->key() == Qt::Key_Escape) {
                finish();
                return;
            }
            if (event->key() == Qt::Key_Return
                || event->key() == Qt::Key_Enter) {
                advance();
                return;
            }
            QWidget::keyPressEvent(event);
        }

        void mousePressEvent(QMouseEvent *event) override {
            event->accept();
        }

    private:
        void advance() {
            if (m_index + 1 >= m_targets.size()) {
                finish();
                return;
            }
            ++m_index;
            updateStep();
        }

        void finish() {
            if (m_finished)
                return;
            m_finished = true;
            if (m_done)
                m_done();
            hide();
            deleteLater();
        }

        void updateStep() {
            if (m_index < 0 || m_index >= m_targets.size()
                || !parentWidget())
                return;

            m_highlight = QRect();
            QWidget *target = m_targets.at(m_index);
            if (target && target->isVisible()) {
                m_highlight = QRect(target->mapTo(parentWidget(), QPoint(0, 0)),
                                    target->size())
                                  .adjusted(-6, -6, 6, 6);
            }

            m_title->setText(m_titles.value(m_index));
            m_text->setText(m_texts.value(m_index));
            m_next->setText(m_index == m_targets.size() - 1 ? m_finishLabel
                                                            : m_nextLabel);

            const int cardWidth = 360;
            const int cardHeight = m_card->sizeHint().height();
            int x = parentWidget()->width() / 2 - cardWidth / 2;
            int y = parentWidget()->height() / 2 - cardHeight / 2;
            if (m_highlight.isValid()) {
                x = qBound(12, m_highlight.center().x() - cardWidth / 2,
                           qMax(12, parentWidget()->width() - cardWidth - 12));
                if (m_highlight.bottom() + 16 + cardHeight
                    < parentWidget()->height()) {
                    y = m_highlight.bottom() + 16;
                } else if (m_highlight.top() - 16 - cardHeight > 0) {
                    y = m_highlight.top() - 16 - cardHeight;
                } else {
                    y = qMax(12, parentWidget()->height() - cardHeight - 12);
                }
            }
            m_card->setGeometry(x, y, cardWidth, cardHeight);
            update();
        }

        QVector<QWidget *> m_targets;
        QStringList m_titles;
        QStringList m_texts;
        QString m_nextLabel;
        QString m_finishLabel;
        std::function<void()> m_done;
        QWidget *m_card = nullptr;
        QLabel *m_title = nullptr;
        QLabel *m_text = nullptr;
        QPushButton *m_next = nullptr;
        QRect m_highlight;
        int m_index = 0;
        bool m_finished = false;
};

} // namespace
void LauncherWindow::showOnboardingTour() {
    if (QSettings().value("onboarding/tour_v1_shown", false).toBool())
        return;
    if (!isVisible())
        return;

    const QVector<QWidget *> targets = {
        engineCombo,
        versionCombo,
        playButton,
        sidebarContentBtn,
    };
    const QStringList titles = {
        tr("Engine selector"),
        tr("Version selector"),
        tr("PLAY"),
        tr("Android tab"),
    };
    const QStringList texts = {
        tr("Choose how to play: Android, Rust (Cinnabar) or GDK (Windows)."),
        tr("Only enabled for Android. It remembers the last version you used."),
        tr("Launches the selected engine. Rust and GDK open their own flow."),
        tr("Extract APK/TMC files and manage content for Android versions here."),
    };

    new TourOverlay(this, targets, titles, texts, tr("Next"), tr("Done"),
                    tr("Skip"), [this]() {
                        QSettings().setValue("onboarding/tour_v1_shown", true);
                    });
}

