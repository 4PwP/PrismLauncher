// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "Graphite.h"

#include <QApplication>
#include <QCache>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRadialGradient>
#include <QWidget>

#include <algorithm>

namespace Graphite {

namespace {
const Tokens* s_active = nullptr;

constexpr int s_gridStep = 46;
constexpr int s_gridMajorEvery = 4;
constexpr qreal s_rimWidth = 7.0;
constexpr qreal s_rimMagnification = 1.035;
constexpr int s_blurFactor = 14;

struct Backdrop {
    QPixmap sharp;
    /// Blurred, and as small as that allows
    QPixmap frosted;
};

struct BackdropKey {
    QSize size;
    qreal dpr{};
    bool grid = false;
    bool dark{};
    QRgb accent{};

    bool operator==(const BackdropKey& other) const = default;
};

size_t qHash(const BackdropKey& key, size_t seed = 0)
{
    return qHashMulti(seed, key.size.width(), key.size.height(), key.dpr, key.dark, key.grid, key.accent);
}

void drawFacet(QPainter& painter, const QPolygonF& shape, QColor color)
{
    const QRectF bounds = shape.boundingRect();
    QLinearGradient gradient(bounds.topLeft(), bounds.bottomRight());
    gradient.setColorAt(0, color);
    color.setAlpha(0);
    gradient.setColorAt(1, color);
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawPolygon(shape);
}

void renderBackdrop(QPainter& painter, const QSizeF& size, const Tokens& tokens, bool grid)
{
    const qreal w = size.width();
    const qreal h = size.height();

    QLinearGradient base(0, 0, 0, h);
    base.setColorAt(0, tokens.backdropTop);
    base.setColorAt(1, tokens.backdropBottom);
    painter.fillRect(QRectF({ 0, 0 }, size), base);

    // Light falling through a cut stone: a few overlapping planes with hard edges
    painter.setRenderHint(QPainter::Antialiasing);
    drawFacet(painter, { { w * 0.46, 0 }, { w, 0 }, { w, h * 0.52 }, { w * 0.70, h * 0.78 } }, tokens.facetA);
    drawFacet(painter, { { w, h * 0.30 }, { w, h }, { w * 0.52, h }, { w * 0.70, h * 0.56 } }, tokens.facetB);
    drawFacet(painter, { { 0, h * 0.38 }, { w * 0.30, h * 0.66 }, { w * 0.18, h }, { 0, h } }, tokens.facetC);

    if (!grid) {
        return;
    }
    painter.setRenderHint(QPainter::Antialiasing, false);
    for (int i = 1; i * s_gridStep < w; ++i) {
        painter.setPen(i % s_gridMajorEvery == 0 ? tokens.gridLineStrong : tokens.gridLine);
        painter.drawLine(QPointF(i * s_gridStep, 0), QPointF(i * s_gridStep, h));
    }
    for (int i = 1; i * s_gridStep < h; ++i) {
        painter.setPen(i % s_gridMajorEvery == 0 ? tokens.gridLineStrong : tokens.gridLine);
        painter.drawLine(QPointF(0, i * s_gridStep), QPointF(w, i * s_gridStep));
    }
}

// A handful of entries covers the open windows. Intermediate sizes seen during a resize are evicted quickly.
QCache<BackdropKey, Backdrop> s_backdrops(3);

BackdropKey backdropKeyOf(const QWidget* window, const Tokens& tokens)
{
    // Lines behind forms and lists look like badly aligned borders, so only the main window gets them
    const bool grid = tokens.grid && window->property("squareCorners").toBool();
    return { window->size(), window->devicePixelRatioF(), grid, tokens.dark, tokens.accent.rgb() };
}

const Backdrop* backdropFor(const QWidget* window, const Tokens& tokens)
{
    const BackdropKey key = backdropKeyOf(window, tokens);
    if (key.size.isEmpty()) {
        return nullptr;
    }
    if (const auto* cached = s_backdrops.object(key)) {
        return cached;
    }

    auto* backdrop = new Backdrop;
    const QSize deviceSize = (QSizeF(key.size) * key.dpr).toSize();

    backdrop->sharp = QPixmap(deviceSize);
    backdrop->sharp.setDevicePixelRatio(key.dpr);
    {
        QPainter painter(&backdrop->sharp);
        renderBackdrop(painter, key.size, tokens, key.grid);
    }

    // Scaling it up again while painting makes this a cheap wide blur, and the backdrop has no detail that would show artifacts
    const QSize small(std::max(1, key.size.width() / s_blurFactor), std::max(1, key.size.height() / s_blurFactor));
    backdrop->frosted = backdrop->sharp.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    backdrop->frosted.setDevicePixelRatio(1);

    s_backdrops.insert(key, backdrop);
    return backdrop;
}

QPainterPath roundedPath(const QRectF& rect, qreal radius)
{
    QPainterPath path;
    path.addRoundedRect(rect, radius, radius);
    return path;
}
}  // namespace

const Tokens* active()
{
    return s_active;
}

void setActive(const Tokens* tokens)
{
    s_active = tokens;
}

static const Tokens& lightTokens()
{
    static const Tokens s_tokens{
        .dark = false,
        .backdropTop = QColor(0xFB, 0xFC, 0xFE),
        .backdropBottom = QColor(0xEE, 0xF1, 0xF8),
        .gridLine = QColor(0x1B, 0x2A, 0x6B, 12),
        .gridLineStrong = QColor(0x1B, 0x2A, 0x6B, 30),
        .facetA = QColor(0x5B, 0x7C, 0xFA, 40),
        .facetB = QColor(0x2F, 0xB8, 0xB0, 34),
        .facetC = QColor(0x5B, 0x7C, 0xFA, 22),
        .ink = QColor(0x0F, 0x14, 0x1C),
        .inkMuted = QColor(0x56, 0x60, 0x73),
        .accent = QColor(0x2B, 0x46, 0xD8),
        .accentText = QColor(0xFF, 0xFF, 0xFF),
        .cta = QColor(0x0F, 0x14, 0x1C),
        .ctaText = QColor(0xFF, 0xFF, 0xFF),
        .danger = QColor(0xC4, 0x2B, 0x3C),
        .glassTop = QColor(0xFF, 0xFF, 0xFF, 190),
        .glassBottom = QColor(0xFF, 0xFF, 0xFF, 112),
        .rimBright = QColor(0xFF, 0xFF, 0xFF, 255),
        .rimDim = QColor(0x1B, 0x2A, 0x6B, 34),
        .shadow = QColor(0x1B, 0x2A, 0x6B, 6),
    };
    return s_tokens;
}

static const Tokens& darkTokens()
{
    static const Tokens s_tokens{
        .dark = true,
        .backdropTop = QColor(0x15, 0x16, 0x19),
        .backdropBottom = QColor(0x0F, 0x10, 0x12),
        .gridLine = QColor(0xFF, 0xFF, 0xFF, 5),
        .gridLineStrong = QColor(0xFF, 0xFF, 0xFF, 11),
        .facetA = QColor(0xFF, 0xFF, 0xFF, 11),
        .facetB = QColor(0xFF, 0xFF, 0xFF, 8),
        .facetC = QColor(0xFF, 0xFF, 0xFF, 6),
        .ink = QColor(0xF2, 0xF2, 0xF4),
        .inkMuted = QColor(0x9A, 0x9B, 0xA3),
        .accent = QColor(0x7C, 0x96, 0xFF),
        .accentText = QColor(0x0A, 0x0D, 0x13),
        .cta = QColor(0xEE, 0xF1, 0xF8),
        .ctaText = QColor(0x0A, 0x0D, 0x13),
        .danger = QColor(0xFF, 0x7A, 0x86),
        .glassTop = QColor(0xFF, 0xFF, 0xFF, 20),
        .glassBottom = QColor(0xFF, 0xFF, 0xFF, 10),
        .rimBright = QColor(0xFF, 0xFF, 0xFF, 58),
        .rimDim = QColor(0xFF, 0xFF, 0xFF, 18),
        .shadow = QColor(0x00, 0x00, 0x00, 22),
    };
    return s_tokens;
}

const QList<Accent>& accents()
{
    static const QList<Accent> s_accents{
        { "sapphire", QColor(0x2B, 0x46, 0xD8), QColor(0x7C, 0x96, 0xFF) },   { "aquamarine", QColor(0x0A, 0x73, 0x80), QColor(0x5F, 0xD4, 0xE0) },
        { "emerald", QColor(0x0B, 0x7A, 0x53), QColor(0x4F, 0xD6, 0xA0) },    { "topaz", QColor(0xA3, 0x56, 0x0A), QColor(0xFF, 0xC0, 0x61) },
        { "ruby", QColor(0xC2, 0x25, 0x4A), QColor(0xFF, 0x80, 0x98) },       { "amethyst", QColor(0x7A, 0x35, 0xC9), QColor(0xC0, 0x9A, 0xFF) },
    };
    return s_accents;
}

Tokens createTokens(bool dark, const QString& accent, bool grid)
{
    Tokens tokens = dark ? darkTokens() : lightTokens();
    tokens.grid = grid;
    const auto found = std::ranges::find(accents(), accent, &Accent::id);
    if (found != accents().end() && found != accents().begin()) {
        tokens.accent = dark ? found->onDark : found->onLight;
        if (!dark) {
            // The light in the backdrop has the same color. It stays neutral in dark mode.
            for (QColor* facet : { &tokens.facetA, &tokens.facetC }) {
                const int alpha = facet->alpha();
                *facet = tokens.accent.lighter(130);
                facet->setAlpha(alpha);
            }
        }
    }
    return tokens;
}

void paintBackdrop(QPainter& painter, const QWidget* window, const QRect& area)
{
    if (s_active == nullptr) {
        return;
    }
    if (const auto* backdrop = backdropFor(window, *s_active)) {
        const qreal dpr = backdrop->sharp.devicePixelRatio();
        painter.drawPixmap(area.toRectF(), backdrop->sharp, QRectF(area.topLeft().toPointF() * dpr, area.size().toSizeF() * dpr));
    }
}

void releaseUnusedBackdrops()
{
    if (s_active == nullptr) {
        s_backdrops.clear();
        return;
    }
    QList<BackdropKey> used;
    for (const auto* window : QApplication::topLevelWidgets()) {
        if (window->isVisible()) {
            used << backdropKeyOf(window, *s_active);
        }
    }
    for (const auto& key : s_backdrops.keys()) {
        if (!used.contains(key)) {
            s_backdrops.remove(key);
        }
    }
}

QBrush backdropBrush(const QWidget* window)
{
    if (s_active != nullptr) {
        if (const auto* backdrop = backdropFor(window, *s_active)) {
            return { backdrop->sharp };
        }
    }
    return window->palette().brush(QPalette::Window);
}

void paintGlass(QPainter& painter, const QWidget* widget, const QRectF& rect, qreal radius, bool withShadow)
{
    if (s_active == nullptr || rect.width() < 2 || rect.height() < 2) {
        return;
    }
    const Tokens& tokens = *s_active;
    const auto* backdrop = backdropFor(widget->window(), tokens);
    if (backdrop == nullptr) {
        return;
    }
    radius = std::min({ radius, rect.width() / 2, rect.height() / 2 });

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    const QPainterPath outline = roundedPath(rect, radius);
    const QPointF windowOrigin = -QPointF(widget->mapTo(widget->window(), QPoint(0, 0)));

    if (withShadow) {
        // Only outside of the panel, as anything below it would shine through
        QPainterPath outside;
        outside.addRect(rect.adjusted(-24, -24, 24, 24));
        outside.addPath(outline);
        painter.save();
        painter.setClipPath(outside, Qt::IntersectClip);
        painter.setPen(Qt::NoPen);
        painter.setBrush(tokens.shadow);
        for (int spread = 1; spread <= 9; spread += 2) {
            painter.drawRoundedRect(rect.adjusted(-spread, -spread + 3, spread, spread + 3), radius + spread, radius + spread);
        }
        painter.restore();
    }

    painter.save();
    painter.setClipPath(outline, Qt::IntersectClip);
    painter.drawPixmap(QRectF(windowOrigin, widget->window()->size()), backdrop->frosted, backdrop->frosted.rect().toRectF());

    // The rim acts as a lens: show the sharp backdrop, magnified around the center of the panel
    if (const QRectF core = rect.adjusted(s_rimWidth, s_rimWidth, -s_rimWidth, -s_rimWidth); core.isValid()) {
        painter.save();
        QPainterPath ring = outline;
        ring.setFillRule(Qt::OddEvenFill);
        ring.addPath(roundedPath(core, std::max(0.0, radius - s_rimWidth)));
        painter.setClipPath(ring, Qt::IntersectClip);
        const QPointF center = rect.center();
        painter.translate(center);
        painter.scale(s_rimMagnification, s_rimMagnification);
        painter.translate(-center);
        painter.drawPixmap(windowOrigin, backdrop->sharp);
        painter.restore();
    }

    QLinearGradient tint(rect.topLeft(), rect.bottomLeft());
    tint.setColorAt(0, tokens.glassTop);
    tint.setColorAt(1, tokens.glassBottom);
    painter.fillRect(rect, tint);
    painter.restore();

    // Light comes from the top left and leaves at the bottom right
    QLinearGradient rim(rect.topLeft(), rect.bottomRight());
    rim.setColorAt(0.0, tokens.rimBright);
    rim.setColorAt(0.35, tokens.rimDim);
    rim.setColorAt(0.7, tokens.rimDim);
    rim.setColorAt(1.0, tokens.rimBright);
    painter.setBrush(Qt::NoBrush);
    if (!tokens.dark) {
        // White on white needs a hairline to separate the edge from the page
        painter.setPen(QPen(tokens.rimDim, 1));
        painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5, radius - 0.5);
        painter.setPen(QPen(QBrush(rim), 1));
        painter.drawRoundedRect(rect.adjusted(1.5, 1.5, -1.5, -1.5), radius - 1.5, radius - 1.5);
    } else {
        painter.setPen(QPen(QBrush(rim), 1));
        painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5, radius - 0.5);
    }
    painter.restore();
}

}  // namespace Graphite
