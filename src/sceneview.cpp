#include "sceneview.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPolygonF>
#include <algorithm>
#include <cmath>

namespace {
constexpr double pi = 3.14159265358979323846;
using Vec = SceneView::Vec;

Vec add(const Vec &a, const Vec &b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec sub(const Vec &a, const Vec &b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec scale(const Vec &a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double dot(const Vec &a, const Vec &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec cross(const Vec &a, const Vec &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double length(const Vec &a) { return std::sqrt(dot(a, a)); }
Vec normalized(const Vec &a) {
    const double l = length(a);
    return l > 0 ? scale(a, 1 / l) : Vec{0, 1, 0};
}

QColor mix(const QColor &base, const QColor &tint, qreal amount) {
    return QColor::fromRgbF(base.redF() + (tint.redF() - base.redF()) * amount,
                            base.greenF() + (tint.greenF() - base.greenF()) * amount,
                            base.blueF() + (tint.blueF() - base.blueF()) * amount);
}

bool finite(const Vec &v) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

Vec toVec(const QVariant &value, const Vec &fallback = {0, 0, 0}) {
    const QVariantList list = value.toList();
    if (list.size() < 3)
        return fallback;
    const Vec v{list[0].toDouble(), list[1].toDouble(), list[2].toDouble()};
    return finite(v) ? v : fallback;
}

double toNumber(const QVariant &value, double fallback) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number) ? number : fallback;
}

// Rotates about x, y and z in that order, angles in degrees.
Vec rotate(const Vec &p, double rx, double ry, double rz) {
    Vec v = p;
    if (rz != 0) {
        const double c = std::cos(rz * pi / 180), s = std::sin(rz * pi / 180);
        v = {v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2]};
    }
    if (rx != 0) {
        const double c = std::cos(rx * pi / 180), s = std::sin(rx * pi / 180);
        v = {v[0], v[1] * c - v[2] * s, v[1] * s + v[2] * c};
    }
    if (ry != 0) {
        const double c = std::cos(ry * pi / 180), s = std::sin(ry * pi / 180);
        v = {v[0] * c + v[2] * s, v[1], -v[0] * s + v[2] * c};
    }
    return v;
}

// Two unit vectors at right angles to the axis and to each other.
void basis(const Vec &axis, Vec *u, Vec *w) {
    const Vec helper = std::fabs(axis[1]) < 0.9 ? Vec{0, 1, 0} : Vec{1, 0, 0};
    *u = normalized(cross(axis, helper));
    *w = cross(axis, *u);
}

class Builder {
public:
    explicit Builder(const QColor &ink) : m_ink(ink) {}

    SceneView::Geometry geometry;

    void add(const QVariantMap &item) {
        const QString type = item.value(QStringLiteral("type")).toString();
        m_color = item.contains(QStringLiteral("color"))
            ? QColor(item.value(QStringLiteral("color")).toString()) : m_ink;
        if (!m_color.isValid())
            m_color = m_ink;
        m_alpha = std::clamp(toNumber(item.value(QStringLiteral("alpha")), 1), 0.05, 1.0);

        if (type == QLatin1String("box"))
            box(item);
        else if (type == QLatin1String("sphere"))
            sphere(toVec(item.value(QStringLiteral("center"))),
                   toNumber(item.value(QStringLiteral("radius")), 0.5),
                   std::clamp(item.value(QStringLiteral("detail"), 10).toInt(), 3, 24));
        else if (type == QLatin1String("cylinder"))
            cylinder(item);
        else if (type == QLatin1String("arrow"))
            arrow(item);
        else if (type == QLatin1String("mesh"))
            mesh(item);
        else if (type == QLatin1String("torus"))
            torus(item);
        else if (type == QLatin1String("line"))
            line(item);
        else if (type == QLatin1String("grid"))
            grid(item);
        else if (type == QLatin1String("label"))
            geometry.labels.push_back({toVec(item.value(QStringLiteral("at"))),
                                       item.value(QStringLiteral("text")).toString(),
                                       item.contains(QStringLiteral("color")) ? m_color : m_ink});
    }

private:
    void face(std::vector<Vec> points, const Vec &outward = {0, 0, 0}) {
        for (const Vec &p : points) {
            if (!finite(p))
                return;
        }
        geometry.faces.push_back({std::move(points), m_color, m_alpha, outward});
    }

    static Vec middle(const std::vector<Vec> &points) {
        Vec sum{0, 0, 0};
        for (const Vec &p : points)
            sum = ::add(sum, p);
        return scale(sum, 1.0 / points.size());
    }

    void box(const QVariantMap &item) {
        const Vec c = toVec(item.value(QStringLiteral("center")));
        const Vec s = toVec(item.value(QStringLiteral("size")), {1, 1, 1});
        const double rx = toNumber(item.value(QStringLiteral("rotX")), 0);
        const double ry = toNumber(item.value(QStringLiteral("rotY")), 0);
        const double rz = toNumber(item.value(QStringLiteral("rotZ")), 0);
        Vec corner[8];
        for (int i = 0; i < 8; ++i) {
            const Vec local{(i & 1 ? 0.5 : -0.5) * s[0], (i & 2 ? 0.5 : -0.5) * s[1],
                            (i & 4 ? 0.5 : -0.5) * s[2]};
            corner[i] = ::add(c, rotate(local, rx, ry, rz));
        }
        static const int sides[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1},
                                        {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
        for (const auto &side : sides) {
            std::vector<Vec> points{corner[side[0]], corner[side[1]], corner[side[2]], corner[side[3]]};
            const Vec out = sub(middle(points), c);
            face(std::move(points), out);
        }
    }

    void sphere(const Vec &c, double r, int rings = 10) {
        if (!(r > 0))
            return;
        const int segments = rings * 2 - 2;
        for (int i = 0; i < rings; ++i) {
            const double a0 = pi * i / rings - pi / 2, a1 = pi * (i + 1) / rings - pi / 2;
            for (int j = 0; j < segments; ++j) {
                const double b0 = 2 * pi * j / segments, b1 = 2 * pi * (j + 1) / segments;
                const auto at = [&](double a, double b) {
                    return Vec{c[0] + r * std::cos(a) * std::cos(b), c[1] + r * std::sin(a),
                               c[2] + r * std::cos(a) * std::sin(b)};
                };
                std::vector<Vec> points;
                if (i == 0)
                    points = {at(a0, b0), at(a1, b1), at(a1, b0)};
                else if (i == rings - 1)
                    points = {at(a0, b0), at(a0, b1), at(a1, b0)};
                else
                    points = {at(a0, b0), at(a0, b1), at(a1, b1), at(a1, b0)};
                const Vec out = sub(middle(points), c);
                face(std::move(points), out);
            }
        }
    }

    void cylinderBetween(const Vec &from, const Vec &to, double r0, double r1, int segments = 24,
                         bool caps = true) {
        const Vec axisVector = sub(to, from);
        if (length(axisVector) <= 0 || (r0 <= 0 && r1 <= 0))
            return;
        Vec u, w;
        basis(normalized(axisVector), &u, &w);
        std::vector<Vec> bottom, top;
        for (int i = 0; i < segments; ++i) {
            const double a = 2 * pi * i / segments;
            const Vec radial = ::add(scale(u, std::cos(a)), scale(w, std::sin(a)));
            bottom.push_back(::add(from, scale(radial, r0)));
            top.push_back(::add(to, scale(radial, r1)));
        }
        const Vec axis = normalized(axisVector);
        const Vec centre = scale(::add(from, to), 0.5);
        for (int i = 0; i < segments; ++i) {
            const int k = (i + 1) % segments;
            std::vector<Vec> points;
            if (r1 <= 0)
                points = {bottom[i], bottom[k], to};
            else if (r0 <= 0)
                points = {from, top[k], top[i]};
            else
                points = {bottom[i], bottom[k], top[k], top[i]};
            // Out from the axis, tipped for a cone. An open tube is seen
            // from inside through its ends, so only a capped one is culled.
            Vec out{0, 0, 0};
            if (caps) {
                const Vec mid = middle(points);
                const Vec along = scale(axis, dot(sub(mid, from), axis));
                const Vec radial = normalized(sub(sub(mid, from), along));
                const double slope = (r0 - r1) / length(axisVector);
                out = ::add(radial, scale(axis, slope));
            }
            face(std::move(points), out);
        }
        if (caps && r0 > 0)
            face(bottom, sub(from, centre));
        if (caps && r1 > 0)
            face(top, sub(to, centre));
    }

    void cylinder(const QVariantMap &item) {
        const double r0 = toNumber(item.value(QStringLiteral("radius")), 0.1);
        const double r1 = toNumber(item.value(QStringLiteral("radius2")), r0);
        cylinderBetween(toVec(item.value(QStringLiteral("from"))),
                        toVec(item.value(QStringLiteral("to")), {0, 1, 0}), r0, r1,
                        std::clamp(item.value(QStringLiteral("segments"), 24).toInt(), 3, 64),
                        item.value(QStringLiteral("caps"), true).toBool());
    }

    void arrow(const QVariantMap &item) {
        const Vec from = toVec(item.value(QStringLiteral("from")));
        const Vec to = toVec(item.value(QStringLiteral("to")), {0, 1, 0});
        const double total = length(sub(to, from));
        if (!(total > 1e-9))
            return;
        const double r = toNumber(item.value(QStringLiteral("radius")),
                                  std::clamp(total * 0.03, 0.01, 0.06));
        const double head = std::min(total * 0.35, r * 5);
        const Vec dir = normalized(sub(to, from));
        const Vec neck = sub(to, scale(dir, head));
        cylinderBetween(from, neck, r, r, 12);
        cylinderBetween(neck, to, r * 2.4, 0, 14);
    }

    void mesh(const QVariantMap &item) {
        std::vector<Vec> vertices;
        for (const QVariant &v : item.value(QStringLiteral("vertices")).toList())
            vertices.push_back(toVec(v));
        for (const QVariant &f : item.value(QStringLiteral("faces")).toList()) {
            std::vector<Vec> points;
            for (const QVariant &index : f.toList()) {
                const int i = index.toInt();
                if (i < 0 || i >= int(vertices.size()))
                    return;
                points.push_back(vertices[i]);
            }
            if (points.size() >= 3)
                face(std::move(points));
        }
    }

    void torus(const QVariantMap &item) {
        const Vec c = toVec(item.value(QStringLiteral("center")));
        const double big = toNumber(item.value(QStringLiteral("radius")), 1);
        const double tube = toNumber(item.value(QStringLiteral("tube")), 0.3);
        if (!(big > 0) || !(tube > 0))
            return;
        const int around = 28, across = 12;
        const auto at = [&](int i, int j) {
            const double a = 2 * pi * i / around, b = 2 * pi * j / across;
            const double ring = big + tube * std::cos(b);
            return Vec{c[0] + ring * std::cos(a), c[1] + tube * std::sin(b), c[2] + ring * std::sin(a)};
        };
        for (int i = 0; i < around; ++i) {
            const double a = 2 * pi * (i + 0.5) / around;
            const Vec ring{c[0] + big * std::cos(a), c[1], c[2] + big * std::sin(a)};
            for (int j = 0; j < across; ++j) {
                std::vector<Vec> points{at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)};
                const Vec out = sub(middle(points), ring);
                face(std::move(points), out);
            }
        }
    }

    void line(const QVariantMap &item) {
        const Vec from = toVec(item.value(QStringLiteral("from")));
        const Vec to = toVec(item.value(QStringLiteral("to")));
        geometry.lines.push_back({from, to, m_color, toNumber(item.value(QStringLiteral("width")), 1.5),
                                  item.value(QStringLiteral("dashed")).toBool()});
    }

    // A square of lines on the floor, which tells the eye where down is.
    void grid(const QVariantMap &item) {
        const Vec c = toVec(item.value(QStringLiteral("center")));
        const double size = std::max(0.1, toNumber(item.value(QStringLiteral("size")), 4));
        const int cells = std::clamp(item.value(QStringLiteral("cells"), 8).toInt(), 1, 40);
        const QColor color = item.contains(QStringLiteral("color")) ? m_color : mix(QColor(Qt::black), m_ink, 0.5);
        for (int i = 0; i <= cells; ++i) {
            const double t = -size / 2 + size * i / cells;
            geometry.lines.push_back({{c[0] + t, c[1], c[2] - size / 2}, {c[0] + t, c[1], c[2] + size / 2},
                                      color, 1, false});
            geometry.lines.push_back({{c[0] - size / 2, c[1], c[2] + t}, {c[0] + size / 2, c[1], c[2] + t},
                                      color, 1, false});
        }
    }

    QColor m_ink;
    QColor m_color;
    double m_alpha = 1;
};
}

SceneView::SceneView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
}

SceneView::Geometry SceneView::build(const QVariantList &scene, const QColor &ink) {
    Builder builder(ink);
    for (const QVariant &item : scene)
        builder.add(item.toMap());
    return builder.geometry;
}

void SceneView::setScene(const QVariantList &scene) {
    m_scene = scene;
    m_geometry = build(scene, m_ink);

    // Frame the box around everything, so a scene can use any units.
    Vec low{1e300, 1e300, 1e300}, high{-1e300, -1e300, -1e300};
    const auto extend = [&](const Vec &p) {
        for (int k = 0; k < 3; ++k) {
            low[k] = std::min(low[k], p[k]);
            high[k] = std::max(high[k], p[k]);
        }
    };
    for (const Face &face : m_geometry.faces) {
        for (const Vec &p : face.points)
            extend(p);
    }
    for (const Line &line : m_geometry.lines) {
        extend(line.from);
        extend(line.to);
    }
    for (const Label &label : m_geometry.labels)
        extend(label.at);
    if (low[0] > high[0]) {
        m_center = {0, 0, 0};
        m_radius = 1;
    } else {
        m_center = ::scale(::add(low, high), 0.5);
        m_radius = std::max(1e-9, length(sub(high, low)) / 2);
    }
    emit sceneChanged();
    update();
}

void SceneView::setYaw(qreal yaw) {
    yaw = std::fmod(yaw, 360.0);
    if (qFuzzyCompare(yaw, m_yaw))
        return;
    m_yaw = yaw;
    emit viewChanged();
    update();
}

void SceneView::setPitch(qreal pitch) {
    pitch = std::clamp(pitch, -89.0, 89.0);
    if (qFuzzyCompare(pitch, m_pitch))
        return;
    m_pitch = pitch;
    emit viewChanged();
    update();
}

void SceneView::setZoom(qreal zoom) {
    zoom = std::clamp(zoom, 0.3, 6.0);
    if (qFuzzyCompare(zoom, m_zoom))
        return;
    m_zoom = zoom;
    emit viewChanged();
    update();
}

void SceneView::setBackgroundColor(const QColor &color) {
    m_background = color;
    emit appearanceChanged();
    update();
}

void SceneView::setInkColor(const QColor &color) {
    m_ink = color;
    // Primitives without a color take the ink, so rebuild them.
    m_geometry = build(m_scene, m_ink);
    emit appearanceChanged();
    update();
}

void SceneView::setFontPixelSize(qreal size) {
    m_fontPixelSize = size;
    emit appearanceChanged();
    update();
}

void SceneView::setShowLabels(bool show) {
    m_showLabels = show;
    emit appearanceChanged();
    update();
}

void SceneView::rotateBy(qreal dx, qreal dy) {
    setYaw(m_yaw + dx * 0.5);
    setPitch(m_pitch + dy * 0.5);
}

void SceneView::resetView() {
    setYaw(-35);
    setPitch(22);
    setZoom(1);
}

void SceneView::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillRect(boundingRect(), m_background);

    const double w = width(), h = height();
    if (w < 2 || h < 2)
        return;

    const double cy = std::cos(m_yaw * pi / 180), sy = std::sin(m_yaw * pi / 180);
    const double cp = std::cos(m_pitch * pi / 180), sp = std::sin(m_pitch * pi / 180);
    // World to camera: around the scene's center, turned by yaw then tilted
    // by pitch. The camera sits on +z looking back at the center.
    const auto view = [&](const Vec &p) {
        const Vec d = sub(p, m_center);
        const double x1 = d[0] * cy + d[2] * sy;
        const double z1 = -d[0] * sy + d[2] * cy;
        const double y2 = d[1] * cp - z1 * sp;
        const double z2 = d[1] * sp + z1 * cp;
        return Vec{x1, y2, z2};
    };
    const double distance = m_radius * 3.2;
    const double focal = std::min(w, h) * 0.5 * 0.92 * std::sqrt(distance * distance - m_radius * m_radius)
        / m_radius * m_zoom;
    const auto project = [&](const Vec &v) {
        const double depth = std::max(distance - v[2], m_radius * 0.05);
        return QPointF(w / 2 + focal * v[0] / depth, h / 2 - focal * v[1] / depth);
    };

    const Vec light = normalized({-0.45, 0.65, 0.75});
    const QColor shadowTone = mix(m_background, QColor(Qt::black), 0.35);

    struct Item {
        double depth;
        int kind;   // 0 face, 1 line
        int index;
        std::vector<Vec> points;
    };
    std::vector<Item> items;
    items.reserve(m_geometry.faces.size() + m_geometry.lines.size());
    // Directions turn like points but don't move with the centre.
    const auto turn = [&](const Vec &d) {
        const double x1 = d[0] * cy + d[2] * sy;
        const double z1 = -d[0] * sy + d[2] * cy;
        return Vec{x1, d[1] * cp - z1 * sp, d[1] * sp + z1 * cp};
    };
    for (int i = 0; i < int(m_geometry.faces.size()); ++i) {
        const Face &face = m_geometry.faces[i];
        Item item{0, 0, i, {}};
        Vec sum{0, 0, 0};
        for (const Vec &p : face.points) {
            const Vec v = view(p);
            sum = ::add(sum, v);
            item.points.push_back(v);
        }
        const Vec centre = ::scale(sum, 1.0 / item.points.size());
        // A solid's far side is hidden behind its near side: skip it,
        // which halves the work for spheres, boxes and cylinders.
        if (face.alpha >= 1 && (face.outward[0] != 0 || face.outward[1] != 0 || face.outward[2] != 0)) {
            const Vec toCamera{-centre[0], -centre[1], distance - centre[2]};
            if (dot(turn(face.outward), toCamera) < 0)
                continue;
        }
        item.depth = centre[2];
        items.push_back(std::move(item));
    }
    for (int i = 0; i < int(m_geometry.lines.size()); ++i) {
        const Vec a = view(m_geometry.lines[i].from), b = view(m_geometry.lines[i].to);
        // Lines sit a hair in front, so an edge drawn on a face stays visible.
        items.push_back({(a[2] + b[2]) / 2 + m_radius * 0.002, 1, i, {a, b}});
    }
    std::stable_sort(items.begin(), items.end(),
                     [](const Item &a, const Item &b) { return a.depth < b.depth; });

    for (const Item &item : items) {
        if (item.kind == 0) {
            const Face &face = m_geometry.faces[item.index];
            // Newell's normal works for any flat polygon, in either winding;
            // lighting both sides means meshes need no consistent winding.
            Vec normal{0, 0, 0};
            const int n = int(item.points.size());
            for (int k = 0; k < n; ++k) {
                const Vec &a = item.points[k], &b = item.points[(k + 1) % n];
                normal[0] += (a[1] - b[1]) * (a[2] + b[2]);
                normal[1] += (a[2] - b[2]) * (a[0] + b[0]);
                normal[2] += (a[0] - b[0]) * (a[1] + b[1]);
            }
            normal = normalized(normal);
            const double diffuse = std::fabs(dot(normal, light));
            const double shade = 0.42 + 0.58 * diffuse;
            QColor color = mix(shadowTone, face.color, shade);
            // A soft highlight where a face looks straight at the light.
            if (diffuse > 0.92)
                color = mix(color, QColor(Qt::white), (diffuse - 0.92) * 1.6);
            color.setAlphaF(face.alpha);

            QPolygonF polygon;
            for (const Vec &v : item.points)
                polygon << project(v);
            painter->setBrush(color);
            // An outline in the fill's own color closes the hairline gaps
            // antialiasing leaves between neighbouring faces.
            painter->setPen(face.alpha < 1 ? QPen(Qt::NoPen) : QPen(color, 0.8));
            painter->drawPolygon(polygon);
        } else {
            const Line &line = m_geometry.lines[item.index];
            QPen pen(line.color, line.width);
            pen.setCapStyle(Qt::RoundCap);
            if (line.dashed)
                pen.setDashPattern({4, 4});
            painter->setPen(pen);
            painter->drawLine(project(item.points[0]), project(item.points[1]));
        }
    }

    if (!m_showLabels)
        return;
    QFont font(QStringLiteral("iA Writer Mono S"));
    font.setPixelSize(std::max(8, int(std::round(m_fontPixelSize))));
    painter->setFont(font);
    const QFontMetricsF metrics(font);
    for (const Label &label : m_geometry.labels) {
        if (label.text.isEmpty())
            continue;
        const QPointF at = project(view(label.at));
        QRectF box = metrics.boundingRect(label.text);
        box.moveCenter(at);
        box.adjust(-4, -1, 4, 1);
        QColor fill = m_background;
        fill.setAlphaF(0.78);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(box, 4, 4);
        painter->setPen(label.color);
        painter->drawText(box, Qt::AlignCenter, label.text);
    }
}
