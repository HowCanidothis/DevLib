import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Date only field, the web DatePickerMenu (Magnetic Model Date): the calendar icon before an underlined read-only field with
// the caption above; a click opens the month calendar (v-date-picker: the month and year title that switches to the years,
// the < > month buttons, the week days, the day grid - the picked day primary, today outlined).
// date: "yyyy-MM-dd" ("" - no date; a binding, e.g. props.<name>). Picking a day (or the clear button, clearable) emits
// edited(date) with the new ISO date ("" when cleared): the handler writes it (props.<name> = date), the field shows the
// bound date again. The date is shown in displayFormat, by default the short date format of the application locale with a
// four digit year.
// editable: false - read-only (the value dimmed, no calendar); enabled: false dims the field.
// mandatory / errorText / hasError: as StringField (mandatory - no date is an error).
// objectName of the field: free; the clickable field inside is "datefield" (autotests: click it to open the calendar).
ColumnLayout {
    id: root

    property string label
    property string date
    property bool editable: true
    property bool clearable: true
    property string displayFormat

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    readonly property bool hasError: errorText !== "" || (mandatory && current === null)

    readonly property var current: parse(date) // the bound date as a JS Date, null when empty or invalid

    signal edited(string date)

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    readonly property int iconSize: 24 // mdi icons of the web fields (v-icon default size)
    readonly property int iconGap: 8

    function parse(text) {
        var match = /^(\d{4})-(\d{1,2})-(\d{1,2})$/.exec(text)
        if(match === null) {
            return null
        }
        var value = new Date(Number(match[1]), Number(match[2]) - 1, Number(match[3]))
        return isNaN(value.getTime()) ? null : value
    }

    function format(value) {
        var pattern = displayFormat !== "" ? displayFormat : Qt.locale().dateFormat(Locale.ShortFormat)
        if(pattern.indexOf("yyyy") === -1) {
            pattern = pattern.replace("yy", "yyyy")
        }
        return Qt.formatDate(value, pattern)
    }

    function pick(value) {
        popup.close()
        root.edited(value !== null ? Qt.formatDate(value, "yyyy-MM-dd") : "")
    }

    function sameDay(a, b) {
        return a !== null && b !== null && a.getFullYear() === b.getFullYear() && a.getMonth() === b.getMonth()
                && a.getDate() === b.getDate()
    }

    // An mdi icon: a path of the 24x24 view box filled with the color
    component PathIcon: Canvas {
        id: pathIcon
        property string path
        property color color: Theme.icon
        implicitWidth: 24
        implicitHeight: 24
        onPathChanged: requestPaint()
        onColorChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = pathIcon.color
            ctx.path = pathIcon.path
            ctx.fill()
        }
    }

    Text {
        text: root.label
        color: root.hasError ? Theme.error : field.activeFocus || popup.visible ? Theme.accent : Theme.textLabel
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideRight
        Layout.fillWidth: true
        Layout.leftMargin: root.iconSize + root.iconGap // the caption of the field, after the prepended icon
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: root.iconGap

        // mdi-calendar (the prepend icon of the web field)
        PathIcon {
            path: "M19,19H5V8H19M16,1V3H8V1H6V3H5C3.89,3 3,3.89 3,5V19A2,2 0 0,0 5,21H19A2,2 0 0,0 21,19V5C21,3.89 20.1,3 19,3H18V1M17,12H12V17H17V12Z"
            color: root.enabled ? Theme.icon : Theme.textDisabled
            opacity: root.enabled ? 1.0 : Theme.iconDisabledOpacity
            Layout.alignment: Qt.AlignVCenter
        }

        AbstractButton {
            id: field
            objectName: "datefield"
            Layout.fillWidth: true
            implicitHeight: Theme.controlHeight
            hoverEnabled: true
            focusPolicy: root.editable ? Qt.StrongFocus : Qt.NoFocus
            leftPadding: 0 // the value starts under the caption, as on the web
            rightPadding: clear.visible ? clear.width + Theme.controlSpacing : Theme.controlPadding
            topPadding: 0
            bottomPadding: 0
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontText

            onClicked: {
                if(!root.editable) {
                    return
                }
                popup.toggle()
            }

            contentItem: Text {
                text: root.current !== null ? root.format(root.current) : ""
                font: field.font
                color: !field.enabled ? Theme.textDisabled : !root.editable ? Theme.textLabel : Theme.text
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            // Underlined field as on the web: see MeasurementField
            background: Item {
                implicitHeight: Theme.controlHeight

                Rectangle {
                    readonly property bool focused: (field.activeFocus || popup.visible) && root.editable
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: focused ? 2 : 1
                    color: root.hasError && field.enabled ? Theme.error
                         : !root.editable || !field.enabled ? Theme.fieldLineReadOnly
                         : focused ? Theme.borderFocus
                         : field.hovered ? Theme.borderHover : Theme.fieldLine
                }
            }

            // mdi-close-circle: the clear button of the web clearable field (on hover or while the calendar is open)
            PathIcon {
                id: clear
                path: "M12,2C17.53,2 22,6.47 22,12C22,17.53 17.53,22 12,22C6.47,22 2,17.53 2,12C2,6.47 6.47,2 12,2M15.59,7L12,10.59L8.41,7L7,8.41L10.59,12L7,15.59L8.41,17L12,13.41L15.59,17L17,15.59L13.41,12L17,8.41L15.59,7Z"
                visible: root.clearable && root.editable && field.enabled && root.current !== null
                         && (field.hovered || clearArea.containsMouse || popup.visible)
                opacity: clearArea.containsMouse ? 1.0 : 0.5
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                z: 1

                MouseArea {
                    id: clearArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.pick(null)
                }
            }
        }
    }

    // The error under the field: see StringField
    Text {
        text: root.errorText !== "" ? root.errorText : qsTr("Required field")
        visible: root.hasError
        color: Theme.error
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        Layout.leftMargin: root.iconSize + root.iconGap
        Layout.topMargin: Theme.messageSpacing - root.spacing
    }

    // The calendar (v-date-picker in a v-menu, offset 2 under the field): a top-level window, not clipped in a low form
    PopupWindow {
        id: popup

        readonly property int cellSize: 40
        readonly property int firstYear: 1900
        readonly property int lastYear: 2100
        property int viewYear: 2000
        property int viewMonth: 0 // 0..11
        property bool yearsMode: false
        readonly property int firstDayOfWeek: Qt.locale().firstDayOfWeek // 0 - Sunday, as Date.getDay()
        readonly property int offset: (new Date(viewYear, viewMonth, 1).getDay() - firstDayOfWeek + 7) % 7
        readonly property int daysInMonth: new Date(viewYear, viewMonth + 1, 0).getDate()

        function shiftMonth(steps) {
            var month = viewMonth + steps
            viewYear += Math.floor(month / 12)
            viewMonth = (month % 12 + 12) % 12
        }

        anchorItem: field
        padding: 12

        onAboutToShow: {
            var shown = root.current !== null ? root.current : new Date()
            viewYear = shown.getFullYear()
            viewMonth = shown.getMonth()
            yearsMode = false
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: Theme.controlSpacing

            // The title (month and year, a click switches to the years) and the month buttons
            RowLayout {
                Layout.fillWidth: true
                spacing: 0

                AbstractButton {
                    id: monthTitle
                    objectName: "datefieldtitle"
                    hoverEnabled: true
                    leftPadding: Theme.controlPadding
                    rightPadding: Theme.controlSpacing
                    implicitHeight: 36
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontText
                    onClicked: popup.yearsMode = !popup.yearsMode

                    contentItem: RowLayout {
                        spacing: 0

                        Text {
                            text: Qt.locale().standaloneMonthName(popup.viewMonth, Locale.LongFormat) + " " + popup.viewYear
                            font: monthTitle.font
                            color: Theme.text
                            verticalAlignment: Text.AlignVCenter
                        }

                        // mdi-menu-down
                        PathIcon {
                            path: "M7,10L12,15L17,10H7Z"
                            rotation: popup.yearsMode ? 180 : 0
                        }
                    }

                    background: Rectangle {
                        radius: Theme.radius
                        color: monthTitle.hovered ? Theme.listHover : "transparent"
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Repeater {
                    // mdi-chevron-left / mdi-chevron-right
                    model: [
                        { step: -1, path: "M15.41,16.58L10.83,12L15.41,7.41L14,6L8,12L14,18L15.41,16.58Z" },
                        { step: 1, path: "M8.59,16.58L13.17,12L8.59,7.41L10,6L16,12L10,18L8.59,16.58Z" }
                    ]

                    AbstractButton {
                        id: monthButton
                        visible: !popup.yearsMode
                        hoverEnabled: true
                        implicitWidth: 36
                        implicitHeight: 36
                        onClicked: popup.shiftMonth(modelData.step)

                        contentItem: Item {
                            PathIcon {
                                anchors.centerIn: parent
                                path: modelData.path
                                color: Theme.text
                            }
                        }

                        background: Rectangle {
                            radius: width / 2
                            color: monthButton.hovered ? Theme.listHover : "transparent"
                        }
                    }
                }
            }

            // The week days
            Row {
                visible: !popup.yearsMode

                Repeater {
                    model: 7

                    Text {
                        width: popup.cellSize
                        height: 32
                        text: Qt.locale().dayName((popup.firstDayOfWeek + index) % 7, Locale.NarrowFormat)
                        color: Theme.textLabel
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            // The days of the month (6 weeks; the days of the next and previous months are not shown, as on the web)
            Grid {
                visible: !popup.yearsMode
                columns: 7

                Repeater {
                    model: 42

                    AbstractButton {
                        id: day
                        readonly property int number: index - popup.offset + 1
                        readonly property bool inMonth: number >= 1 && number <= popup.daysInMonth
                        readonly property var value: new Date(popup.viewYear, popup.viewMonth, number)
                        readonly property bool picked: inMonth && root.sameDay(value, root.current)
                        readonly property bool today: inMonth && root.sameDay(value, new Date())

                        width: popup.cellSize
                        height: popup.cellSize
                        enabled: inMonth
                        hoverEnabled: true
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontText
                        onClicked: root.pick(value)

                        contentItem: Text {
                            text: day.inMonth ? day.number : ""
                            font: day.font
                            color: day.picked ? "#ffffff" : Theme.text
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            anchors.centerIn: parent
                            width: popup.cellSize - 4
                            height: width
                            radius: width / 2
                            visible: day.inMonth
                            color: day.picked ? Theme.accent : day.hovered ? Theme.listHover : "transparent"
                            border.width: day.today && !day.picked ? 1 : 0
                            border.color: Theme.text
                        }
                    }
                }
            }

            // The years (the title switches to them): a pick shows the month of that year
            GridView {
                id: years
                visible: popup.yearsMode
                Layout.preferredWidth: 7 * popup.cellSize
                Layout.preferredHeight: 32 + 6 * popup.cellSize + Theme.controlSpacing // the place of the days
                cellWidth: width / 3
                cellHeight: popup.cellSize
                clip: true
                model: popup.lastYear - popup.firstYear + 1
                ScrollBar.vertical: ScrollBar {}

                onVisibleChanged: {
                    if(visible) {
                        positionViewAtIndex(popup.viewYear - popup.firstYear, GridView.Center)
                    }
                }

                delegate: AbstractButton {
                    id: year
                    readonly property int value: popup.firstYear + index
                    width: years.cellWidth
                    height: years.cellHeight
                    hoverEnabled: true
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontText
                    onClicked: {
                        popup.viewYear = value
                        popup.yearsMode = false
                    }

                    contentItem: Text {
                        text: year.value
                        font: year.font
                        color: year.value === popup.viewYear ? "#ffffff" : Theme.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        anchors.centerIn: parent
                        width: 72
                        height: 32
                        radius: height / 2
                        color: year.value === popup.viewYear ? Theme.accent : year.hovered ? Theme.listHover : "transparent"
                    }
                }
            }
        }
    }
}
