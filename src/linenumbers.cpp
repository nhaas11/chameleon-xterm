// SPDX-License-Identifier: MIT
#include "linenumbers.h"

#include <QAccessible>
#include <QFontMetrics>
#include <QPainter>
#include <QScrollBar>
#include <QTimer>

namespace {
constexpr int TerminalMargin = 1;   // Konsole's default space around the text, in pixels
constexpr int Padding = 6;

QColor mix(const QColor &a, const QColor &b, double share)
{
    return QColor::fromRgbF(a.redF() * (1 - share) + b.redF() * share, a.greenF() * (1 - share) + b.greenF() * share,
                            a.blueF() * (1 - share) + b.blueF() * share);
}
}

LineNumberGutter::LineNumberGutter(QWidget *terminal, QWidget *parent)
    : QWidget(parent)
    , m_terminal(terminal)
    , m_timer(new QTimer(this))
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setToolTip(QStringLiteral("Line numbers. Turn them off in Settings."));
    // The terminal tells no one when its cursor moves, so look a few times a second while this is shown
    m_timer->setInterval(250);
    connect(m_timer, &QTimer::timeout, this, &LineNumberGutter::poll);
    findDisplay();
}

bool LineNumberGutter::findDisplay()
{
    if (m_display && m_scroll) {
        return true;
    }
    if (!m_terminal) {
        return false;
    }
    for (QWidget *child : m_terminal->findChildren<QWidget *>()) {
        if (qstrcmp(child->metaObject()->className(), "Konsole::TerminalDisplay") == 0) {
            m_display = child;
            m_scroll = child->findChild<QScrollBar *>();
            break;
        }
    }
    if (m_scroll) {
        connect(m_scroll, &QScrollBar::valueChanged, this, &LineNumberGutter::poll);
        connect(m_scroll, &QScrollBar::rangeChanged, this, &LineNumberGutter::poll);
    }
    return m_display && m_scroll;
}

int LineNumberGutter::cursorRow() const
{
    // Konsole describes its screen to screen readers: the text of all rows, and the cursor's place in it
    QAccessibleInterface *accessible = QAccessible::queryAccessibleInterface(m_display);
    QAccessibleTextInterface *text = accessible ? accessible->textInterface() : nullptr;
    const int rows = m_scroll->pageStep();
    if (!text || rows <= 0) {
        return -1;
    }
    const int columns = text->characterCount() / rows;
    return columns > 0 ? text->cursorPosition() / columns : -1;
}

void LineNumberGutter::poll()
{
    if (!findDisplay()) {
        return;
    }
    const VisibleLines lines = visibleLines(m_scroll->value(), m_scroll->maximum(), m_scroll->pageStep(), cursorRow());
    const int rowHeight = QFontMetrics(m_display->font()).height();
    const int digits = qMax(3, int(QString::number(m_scroll->maximum() + m_scroll->pageStep()).size()));
    if (lines == m_lines && rowHeight == m_rowHeight && digits == m_digits) {
        return;
    }
    const bool wider = digits != m_digits || rowHeight != m_rowHeight;
    m_lines = lines;
    m_rowHeight = rowHeight;
    m_digits = digits;
    if (wider) {
        updateGeometry();
    }
    update();
}

QSize LineNumberGutter::sizeHint() const
{
    const QFont font = m_display ? m_display->font() : this->font();
    return {QFontMetrics(font).horizontalAdvance(QString(m_digits, QLatin1Char('9'))) + 2 * Padding, 0};
}

void LineNumberGutter::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    if (!m_display) {
        painter.fillRect(rect(), palette().window());
        return;
    }
    // The terminal's own colours: its background, and its text dimmed halfway into it
    const QColor background = m_display->palette().color(m_display->backgroundRole());
    const QColor foreground = m_display->palette().color(m_display->foregroundRole());
    painter.fillRect(rect(), background);
    painter.setPen(mix(background, foreground, 0.12));
    painter.drawLine(width() - 1, 0, width() - 1, height());
    if (m_rowHeight <= 0) {
        return;
    }
    painter.setFont(m_display->font());
    painter.setPen(mix(background, foreground, 0.5));
    const int top = m_display->mapTo(window(), QPoint(0, 0)).y() - mapTo(window(), QPoint(0, 0)).y() + TerminalMargin;
    for (int row = 0; row < m_lines.count; ++row) {
        const QRect line(0, top + row * m_rowHeight, width() - Padding, m_rowHeight);
        painter.drawText(line, Qt::AlignRight | Qt::AlignVCenter, QString::number(m_lines.first + row));
    }
}

void LineNumberGutter::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    poll();
    m_timer->start();
}

void LineNumberGutter::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}
