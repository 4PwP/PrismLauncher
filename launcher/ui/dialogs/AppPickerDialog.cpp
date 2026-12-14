// SPDX-License-Identifier: GPL-3.0-only

#include "AppPickerDialog.h"

#include <QCollator>
#include <QDialogButtonBox>
#include <QDirListing>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSet>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>

#include "Commandline.h"

namespace {
constexpr int s_commandRole = Qt::UserRole;

struct DesktopEntry {
    QString name;
    QString command;
    QString icon;
    bool preferred = false;
};

/// What can be started with a file, without the placeholders for it
QString cleanCommand(const QString& exec)
{
    QStringList result;
    for (const auto& argument : Commandline::splitArgs(exec)) {
        // Placeholders, and the markers Flatpak puts around them
        if ((argument.size() == 2 && argument.startsWith('%') && argument != "%%") || argument.startsWith("@@")) {
            continue;
        }
        result.append(Commandline::quoteForSplitCommand(QString(argument).replace("%%", "%")));
    }
    // Nothing is marked for forwarding without those
    result.removeAll("--file-forwarding");
    return result.join(' ');
}

std::optional<DesktopEntry> readDesktopEntry(const QString& path, const QString& mimeType)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    const QString locale = QLocale().name();
    const QStringList nameKeys{ "Name", "Name[" + locale.section('_', 0, 0) + "]", "Name[" + locale + "]" };

    DesktopEntry entry;
    qsizetype nameRank = -1;
    bool inEntry = false;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith('[')) {
            inEntry = line == "[Desktop Entry]";
            continue;
        }
        const auto separator = line.indexOf('=');
        if (!inEntry || separator < 0) {
            continue;
        }
        const QString key = line.left(separator).trimmed();
        const QString value = line.mid(separator + 1).trimmed();
        if (const auto rank = nameKeys.indexOf(key); rank > nameRank) {
            nameRank = rank;
            entry.name = value;
        } else if (key == "Exec") {
            entry.command = cleanCommand(value);
        } else if (key == "Icon") {
            entry.icon = value;
        } else if (key == "MimeType") {
            entry.preferred = !mimeType.isEmpty() && value.split(';').contains(mimeType);
        } else if ((key == "NoDisplay" || key == "Hidden" || key == "Terminal") && value == "true") {
            // Those for the terminal would run without being visible
            return {};
        } else if (key == "Type" && value != "Application") {
            return {};
        }
    }
    if (entry.name.isEmpty() || entry.command.isEmpty()) {
        return {};
    }
    return entry;
}
}  // namespace

std::optional<AppPickerDialog::App> AppPickerDialog::pick(QWidget* parent,
                                                          const QString& title,
                                                          const QString& mimeType,
                                                          const QString& search)
{
    AppPickerDialog dialog(parent, title, mimeType, search);
    if (dialog.exec() != QDialog::Accepted) {
        return {};
    }
    return dialog.m_result;
}

AppPickerDialog::AppPickerDialog(QWidget* parent, const QString& title, const QString& mimeType, const QString& search)
    : QDialog(parent), m_search(new QLineEdit(this)), m_list(new QListWidget(this))
{
    setWindowTitle(title);
    setWindowModality(Qt::WindowModal);
    resize(440, 480);

    m_search->setPlaceholderText(tr("Search applications"));
    m_search->setClearButtonEnabled(true);
    m_list->setIconSize({ 28, 28 });
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setUniformItemSizes(true);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_choose = buttons->addButton(tr("Choose"), QDialogButtonBox::AcceptRole);
    m_choose->setDefault(true);
    auto* browseButton = buttons->addButton(tr("Other..."), QDialogButtonBox::ResetRole);
    browseButton->setToolTip(tr("Pick a program that isn't listed here"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 8, 14, 14);
    layout->setSpacing(10);
    layout->addWidget(m_search);
    layout->addWidget(m_list, 1);
    layout->addWidget(buttons);

    addApps(mimeType);

    const auto choose = [this] {
        const auto* item = m_list->currentItem();
        if (item != nullptr && !item->isHidden()) {
            m_result = App{ .name = item->text(), .command = item->data(s_commandRole).toString() };
            accept();
        }
    };
    connect(buttons, &QDialogButtonBox::accepted, this, choose);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_list, &QListWidget::itemActivated, this, choose);
    connect(browseButton, &QPushButton::clicked, this, &AppPickerDialog::browse);
    connect(m_search, &QLineEdit::textChanged, this, &AppPickerDialog::filter);

    m_search->setText(search);
    filter(search);
    m_search->setFocus();
}

void AppPickerDialog::addApps(const QString& mimeType)
{
    QList<DesktopEntry> entries;
    // The first folder that has an entry wins, as it overrides the others
    QSet<QString> seen;
    using Flag = QDirListing::IteratorFlag;
    for (const auto& folder : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        for (const auto& file : QDirListing(folder, { "*.desktop" }, Flag::FilesOnly | Flag::Recursive | Flag::FollowDirSymlinks)) {
            const QString id = file.filePath().mid(folder.size() + 1).replace('/', '-');
            if (seen.contains(id)) {
                continue;
            }
            seen.insert(id);
            if (auto entry = readDesktopEntry(file.filePath(), mimeType)) {
                entries.append(*entry);
            }
        }
    }

    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::ranges::stable_sort(entries, [&collator](const DesktopEntry& a, const DesktopEntry& b) {
        return a.preferred != b.preferred ? a.preferred : collator.compare(a.name, b.name) < 0;
    });

    QIcon fallback = QIcon::fromTheme("application-x-executable");
    if (fallback.isNull()) {
        // Keeps the names aligned
        QPixmap empty(m_list->iconSize());
        empty.fill(Qt::transparent);
        fallback = QIcon(empty);
    }
    for (const auto& entry : entries) {
        QIcon icon = QFileInfo(entry.icon).isAbsolute() ? QIcon(entry.icon) : QIcon::fromTheme(entry.icon);
        if (icon.isNull()) {
            // The theme of the launcher doesn't cover other applications
            for (const auto* pattern : { "icons/hicolor/scalable/apps/%1.svg", "icons/hicolor/48x48/apps/%1.png",
                                         "icons/hicolor/128x128/apps/%1.png", "icons/hicolor/256x256/apps/%1.png", "pixmaps/%1.png",
                                         "pixmaps/%1.svg" }) {
                const QString path = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QString(pattern).arg(entry.icon));
                if (!entry.icon.isEmpty() && !path.isEmpty()) {
                    icon = QIcon(path);
                    break;
                }
            }
        }
        auto* item = new QListWidgetItem(icon.isNull() ? fallback : icon, entry.name, m_list);
        item->setData(s_commandRole, entry.command);
        item->setToolTip(entry.command);
        item->setSizeHint({ 0, 42 });
    }
}

void AppPickerDialog::filter(const QString& text)
{
    QListWidgetItem* first = nullptr;
    for (int i = 0; i < m_list->count(); ++i) {
        auto* item = m_list->item(i);
        const bool matches = item->text().contains(text.trimmed(), Qt::CaseInsensitive);
        item->setHidden(!matches);
        if (matches && first == nullptr) {
            first = item;
        }
    }
    m_list->setCurrentItem(first);
    m_choose->setEnabled(first != nullptr);
}

void AppPickerDialog::browse()
{
#ifdef Q_OS_WIN
    const QString types = tr("Executables (*.exe *.bat);;All Files (*)");
#else
    const QString types = tr("All Files (*)");
#endif
    const QString path = QFileDialog::getOpenFileName(this, windowTitle(), {}, types);
    if (path.isEmpty()) {
        return;
    }
    const QFileInfo info(path);
    if (!info.isExecutable()) {
        QMessageBox::warning(this, tr("Invalid program"), tr("The selected file is not executable."));
        return;
    }
    m_result = App{ .name = info.baseName(), .command = Commandline::quoteForSplitCommand(path) };
    accept();
}
