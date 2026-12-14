/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once
#include <QDialog>
#include <QHash>
#include <QImage>
#include <QItemSelection>
#include <QLineEdit>
#include <QSortFilterProxyModel>

class BaseInstance;
class QLabel;
class QStandardItemModel;

namespace Ui {
class IconPickerDialog;
}

class IconPickerDialog : public QDialog {
    Q_OBJECT

   public:
    /// @param instance if set, the icons of its installed mods can be picked as well
    explicit IconPickerDialog(QWidget* parent = nullptr, BaseInstance* instance = nullptr);
    ~IconPickerDialog();
    int execWithSelection(QString selection);
    QString selectedIconKey;

    enum IconPickerCategory {
        Any,
        BuiltIn,
        Modpacks,
        Custom,
        InstalledMods,
    };
    Q_ENUM(IconPickerCategory)

   protected:
    void accept() override;
    bool eventFilter(QObject*, QEvent*) override;

   private:
    Ui::IconPickerDialog* ui;
    QPushButton* buttonRemove;
    QLineEdit* searchBar;
    QSortFilterProxyModel* proxyModel;

    void showModel(QSortFilterProxyModel* model);
    void loadModIcons();
    void updatePlaceholder();

    BaseInstance* m_instance;
    QLabel* m_placeholder;
    QStandardItemModel* m_modModel = nullptr;
    QSortFilterProxyModel* m_modProxyModel = nullptr;
    bool m_loadingMods = false;
    /// Icons of the installed mods by the key they get when they are picked
    QHash<QString, QImage> m_modIcons;

   private slots:
    void selectionChanged(QItemSelection, QItemSelection);
    void activated(QModelIndex);
    void delayed_scroll(QModelIndex);
    void addNewIcon();
    void removeSelectedIcon();
    void openFolder();
    void filterIcons(const QString& text);
    void filterIconsByCategory(IconPickerCategory);
};
