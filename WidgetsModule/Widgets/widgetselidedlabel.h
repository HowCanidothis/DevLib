#ifndef WIDGETSELIDEDLABEL_H
#define WIDGETSELIDEDLABEL_H

#include <QLabel>

// One-line label that never clips its text: when the text is wider than the label, it is drawn cut on the right with "…"
// (spec C 2.3 "never clip without an ellipsis", R3-06 'Separation Fa' / 'Add AC Of'; Cloud BaseWrapper title:
// text-no-wrap text-truncate + title=, BaseWrapper.vue:59-77).
// A QLabel on purpose: the style sheet rules of the labels it replaces (QLabel#..., QLabel[Title=true]) keep applying, and
// text() / setText() keep their meaning (text() is always the full text; QLabel::setText through a QLabel* works too).
//  - sizeHint(): the full text (what the label wants); minimumSizeHint(): the ellipsis only (min(full, "…")), so a layout may
//    give it any width in between. A caller that wants a larger floor uses setMinimumWidth (WPSCViewHeader: 96 px).
//  - dynamic property a_elided (bool, set on change only; automation contract C, automation_contracts.md) and signal
//    ElidedChanged: the text is cut now; a_uiState "elided=0|1" as well (spec C 6). No repolish: QSS rules keyed on a_elided
//    would need one, none exist. Plain text only, no word wrap.
//  - AutoToolTip (default true): while cut, the tool tip is the full text; while not cut, no tool tip (a tool tip that
//    repeats the visible text is noise). A tool tip set from outside with setToolTip is left alone: disable AutoToolTip
//    to compose your own (WPSCViewHeader adds the view description).
class WidgetsElidedLabel : public QLabel
{
    Q_OBJECT
    using Super = QLabel;

public:
    explicit WidgetsElidedLabel(QWidget* parent = nullptr);
    explicit WidgetsElidedLabel(const QString& text, QWidget* parent = nullptr);

    bool IsElided() const { return m_elided; }
    // The width the full text needs (sizeHint().width()), for callers that measure before they lay out.
    qint32 FullWidth() const { return sizeHint().width(); }

    void SetAutoToolTip(bool autoToolTip);
    bool AutoToolTip() const { return m_autoToolTip; }

    QSize minimumSizeHint() const override;

public slots:
    // Same as QLabel::setText; also refreshes the cut state at once (QLabel::setText through a QLabel* refreshes it on the
    // next paint, queued).
    void setText(const QString& text);

signals:
    void ElidedChanged(bool elided);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    QRect textRect() const;
    QString displayText(bool* elided) const;
    void updateElided();
    void scheduleUpdateElided();

    bool m_elided = false;
    bool m_autoToolTip = true;
    bool m_ownToolTip = false;      // the current tool tip was set by AutoToolTip
    bool m_updateScheduled = false; // a queued updateElided is pending (coalesced)
    QString m_measuredText;         // the text updateElided last measured
    qint32 m_measuredWidth = -1;    // the label width updateElided last measured
};

#endif // WIDGETSELIDEDLABEL_H
