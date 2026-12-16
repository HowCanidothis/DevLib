#ifndef WIDGETSDIRTYFRAME_H
#define WIDGETSDIRTYFRAME_H

#include <QFrame>

#include <PropertiesModule/internal.hpp>

// The "unsaved changes" frame of a section / card (the web BaseWrapper show-border: a 3px warning frame over the card, radius
// of the card, not taking any place). Bind puts a frame over the widget (a child QFrame "DirtyFrameBorder", transparent for
// the mouse, above the other children, following the widget size) and shows it while dirty is true; the frame has the style
// property a_dirty (style/style.qss: QFrame[a_dirty=true] - the same frame on any QFrame that sets the property itself).
class WidgetsDirtyFrame : public QFrame
{
    using Super = QFrame;
public:
    // frame: the section / card; dirty: e.g. a property that follows EditingObject::IsDirty (OnDirtyChanged). The connection
    // goes to connections (the container of the owner of frame: dirty may live longer than frame). Binding the same widget
    // again reuses its frame.
    static void Bind(QWidget* frame, LocalPropertyBool* dirty, const DispatcherConnectionsSafe& connections);

private:
    explicit WidgetsDirtyFrame(QWidget* target);

    bool eventFilter(QObject* watched, QEvent* event) override;

    QWidget* m_target;
};

#endif // WIDGETSDIRTYFRAME_H
