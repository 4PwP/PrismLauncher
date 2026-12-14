// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "PlayerFigure.h"

#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QVariantAnimation>
#include <QTimerEvent>
#include <QStyle>
#include <QPainterPath>
#include <QVector3D>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {

constexpr qreal s_pitch = 9;             // degrees, camera looks slightly down
constexpr qreal s_cameraDistance = 110;  // in skin pixels
constexpr qreal s_modelCenter = 16;      // half of the height of a player
constexpr int s_supersampling = 2;
constexpr int s_turnInterval = 50;

struct Box {
    QVector3D min;
    QVector3D max;
    // texture offset and size of the box, which can differ from its actual size for inflated layers
    QPoint uv;
    int width{};
    int height{};
    int depth{};
    bool mirrored = false;
};

struct Part {
    Box base;
    Box layer;
    bool hasLayer;
};

Box inflated(Box box, QPoint uv, float by)
{
    const QVector3D amount(by, by, by);
    box.min -= amount;
    box.max += amount;
    box.uv = uv;
    box.mirrored = false;
    return box;
}

QList<Part> buildParts(bool slim, bool legacy)
{
    const int arm = slim && !legacy ? 3 : 4;
    const auto armF = static_cast<float>(arm);

    const Box head{ { -4, 24, -4 }, { 4, 32, 4 }, { 0, 0 }, 8, 8, 8 };
    const Box body{ { -4, 12, -2 }, { 4, 24, 2 }, { 16, 16 }, 8, 12, 4 };
    const Box rightArm{ { -4 - armF, 12, -2 }, { -4, 24, 2 }, { 40, 16 }, arm, 12, 4 };
    const Box rightLeg{ { -4, 0, -2 }, { 0, 12, 2 }, { 0, 16 }, 4, 12, 4 };
    Box leftArm{ { 4, 12, -2 }, { 4 + armF, 24, 2 }, { 32, 48 }, arm, 12, 4 };
    Box leftLeg{ { 0, 0, -2 }, { 4, 12, 2 }, { 16, 48 }, 4, 12, 4 };
    if (legacy) {
        // Skins from before 1.8 only have one arm and one leg
        leftArm.uv = rightArm.uv;
        leftLeg.uv = rightLeg.uv;
        leftArm.mirrored = leftLeg.mirrored = true;
    }

    return {
        { rightLeg, inflated(rightLeg, { 0, 32 }, 0.25F), !legacy }, { leftLeg, inflated(leftLeg, { 0, 48 }, 0.25F), !legacy },
        { body, inflated(body, { 16, 32 }, 0.25F), !legacy },        { rightArm, inflated(rightArm, { 40, 32 }, 0.25F), !legacy },
        { leftArm, inflated(leftArm, { 48, 48 }, 0.25F), !legacy },  { head, inflated(head, { 32, 0 }, 0.5F), true },
    };
}

/// A figure cut from crystal, for when there is no skin to show
QImage placeholderSkin()
{
    QImage skin(64, 64, QImage::Format_ARGB32);
    skin.fill(Qt::transparent);
    static constexpr std::array<QRgb, 5> s_shades{ 0xFF2B46D8, 0xFF3F5CF0, 0xFF5B7CFA, 0xFF8AA2FF, 0xFFA9BCFF };

    for (const QRect& region : { QRect(0, 0, 32, 16), QRect(0, 16, 56, 16), QRect(16, 48, 32, 16) }) {
        for (int y = region.top(); y <= region.bottom(); ++y) {
            for (int x = region.left(); x <= region.right(); ++x) {
                // diagonal facets
                const int facet = ((x + y) / 5 + (x - y + 64) / 7) % static_cast<int>(s_shades.size());
                skin.setPixel(x, y, s_shades[static_cast<size_t>(facet)]);
            }
        }
    }
    for (const int x : { 9, 10, 13, 14 }) {
        skin.setPixel(x, 12, 0xFFFFFFFF);
    }
    return skin;
}

}  // namespace

class Projection {
   public:
    Projection(qreal yaw, qreal scale, QPointF origin)
        : m_sinYaw(std::sin(qDegreesToRadians(yaw)))
        , m_cosYaw(std::cos(qDegreesToRadians(yaw)))
        , m_sinPitch(std::sin(qDegreesToRadians(s_pitch)))
        , m_cosPitch(std::cos(qDegreesToRadians(s_pitch)))
        , m_scale(scale)
        , m_origin(origin)
    {}

    /// Rotates into camera space, where z points at the viewer
    QVector3D toCamera(const QVector3D& p) const
    {
        const qreal y = p.y() - s_modelCenter;
        const qreal x1 = p.x() * m_cosYaw + p.z() * m_sinYaw;
        const qreal z1 = -p.x() * m_sinYaw + p.z() * m_cosYaw;
        const qreal y2 = y * m_cosPitch - z1 * m_sinPitch;
        const qreal z2 = y * m_sinPitch + z1 * m_cosPitch;
        return { static_cast<float>(x1), static_cast<float>(y2), static_cast<float>(z2) };
    }

    QPointF project(const QVector3D& p) const
    {
        const QVector3D camera = toCamera(p);
        const qreal perspective = s_cameraDistance / (s_cameraDistance - camera.z());
        return { m_origin.x() + camera.x() * perspective * m_scale, m_origin.y() - camera.y() * perspective * m_scale };
    }

   private:
    qreal m_sinYaw;
    qreal m_cosYaw;
    qreal m_sinPitch;
    qreal m_cosPitch;
    qreal m_scale;
    QPointF m_origin;
};

namespace {

void drawFace(QPainter& painter, const QImage& skin, QRect source, bool mirrored, const QPolygonF& target, int shade)
{
    // The winding tells which way the face points: skip the ones on the far side
    const QPointF a = target[1] - target[0];
    const QPointF b = target[3] - target[0];
    if (a.x() * b.y() - a.y() * b.x() <= 0) {
        return;
    }

    QImage texture = skin.copy(source);
    if (mirrored) {
        texture = texture.transformed(QTransform::fromScale(-1, 1));
    }
    if (shade > 0) {
        QPainter shader(&texture);
        shader.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        shader.fillRect(texture.rect(), QColor(0, 0, 0, shade));
    }

    QTransform transform;
    if (!QTransform::quadToQuad(QPolygonF(QList<QPointF>{ { 0, 0 },
                                                          { static_cast<qreal>(source.width()), 0 },
                                                          { static_cast<qreal>(source.width()), static_cast<qreal>(source.height()) },
                                                          { 0, static_cast<qreal>(source.height()) } }),
                                target, transform)) {
        return;
    }
    painter.setTransform(transform);
    painter.drawImage(0, 0, texture);
    painter.resetTransform();
}

void drawBox(QPainter& painter, const QImage& skin, const Box& box, const Projection& projection)
{
    const auto corner = [&](bool maxX, bool maxY, bool maxZ) {
        return projection.project(
            { maxX ? box.max.x() : box.min.x(), maxY ? box.max.y() : box.min.y(), maxZ ? box.max.z() : box.min.z() });
    };
    const int u = box.uv.x();
    const int v = box.uv.y();
    const int w = box.width;
    const int h = box.height;
    const int d = box.depth;

    // The sides of mirrored limbs swap places
    const QRect outerSide(u, v + d, d, h);
    const QRect innerSide(u + d + w, v + d, d, h);

    // corners are in the order top left, top right, bottom right, bottom left, as seen from outside
    const auto face = [&](const QRect& source, const QPolygonF& target, int shade) {
        drawFace(painter, skin, source, box.mirrored, target, shade);
    };
    using Corners = QList<QPointF>;
    face({ u + d + w + d, v + d, w, h },
         Corners{ corner(true, true, false), corner(false, true, false), corner(false, false, false), corner(true, false, false) }, 60);
    face(box.mirrored ? innerSide : outerSide,
         Corners{ corner(false, true, false), corner(false, true, true), corner(false, false, true), corner(false, false, false) }, 45);
    face(box.mirrored ? outerSide : innerSide,
         Corners{ corner(true, true, true), corner(true, true, false), corner(true, false, false), corner(true, false, true) }, 70);
    face({ u + d, v, w, d },
         Corners{ corner(false, true, false), corner(true, true, false), corner(true, true, true), corner(false, true, true) }, 0);
    face({ u + d, v + d, w, h },
         Corners{ corner(false, true, true), corner(true, true, true), corner(true, false, true), corner(false, false, true) }, 0);
}

/// The second layer of a skin. Its pixels are solid blocks that stand on the part below, rather than a shell that floats around it.
class LayerPainter {
   public:
    LayerPainter(QPainter& painter, const QImage& skin, const Part& part, const Projection& projection)
        : m_painter(painter), m_skin(skin), m_projection(projection)
    {
        const Box& box = part.layer;
        const int u = box.uv.x();
        const int v = box.uv.y();
        const int w = box.width;
        const int h = box.height;
        const int d = box.depth;
        const QVector3D size = box.max - box.min;
        const QVector3D right(size.x(), 0, 0);
        const QVector3D down(0, -size.y(), 0);
        const QVector3D front(0, 0, size.z());
        const QVector3D top(box.min.x(), box.max.y(), box.min.z());
        const float thickness = part.base.min.x() - box.min.x();
        m_faces = { {
            { { u + d + w + d, v + d, w, h }, top + right, -right, down, { 0, 0, thickness }, 60 },
            { { u, v + d, d, h }, top, front, down, { thickness, 0, 0 }, 45 },
            { { u + d + w, v + d, d, h }, top + right + front, -front, down, { -thickness, 0, 0 }, 70 },
            { { u + d, v, w, d }, top, right, front, { 0, -thickness, 0 }, 0 },
            { { u + d, v + d, w, h }, top + front, right, down, { 0, 0, -thickness }, 0 },
        } };
        for (auto& face : m_faces) {
            face.visible = facesViewer({ project(face, 0, 0, false), project(face, face.source.width(), 0, false),
                                         project(face, face.source.width(), face.source.height(), false),
                                         project(face, 0, face.source.height(), false) });
        }
    }

    /// What sticks out from behind, has to be called before the part itself gets painted
    void paintFarSide()
    {
        for (const auto& face : m_faces) {
            if (!face.visible) {
                paintBlocks(face);
            }
        }
    }

    void paintNearSide()
    {
        for (const auto& face : m_faces) {
            if (face.visible) {
                paintBlocks(face);
            }
        }
        // These are closer than anything above
        for (const auto& face : m_faces) {
            if (face.visible) {
                const int w = face.source.width();
                const int h = face.source.height();
                drawFace(m_painter, m_skin, face.source, false,
                         QList<QPointF>{ project(face, 0, 0, false), project(face, w, 0, false), project(face, w, h, false),
                                         project(face, 0, h, false) },
                         face.shade);
            }
        }
    }

   private:
    struct Face {
        QRect source;
        // top left corner as seen from outside, and the way to the others
        QVector3D origin;
        QVector3D right;
        QVector3D down;
        QVector3D inwards;
        int shade{};
        bool visible = false;
    };

    static bool facesViewer(const std::array<QPointF, 4>& quad)
    {
        const QPointF a = quad[1] - quad[0];
        const QPointF b = quad[3] - quad[0];
        return a.x() * b.y() - a.y() * b.x() > 0;
    }

    QPointF project(const Face& face, int x, int y, bool inside) const
    {
        QVector3D point = face.origin + face.right * (static_cast<float>(x) / static_cast<float>(face.source.width())) +
                          face.down * (static_cast<float>(y) / static_cast<float>(face.source.height()));
        if (inside) {
            point += face.inwards;
        }
        return m_projection.project(point);
    }

    void paintQuad(const std::array<QPointF, 4>& quad, QRgb pixel, int shade)
    {
        if (!facesViewer(quad)) {
            return;
        }
        const int light = 255 - shade;
        m_painter.setBrush(QColor(qRed(pixel) * light / 255, qGreen(pixel) * light / 255, qBlue(pixel) * light / 255, qAlpha(pixel)));
        m_painter.drawConvexPolygon(quad.data(), 4);
    }

    /// Everything except for the outer surface
    void paintBlocks(const Face& face)
    {
        const int w = face.source.width();
        const int h = face.source.height();
        const auto pixelAt = [&](int x, int y) -> QRgb {
            return x >= 0 && y >= 0 && x < w && y < h ? m_skin.pixel(face.source.x() + x, face.source.y() + y) : 0;
        };
        m_painter.setPen(Qt::NoPen);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const QRgb pixel = pixelAt(x, y);
                const bool atEdge = x == 0 || y == 0 || x == w - 1 || y == h - 1;
                // The part covers the rest of the far side
                if (qAlpha(pixel) == 0 || (!face.visible && !atEdge)) {
                    continue;
                }
                const auto outer = [&](int dx, int dy) { return project(face, x + dx, y + dy, false); };
                const auto inner = [&](int dx, int dy) { return project(face, x + dx, y + dy, true); };
                if (qAlpha(pixelAt(x - 1, y)) == 0) {
                    paintQuad({ inner(0, 0), outer(0, 0), outer(0, 1), inner(0, 1) }, pixel, 50);
                }
                if (qAlpha(pixelAt(x + 1, y)) == 0) {
                    paintQuad({ outer(1, 0), inner(1, 0), inner(1, 1), outer(1, 1) }, pixel, 50);
                }
                if (qAlpha(pixelAt(x, y - 1)) == 0) {
                    paintQuad({ inner(0, 0), inner(1, 0), outer(1, 0), outer(0, 0) }, pixel, 10);
                }
                if (qAlpha(pixelAt(x, y + 1)) == 0) {
                    paintQuad({ outer(0, 1), outer(1, 1), inner(1, 1), inner(0, 1) }, pixel, 80);
                }
                if (!face.visible) {
                    paintQuad({ inner(1, 0), inner(0, 0), inner(0, 1), inner(1, 1) }, pixel, 70);
                }
            }
        }
    }

    QPainter& m_painter;
    const QImage& m_skin;
    const Projection& m_projection;
    std::array<Face, 5> m_faces;
};

}  // namespace

PlayerFigure::PlayerFigure(QWidget* parent) : QWidget(parent), m_boop(new QVariantAnimation(this))
{
    m_boop->setDuration(650);
    m_boop->setStartValue(0.0);
    m_boop->setEndValue(1.0);
    connect(m_boop, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        // Down quickly, then it springs back and wobbles a bit
        const qreal time = value.toReal();
        m_squish = 0.42 * std::exp(-4.5 * time) * std::sin(time * 3.5 * 2 * std::numbers::pi) * (1 - time);
        if (m_squish < 0) {
            // There is not much space above it
            m_squish *= 0.3;
        }
        update();
    });

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    setCursor(Qt::OpenHandCursor);
    setSkin({}, false);
}

void PlayerFigure::setCape(const QImage& cape)
{
    // Capes are 64x32, or a multiple of that. Very old ones leave out the unused part.
    const bool valid = cape.width() >= 22 && cape.height() >= 17;
    const QImage converted = valid ? cape.convertToFormat(QImage::Format_ARGB32) : QImage();
    if (converted == m_cape) {
        return;
    }
    m_cape = converted;
    m_remainingTurn = 360;
    m_cache = {};
    updateTurning();
    update();
}

void PlayerFigure::setTurning(bool turning)
{
    m_turning = turning;
    updateTurning();
}

void PlayerFigure::updateTurning()
{
    const bool animated = style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, this) > 0;
    const bool wanted = m_turning && m_remainingTurn > 0 && !m_cape.isNull() && isVisible() && window()->isActiveWindow() && !m_dragging && animated;
    if (wanted && m_turnTimer == 0) {
        m_turnTimer = startTimer(s_turnInterval);
    } else if (!wanted && m_turnTimer != 0) {
        killTimer(m_turnTimer);
        m_turnTimer = 0;
    }
}

void PlayerFigure::timerEvent(QTimerEvent* event)
{
    if (event->timerId() != m_turnTimer) {
        QWidget::timerEvent(event);
        return;
    }
    constexpr qreal step = 0.021 * s_turnInterval;
    m_yaw = std::fmod(m_yaw + step, 360.0);
    m_remainingTurn -= step;
    if (m_remainingTurn <= 0) {
        updateTurning();
    }
    m_cache = {};
    update();
}

void PlayerFigure::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    updateTurning();
}

void PlayerFigure::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    updateTurning();
}

void PlayerFigure::drawCape(QPainter& painter, const Projection& projection) const
{
    // 10x16x1, hanging from the shoulders and leaning away from the back
    const qreal scale = m_cape.width() >= 64 ? m_cape.width() / 64.0 : 1.0;
    const qreal lean = qDegreesToRadians(8.0);
    const auto corner = [&](float x, float down, float depth) {
        const auto y = static_cast<float>(24 - down * std::cos(lean));
        const auto z = static_cast<float>(-2.3 - down * std::sin(lean) - depth);
        return projection.project({ x, y, z });
    };
    const auto source = [scale](int x, int y, int width, int height) {
        return QRectF(x * scale, y * scale, width * scale, height * scale).toRect();
    };
    using Corners = QList<QPointF>;
    // corners as seen from outside, starting at the top left
    drawFace(painter, m_cape, source(12, 1, 10, 16), false, Corners{ corner(-5, 0, 0), corner(5, 0, 0), corner(5, 16, 0), corner(-5, 16, 0) }, 70);
    drawFace(painter, m_cape, source(0, 1, 1, 16), false, Corners{ corner(5, 0, 0), corner(5, 0, 1), corner(5, 16, 1), corner(5, 16, 0) }, 50);
    drawFace(painter, m_cape, source(11, 1, 1, 16), false, Corners{ corner(-5, 0, 1), corner(-5, 0, 0), corner(-5, 16, 0), corner(-5, 16, 1) }, 50);
    drawFace(painter, m_cape, source(1, 0, 10, 1), false, Corners{ corner(5, 0, 0), corner(-5, 0, 0), corner(-5, 0, 1), corner(5, 0, 1) }, 0);
    drawFace(painter, m_cape, source(1, 1, 10, 16), false, Corners{ corner(5, 0, 1), corner(-5, 0, 1), corner(-5, 16, 1), corner(5, 16, 1) }, 12);
}

void PlayerFigure::setSkin(const QImage& skin, bool slim)
{
    const bool valid = skin.width() == 64 && (skin.height() == 64 || skin.height() == 32);
    m_skin = valid ? skin.convertToFormat(QImage::Format_ARGB32) : placeholderSkin();
    m_slim = valid && slim;
    m_cache = {};
    update();
}

QImage PlayerFigure::renderFigure(const QSize& size) const
{
    // Only needed for the edges, which hardly matter if there are many pixels
    const int supersampling = size.height() >= 350 ? 2 : s_supersampling;
    QImage image(size * supersampling, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);

    // The figure is 32 pixels tall, leave some room for the platform and for parts that are closer to the camera
    const qreal scale = image.height() / 41.0;
    const Projection projection(m_yaw, scale, { image.width() / 2.0, image.height() * 0.475 });

    auto parts = buildParts(m_slim, m_skin.height() == 32);
    std::ranges::stable_sort(parts, [&projection](const Part& a, const Part& b) {
        return projection.toCamera((a.base.min + a.base.max) / 2).z() < projection.toCamera((b.base.min + b.base.max) / 2).z();
    });
    // The camera is above, so whatever is lower never covers something higher up
    std::ranges::stable_sort(parts, [](const Part& a, const Part& b) { return a.base.min.y() < b.base.min.y(); });

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    // Seen from behind it covers everything but the head, which is the last part
    const bool fromBehind = std::cos(qDegreesToRadians(m_yaw)) < 0;
    if (!m_cape.isNull() && !fromBehind) {
        drawCape(painter, projection);
    }
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const auto& part = parts.at(i);
        if (!m_cape.isNull() && fromBehind && i == parts.size() - 1) {
            drawCape(painter, projection);
        }
        // The base layer ignores transparency in game
        if (part.hasLayer) {
            LayerPainter layer(painter, m_skin, part, projection);
            layer.paintFarSide();
            drawBox(painter, m_skin, part.base, projection);
            layer.paintNearSide();
        } else {
            drawBox(painter, m_skin, part.base, projection);
        }
    }
    painter.end();

    return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

void PlayerFigure::boop()
{
    if (style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, this) > 0) {
        m_boop->stop();
        m_boop->start();
    }
}

void PlayerFigure::setPreferredSize(const QSize& size)
{
    if (m_preferredSize != size) {
        m_preferredSize = size;
        updateGeometry();
    }
}

void PlayerFigure::paintEvent(QPaintEvent* /*event*/)
{
    const qreal dpr = devicePixelRatioF();
    const QSize wanted = (QSizeF(size()) * dpr).toSize();
    if (wanted.isEmpty()) {
        return;
    }
    if (m_cache.size() != wanted) {
        m_cache = renderFigure(wanted);
        m_cache.setDevicePixelRatio(dpr);
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QColor accent = palette().color(QPalette::Highlight);
    const auto tinted = [&accent](int alpha) {
        QColor color = accent;
        color.setAlpha(alpha);
        return color;
    };

    // platform
    const qreal unit = height() / 41.0;
    const QPointF center(width() / 2.0, height() * 0.475 + 16.2 * unit);
    const qreal radiusX = std::min(13.0 * unit, width() / 2.0 - 6);
    const qreal radiusY = radiusX * 0.28;
    painter.setPen(QPen(tinted(120), 1.2));
    painter.setBrush(tinted(18));
    painter.drawEllipse(center, radiusX, radiusY);
    for (int angle = 0; angle < 360; angle += 45) {
        // ticks turn together with the figure
        const qreal radians = qDegreesToRadians(angle - m_yaw);
        const QPointF direction(std::cos(radians) * radiusX, std::sin(radians) * radiusY);
        painter.drawLine(center + direction * 0.94, center + direction * 1.06);
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 46));
    painter.drawEllipse(center, radiusX * 0.5, radiusY * 0.5);

    if (m_squish != 0) {
        // Gets wider as it gets shorter, with its feet staying where they are
        painter.translate(center);
        painter.scale(1 + 0.7 * m_squish, 1 - m_squish);
        painter.translate(-center);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
    }
    painter.drawImage(0, 0, m_cache);
}

void PlayerFigure::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        update();
    } else if (event->type() == QEvent::ActivationChange) {
        // Nobody looks at it while something else is in use, most likely the game
        updateTurning();
    }
    QWidget::changeEvent(event);
}

void PlayerFigure::enterEvent(QEnterEvent* event)
{
    if (m_remainingTurn <= 0) {
        m_remainingTurn = 360;
        updateTurning();
    }
    QWidget::enterEvent(event);
}

void PlayerFigure::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_lastMouseX = event->pos().x();
    m_pressPosition = event->pos();
    m_dragging = true;
    updateTurning();
    setCursor(Qt::ClosedHandCursor);
}

void PlayerFigure::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton)) {
        return;
    }
    m_yaw = std::fmod(m_yaw + (event->pos().x() - m_lastMouseX) * 0.8, 360.0);
    m_lastMouseX = event->pos().x();
    m_cache = {};
    update();
}

void PlayerFigure::mouseReleaseEvent(QMouseEvent* event)
{
    // Anything further than this was meant to turn it
    if (m_dragging && event->button() == Qt::LeftButton &&
        (event->pos() - m_pressPosition).manhattanLength() < QApplication::startDragDistance()) {
        boop();
    }
    m_dragging = false;
    updateTurning();
    setCursor(Qt::OpenHandCursor);
    QWidget::mouseReleaseEvent(event);
}
