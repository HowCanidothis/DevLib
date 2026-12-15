import QtQuick 2.15
import QtQuick.Controls 2.15
import DevLib 1.0

// Flat square button with an icon, the look of a QPushButton with ButtonRole::Icon.
// iconName: name of an icon of IconsManager (the names of ActionIcons, Icons: "Delete" = ActionIcons::Delete), served
// by the image provider "devlibicons" (QmlIconProvider) with the palette IconsManager gives it.
AbstractButton {
    id: root

    property string iconName

    implicitWidth: Theme.iconSize + 2 * Theme.iconPadding
    implicitHeight: implicitWidth
    padding: Theme.iconPadding
    hoverEnabled: true

    contentItem: Image {
        // IconsRevision (QmlEngine root context): reloads the pixmap when the icon palette changes
        source: root.iconName !== "" ? "image://devlibicons/" + root.iconName + "?" + IconsRevision.value : ""
        sourceSize: Qt.size(Theme.iconSize, Theme.iconSize)
        fillMode: Image.PreserveAspectFit
        opacity: root.enabled ? 1.0 : Theme.iconDisabledOpacity
    }

    background: Rectangle {
        radius: Theme.radius
        color: !root.enabled ? Theme.disabledBackground
             : root.hovered || root.pressed || root.checked ? Theme.hover : "transparent"
    }
}
