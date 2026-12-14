// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include "FusionTheme.h"
#include "Graphite.h"

class GraphiteTheme : public FusionTheme {
   public:
    enum class Variant { Light, Dark };

    explicit GraphiteTheme(Variant variant) : m_variant(variant) {}
    ~GraphiteTheme() override = default;

    QString id() override { return m_variant == Variant::Dark ? QStringLiteral("graphite-dark") : QStringLiteral("graphite-light"); }
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override { return true; }
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    QColor fadeColor() override;
    double fadeAmount() override { return 0.5; }

   protected:
    void prepare() override;
    QStyle* createStyle() override;

   private:
    Variant m_variant;
    Graphite::Tokens m_tokens;
};
