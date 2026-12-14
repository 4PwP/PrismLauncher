// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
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

#pragma once

#include <QModelIndex>
#include <QWidget>

#include "minecraft/auth/AccountList.h"
#include "ui/pages/BasePage.h"

class PlayerFigure;
class QAction;
class QLabel;
class QListView;
class QMenu;
class QPushButton;
class QToolButton;

/// Pick an account on the left, see and change what it looks like on the right
class AccountListPage : public QWidget, public BasePage {
    Q_OBJECT
   public:
    explicit AccountListPage(QWidget* parent = nullptr);

    QString displayName() const override { return tr("Accounts"); }
    QIcon icon() const override
    {
        auto icon = QIcon::fromTheme("accounts");
        if (icon.isNull()) {
            icon = QIcon::fromTheme("noaccount");
        }
        return icon;
    }
    QString id() const override { return "accounts"; }
    QString helpPage() const override { return "getting-started/adding-an-account"; }
    void retranslate() override;

   private:
    void addMicrosoft();
    void addOffline();
    void remove();
    void refresh();
    void toggleDefault();
    void manageSkins();
    void move(int delta);

    void showContextMenu(const QPoint& pos);
    /// Shows the selected account, or how to add one if there is none
    void updateDetails();
    /// Makes sure that something is selected if possible
    void ensureSelection();

    QModelIndex selectedIndex() const;
    MinecraftAccountPtr selectedAccount() const;

    AccountList* m_accounts;

    QListView* m_list;
    QPushButton* m_addMicrosoft;
    QPushButton* m_addOffline;

    PlayerFigure* m_figure;
    QLabel* m_name;
    QLabel* m_status;
    QPushButton* m_skins;
    QPushButton* m_delete;

    QMenu* m_menu;
    QAction* m_default;
    QAction* m_refresh;
    QAction* m_moveUp;
    QAction* m_moveDown;
    QAction* m_remove;

    /// What the figure currently shows, to avoid loading it over and over again
    QString m_shownAccount;
    QByteArray m_shownSkin;
    QString m_shownCape;
};
