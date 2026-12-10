// SPDX-License-Identifier: MIT
// Line numbers in a column to the left of a Konsole terminal.
#pragma once

#include <QPointer>
#include <QWidget>

class QScrollBar;
class QTimer;

// Which line numbers a terminal shows. Konsole's scroll bar gives the first line on screen (value), the lines
// of history above the screen (maximum) and the rows on screen (page); the screen itself holds lines
// maximum .. maximum + page - 1. Only lines up to the cursor exist, so empty rows below it get no number.
struct VisibleLines {
    int first = 1;    // the number of the top row, counted from 1
    int count = 0;    // how many rows from the top get a number
    bool operator==(const VisibleLines &) const = default;
};

inline VisibleLines visibleLines(int value, int maximum, int page, int cursorRow)
{
    if (page <= 0) {
        return {};
    }
    const int lastRow = cursorRow >= 0 && cursorRow < page ? cursorRow : page - 1;   // unknown: number them all
    const int lastLine = maximum + lastRow;                                            // counted from 0
    const int count = qBound(0, lastLine - value + 1, page);
    return {value + 1, count};
}

class LineNumberGutter : public QWidget
{
    Q_OBJECT
public:
    // terminal: the Konsole part's widget; the terminal display inside it is found and followed
    explicit LineNumberGutter(QWidget *terminal, QWidget *parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void poll();
    int cursorRow() const;
    bool findDisplay();

    QPointer<QWidget> m_terminal;
    QPointer<QWidget> m_display;
    QPointer<QScrollBar> m_scroll;
    QTimer *m_timer = nullptr;
    VisibleLines m_lines;
    int m_rowHeight = 0;
    int m_digits = 3;
};
