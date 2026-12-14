// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2025 TheKodeToad <TheKodeToad@proton.me>
 *  Copyright (C) 2022 Tayou <git@tayou.org>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <QMap>
#include <QVariant>

#include <QDialog>

#include <translations/TranslationsModel.h>
#include <QTextCursor>

class QTextCharFormat;
class SettingsObject;

namespace Ui {
class AppearanceWidget;
}

/// Every change except for the ones to the console applies immediately, so that it can be seen behind the settings
class AppearanceWidget : public QWidget {
    Q_OBJECT

   public:
    explicit AppearanceWidget(QWidget* parent = nullptr);
    ~AppearanceWidget() override;

    void applySettings();
    void loadSettings();
    /// Looks for cat packs
    void loadCatPacks();
    void retranslateUi();

   private:
    /// Keeps the value of a setting the same as the selected entry of a combo box. @p values are in the order of the entries.
    void bindChoice(class QComboBox* box, const QString& setting, const QStringList& values, bool isTheme);
    void loadLayout();
    void saveLayout(const QString& setting, const QVariant& value);
    void resetLayout();

    void updateAccentIcons();
    void updateConsolePreview();
    void updateCatPreview();

    Ui::AppearanceWidget* m_ui;
    bool m_loading = false;
    /// What to go back to if the changes are discarded
    QMap<QString, QVariant> m_previous;
    QTextCharFormat m_defaultFormat;
};
