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

#include <QDirIterator>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <QtConcurrentMap>

#include "Application.h"

#include "IconPickerDialog.h"
#include "ui_IconPickerDialog.h"

#include <DesktopServices.h>
#include "FileSystem.h"
#include "icons/IconList.h"
#include "icons/IconUtils.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/tasks/LocalModParseTask.h"

namespace {
class DecorSizeDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        // HACK: qt ignores the iconSize property and only uses it as a maximum icon size
        option->decorationSize = { 48, 48 };
    }
};

class IconProxyModel : public QSortFilterProxyModel {
   public:
    explicit IconProxyModel(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {}

    QVariant data(const QModelIndex& proxyIndex, int role) const override
    {
        switch (role) {
            case Qt::SizeHintRole:
                return QSize(100, 48 + 30);
            case Qt::ToolTipRole:
                return QSortFilterProxyModel::data(proxyIndex, Qt::DisplayRole);
            default:
                return QSortFilterProxyModel::data(proxyIndex, role);
        }
    }

    void setCategory(IconPickerDialog::IconPickerCategory category)
    {
        if (m_category == category)
            return;
        m_category = category;
        invalidateFilter();
    }

   protected:
    bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const override
    {
        if (!QSortFilterProxyModel::filterAcceptsRow(source_row, source_parent))
            return false;

        if (m_category == IconPickerDialog::Any)
            return true;

        auto model = static_cast<IconList*>(sourceModel());
        QModelIndex index = model->index(source_row, 0, source_parent);
        QString key = model->data(index, Qt::UserRole).toString();
        const MMCIcon* icon = model->icon(key);

        if (!icon)
            return false;

        bool isModpack = false;
        bool isBuiltin = icon->isBuiltIn();

        if (!isBuiltin) {
            const QString& name = icon->name();
            if (name.startsWith("curseforge_", Qt::CaseInsensitive) || name.startsWith("modrinth_", Qt::CaseInsensitive) ||
                name.startsWith("ftb_", Qt::CaseInsensitive) || name.startsWith("technic_", Qt::CaseInsensitive) ||
                name.startsWith("atl_", Qt::CaseInsensitive)) {
                isModpack = true;
            }
        }

        switch (m_category) {
            case IconPickerDialog::BuiltIn:
                return isBuiltin;
            case IconPickerDialog::Modpacks:
                return isModpack;
            case IconPickerDialog::Custom:
                return !isBuiltin && !isModpack;
            default:
                return true;
        }
    }

    bool lessThan(const QModelIndex& sourceLeft, const QModelIndex& sourceRight) const override
    {
        const auto keyLeft = sourceModel()->data(sourceLeft, Qt::UserRole).toString();
        const auto keyRight = sourceModel()->data(sourceRight, Qt::UserRole).toString();
        const bool leftIsSubdir = keyLeft.contains(QDir::separator());
        const bool rightIsSubdir = keyRight.contains(QDir::separator());

        if (leftIsSubdir != rightIsSubdir) {
            return !leftIsSubdir;  // root-level icons come first
        }
        return keyLeft.localeAwareCompare(keyRight) < 0;
    }

   private:
    IconPickerDialog::IconPickerCategory m_category = IconPickerDialog::Any;
};

struct ModIcon {
    QString key;
    QString name;
    QImage image;
};

/// Runs outside of the main thread
ModIcon readModIcon(const QString& path)
{
    Mod mod{ QFileInfo(path) };
    if (!ModUtils::process(mod) || mod.iconPath().isEmpty()) {
        return {};
    }
    QImage image = ModUtils::loadIconFile(mod.type(), path, mod.iconPath()).toImage();
    if (image.isNull()) {
        return {};
    }

    constexpr int minSize = 128;
    constexpr int maxSize = 256;
    const int size = std::max(image.width(), image.height());
    if (size < minSize) {
        // Icons are never drawn larger than they are, and most small ones are pixel art
        const int factor = (minSize + size - 1) / size;
        image = image.scaled(image.size() * factor, Qt::KeepAspectRatio, Qt::FastTransformation);
    } else if (size > maxSize) {
        image = image.scaled(maxSize, maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const QString modId = mod.details().mod_id;
    const QString id = modId.isEmpty() ? QFileInfo(path).completeBaseName() : modId;
    // The prefix keeps mods from replacing built-in icons with the same name
    return { "mod_" + FS::RemoveInvalidFilenameChars(id, '-'), mod.name(), image };
}
}  // namespace

IconPickerDialog::IconPickerDialog(QWidget* parent, BaseInstance* instance)
    : QDialog(parent), ui(new Ui::IconPickerDialog), m_instance(instance)
{
    ui->setupUi(this);
    setWindowModality(Qt::WindowModal);

    static const QString context_text[] = {
        tr("All"), tr("Built-in"), tr("Modpacks"), tr("Custom"),
    };
    static const IconPickerCategory context_id[] = {
        Any, BuiltIn, Modpacks, Custom,
    };
    const int cnt = sizeof(context_text) / sizeof(context_text[0]);
    for (int i = 0; i < cnt; ++i) {
        ui->contextCombo->addItem(context_text[i], context_id[i]);
        if (i == 0) {
            ui->contextCombo->insertSeparator(i + 1);
        }
    }

    if (dynamic_cast<MinecraftInstance*>(m_instance) != nullptr) {
        ui->contextCombo->addItem(tr("Installed Mods"), InstalledMods);
    }

    m_placeholder = new QLabel(ui->iconView->viewport());
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    m_placeholder->setEnabled(false);
    m_placeholder->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_placeholder->hide();
    auto* placeholderLayout = new QVBoxLayout(ui->iconView->viewport());
    placeholderLayout->addWidget(m_placeholder);

    proxyModel = new IconProxyModel(this);
    proxyModel->setSourceModel(APPLICATION->icons());
    proxyModel->setDynamicSortFilter(true);
    proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxyModel->sort(0);
    ui->iconView->setModel(proxyModel);

    auto contentsWidget = ui->iconView;
    contentsWidget->viewport()->setAcceptDrops(true);
    contentsWidget->installEventFilter(this);
    contentsWidget->setItemDelegate(new DecorSizeDelegate(this));
    contentsWidget->setModel(proxyModel);

    // NOTE: ResetRole forces the button to be on the left, while the OK/Cancel ones are on the right. We win.
    auto buttonAdd = ui->buttonBox->addButton(tr("Add Icon"), QDialogButtonBox::ResetRole);
    buttonRemove = ui->buttonBox->addButton(tr("Remove Icon"), QDialogButtonBox::ResetRole);

    ui->buttonBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    ui->buttonBox->button(QDialogButtonBox::Ok)->setText(tr("OK"));

    connect(buttonAdd, &QPushButton::clicked, this, &IconPickerDialog::addNewIcon);
    connect(buttonRemove, &QPushButton::clicked, this, &IconPickerDialog::removeSelectedIcon);

    connect(contentsWidget, &QAbstractItemView::doubleClicked, this, &IconPickerDialog::activated);

    connect(contentsWidget->selectionModel(), &QItemSelectionModel::selectionChanged, this, &IconPickerDialog::selectionChanged);

    auto buttonFolder = ui->buttonBox->addButton(tr("Open Folder"), QDialogButtonBox::ResetRole);
    connect(buttonFolder, &QPushButton::clicked, this, &IconPickerDialog::openFolder);
    connect(ui->searchLine, &QLineEdit::textChanged, this, &IconPickerDialog::filterIcons);
    connect(ui->contextCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        IconPickerCategory category = static_cast<IconPickerCategory>(ui->contextCombo->itemData(index).toInt());
        filterIconsByCategory(category);
    });
}

bool IconPickerDialog::eventFilter(QObject* obj, QEvent* evt)
{
    if (obj != ui->iconView)
        return QDialog::eventFilter(obj, evt);
    if (evt->type() != QEvent::KeyPress) {
        return QDialog::eventFilter(obj, evt);
    }
    QKeyEvent* keyEvent = static_cast<QKeyEvent*>(evt);
    switch (keyEvent->key()) {
        case Qt::Key_Delete:
            removeSelectedIcon();
            return true;
        case Qt::Key_Plus:
            addNewIcon();
            return true;
        default:
            break;
    }
    return QDialog::eventFilter(obj, evt);
}

void IconPickerDialog::addNewIcon()
{
    //: The title of the select icons open file dialog
    QString selectIcons = tr("Select Icons");
    // The type of icon files
    auto filter = IconUtils::getIconFilter();
    QStringList fileNames = QFileDialog::getOpenFileNames(this, selectIcons, QString(), tr("Icons %1").arg(filter));
    auto* list = APPLICATION->icons();
    list->installIcons(fileNames);
    if (fileNames.isEmpty()) {
        return;
    }
    if (ui->iconView->model() != proxyModel) {
        ui->contextCombo->setCurrentIndex(0);
    }

    auto key = QFileInfo(fileNames.first()).completeBaseName();
    connect(
        list, &IconList::iconUpdated, this,
        [this, list, key] { ui->iconView->setCurrentIndex(proxyModel->mapFromSource(list->index(list->getIconIndex(key)))); },
        static_cast<Qt::ConnectionType>(Qt::QueuedConnection | Qt::SingleShotConnection));
}

void IconPickerDialog::removeSelectedIcon()
{
    // The icons of installed mods belong to the mods
    if (ui->iconView->model() != proxyModel) {
        return;
    }
    if (APPLICATION->icons()->trashIcon(selectedIconKey))
        return;

    APPLICATION->icons()->deleteIcon(selectedIconKey);
}

void IconPickerDialog::activated(QModelIndex index)
{
    selectedIconKey = index.data(Qt::UserRole).toString();
    accept();
}

void IconPickerDialog::selectionChanged(QItemSelection selected, QItemSelection deselected)
{
    if (selected.empty())
        return;

    QString key = selected.first().indexes().first().data(Qt::UserRole).toString();
    if (!key.isEmpty()) {
        selectedIconKey = key;
    }
    buttonRemove->setEnabled(ui->iconView->model() == proxyModel && APPLICATION->icons()->iconFileExists(selectedIconKey));
}

int IconPickerDialog::execWithSelection(QString selection)
{
    auto list = APPLICATION->icons();
    auto contentsWidget = ui->iconView;
    selectedIconKey = selection;

    int index_nr = list->getIconIndex(selection);
    auto model_index = proxyModel->mapFromSource(list->index(index_nr));
    contentsWidget->selectionModel()->select(model_index, QItemSelectionModel::Current | QItemSelectionModel::Select);

    QMetaObject::invokeMethod(this, "delayed_scroll", Qt::QueuedConnection, Q_ARG(QModelIndex, model_index));
    return QDialog::exec();
}

void IconPickerDialog::delayed_scroll(QModelIndex model_index)
{
    auto contentsWidget = ui->iconView;
    contentsWidget->scrollTo(model_index);
}

IconPickerDialog::~IconPickerDialog()
{
    delete ui;
}

void IconPickerDialog::openFolder()
{
    DesktopServices::openPath(APPLICATION->icons()->iconDirectory(selectedIconKey), true);
}

void IconPickerDialog::filterIcons(const QString& query)
{
    proxyModel->setFilterFixedString(query);
    if (m_modProxyModel != nullptr) {
        m_modProxyModel->setFilterFixedString(query);
        updatePlaceholder();
    }
}

void IconPickerDialog::filterIconsByCategory(IconPickerCategory category)
{
    if (category == InstalledMods) {
        if (m_modModel == nullptr) {
            loadModIcons();
        }
        showModel(m_modProxyModel);
    } else {
        static_cast<IconProxyModel*>(proxyModel)->setCategory(category);
        showModel(proxyModel);
    }
    updatePlaceholder();
}

void IconPickerDialog::showModel(QSortFilterProxyModel* model)
{
    auto* view = ui->iconView;
    if (view->model() == model) {
        return;
    }
    auto* oldSelection = view->selectionModel();
    view->setModel(model);
    delete oldSelection;
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this, &IconPickerDialog::selectionChanged);

    // Files can only be dropped into the list of the launcher's own icons
    view->setDragDropMode(model == proxyModel ? QAbstractItemView::DragDrop : QAbstractItemView::NoDragDrop);
    buttonRemove->setEnabled(model == proxyModel && APPLICATION->icons()->iconFileExists(selectedIconKey));
}

void IconPickerDialog::loadModIcons()
{
    m_modModel = new QStandardItemModel(this);
    m_modProxyModel = new IconProxyModel(this);
    m_modProxyModel->setSourceModel(m_modModel);
    m_modProxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_modProxyModel->setFilterFixedString(ui->searchLine->text());
    m_modProxyModel->sort(0);

    auto* instance = dynamic_cast<MinecraftInstance*>(m_instance);
    QStringList files;
    for (const auto& folder : { instance->modsRoot(), instance->coreModsDir() }) {
        QDirIterator it(folder, { "*.jar", "*.zip", "*.jar.disabled", "*.zip.disabled" }, QDir::Files);
        while (it.hasNext()) {
            files.append(it.next());
        }
    }
    if (files.isEmpty()) {
        return;
    }

    m_loadingMods = true;
    auto* watcher = new QFutureWatcher<ModIcon>(this);
    connect(watcher, &QFutureWatcherBase::resultReadyAt, this, [this, watcher](int index) {
        const ModIcon icon = watcher->resultAt(index);
        if (icon.image.isNull() || m_modIcons.contains(icon.key)) {
            return;
        }
        m_modIcons.insert(icon.key, icon.image);
        auto* item = new QStandardItem(QIcon(QPixmap::fromImage(icon.image)), icon.name);
        item->setData(icon.key, Qt::UserRole);
        item->setEditable(false);
        m_modModel->appendRow(item);
        updatePlaceholder();
    });
    connect(watcher, &QFutureWatcherBase::finished, this, [this] {
        m_loadingMods = false;
        updatePlaceholder();
    });
    // Don't keep reading mods when the dialog has been closed
    connect(this, &QDialog::finished, watcher, &QFutureWatcherBase::cancel);
    watcher->setFuture(QtConcurrent::mapped(files, readModIcon));
}

void IconPickerDialog::updatePlaceholder()
{
    const bool visible = ui->iconView->model() == m_modProxyModel && m_modProxyModel != nullptr && m_modProxyModel->rowCount() == 0;
    if (visible) {
        if (m_loadingMods) {
            m_placeholder->setText(tr("Loading..."));
        } else if (m_modIcons.isEmpty()) {
            m_placeholder->setText(tr("There are no mods with an icon in this instance."));
        } else {
            m_placeholder->setText(tr("No mods match your search."));
        }
    }
    m_placeholder->setVisible(visible);
}

void IconPickerDialog::accept()
{
    // Keep a copy of the icon, so that it stays when the mod is updated or removed
    if (const auto it = m_modIcons.constFind(selectedIconKey); it != m_modIcons.constEnd()) {
        auto* icons = APPLICATION->icons();
        const QString path = QDir(icons->getDirectory()).absoluteFilePath(selectedIconKey + ".png");
        if (!FS::ensureFilePathExists(path) || !it->save(path, "PNG") ||
            !icons->addIcon(selectedIconKey, selectedIconKey, path, IconType::FileBased)) {
            QMessageBox::warning(this, tr("Error"), tr("The icon could not be saved to %1.").arg(path));
            return;
        }
    }
    QDialog::accept();
}
