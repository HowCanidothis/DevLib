import QtQuick 2.15
import QtQuick.Window 2.15
import DevLib 1.0

// A popup in a top-level window (Qt.Popup) under an item: the lists and the calendar of the fields. A Popup of Quick Controls
// is drawn inside the QQuickWidget and is clipped in a low form (QML_MIGRATION.md, "Popups"); this window is not. It opens
// under anchorItem (offset px lower: 2 as the web v-menu of the date field, 4 for the lists), above it when the screen has no
// room below, and is kept on the
// screen; a press outside closes it (Qt.Popup), Escape too. The content goes into the rounded menu plate (Theme.popupBackground)
// with padding; the window takes the implicit size of the content (width at least minimumContentWidth).
// Internal type of the DevLib fields (qmldir: internal).
Window {
    id: root

    property Item anchorItem
    property int padding: Theme.containerPadding
    property int minimumContentWidth: 0
    property int offset: 2 // the gap between the anchor item and the window
    default property alias content: container.data
    readonly property Item popupContent: container.children.length > 0 ? container.children[0] : null
    readonly property bool opened: visible

    property double closedAt: 0 // the press that closed the window also reaches the field: it must not open it again

    signal aboutToShow()

    function open() {
        if(anchorItem === null) {
            return
        }
        aboutToShow()
        var below = anchorItem.mapToGlobal(0, anchorItem.height + offset)
        var above = anchorItem.mapToGlobal(0, -offset)
        var left = Screen.virtualX
        var top = Screen.virtualY
        var right = left + Screen.desktopAvailableWidth
        var bottom = top + Screen.desktopAvailableHeight
        x = Math.max(left, Math.min(below.x, right - width))
        y = below.y + height <= bottom ? below.y : Math.max(top, above.y - height)
        show()
        requestActivate()
        keys.forceActiveFocus()
    }

    // A click on the field toggles the window; the press that just closed it does not open it again
    function toggle() {
        if(visible) {
            close()
        } else if(Date.now() - closedAt > 250) {
            open()
        }
    }

    flags: Qt.Popup | Qt.FramelessWindowHint | Qt.NoDropShadowWindowHint
    transientParent: null // not the hidden offscreen window of the QQuickWidget
    color: "transparent" // the rounded plate (QQuickWindow takes an alpha buffer for a transparent color)
    width: Math.max(minimumContentWidth, popupContent !== null ? popupContent.implicitWidth : 0) + 2 * padding
    height: (popupContent !== null ? popupContent.implicitHeight : 0) + 2 * padding

    // A press in another window takes the activation: the popup closes, as a menu
    onActiveChanged: {
        if(!active && visible) {
            close()
        }
    }

    onVisibleChanged: {
        if(!visible) {
            closedAt = Date.now()
        }
    }

    // The plate with the hairline edge of the Widgets menus (QMenu: 1px @cTheme.sheetBorder, Cloud menu-shadow): without it the
    // white light-theme calendar / list had no visible panel on the white page (R3-38)
    Rectangle {
        anchors.fill: parent
        radius: Theme.radius
        color: Theme.popupBackground
        border.width: 1
        border.color: Theme.tokens.sheetBorder !== undefined ? Theme.tokens.sheetBorder : Theme.filledBorder
    }

    // Escape closes; the content item with focus: true takes the keys first (the list of EnumField)
    FocusScope {
        id: keys
        anchors.fill: parent
        focus: true
        Keys.onEscapePressed: root.close()

        Item {
            id: container
            anchors.fill: parent
            anchors.margins: root.padding
        }
    }
}
