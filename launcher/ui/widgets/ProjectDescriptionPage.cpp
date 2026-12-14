#include "ProjectDescriptionPage.h"

#include "LinkButtons.h"
#include "VariableSizedImageObject.h"

#include <QDebug>

ProjectDescriptionPage::ProjectDescriptionPage(QWidget* parent) : QTextBrowser(parent), m_links(new LinkButtons(this)), m_image_text_object(new VariableSizedImageObject)
{
    m_image_text_object->setParent(this);
    document()->documentLayout()->registerHandler(QTextFormat::ImageObject, m_image_text_object.get());
}

void ProjectDescriptionPage::setMetaEntry(QString entry)
{
    if (m_image_text_object)
        m_image_text_object->setMetaEntry(entry);
}

void ProjectDescriptionPage::setLinks(const QList<QPair<QString, QString>>& links)
{
    m_links->setLinks(links);
    placeLinks();
}

void ProjectDescriptionPage::clear()
{
    setLinks({});
    QTextBrowser::clear();
}

void ProjectDescriptionPage::resizeEvent(QResizeEvent* event)
{
    QTextBrowser::resizeEvent(event);
    placeLinks();
}

void ProjectDescriptionPage::placeLinks()
{
    constexpr int margin = 10;
    const int height = m_links->isHidden() ? 0 : m_links->sizeHint().height();
    const int space = height > 0 ? height + (2 * margin) : 0;
    if (viewportMargins().top() != space) {
        setViewportMargins(0, space, 0, 0);
    }
    m_links->setGeometry(margin, margin, width() - (2 * margin), height);
}

void ProjectDescriptionPage::flush()
{
    if (m_image_text_object)
        m_image_text_object->flush();
}
