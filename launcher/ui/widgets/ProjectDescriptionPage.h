#pragma once

#include <QList>
#include <QPair>
#include <QTextBrowser>

#include "QObjectPtr.h"

QT_BEGIN_NAMESPACE
class VariableSizedImageObject;
QT_END_NAMESPACE
class LinkButtons;

/** This subclasses QTextBrowser to provide additional capabilities
 *  to it, like allowing for images to be shown.
 */
class ProjectDescriptionPage final : public QTextBrowser {
    Q_OBJECT

   public:
    ProjectDescriptionPage(QWidget* parent = nullptr);

    void setMetaEntry(QString entry);

    /// Shown as buttons above the text
    void setLinks(const QList<QPair<QString, QString>>& links);
    void clear();

   public slots:
    /** Flushes the current processing happening in the page.
     *
     *  Should be called when changing the page's content entirely, to
     *  prevent old tasks from changing the new content.
     */
    void flush();

   protected:
    void resizeEvent(QResizeEvent* event) override;

   private:
    void placeLinks();

    LinkButtons* m_links;
    shared_qobject_ptr<VariableSizedImageObject> m_image_text_object;
};
