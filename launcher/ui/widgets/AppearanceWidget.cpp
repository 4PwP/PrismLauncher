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
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "AppearanceWidget.h"
#include "ui_AppearanceWidget.h"

#include <DesktopServices.h>
#include <QPainter>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include "BuildConfig.h"
#include "ui/themes/CatPack.h"
#include "ui/themes/Graphite.h"
#include "ui/themes/ITheme.h"
#include "ui/themes/ThemeManager.h"

#include <Application.h>
#include "settings/SettingsObject.h"

namespace {
const QStringList s_playerSides{ "left", "right", "hidden" };
const QStringList s_launchSides{ "top", "bottom", "hidden" };
const QStringList s_panelSides{ "left", "right" };
const QStringList s_playtimeSides{ "left", "center", "right", "hidden" };
const QStringList s_layoutSettings{ "PlayerSide",        "PlayerScale",        "PlayerTurns",  "LaunchPanelVisible", "LaunchPanelSide",
                                    "InstancePanelSide", "ShowGlobalGameTime", "PlaytimeSide", "StatusBarVisible",   "InstanceIconSize" };
const QStringList s_colorSettings{ "ColorMode", "AccentGem", "BackdropLines" };
}  // namespace

AppearanceWidget::AppearanceWidget(QWidget* parent) : QWidget(parent), m_ui(new Ui::AppearanceWidget)
{
    m_ui->setupUi(this);
    m_defaultFormat = QTextCharFormat(m_ui->consolePreview->currentCharFormat());

    // There is more to see than what fits into small windows
    auto* content = new QWidget;
    content->setLayout(layout());
    content->layout()->setContentsMargins(0, 0, 8, 0);
    // The longest entry would widen the page otherwise, but not before the style changes for the first time
    for (auto* box : content->findChildren<QComboBox*>()) {
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(10);
    }
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(content);
    // Only scroll vertically
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    content->ensurePolished();
    scrollArea->setMinimumWidth(content->minimumSizeHint().width() + 24);
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->addWidget(scrollArea);

    loadSettings();
    for (const QString& setting : s_layoutSettings + s_colorSettings) {
        m_previous.insert(setting, APPLICATION->settings()->get(setting));
    }

    QStringList accents;
    for (const auto& accent : Graphite::accents()) {
        accents << accent.id;
    }
    bindChoice(m_ui->modeBox, "ColorMode", { "system", "light", "dark" }, true);
    bindChoice(m_ui->accentBox, "AccentGem", accents, true);
    connect(m_ui->linesBox, &QCheckBox::toggled, this, [this](bool checked) {
        if (!m_loading) {
            APPLICATION->settings()->set("BackdropLines", checked);
            APPLICATION->themeManager()->applyCurrentlySelectedTheme();
        }
    });

    connect(m_ui->layoutPreview, &LayoutPreview::edited, this, [this] {
        loadLayout();
        emit APPLICATION->layoutChanged();
    });
    bindChoice(m_ui->playerBox, "PlayerSide", s_playerSides, false);
    bindChoice(m_ui->panelBox, "InstancePanelSide", s_panelSides, false);
    // These can also be hidden in other places, which must not lose track of where they belong
    connect(m_ui->launchBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_loading) {
            return;
        }
        const QString side = s_launchSides.value(index);
        APPLICATION->settings()->set("LaunchPanelVisible", side != "hidden");
        if (side != "hidden") {
            APPLICATION->settings()->set("LaunchPanelSide", side);
        }
        saveLayout({}, {});
    });
    connect(m_ui->playtimeBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_loading) {
            return;
        }
        const QString side = s_playtimeSides.value(index);
        APPLICATION->settings()->set("ShowGlobalGameTime", side != "hidden");
        if (side != "hidden") {
            APPLICATION->settings()->set("PlaytimeSide", side);
            // It is the only thing down there most of the time
            APPLICATION->settings()->set("StatusBarVisible", true);
        }
        saveLayout({}, {});
    });
    connect(m_ui->playerSizeSlider, &QSlider::valueChanged, this, [this](int value) { saveLayout("PlayerScale", value); });
    connect(m_ui->iconSizeSlider, &QSlider::valueChanged, this, [this](int value) { saveLayout("InstanceIconSize", value); });
    connect(m_ui->playerTurnsBox, &QCheckBox::toggled, this, [this](bool checked) { saveLayout("PlayerTurns", checked); });
    connect(m_ui->resetLayoutButton, &QPushButton::clicked, this, &AppearanceWidget::resetLayout);

    connect(m_ui->fontSizeBox, &QSpinBox::valueChanged, this, &AppearanceWidget::updateConsolePreview);
    connect(m_ui->consoleFont, &QFontComboBox::currentFontChanged, this, &AppearanceWidget::updateConsolePreview);

    connect(m_ui->catPackComboBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        APPLICATION->settings()->set("BackgroundCat", m_ui->catPackComboBox->itemData(index).toString());
        emit APPLICATION->currentCatChanged(index);
        updateCatPreview();
    });
    connect(m_ui->catOpacitySlider, &QAbstractSlider::valueChanged, this, &AppearanceWidget::updateCatPreview);
    connect(m_ui->catPackFolder, &QPushButton::clicked, this,
            [] { DesktopServices::openPath(APPLICATION->themeManager()->getCatPacksFolder().path()); });
    const auto updateCatControls = [this](bool enabled) {
        for (QWidget* widget : std::initializer_list<QWidget*>{ m_ui->catPackComboBox, m_ui->catOpacitySlider, m_ui->catFitComboBox }) {
            widget->setEnabled(enabled);
        }
    };
    connect(m_ui->enableCatCheckBox, &QCheckBox::toggled, this, updateCatControls);
    updateCatControls(m_ui->enableCatCheckBox->isChecked());

    updateAccentIcons();
    updateConsolePreview();
}

AppearanceWidget::~AppearanceWidget()
{
    // Not applied, so the settings were closed with Cancel. Repainting everything has to wait until this widget is gone.
    QMetaObject::invokeMethod(
        APPLICATION,
        [previous = m_previous] {
            bool changed = false;
            for (auto it = previous.begin(); it != previous.end(); ++it) {
                if (APPLICATION->settings()->get(it.key()) != it.value()) {
                    APPLICATION->settings()->set(it.key(), it.value());
                    changed = true;
                }
            }
            if (changed) {
                APPLICATION->themeManager()->applyCurrentlySelectedTheme();
                emit APPLICATION->layoutChanged();
            }
        },
        Qt::QueuedConnection);
    delete m_ui;
}

void AppearanceWidget::bindChoice(QComboBox* box, const QString& setting, const QStringList& values, bool isTheme)
{
    connect(box, &QComboBox::currentIndexChanged, this, [this, setting, values, isTheme](int index) {
        if (m_loading || index < 0) {
            return;
        }
        if (!isTheme) {
            saveLayout(setting, values.value(index));
            return;
        }
        APPLICATION->settings()->set(setting, values.value(index));
        APPLICATION->themeManager()->applyCurrentlySelectedTheme();
        updateAccentIcons();
        updateConsolePreview();
    });
}

void AppearanceWidget::saveLayout(const QString& setting, const QVariant& value)
{
    if (m_loading) {
        return;
    }
    if (!setting.isEmpty()) {
        APPLICATION->settings()->set(setting, value);
    }
    m_ui->layoutPreview->update();
    emit APPLICATION->layoutChanged();
}

void AppearanceWidget::resetLayout()
{
    for (const QString& setting : s_layoutSettings) {
        APPLICATION->settings()->reset(setting);
    }
    loadLayout();
    saveLayout({}, {});
}

void AppearanceWidget::loadLayout()
{
    auto* settings = APPLICATION->settings();
    m_loading = true;
    const auto select = [settings](QComboBox* box, const QStringList& values, const QString& setting) {
        box->setCurrentIndex(static_cast<int>(std::max<qsizetype>(0, values.indexOf(settings->get(setting).toString()))));
    };
    select(m_ui->playerBox, s_playerSides, "PlayerSide");
    select(m_ui->panelBox, s_panelSides, "InstancePanelSide");
    select(m_ui->launchBox, s_launchSides, "LaunchPanelSide");
    if (!settings->get("LaunchPanelVisible").toBool()) {
        m_ui->launchBox->setCurrentIndex(static_cast<int>(s_launchSides.indexOf("hidden")));
    }
    select(m_ui->playtimeBox, s_playtimeSides, "PlaytimeSide");
    if (!settings->get("ShowGlobalGameTime").toBool() || !settings->get("StatusBarVisible").toBool()) {
        m_ui->playtimeBox->setCurrentIndex(static_cast<int>(s_playtimeSides.indexOf("hidden")));
    }
    m_ui->playerSizeSlider->setValue(settings->get("PlayerScale").toInt());
    m_ui->iconSizeSlider->setValue(settings->get("InstanceIconSize").toInt());
    m_ui->playerTurnsBox->setChecked(settings->get("PlayerTurns").toBool());
    m_loading = false;
    m_ui->layoutPreview->update();
}

void AppearanceWidget::applySettings()
{
    m_previous.clear();

    SettingsObject* settings = APPLICATION->settings();
    QString consoleFontFamily = m_ui->consoleFont->currentFont().family();
    settings->set("ConsoleFont", consoleFontFamily);
    settings->set("ConsoleFontSize", m_ui->fontSizeBox->value());
    const bool catEnabled = m_ui->enableCatCheckBox->isChecked();
    settings->set("EnableCat", catEnabled);
    if (!catEnabled) {
        settings->set("TheCat", false);
    }
    settings->set("CatOpacity", m_ui->catOpacitySlider->value());
    auto catFit = m_ui->catFitComboBox->currentIndex();
    settings->set("CatFit", catFit == 0 ? "fit" : catFit == 1 ? "fill" : "strech");
}

void AppearanceWidget::loadSettings()
{
    SettingsObject* settings = APPLICATION->settings();

    m_loading = true;
    const QString mode = settings->get("ColorMode").toString();
    m_ui->modeBox->setCurrentIndex(mode == "dark" ? 2 : mode == "light" ? 1 : 0);
    const auto& accents = Graphite::accents();
    const auto accent = std::ranges::find(accents, settings->get("AccentGem").toString(), &Graphite::Accent::id);
    m_ui->accentBox->setCurrentIndex(accent != accents.end() ? static_cast<int>(accent - accents.begin()) : 0);
    m_ui->linesBox->setChecked(settings->get("BackdropLines").toBool());
    m_loading = false;
    loadLayout();

    QString fontFamily = settings->get("ConsoleFont").toString();
    QFont consoleFont(fontFamily);
    m_ui->consoleFont->setCurrentFont(consoleFont);

    bool conversionOk = true;
    int fontSize = settings->get("ConsoleFontSize").toInt(&conversionOk);
    if (!conversionOk) {
        fontSize = 11;
    }
    m_ui->fontSizeBox->setValue(fontSize);

    m_ui->enableCatCheckBox->setChecked(settings->get("EnableCat").toBool());
    m_ui->catOpacitySlider->setValue(settings->get("CatOpacity").toInt());

    auto catFit = settings->get("CatFit").toString();
    m_ui->catFitComboBox->setCurrentIndex(catFit == "fit" ? 0 : catFit == "fill" ? 1 : 2);
}

void AppearanceWidget::retranslateUi()
{
    const QSignalBlocker blocker(this);
    m_ui->retranslateUi(this);
}

void AppearanceWidget::loadCatPacks()
{
    const QSignalBlocker blocker(m_ui->catPackComboBox);
    APPLICATION->themeManager()->refresh();
    m_ui->catPackComboBox->clear();
    const QString current = APPLICATION->settings()->get("BackgroundCat").toString();
    for (auto* cat : APPLICATION->themeManager()->getValidCatPacks()) {
        m_ui->catPackComboBox->addItem(QIcon(cat->path()), cat->name(), cat->id());
        if (cat->id() == current) {
            m_ui->catPackComboBox->setCurrentIndex(m_ui->catPackComboBox->count() - 1);
        }
    }
    updateCatPreview();
}

void AppearanceWidget::updateAccentIcons()
{
    const auto& accents = Graphite::accents();
    const bool dark = APPLICATION->themeManager()->isDark();
    for (int i = 0; i < accents.size(); ++i) {
        // A stone seen from above
        QPixmap gem(32, 32);
        gem.fill(Qt::transparent);
        QPainter painter(&gem);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const QColor color = dark ? accents[i].onDark : accents[i].onLight;
        painter.setBrush(color);
        painter.drawPolygon(QPolygonF{ { 10, 3 }, { 22, 3 }, { 29, 10 }, { 29, 22 }, { 22, 29 }, { 10, 29 }, { 3, 22 }, { 3, 10 } });
        painter.setBrush(color.lighter(135));
        painter.drawPolygon(QPolygonF{ { 13, 10 }, { 19, 10 }, { 22, 13 }, { 22, 19 }, { 19, 22 }, { 13, 22 }, { 10, 19 }, { 10, 13 } });
        painter.end();
        m_ui->accentBox->setItemIcon(i, gem);
    }
}

void AppearanceWidget::updateConsolePreview()
{
    const LogColors& colors = APPLICATION->themeManager()->getLogColors();

    int fontSize = m_ui->fontSizeBox->value();
    QString fontFamily = m_ui->consoleFont->currentFont().family();
    m_ui->consolePreview->clear();
    m_defaultFormat.setFont(QFont(fontFamily, fontSize));

    auto print = [this, colors](const QString& message, MessageLevel level) {
        QTextCharFormat format(m_defaultFormat);

        QColor bg = colors.background.value(level);
        QColor fg = colors.foreground.value(level);

        if (bg.isValid())
            format.setBackground(bg);

        if (fg.isValid())
            format.setForeground(fg);

        // append a paragraph/line
        auto workCursor = m_ui->consolePreview->textCursor();
        workCursor.movePosition(QTextCursor::End);
        workCursor.insertText(message, format);
        workCursor.insertBlock();
    };

    print(QString("%1 version: %2\n").arg(BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.printableVersionString()), MessageLevel::Launcher);

    QDate today = QDate::currentDate();

    if (today.month() == 10 && today.day() == 31)
        print(tr("[ERROR] OOoooOOOoooo! A spooky error!"), MessageLevel::Error);
    else
        print(tr("[ERROR] A spooky error!"), MessageLevel::Error);

    print(tr("[INFO] A harmless message..."), MessageLevel::Info);
    print(tr("[WARN] A not so spooky warning."), MessageLevel::Warning);
    print(tr("[DEBUG] A secret debugging message..."), MessageLevel::Debug);
    print(tr("[FATAL] A terrifying fatal error!"), MessageLevel::Fatal);
}

void AppearanceWidget::updateCatPreview()
{
    const QPixmap cat = QIcon(APPLICATION->themeManager()->getCatPack()).pixmap(QSize(110, 110), devicePixelRatioF());
    QPixmap faded(cat.size());
    faded.setDevicePixelRatio(cat.devicePixelRatio());
    faded.fill(Qt::transparent);
    QPainter painter(&faded);
    painter.setOpacity(m_ui->catOpacitySlider->value() / 100.0);
    painter.drawPixmap(0, 0, cat);
    painter.end();
    m_ui->catPreview->setPixmap(faded);
}
