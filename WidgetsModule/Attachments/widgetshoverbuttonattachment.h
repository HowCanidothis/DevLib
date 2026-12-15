#ifndef WIDGETSHOVERBUTTONATTACHMENT_H
#define WIDGETSHOVERBUTTONATTACHMENT_H

#include <QObject>
#include <QPointer>
#include <QHash>

#include <SharedModule/internal.hpp>

class QWidget;

// One pane (usually a WidgetsHoverButton) shared by many target widgets, as WidgetsAbstractViewRowAttachment for the
// rows of a view, but for plain widgets: shown over the target under the mouse, in its corner (alignment and offset),
// hidden when the mouse leaves both the target and the pane, or the target is hidden or destroyed.
// The pane is a child of the target's parent (moved there on show), so it may stick out of the target (negative
// offset) and is not deleted with the target. If the parent deletes it, the pane is created again on the next show.
// A target that is not a plain child (a window) is ignored.
class WidgetsHoverButtonAttachment : public QObject
{
    using Super = QObject;
public:
    using FPaneCreator = std::function<QWidget* (WidgetsHoverButtonAttachment*)>;
    using FCanShow = std::function<bool ()>;

    // paneCreator: creates the pane without a parent; called on the first show (and again if the pane was deleted).
    // alignment: corner of the target (Qt::AlignLeft / AlignRight / AlignHCenter with AlignTop / AlignBottom / AlignVCenter).
    // offset: from that corner into the target, in pixels; negative - outside the target.
    WidgetsHoverButtonAttachment(const FPaneCreator& paneCreator, Qt::Alignment alignment = Qt::AlignTop | Qt::AlignRight,
                                 const QPoint& offset = QPoint());

    // The pane is shown on target while the mouse is over it and canShow() (nullptr - always) is true.
    void Attach(QWidget* target, const FCanShow& canShow = nullptr);
    void Detach(QWidget* target);
    // Recomputes the visibility and the position for the target under the mouse (call when canShow may have changed).
    void Update();

    // The target the pane is shown on now; null while hidden.
    QWidget* GetCurrentTarget() const { return m_current.data(); }
    // The pane, null before the first show.
    QWidget* GetPane() const { return m_pane.data(); }

    // QObject interface
public:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* ensurePane();
    void showOn(QWidget* target);
    void hidePane();
    void place();
    bool canShow(QWidget* target) const;
    QWidget* hoveredTarget() const;
    static bool isUnderCursor(const QWidget* widget);

    FPaneCreator m_paneCreator;
    Qt::Alignment m_alignment;
    QPoint m_offset;
    QPointer<QWidget> m_pane;
    QPointer<QWidget> m_current;
    QHash<QObject*, FCanShow> m_targets;
};

#endif // WIDGETSHOVERBUTTONATTACHMENT_H
