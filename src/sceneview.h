#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QString>
#include <QVariantList>
#include <array>
#include <vector>

// A small 3D view for the Geometry, Physics and Chemistry modes, painted in
// C++ with QPainter like the graph, so the app needs no 3D module. A scene
// is a list of primitives, each a map with a "type":
//
//   box       center [x,y,z], size [w,h,d], optional rotX/rotY/rotZ degrees
//   sphere    center, radius, optional detail (rings, 10 by default)
//   cylinder  from, to, radius (radius2 for a cone frustum; 0 makes a cone),
//             optional segments and caps (false for a tube between points)
//   arrow     from, to, optional radius: a shaft and a head
//   mesh      vertices [[x,y,z]…], faces [[i,j,k…]…]
//   torus     center, radius, tube
//   line      from, to, optional width, dashed
//   label     at, text
//
// Each also takes "color" and an optional "alpha". Faces are lit by one
// light that follows the camera, sorted back to front, and drawn flat: the
// look of a technical illustration rather than a game, and cheap enough to
// turn smoothly on a laptop. The camera frames the whole scene by itself.
class SceneView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList scene READ scene WRITE setScene NOTIFY sceneChanged)
    Q_PROPERTY(qreal yaw READ yaw WRITE setYaw NOTIFY viewChanged)
    Q_PROPERTY(qreal pitch READ pitch WRITE setPitch NOTIFY viewChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY viewChanged)
    Q_PROPERTY(QColor backgroundColor MEMBER m_background WRITE setBackgroundColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor inkColor MEMBER m_ink WRITE setInkColor NOTIFY appearanceChanged)
    Q_PROPERTY(qreal fontPixelSize MEMBER m_fontPixelSize WRITE setFontPixelSize NOTIFY appearanceChanged)
    Q_PROPERTY(bool showLabels MEMBER m_showLabels WRITE setShowLabels NOTIFY appearanceChanged)

public:
    explicit SceneView(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    QVariantList scene() const { return m_scene; }
    void setScene(const QVariantList &scene);
    qreal yaw() const { return m_yaw; }
    void setYaw(qreal yaw);
    qreal pitch() const { return m_pitch; }
    void setPitch(qreal pitch);
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);
    void setBackgroundColor(const QColor &color);
    void setInkColor(const QColor &color);
    void setFontPixelSize(qreal size);
    void setShowLabels(bool show);

    // Turns the camera by a drag of this many pixels.
    Q_INVOKABLE void rotateBy(qreal dx, qreal dy);
    Q_INVOKABLE void resetView();

    using Vec = std::array<double, 3>;
    struct Face {
        std::vector<Vec> points;
        QColor color;
        double alpha = 1;
        // Which way is out, for a face of a closed solid: one turned away
        // from the camera is hidden by the solid's near side and is skipped.
        // Zero for an open surface, which is always drawn.
        Vec outward{0, 0, 0};
    };
    struct Line {
        Vec from, to;
        QColor color;
        double width = 1.5;
        bool dashed = false;
    };
    struct Label {
        Vec at;
        QString text;
        QColor color;
    };

    // The scene as world-space polygons, lines and labels; public so the
    // tests can check that every primitive builds into something.
    struct Geometry {
        std::vector<Face> faces;
        std::vector<Line> lines;
        std::vector<Label> labels;
    };
    static Geometry build(const QVariantList &scene, const QColor &ink);

signals:
    void sceneChanged();
    void viewChanged();
    void appearanceChanged();

private:
    QVariantList m_scene;
    Geometry m_geometry;
    // The bounding sphere the camera frames.
    Vec m_center{0, 0, 0};
    double m_radius = 1;

    qreal m_yaw = -35;
    qreal m_pitch = 22;
    qreal m_zoom = 1;
    QColor m_background = QColor(QStringLiteral("#101010"));
    QColor m_ink = QColor(QStringLiteral("#eeeeee"));
    qreal m_fontPixelSize = 12;
    bool m_showLabels = true;
};
