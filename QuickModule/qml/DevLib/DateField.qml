import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Shapes 1.15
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
// filled: a filled tile with the caption inside instead of the underline (Cloud .ai-filled-form, see MeasurementField);
// the calendar icon is then inside the tile at the start, before the caption and the value (Cloud wellboreInfo): the prepend
// rect of the Widgets tile (Theme.filledIconSize, centered at Theme.filledPrependCenterX, opacity .7), the caption and the
// value from Theme.filledPrependTextLeft; the clear button is the append icon. Read-only (a locked form): no calendar and
// no indent for it (spec A Q4, WP3-06).
ColumnLayout {
    id: root

    property string label
    property string date
    property bool editable: true
    // R1-82: the hint over a field made read-only by the padlock of its form (editable: false on an enabled field; the computed fields
    // are enabled: false and get none). Set it empty for a field read-only for another reason.
    property string lockedToolTip: qsTr("Locked %1 click the padlock to edit").arg("\u2014")
    property bool clearable: true
    property string displayFormat

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    readonly property bool hasError: errorText !== "" || (mandatory && current === null)
    property bool filled: Theme.inFilledForm(root)

    readonly property var current: parse(date) // the bound date as a JS Date, null when empty or invalid

    signal edited(string date)

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    readonly property int iconSize: 24 // mdi icons of the web fields (v-icon default size)
    readonly property int iconGap: 8
    readonly property string calendarPath: "M19,19H5V8H19M16,1V3H8V1H6V3H5C3.89,3 3,3.89 3,5V19A2,2 0 0,0 5,21H19A2,2 0 0,0 21,19V5C21,3.89 20.1,3 19,3H18V1M17,12H12V17H17V12Z" // mdi-calendar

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

    // mdi-calendar of the web field drawn with rectangles in the 24x24 view box (the frame 3..21 with radius 2 and 2px sides, the
    // top bar to 8, the rings 6..8 / 16..18 from 1 to 3, the day 12..17): the same glyph as the Widgets tile paints. Rectangles,
    // not a Shape: the Shape fill of the tile icon rendered near-black in dark (R3-01).
    component CalendarIcon: Item {
        id: calendarIcon
        property color color: Theme.icon
        property real size: 24
        readonly property real unit: size / 24
        implicitWidth: size
        implicitHeight: size

        Rectangle { // the frame
            x: 3 * calendarIcon.unit
            y: 3 * calendarIcon.unit
            width: 18 * calendarIcon.unit
            height: 18 * calendarIcon.unit
            radius: 2 * calendarIcon.unit
            color: "transparent"
            border.width: 2 * calendarIcon.unit
            border.color: calendarIcon.color
        }
        Rectangle { // the top bar (rounded top corners)
            x: 3 * calendarIcon.unit
            y: 3 * calendarIcon.unit
            width: 18 * calendarIcon.unit
            height: 5 * calendarIcon.unit
            radius: 2 * calendarIcon.unit
            color: calendarIcon.color
        }
        Rectangle { // the top bar (square bottom edge)
            x: 3 * calendarIcon.unit
            y: 5 * calendarIcon.unit
            width: 18 * calendarIcon.unit
            height: 3 * calendarIcon.unit
            color: calendarIcon.color
        }
        Rectangle { // the left ring
            x: 6 * calendarIcon.unit
            y: 1 * calendarIcon.unit
            width: 2 * calendarIcon.unit
            height: 3 * calendarIcon.unit
            color: calendarIcon.color
        }
        Rectangle { // the right ring
            x: 16 * calendarIcon.unit
            y: 1 * calendarIcon.unit
            width: 2 * calendarIcon.unit
            height: 3 * calendarIcon.unit
            color: calendarIcon.color
        }
        Rectangle { // the day
            x: 12 * calendarIcon.unit
            y: 12 * calendarIcon.unit
            width: 5 * calendarIcon.unit
            height: 5 * calendarIcon.unit
            color: calendarIcon.color
        }
    }

    // An mdi icon: a path of the 24x24 view box filled with the color, drawn size x size (the tile icons are 20, as the
    // Widgets tile). A Shape, not a Canvas: scene graph geometry is rebuilt with the scene graph, a Canvas lost its painting
    // when the page was reused (WP2-07). No layer: a multisampled layer per icon inside the QQuickWidget kept the light colors
    // in dark (WP3-01); the edges are not multisampled. The winding fill as the Canvas (nonzero) for the holes of the mdi paths.
    component PathIcon: Item {
        id: pathIcon
        property string path
        property color color: Theme.icon
        property real size: 24
        implicitWidth: size
        implicitHeight: size

        Shape {
            anchors.centerIn: parent
            width: 24
            height: 24
            scale: pathIcon.size / 24 // the view box scaled around the center
            antialiasing: true

            ShapePath {
                fillColor: pathIcon.color
                fillRule: ShapePath.WindingFill
                strokeColor: "transparent"
                strokeWidth: -1
                PathSvg { path: pathIcon.path }
            }
        }
    }

    Text {
        visible: !root.filled // the tile shows the caption inside
        text: root.label
        color: root.hasError ? Theme.error : field.activeFocus || popup.visible ? Theme.accent : Theme.textLabel
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideRight
        Layout.fillWidth: true
        // the caption of the field, after the prepended icon; read-only: no icon, no indent (WP3-06)
        Layout.leftMargin: root.editable ? root.iconSize + root.iconGap : 0
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: root.iconGap

        // mdi-calendar (the prepend icon of the web field); the tile has it inside
        // Read-only (a locked form): no calendar, as a locked Widgets date field (the calendar button is hidden); the caption
        // drops its indent too, so the value stays under it
        CalendarIcon {
            visible: !root.filled && root.editable
            color: root.enabled ? Theme.icon : Theme.textDisabled
            opacity: root.enabled ? 1.0 : Theme.iconDisabledOpacity
            Layout.alignment: Qt.AlignVCenter
        }

        AbstractButton {
            id: field
            objectName: "datefield"
            Layout.fillWidth: true
            implicitHeight: root.filled ? Theme.filledHeight : Theme.controlHeight
            hoverEnabled: true
            focusPolicy: root.editable ? Qt.StrongFocus : Qt.NoFocus
            // R1-82: the padlock hint while the form is locked (lockedToolTip)
            ToolTip.visible: hovered && !root.editable && enabled && root.lockedToolTip !== ""
            ToolTip.text: root.lockedToolTip
            ToolTip.delay: 500
            // the value starts under the caption, as on the web; in the tile after the calendar icon (the value rect of the
            // Widgets tile with a prepend icon; Cloud .ai-filled-form prepend icon: --v-field-padding-start 42px)
            // read-only: no calendar in the tile, the value and the caption start at the tile padding (WP3-06)
            leftPadding: !root.filled ? 0 : root.editable ? Theme.filledPrependTextLeft : Theme.filledTextLeft
            // the tile: the value ends before the append clear button while it is shown, otherwise at the padding
            rightPadding: root.filled ? (clear.visible ? Theme.filledAppendInset + clear.width + Theme.filledAppendSpacing
                                                       : Theme.filledTextLeft)
                                      : clear.visible ? clear.width + Theme.controlSpacing : Theme.controlPadding
            topPadding: root.filled ? Theme.filledValueTop : 0
            bottomPadding: root.filled ? Theme.filledValueBottom : 0
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontText
            // Disabled tile: one dimming of the whole tile (fill, icon, caption, value), as the Widgets tile
            opacity: root.filled && !enabled ? Theme.disabledOpacity : 1.0

            onClicked: {
                if(!root.editable) {
                    return
                }
                popup.toggle()
            }

            contentItem: Text {
                text: root.current !== null ? root.format(root.current) : ""
                font: field.font
                // a tile: the normal value also when disabled or read-only (the tile opacity dims a disabled one once)
                color: root.filled ? Theme.text
                     : !field.enabled ? Theme.textDisabled
                     : !root.editable ? Theme.textLabel : Theme.text
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            // Underlined field as on the web, or the filled tile: see MeasurementField
            background: Item {
                readonly property bool focused: (field.activeFocus || popup.visible) && root.editable
                // Cloud: disabled - a dimmed tile; read-only - normal contrast, no hover (focused is false then)
                readonly property bool dimmed: !field.enabled
                implicitHeight: root.filled ? Theme.filledHeight : Theme.controlHeight

                Rectangle {
                    visible: !root.filled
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

                Rectangle {
                    visible: root.filled
                    anchors.fill: parent
                    radius: Math.min(Theme.radiusControl, height / 2)
                    color: field.hovered && !parent.dimmed && root.editable ? Theme.filledHover : Theme.filledBackground
                    border.width: Theme.filledBorderWidth
                    border.color: root.hasError && field.enabled ? Theme.error
                                : parent.focused ? Theme.borderFocus : Theme.filledBorder
                }

                // mdi-calendar inside the tile: the prepend rect of the Widgets tile, centered at filledPrependCenterX and
                // vertically (Cloud .ai-filled-form .v-input__prepend: left 12px, opacity .7)
                // R3-01: drawn with rectangles, not a Shape fill (the Shape stayed near-black (16,16,16) on the dark tile); the same
                // glyph and color as the Widgets tile (WidgetsFieldTileBase paints mdi-calendar in textDefault at .7, UT4-01)
                CalendarIcon {
                    visible: root.filled && root.editable // read-only: no calendar (field.leftPadding drops its indent)
                    size: Theme.filledIconSize
                    x: Theme.filledPrependCenterX - width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    opacity: Theme.filledIconOpacity
                }

                // The caption rect of the Widgets tile (after the prepend icon), see StringField; not accented on focus
                Text {
                    readonly property bool raised: root.current !== null || parent.focused
                    visible: root.filled
                    x: field.leftPadding
                    y: raised ? Theme.filledLabelTop : Math.round((parent.height - height) / 2)
                    width: parent.width - field.leftPadding - field.rightPadding
                    text: root.label
                    color: root.hasError && field.enabled ? Theme.error : Theme.filledLabelColor
                    font.family: Theme.fontFamily
                    font.pixelSize: raised ? Theme.filledLabelFont : Theme.fontText
                    elide: Text.ElideRight
                }
            }

            // mdi-close-circle: the clear button of the web clearable field (on hover or while the calendar is open)
            PathIcon {
                id: clear
                path: "M12,2C17.53,2 22,6.47 22,12C22,17.53 17.53,22 12,22C6.47,22 2,17.53 2,12C2,6.47 6.47,2 12,2M15.59,7L12,10.59L8.41,7L7,8.41L10.59,12L7,15.59L8.41,17L12,13.41L15.59,17L17,15.59L13.41,12L17,8.41L15.59,7Z"
                // While the calendar is open or the field has the focus (UT4-20): the hover of the field stayed true after the
                // popup window over it closed (also with a stale-hover guard), the clear button stayed shown after a click elsewhere
                visible: root.clearable && root.editable && field.enabled && root.current !== null
                         && (popup.visible || field.activeFocus || clearArea.containsMouse)
                opacity: clearArea.containsMouse ? 1.0 : 0.5
                size: root.filled ? Theme.filledIconSize : 24 // the tile: an append icon of the Widgets tile
                anchors.right: parent.right
                anchors.rightMargin: root.filled ? Theme.filledAppendInset : 0 // the append rect: not flush against the tile wall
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
        font.pixelSize: root.filled ? Theme.filledMessageFont : Theme.fontCaption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        Layout.leftMargin: root.filled ? Theme.filledMessageIndent : root.iconSize + root.iconGap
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
