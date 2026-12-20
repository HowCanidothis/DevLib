#ifndef WIDGETSDIRTYFRAME_H
#define WIDGETSDIRTYFRAME_H

#include <QFrame>

#include <PropertiesModule/internal.hpp>

// The ring of a card (spec D 3.8; the web BaseWrapper .wrapper-border): a 2px frame over the card, the radius of the card, not
// taking any place - a child QFrame "DirtyFrameBorder", transparent for the mouse, above the other children, following the card
// size. Two sources, dirty wins (Cloud: show-border over drawerIsShow):
// - dirty ("unsaved changes", warning): Bind;
// - drawer (the card owns the open drawer, accent): the property a_ring of the card, written by the drawer host ("drawer" /
//   "none"; "dirty" written by other code counts as dirty until "none").
// The card keeps a_ring = the shown ring (none | drawer | dirty: the ui_tree readout); the frame has the style properties
// a_ringFrame, a_ring and a_dirty (style/style.qss: QFrame[a_ringFrame=true][a_ring=...]; QFrame[a_dirty=true] - the same
// warning frame on any QFrame that sets the property itself).
class WidgetsDirtyFrame : public QFrame
{
    using Super = QFrame;
public:
    // frame: the section / card; dirty: e.g. a property that follows EditingObject::IsDirty (OnDirtyChanged). The connection
    // goes to connections (the container of the owner of frame: dirty may live longer than frame). Binding the same widget
    // again reuses its frame.
    static void Bind(QWidget* frame, LocalPropertyBool* dirty, const DispatcherConnectionsSafe& connections);
    // The ring of a card without a dirty source (DockWidgetsContainer): follows a_ring of the card only. The existing frame of
    // the card is reused.
    static WidgetsDirtyFrame* Install(QWidget* card);

private:
    explicit WidgetsDirtyFrame(QWidget* target);

    static WidgetsDirtyFrame* find(QWidget* card);
    void setDirty(bool dirty);
    // The a_ring value written to the card by its owner (the drawer host).
    void takeRequest();
    void apply();
    bool eventFilter(QObject* watched, QEvent* event) override;

    QWidget* m_target;
    bool m_dirty = false;    // Bind
    bool m_external = false; // a_ring "dirty" written to the card by other code
    bool m_drawer = false;   // a_ring "drawer" written to the card
    bool m_applying = false; // apply writes a_ring of the card itself
};

#endif // WIDGETSDIRTYFRAME_H
