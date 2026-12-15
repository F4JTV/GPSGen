import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

// Map with the scenario drawn on top: fixed position or route, and while
// transmitting the simulated receiver and its live target.
Item {
    id: panel

    property bool follow: true
    property int selectedWaypoint: -1
    readonly property bool routeMode: App.mode === 1
    readonly property color routeColor: "#1565c0"
    readonly property color simColor: "#e53935"

    function centerOnScenario() {
        if (App.onAir && App.hasSimPosition)
            map.centerOn(App.simLat, App.simLon)
        else if (routeMode && App.waypoints.count > 0)
            map.centerOn(App.waypoints.path[0].lat, App.waypoints.path[0].lon)
        else
            map.centerOn(App.staticLat, App.staticLon)
    }

    function projected(points, closed) {
        const out = []
        for (let i = 0; i < points.length; ++i)
            out.push(Qt.point(map.screenX(points[i].lon), map.screenY(points[i].lat)))
        if (closed && points.length > 2)
            out.push(out[0])
        return out
    }

    Connections {
        target: App
        function onTxStateChanged() {
            if (App.onAir)
                panel.follow = true
        }
    }

    SlippyMap {
        id: map
        anchors.fill: parent
        centerLat: App.mapLat
        centerLon: App.mapLon
        zoomLevel: App.mapZoom
        tileUrl: App.tileUrl

        onTapped: (lat, lon) => App.mapTapped(lat, lon)
        onUserPanned: panel.follow = false
        onViewChanged: saveView.restart()

        Timer {
            id: saveView
            interval: 800
            onTriggered: {
                App.mapLat = map.centerLat
                App.mapLon = map.centerLon
                App.mapZoom = map.zoomLevel
            }
        }

        Binding {
            target: map
            property: "centerLat"
            value: App.simLat
            when: panel.follow && App.onAir && App.hasSimPosition
            restoreMode: Binding.RestoreNone
        }
        Binding {
            target: map
            property: "centerLon"
            value: App.simLon
            when: panel.follow && App.onAir && App.hasSimPosition
            restoreMode: Binding.RestoreNone
        }

        // Route line
        Shape {
            anchors.fill: parent
            visible: panel.routeMode && App.waypoints.count > 1
            ShapePath {
                strokeColor: panel.routeColor
                strokeWidth: 3
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathPolyline { path: panel.projected(App.waypoints.path, App.routeLoop) }
            }
        }

        // Line from the receiver to its live target
        Shape {
            anchors.fill: parent
            visible: App.onAir && App.hasTarget && App.hasSimPosition
            ShapePath {
                strokeColor: panel.simColor
                strokeWidth: 2
                strokeStyle: ShapePath.DashLine
                dashPattern: [3, 3]
                fillColor: "transparent"
                PathPolyline {
                    path: [Qt.point(map.screenX(App.simLon), map.screenY(App.simLat)),
                           Qt.point(map.screenX(App.targetLon), map.screenY(App.targetLat))]
                }
            }
        }

        // Waypoints
        Repeater {
            model: panel.routeMode ? App.waypoints : null
            delegate: WaypointMarker {
                required property int wpIndex
                required property double lat
                required property double lon
                number: wpIndex + 1
                selected: panel.selectedWaypoint === wpIndex
                editable: !App.onAir
                x: map.screenX(lon) - width / 2
                y: map.screenY(lat) - height / 2
                onClicked: panel.selectedWaypoint = wpIndex
                onDragged: (dx, dy) => {
                    const c = map.coordAt(x + width / 2 + dx, y + height / 2 + dy)
                    App.waypoints.moveTo(wpIndex, c.lat, c.lon)
                }
            }
        }

        // Fixed position (idle)
        PositionPin {
            visible: !panel.routeMode && !App.onAir
            x: map.screenX(App.staticLon) - width / 2
            y: map.screenY(App.staticLat) - height
            onDragged: (dx, dy) => {
                const c = map.coordAt(x + width / 2 + dx, y + height + dy)
                App.setStaticPosition(c.lat, c.lon)
            }
        }

        // Live target
        TargetMarker {
            visible: App.onAir && App.hasTarget
            x: map.screenX(App.targetLon) - width / 2
            y: map.screenY(App.targetLat) - height / 2
            color: panel.simColor
        }

        // Simulated receiver
        ReceiverMarker {
            visible: App.onAir && App.hasSimPosition
            x: map.screenX(App.simLon) - width / 2
            y: map.screenY(App.simLat) - height / 2
            heading: App.simHeading
            moving: App.simSpeed > 1
            color: panel.simColor
        }
    }

    // Hint
    Rectangle {
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: 8 }
        width: Math.min(hint.implicitWidth, panel.width - 120) + 20
        height: hint.height + 12
        radius: 4
        color: "#a0000000"
        Text {
            id: hint
            anchors.centerIn: parent
            width: Math.min(implicitWidth, panel.width - 120)
            font.pixelSize: 13
            color: "white"
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            text: {
                if (App.onAir)
                    return panel.routeMode ? qsTr("Transmitting the route") : qsTr("Tap the map to move the receiver")
                return panel.routeMode ? qsTr("Tap the map to add waypoints, drag them to adjust")
                                       : qsTr("Tap the map to place the receiver")
            }
        }
    }

    // Map buttons
    ColumnLayout {
        anchors { right: parent.right; bottom: attribution.top; margins: 8 }
        spacing: 6
        MapButton {
            text: "+"
            Accessible.name: qsTr("Zoom in")
            onClicked: map.zoomAround(map.width / 2, map.height / 2, Math.round(map.zoomLevel) + 1)
        }
        MapButton {
            text: "−"
            Accessible.name: qsTr("Zoom out")
            onClicked: map.zoomAround(map.width / 2, map.height / 2, Math.round(map.zoomLevel) - 1)
        }
        MapButton {
            locate: true
            checked: panel.follow && App.onAir
            Accessible.name: qsTr("Center on the receiver")
            onClicked: {
                panel.follow = true
                panel.centerOnScenario()
            }
        }
    }

    Rectangle {
        id: attribution
        anchors { right: parent.right; bottom: parent.bottom }
        width: attributionText.implicitWidth + 12
        height: attributionText.implicitHeight + 6
        color: "#c0ffffff"
        Text {
            id: attributionText
            anchors.centerIn: parent
            font.pixelSize: 11
            color: "#333333"
            text: qsTr("© OpenStreetMap contributors")
        }
    }
}
