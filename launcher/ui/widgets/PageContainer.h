// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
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

#include <QListView>
#include <QModelIndex>
#include <QWidget>

#include "ui/pages/BasePageContainer.h"
#include "ui/pages/BasePageProvider.h"

class QLayout;
class IconLabel;
class QSortFilterProxyModel;
class PageModel;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class QHBoxLayout;
class QListView;
class QLineEdit;
class QVBoxLayout;
class QStackedLayout;
class QGridLayout;

class PageContainer : public QWidget, public BasePageContainer {
    Q_OBJECT
   public:
    explicit PageContainer(BasePageProvider* pageProvider, QString defaultId = QString(), QWidget* parent = nullptr);
    ~PageContainer() override = default;

    void addButtons(QWidget* buttons);
    void addButtons(QLayout* buttons);

    void useSidebarStyle(bool sidebar);
    /// Whether the name of the page is shown above it
    void setHeaderVisible(bool visible);
    /// Adds a field above the list of pages to find settings by what is written next to them
    void enableSearch();

    void setSaveOnPageChange(bool save) { m_saveOnPageChange = save; }

    /*
     * Save any unsaved state and prepare to be closed.
     * @return true if everything can be saved, false if there is something that requires attention
     */
    bool prepareToClose();
    bool saveAll();

    /* request close - used by individual pages */
    bool requestClose() override
    {
        if (m_container) {
            return m_container->requestClose();
        }
        return false;
    }

    bool selectPage(QString pageId) override;
    BasePage* selectedPage() const override;
    BasePage* getPage(QString pageId) override;
    const QList<BasePage*>& getPages() const;

    void refreshContainer() override;
    virtual void setParentContainer(BasePageContainer* container) { m_container = container; };

    void changeEvent(QEvent*) override;

    void hidePageList() { m_pageList->hide(); }

   private:
    void search(const QString& text);
    void createUI();
    void updateFooter();
    void retranslate();

   public slots:
    void help();

   signals:
    /** Emitted when the currently selected page is changed */
    void selectedPageChanged(BasePage* previous, BasePage* selected);

   private slots:
    void currentChanged(const QModelIndex& current);
    void showPage(int row);

   private:
    BasePageContainer* m_container = nullptr;
    BasePage* m_currentPage = 0;
    QSortFilterProxyModel* m_proxyModel;
    PageModel* m_model;
    QStackedLayout* m_pageStack;
    QListView* m_pageList;
    QLabel* m_header;
    QLineEdit* m_search = nullptr;
    QVBoxLayout* m_listLayout = nullptr;
    QGridLayout* m_layout;
    QHBoxLayout* m_bottomLayout = nullptr;
    QWidget* m_footer = nullptr;
    bool m_saveOnPageChange = false;
};
