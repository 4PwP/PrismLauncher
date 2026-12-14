// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QColor>
#include <QList>
#include <QRectF>
#include <QString>

class QPainter;
class QWidget;

/// Drawing primitives for the liquid glass look.
///
/// Every window paints one procedural backdrop. Glass panels then sample a blurred copy of that same backdrop, and a slightly
/// magnified copy along their rim, so lines behind a panel visibly soften and bend the way they do behind real glass.
namespace Graphite {

struct Tokens {
    bool dark{};
    bool grid = true;  ///< whether the main window has lines in its backdrop

    QColor backdropTop;
    QColor backdropBottom;
    QColor gridLine;
    QColor gridLineStrong;
    QColor facetA;
    QColor facetB;
    QColor facetC;

    QColor ink;         ///< primary text
    QColor inkMuted;    ///< secondary text
    QColor accent;      ///< selection, focus, links
    QColor accentText;  ///< text on top of accent
    QColor cta;         ///< fill of the launch button
    QColor ctaText;
    QColor danger;

    QColor glassTop;  ///< tint gradient of a glass panel
    QColor glassBottom;
    QColor rimBright;  ///< specular edge
    QColor rimDim;
    QColor shadow;
};

/// Tokens in use, or nullptr as long as the theme has not been applied
const Tokens* active();
void setActive(const Tokens* tokens);

/// Color for selections and everything else that has to stand out
struct Accent {
    QString id;
    QColor onLight;
    QColor onDark;
};
const QList<Accent>& accents();

/// @param accent id of one of the accents, the first one is used if there is none like that
Tokens createTokens(bool dark, const QString& accent, bool grid);

/// Paints a part of the window backdrop. @p window has to be a top level widget.
void paintBackdrop(QPainter& painter, const QWidget* window, const QRect& area);
/// The same as a brush, for windows that are not rectangular
QBrush backdropBrush(const QWidget* window);

/// Frees the backdrops of windows that are gone
void releaseUnusedBackdrops();

/// Paints a glass panel. @p rect is in the coordinate system of @p widget, which @p painter has to be set up for.
void paintGlass(QPainter& painter, const QWidget* widget, const QRectF& rect, qreal radius, bool withShadow = true);

}  // namespace Graphite
