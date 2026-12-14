// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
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

#include "PageContainer.h"
#include "BuildConfig.h"
#include "PageContainer_p.h"

#include <QAbstractButton>
#include <QGroupBox>
#include <QScrollArea>
#include <QShortcut>
#include <QStyle>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStackedLayout>
#include <QStyledItemDelegate>
#include <QUrl>
#include <utility>

#include "settings/SettingsObject.h"

#include "ui/widgets/IconLabel.h"

#include "Application.h"
#include "DesktopServices.h"

class PageEntryFilterModel : public QSortFilterProxyModel {
   public:
    explicit PageEntryFilterModel(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {}

    /// Only shows the given pages, or all of them if there are none
    void setMatches(const QSet<const BasePage*>& matches)
    {
        m_matches = matches;
        invalidate();
    }

   protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        const QString pattern = filterRegularExpression().pattern();
        auto* const model = static_cast<PageModel*>(sourceModel());
        auto* const page = model->pages().at(sourceRow);
        if (!page->shouldDisplay()) {
            return false;
        }
        if (!m_matches.isEmpty() && !m_matches.contains(page)) {
            return false;
        }
        // Regular contents check, then check page-filter.
        return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
    }

   private:
    QSet<const BasePage*> m_matches;
};

PageContainer::PageContainer(BasePageProvider* pageProvider, QString defaultId, QWidget* parent)
    : QWidget(parent), m_proxyModel(new PageEntryFilterModel(this)), m_model(new PageModel(this))
{
    createUI();
    useSidebarStyle(true);

    int counter = 0;
    auto pages = pageProvider->getPages();
    for (auto* page : pages) {
        auto* widget = dynamic_cast<QWidget*>(page);
        widget->setParent(this);
        page->stackIndex = m_pageStack->addWidget(widget);
        page->listIndex = counter;
        page->setParentContainer(this);
        counter++;
    }
    m_model->setPages(pages);

    m_proxyModel->setSourceModel(m_model);
    m_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);

    m_pageList->setIconSize(QSize(pageIconSize, pageIconSize));
    m_pageList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pageList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_pageList->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    m_pageList->setModel(m_proxyModel);
    connect(m_pageList->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &PageContainer::currentChanged);
    m_pageStack->setStackingMode(QStackedLayout::StackOne);
    m_pageList->setFocus();
    selectPage(std::move(defaultId));
}

bool PageContainer::selectPage(QString pageId)
{
    // now find what we want to have selected...
    auto* page = m_model->findPageEntryById(pageId);
    QModelIndex index;
    if (page) {
        index = m_proxyModel->mapFromSource(m_model->index(page->listIndex));
    }
    if (!index.isValid()) {
        index = m_proxyModel->index(0, 0);
    }
    if (index.isValid()) {
        m_pageList->setCurrentIndex(index);
        return true;
    }
    return false;
}

BasePage* PageContainer::getPage(QString pageId)
{
    return m_model->findPageEntryById(pageId);
}

BasePage* PageContainer::selectedPage() const
{
    return m_currentPage;
}

const QList<BasePage*>& PageContainer::getPages() const
{
    return m_model->pages();
}

void PageContainer::refreshContainer()
{
    m_proxyModel->invalidate();
    if (!m_currentPage->shouldDisplay()) {
        auto index = m_proxyModel->index(0, 0);
        if (index.isValid()) {
            m_pageList->setCurrentIndex(index);
        } else {
            // FIXME: unhandled corner case: what to do when there's no page to select?
        }
    }
}

void PageContainer::createUI()
{
    m_pageStack = new QStackedLayout;
    m_pageList = new PageView;
    m_header = new QLabel();

    QFont headerLabelFont = m_header->font();
    headerLabelFont.setBold(true);
    const int pointSize = headerLabelFont.pointSize();
    if (pointSize > 0) {
        headerLabelFont.setPointSize(pointSize + 5);
    }
    m_header->setFont(headerLabelFont);

    auto* headerHLayout = new QHBoxLayout;
    headerHLayout->addWidget(m_header);
    headerHLayout->setContentsMargins(2, 0, 0, 0);

    m_pageStack->setContentsMargins(0, 0, 0, 0);
    m_pageStack->addWidget(new QWidget(this));

    m_layout = new QGridLayout;
    m_layout->addLayout(headerHLayout, 0, 1, 1, 1);
    m_listLayout = new QVBoxLayout;
    m_listLayout->setSpacing(10);
    m_listLayout->addWidget(m_pageList);
    m_layout->addLayout(m_listLayout, 0, 0, 3, 1);
    m_layout->addLayout(m_pageStack, 1, 1, 1, 1);
    m_layout->setColumnStretch(1, 4);
    m_layout->setContentsMargins(14, 2, 14, 14);
    m_layout->setHorizontalSpacing(14);
    m_layout->setVerticalSpacing(10);
    setLayout(m_layout);
}

void PageContainer::retranslate()
{
    if (m_currentPage) {
        m_header->setText(m_currentPage->displayName());
    }

    for (auto* page : m_model->pages()) {
        page->retranslate();
    }
}

void PageContainer::addButtons(QWidget* buttons)
{
    m_layout->addWidget(buttons, 2, 1);
}

void PageContainer::addButtons(QLayout* buttons)
{
    m_bottomLayout = new QHBoxLayout;
    m_bottomLayout->setSpacing(12);
    m_bottomLayout->addLayout(buttons);
    m_layout->addLayout(m_bottomLayout, 2, 1);
    updateFooter();
}

void PageContainer::updateFooter()
{
    if (m_bottomLayout == nullptr) {
        return;
    }
    if (m_footer != nullptr) {
        m_footer->hide();
        m_bottomLayout->removeWidget(m_footer);
    }
    m_footer = m_currentPage != nullptr ? m_currentPage->footer() : nullptr;
    if (m_footer != nullptr) {
        m_bottomLayout->insertWidget(0, m_footer, 1);
        m_footer->show();
    }
}

void PageContainer::setHeaderVisible(bool visible)
{
    m_header->setVisible(visible);
}

void PageContainer::useSidebarStyle(bool sidebar)
{
    m_pageList->setProperty("_kde_side_panel_view", sidebar);
}

void PageContainer::enableSearch()
{
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search settings"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(170);
    m_listLayout->insertWidget(0, m_search);
    connect(m_search, &QLineEdit::textChanged, this, &PageContainer::search);

    auto* shortcut = new QShortcut(QKeySequence::Find, this);
    connect(shortcut, &QShortcut::activated, m_search, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
}

void PageContainer::search(const QString& text)
{
    const QString wanted = text.trimmed();
    const auto textOf = [](const QWidget* widget) -> QString {
        QString result;
        if (const auto* label = qobject_cast<const QLabel*>(widget)) {
            result = label->text();
        } else if (const auto* button = qobject_cast<const QAbstractButton*>(widget)) {
            result = button->text();
        } else if (const auto* group = qobject_cast<const QGroupBox*>(widget)) {
            result = group->title();
        }
        // mnemonics
        return result.remove('&');
    };

    QSet<const BasePage*> matches;
    QHash<const BasePage*, QWidget*> targets;
    if (!wanted.isEmpty()) {
        for (auto* page : m_model->pages()) {
            bool found = page->displayName().contains(wanted, Qt::CaseInsensitive);
            for (auto* widget : dynamic_cast<QWidget*>(page)->findChildren<QWidget*>()) {
                // Not just visible ones, as most of it is on other tabs
                if (textOf(widget).contains(wanted, Qt::CaseInsensitive)) {
                    targets.insert(page, widget);
                    found = true;
                    break;
                }
            }
            if (found) {
                matches.insert(page);
            }
        }
    }
    // Keep the list as it is if there are no results
    m_search->setProperty("noResults", !wanted.isEmpty() && matches.isEmpty());
    m_search->style()->unpolish(m_search);
    m_search->style()->polish(m_search);

    const auto* previous = m_currentPage;
    static_cast<PageEntryFilterModel*>(m_proxyModel)->setMatches(matches);
    if (matches.isEmpty()) {
        return;
    }
    if (!matches.contains(previous)) {
        m_pageList->setCurrentIndex(m_proxyModel->index(0, 0));
    }

    // Bring it into view
    QWidget* target = targets.value(m_currentPage);
    // The contents of folded groups are hidden, but not the group itself
    while (target != nullptr && target->property("hiddenByFolding").toBool()) {
        target = target->parentWidget();
    }
    for (auto* parent = target != nullptr ? target->parentWidget() : nullptr; parent != nullptr && parent != this;
         parent = parent->parentWidget()) {
        if (auto* tabs = qobject_cast<QTabWidget*>(parent)) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->widget(i)->isAncestorOf(target)) {
                    tabs->setCurrentIndex(i);
                }
            }
        } else if (auto* area = qobject_cast<QScrollArea*>(parent)) {
            QTimer::singleShot(0, target, [area, target] { area->ensureWidgetVisible(target, 0, 80); });
        }
    }
}

void PageContainer::showPage(int row)
{
    if (m_currentPage) {
        m_currentPage->closed();
        if (m_saveOnPageChange) {
            m_currentPage->apply();
        }
    }
    if (row != -1) {
        m_currentPage = m_model->pages().at(row);
    } else {
        m_currentPage = nullptr;
    }
    if (m_currentPage) {
        m_pageStack->setCurrentIndex(m_currentPage->stackIndex);
        m_header->setText(m_currentPage->displayName());
        m_currentPage->opened();
    } else {
        m_pageStack->setCurrentIndex(0);
        m_header->setText(QString());
    }
    updateFooter();
}

void PageContainer::help()
{
    if (m_currentPage) {
        QString pageId = m_currentPage->helpPage();
        if (pageId.isEmpty()) {
            return;
        }
        DesktopServices::openUrl(QUrl(BuildConfig.HELP_URL.arg(pageId)));
    }
}

void PageContainer::currentChanged(const QModelIndex& current)
{
    int selectedIndex = current.isValid() ? m_proxyModel->mapToSource(current).row() : -1;

    Q_ASSERT(selectedIndex < m_model->pages().size() && selectedIndex >= 0);

    auto* selected = m_model->pages().at(selectedIndex);
    auto* previous = m_currentPage;

    emit selectedPageChanged(previous, selected);

    showPage(selectedIndex);
}

bool PageContainer::prepareToClose()
{
    if (!m_saveOnPageChange && !saveAll()) {
        return false;
    }
    if (m_currentPage) {
        if (m_saveOnPageChange) {
            // NOTE: we only need to save the current page if we're saving on page change
            m_currentPage->apply();
        }
        m_currentPage->closed();
    }
    return true;
}

bool PageContainer::saveAll()
{
    for (auto* page : m_model->pages()) {
        if (!page->apply()) {
            return false;
        }
    }
    return true;
}

void PageContainer::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QWidget::changeEvent(event);
}
