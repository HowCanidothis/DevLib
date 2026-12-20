#ifndef WIDGETSDRAWERHOST_H
#define WIDGETSDRAWERHOST_H

#include <QFrame>
#include <QPointer>
#include <QVector>

#include <functional>

#include <PropertiesModule/internal.hpp>
#include "WidgetsModule/widgetsdeclarations.h"

class QTimer;
class WidgetsDrawer;
class WidgetsDrawerHost;

// The home of a drawer in its view (spec D 3.3, "borrowed while open"): a hidden child of the view that takes the place of the
// drawer in its splitter / layout (or a free child of the drawer parent for a drawer over its view). The drawer lives in the slot
// while it is closed: findChild from the view works as before. A drawer host borrows the drawer while it is open (the slot lists
// it in ApiExternalChildren for the autotests API) and gives it back on close. Inline (no host: dialogs, views outside a dock
// area) the slot itself is the panel: shown in the place of the drawer with the drawer inside.
// The slot dies with the view: a borrowed drawer is deleted with it synchronously (as the drawer died with the view before).
class WidgetsDrawerHomeSlot : public QWidget
{
    Q_OBJECT
    using Super = QWidget;
public:
    // The slot of the drawer, created in the place of the drawer on the first call (the drawer must have a parent).
    static WidgetsDrawerHomeSlot* Ensure(WidgetsDrawer* drawer);
    static WidgetsDrawerHomeSlot* Of(const WidgetsDrawer* drawer);
    ~WidgetsDrawerHomeSlot() override;

    WidgetsDrawer* Drawer() const;
    // The widget where the drawer lives (the view or its splitter): the owner of an open drawer (visibility, enabled)
    QWidget* Home() const { return parentWidget(); }
    // The drawer is in the slot (not borrowed by a host)
    bool IsHome() const;
    WidgetsDrawerHost* Host() const;

    // Inline mode: the slot is shown in the place of the drawer (width - its maximum width; a free slot lies at the right edge
    // of its parent). The drawer explicitly hidden by its view keeps the slot hidden.
    void SetInlineOpen(bool open, qint32 width = WidgetsDrawerWidth());
    bool InlineOpen() const { return m_inlineOpen; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    friend class WidgetsDrawerHost;
    explicit WidgetsDrawerHomeSlot(WidgetsDrawer* drawer);
    void lend(WidgetsDrawerHost* host); // the drawer leaves for the host (the host reparents it)
    void takeBack();                    // the drawer comes back (hidden with the slot)
    void updateInline();

    QPointer<WidgetsDrawer> m_drawer;
    QPointer<WidgetsDrawerHost> m_host;
    bool m_free = false;       // not in a splitter / layout: inline it lies over the right edge of its parent
    bool m_inlineOpen = false;
    qint32 m_inlineWidth = 0;
    bool m_moving = false;     // the drawer is being reparented: its show / hide events are ours
    QSize m_minimumSize;       // the drawer size limits, restored on its return
    QSize m_maximumSize;
    bool m_forceDisabled = false; // the drawer was disabled explicitly before it was lent
};

// Scrim under an overlay drawer (objectName DrawerScrim, color - drawer.qss): a press closes the drawer and is consumed.
class WidgetsDrawerScrim : public QFrame
{
    Q_OBJECT
    using Super = QFrame;
public:
    explicit WidgetsDrawerScrim(WidgetsDrawerHost* host);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    WidgetsDrawerHost* m_host;
};

// The shadow of an overlay sheet (theme token sheetShadow, offset 0,12, blur 40), painted under the drawer, over the scrim.
class WidgetsDrawerShadow : public QWidget
{
    Q_OBJECT
    using Super = QWidget;
public:
    explicit WidgetsDrawerShadow(QWidget* parent);
    // The sheet rectangle in the parent coordinates: the widget covers it with the shadow margins
    void SetSheet(const QRect& sheet, qint32 radius);

    static constexpr qint32 OffsetY = 12;
    static constexpr qint32 Blur = 40;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QRect m_sheet; // in own coordinates
    qint32 m_radius = 0;
};

// The resize handle on the left edge of the drawer (objectName DrawerResizeHandle, 11px: 5 out, the edge, 5 in; look - drawer.qss,
// property a_hovered under the mouse and while dragging). The right edge of the drawer stays.
class WidgetsDrawerResizeHandle : public QWidget
{
    Q_OBJECT
    using Super = QWidget;
public:
    explicit WidgetsDrawerResizeHandle(WidgetsDrawerHost* host);

    static constexpr qint32 GrabWidth = 11;

protected:
    bool event(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void setHovered(bool hovered);

    WidgetsDrawerHost* m_host;
    bool m_dragging = false;
    qint32 m_startX = 0;
    qint32 m_startWidth = 0;
};

// The drawer host of a window (spec D 3.2): the right edge of the work area (the DockArea of the main window and of every
// floating window). Settings drawers of the cards open here: overlay (not pinned: a sheet over the work area, a scrim, a click
// outside closes) or docked (pinned: a column at the right edge, the work area narrower). One drawer open in the application
// (RegisterExclusive / CloseOthers); nested drawers stack over their parent (OpenChild / Back). The pin and the width are global
// user settings (QSettings Drawer/Pinned, Drawer/Width). Automation: objectName DrawerHost, a_drawerPinned, a_uiState; children
// DrawerScrim, DrawerResizeHandle, DrawerStage (the drawers).
class WidgetsDrawerHost : public QWidget
{
    Q_OBJECT
    using Super = QWidget;
    // Metrics from drawer.qss (spec D 3.4): overlay x = w - inset - dw, y = inset, h = h - inset - gapBottom; docked top
    // dockedGapTop, bottom gapBottom
    Q_PROPERTY(int inset READ inset WRITE setInset)
    Q_PROPERTY(int dockedGapTop READ dockedGapTop WRITE setDockedGapTop)
    Q_PROPERTY(int gapBottom READ gapBottom WRITE setGapBottom)
public:
    ~WidgetsDrawerHost() override;

    // Puts a host in the place of content (in the splitter / layout of its parent) with content inside. Call before content is
    // shown (it is reparented). Once per content: a second call returns the existing host.
    static WidgetsDrawerHost* Install(QWidget* content);
    // The host of the window of widget (the nearest one up its parents within its window), nullptr - no host (inline)
    static WidgetsDrawerHost* For(const QWidget* widget);
    // The host where the drawer is open now, nullptr - closed or inline
    static WidgetsDrawerHost* HostOf(const WidgetsDrawer* drawer);

    // Global user settings: the pin (default false, as Cloud) and the drawer width (default WidgetsDrawerWidth(), clamped on use)
    static LocalPropertyBool& Pinned();
    static LocalPropertyInt& Width();
    static void SaveWidth();
    // Width limits (Cloud): min = WidgetsDrawerWidth(), max = min(2 * min, host width / 2)
    static qint32 MinimumWidth();
    qint32 MaximumWidth() const;
    // The width of the open drawer: Width() clamped to the limits of this host
    qint32 DrawerWidth() const;

    using FClosed = std::function<void ()>;
    // Opens drawer as the root drawer of this host, closing the open one (its onClosed is called). owner - the widget where the
    // drawer lives (the drawer follows its enabled state; hidden / moved to another window - the drawer closes); the card of the
    // owner (a_card) gets a_ring = drawer. onClosed - called when the host closes the drawer (scrim, owner, close button, another
    // drawer), not when the caller closes it by Close(). focusBack - takes the focus on close if the focus was in the drawer.
    bool Open(WidgetsDrawer* drawer, QWidget* owner, const FClosed& onClosed = nullptr, QWidget* focusBack = nullptr);
    // A nested drawer over parent (open in this host): the same place and mode, no own scrim; Back closes it.
    bool OpenChild(WidgetsDrawer* parent, WidgetsDrawer* child, const FClosed& onClosed = nullptr);
    // Closes the drawer and the drawers over it (the root - everything)
    void Close(WidgetsDrawer* drawer);
    void CloseAll();
    // Closes the top nested drawer; false - no nested drawer
    bool Back();

    bool IsOpen() const { return !m_stack.isEmpty(); }
    WidgetsDrawer* Current() const;
    WidgetsDrawer* Root() const;
    // 0 - the root, -1 - not open here
    qint32 Level(const WidgetsDrawer* drawer) const;
    QWidget* Owner() const;
    QWidget* Content() const { return m_content; }
    // overlay | docked
    QString Mode() const;

    // One open drawer in the application (Cloud CLOSE_ALL_DRAWERS_WITH_SETTINGS): the gear bindings register here.
    static void RegisterExclusive(QWidget* drawer, const std::function<bool ()>& isOpen, const std::function<void ()>& close);
    // Closes every registered drawer except opened
    static void CloseOthers(const QWidget* opened);
    // Closes the registered drawer if it is open
    static void CloseRegistered(const QWidget* drawer);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    int inset() const { return m_inset; }
    void setInset(int inset);
    int dockedGapTop() const { return m_dockedGapTop; }
    void setDockedGapTop(int gap);
    int gapBottom() const { return m_gapBottom; }
    void setGapBottom(int gap);

protected:
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    friend class WidgetsDrawerHomeSlot;
    friend class WidgetsDrawerResizeHandle;
    explicit WidgetsDrawerHost();

    struct Entry
    {
        QPointer<WidgetsDrawer> Drawer;
        WidgetsDrawer* Raw = nullptr; // the key after the drawer is destroyed
        QPointer<QWidget> Owner;
        QPointer<QWidget> FocusBack;
        FClosed OnClosed;
        QString OwnerName;
        QMetaObject::Connection Destroyed;
    };

    bool push(WidgetsDrawer* drawer, QWidget* owner, const FClosed& onClosed, QWidget* focusBack);
    void closeFrom(qint32 index, bool callbacks);
    // The drawer goes away without callbacks (its slot is destroyed, the drawer is destroyed)
    void detach(WidgetsDrawer* drawer);
    void detachRaw(WidgetsDrawer* raw);
    void release(Entry& entry, bool giveBack);
    void relayout();
    void scheduleRelayout();
    void checkOwners();
    void applyEnabled(const Entry& entry);
    void setRingCard(QWidget* card);
    void setOutsideFilter(bool on);
    void updateUiState(bool open, const QRect& sheet);
    static QWidget* cardOf(QWidget* owner);
    static QString ownerNameOf(QWidget* owner);

    QWidget* m_content = nullptr;
    WidgetsDrawerScrim* m_scrim;
    WidgetsDrawerShadow* m_shadow;
    QWidget* m_stage;
    WidgetsDrawerResizeHandle* m_handle;
    QTimer* m_relayoutTimer;
    QVector<Entry> m_stack;
    QPointer<QWidget> m_ringCard;
    bool m_outsideFilter = false;
    bool m_moving = false;
    bool m_ownersCheckQueued = false;
    int m_inset = 12;
    int m_dockedGapTop = 4;
    int m_gapBottom = 8;
    qint32 m_sheetRadius = 16;
    QString m_uiState;
    DispatcherConnectionsSafe m_connections;
};

#endif // WIDGETSDRAWERHOST_H
