#ifndef HORIZONTALSCROLLSTRIP_H
#define HORIZONTALSCROLLSTRIP_H

#include <QWidget>

#include <PropertiesModule/internal.hpp>

class QScrollArea;
class QPushButton;
class QHBoxLayout;

// Horizontal strip of widgets clipped by width.
// Scrollbars are hidden, scrolling - by arrows at the edges (optionally by the wheel).
// No styles: colors, sizes and icons are set by the user (QSS by the buttons' objectName).
class HorizontalScrollStrip : public QFrame
{
    Q_OBJECT
    using Super = QFrame;
    Q_PROPERTY(qint32 spacing MEMBER Spacing);

public:
    HorizontalScrollStrip(QWidget* parent = nullptr);

    void Clear();                        // removes all items (deleteLater)
    void AddWidget(QWidget* widget);     // the widget becomes a child of the strip
    void InsertWidget(qint32 index, QWidget* widget); // insertion by index into the layout
    void RemoveWidget(QWidget* widget);  // removes from the strip, ownership goes to the caller

    // true (default): arrows are visible only on overflow.
    // false: arrows are always visible, inactive at the edges.
    void SetAutoHideArrows(bool autoHide);
    bool IsAutoHideArrows() const { return m_autoHideArrows; }

    // Horizontal scrolling by the mouse wheel (via WidgetScrollAreaWrapper::AddScrollByWheel).
    void EnableWheelScrolling();

    // Shows the right end of the content and keeps it there while the content width changes (the layout of added items
    // is applied later), until the user scrolls (arrows, wheel).
    void ScrollToEnd();

    QPushButton* GetLeftButton() const { return m_leftButton; }
    QPushButton* GetRightButton() const { return m_rightButton; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    LocalPropertyInt Spacing;            // spacing between items, 8 by default

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void scrollByStep(qint32 direction); // -1 left, +1 right
    void updateArrowsVisibility();       // the only place of the arrow visibility policy
    void updateArrowsEnabled();
    bool isOverflow() const;

    QPushButton* m_leftButton;
    QPushButton* m_rightButton;
    QScrollArea* m_scrollArea;
    QWidget* m_content;
    QHBoxLayout* m_layout;
    bool m_autoHideArrows;
    bool m_scrollToEnd; // ScrollToEnd: follow the right end on range changes
};

#endif // HORIZONTALSCROLLSTRIP_H
