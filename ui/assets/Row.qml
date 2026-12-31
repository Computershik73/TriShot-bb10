import bb.cascades 1.3

Container {
    id: row
    property alias text: label.text
    property alias on: toggle.checked
    signal changed(bool value)
    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
    horizontalAlignment: HorizontalAlignment.Fill
    topPadding: ui.du(1); bottomPadding: ui.du(1)
    Label { id: label; multiline: true; verticalAlignment: VerticalAlignment.Center; layoutProperties: StackLayoutProperties { spaceQuota: 1 } }
    ToggleButton { id: toggle; verticalAlignment: VerticalAlignment.Center; onCheckedChanged: row.changed(checked) }
}
