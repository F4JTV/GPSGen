import QtQuick

// OpenStreetMap tile view (Web Mercator) with pan, wheel/pinch zoom and tap.
// Children placed in 'overlay' can use screenX()/screenY() to follow the map.
Item {
    id: map

    property real centerLat: 43.71
    property real centerLon: 7.26
    property real zoomLevel: 12
    property int minZoom: 2
    property int maxZoom: 19
    property string tileUrl: "https://tile.openstreetmap.org/%1/%2/%3.png"
    property bool interactive: true
    default property alias overlayData: overlay.data

    signal tapped(real lat, real lon)
    signal userPanned()
    signal viewChanged()

    readonly property int tileZoom: Math.max(minZoom, Math.min(maxZoom, Math.floor(zoomLevel + 1e-6)))
    readonly property real worldSize: 256 * Math.pow(2, zoomLevel)
    readonly property real centerX: lonToWorldX(centerLon)
    readonly property real centerY: latToWorldY(centerLat)

    clip: true

    function clampLat(lat) { return Math.max(-85.05, Math.min(85.05, lat)) }
    function wrapLon(lon) { return ((lon + 180) % 360 + 360) % 360 - 180 }
    function lonToWorldX(lon) { return (lon + 180) / 360 * worldSize }
    function latToWorldY(lat) {
        const s = Math.sin(clampLat(lat) * Math.PI / 180)
        return (0.5 - Math.log((1 + s) / (1 - s)) / (4 * Math.PI)) * worldSize
    }
    function worldXToLon(x) { return x / worldSize * 360 - 180 }
    function worldYToLat(y) {
        const n = Math.PI - 2 * Math.PI * y / worldSize
        return 180 / Math.PI * Math.atan(0.5 * (Math.exp(n) - Math.exp(-n)))
    }
    function screenX(lon) { return lonToWorldX(lon) - centerX + width / 2 }
    function screenY(lat) { return latToWorldY(lat) - centerY + height / 2 }
    function coordAt(x, y) {
        return { lat: worldYToLat(centerY + y - height / 2),
                 lon: wrapLon(worldXToLon(centerX + x - width / 2)) }
    }
    function setCenterWorld(wx, wy) {
        wy = Math.max(0, Math.min(worldSize, wy))
        centerLat = clampLat(worldYToLat(wy))
        centerLon = wrapLon(worldXToLon(wx))
    }
    function panBy(dx, dy) { setCenterWorld(centerX - dx, centerY - dy) }
    function zoomAround(x, y, newZoom) {
        newZoom = Math.max(minZoom, Math.min(maxZoom, newZoom))
        const c = coordAt(x, y)
        zoomLevel = newZoom
        // keep the coordinate under the cursor in place
        setCenterWorld(lonToWorldX(c.lon) - (x - width / 2), latToWorldY(c.lat) - (y - height / 2))
    }
    function centerOn(lat, lon) {
        centerLat = clampLat(lat)
        centerLon = wrapLon(lon)
    }

    function refreshTiles() {
        if (width <= 0 || height <= 0)
            return
        const z = tileZoom
        const n = Math.pow(2, z)
        const ts = 256 * Math.pow(2, zoomLevel - z)
        const left = centerX - width / 2
        const top = centerY - height / 2
        const x0 = Math.floor(left / ts), x1 = Math.floor((left + width) / ts)
        const y0 = Math.max(0, Math.floor(top / ts)), y1 = Math.min(n - 1, Math.floor((top + height) / ts))
        const wanted = {}
        for (let y = y0; y <= y1; ++y)
            for (let x = x0; x <= x1; ++x)
                wanted[z + "/" + x + "/" + y] = { tx: x, ty: y }
        for (let i = tileModel.count - 1; i >= 0; --i) {
            const t = tileModel.get(i)
            const key = t.tz + "/" + t.tx + "/" + t.ty
            if (wanted[key] !== undefined)
                delete wanted[key]
            else
                tileModel.remove(i)
        }
        for (const key in wanted)
            tileModel.append({ tx: wanted[key].tx, ty: wanted[key].ty, tz: z })
    }

    onCenterXChanged: { Qt.callLater(refreshTiles); viewChanged() }
    onCenterYChanged: { Qt.callLater(refreshTiles); viewChanged() }
    onZoomLevelChanged: { Qt.callLater(refreshTiles); viewChanged() }
    onWidthChanged: Qt.callLater(refreshTiles)
    onHeightChanged: Qt.callLater(refreshTiles)
    Component.onCompleted: refreshTiles()

    Rectangle {
        anchors.fill: parent
        color: "#dfe3e6"
    }

    ListModel { id: tileModel }

    Repeater {
        model: tileModel
        delegate: Image {
            required property int tx
            required property int ty
            required property int tz
            readonly property real size: 256 * Math.pow(2, map.zoomLevel - tz)
            readonly property int count: Math.pow(2, tz)
            x: tx * size - map.centerX + map.width / 2
            y: ty * size - map.centerY + map.height / 2
            width: size
            height: size
            sourceSize: Qt.size(256, 256)
            asynchronous: true
            cache: true
            smooth: true
            source: map.tileUrl.arg(tz).arg(((tx % count) + count) % count).arg(ty)
            Accessible.ignored: true
        }
    }

    PinchArea {
        id: pinchArea
        anchors.fill: parent
        enabled: map.interactive
        property real startZoom: 0

        onPinchStarted: startZoom = map.zoomLevel
        onPinchUpdated: (pinch) => map.zoomAround(pinch.center.x, pinch.center.y,
                                                  startZoom + Math.log(pinch.scale) / Math.LN2)

        MouseArea {
            id: mouse
            anchors.fill: parent
            enabled: map.interactive
            acceptedButtons: Qt.LeftButton
            property real lastX: 0
            property real lastY: 0
            property real moved: 0

            onPressed: (e) => { lastX = e.x; lastY = e.y; moved = 0 }
            onPositionChanged: (e) => {
                const dx = e.x - lastX, dy = e.y - lastY
                moved += Math.abs(dx) + Math.abs(dy)
                lastX = e.x
                lastY = e.y
                if (moved > 4) {
                    map.panBy(dx, dy)
                    map.userPanned()
                }
            }
            onClicked: (e) => {
                if (moved <= 8) {
                    const c = map.coordAt(e.x, e.y)
                    map.tapped(c.lat, c.lon)
                }
            }
            onDoubleClicked: (e) => map.zoomAround(e.x, e.y, Math.round(map.zoomLevel) + 1)
            onWheel: (w) => {
                const steps = w.angleDelta.y / 120
                map.zoomAround(w.x, w.y, map.zoomLevel + steps * 0.5)
            }
        }
    }

    Item {
        id: overlay
        anchors.fill: parent
    }
}
