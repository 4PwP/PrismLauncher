// SPDX-License-Identifier: GPL-3.0-only

#include "FoldingGroupBox.h"

#include <QEvent>
#include <QGroupBox>
#include <QLabel>
#include <QStyle>
#include <QVariantAnimation>

#include "ui/themes/Graphite.h"

namespace {
constexpr auto s_foldingProperty = "folding";

int foldedHeight(const QGroupBox* group)
{
    // Just the title, see the space for it in the stylesheet
    return qMax(38, group->fontMetrics().height() + 20);
}

/// There isn't enough space for the contents of folded groups, so they would show up on top of each other
void setContentsVisible(QGroupBox* group, bool visible)
{
    constexpr auto hiddenProperty = "hiddenByFolding";
    for (auto* child : group->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        if (child->objectName() == QLatin1StringView("groupSummary")) {
            continue;
        }
        if (visible && child->property(hiddenProperty).toBool()) {
            child->setProperty(hiddenProperty, false);
            child->show();
        } else if (!visible && !child->isHidden()) {
            child->setProperty(hiddenProperty, true);
            child->hide();
        }
    }
}

void setFolded(QGroupBox* group, bool folded, bool animated)
{
    if (!folded) {
        setContentsVisible(group, true);
    }
    if (auto* previous = group->findChild<QVariantAnimation*>(QStringLiteral("foldAnimation"), Qt::FindDirectChildrenOnly)) {
        delete previous;
    }
    const int target = folded ? foldedHeight(group) : QWIDGETSIZE_MAX;
    const int duration = group->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, group);
    if (!animated || duration <= 0 || !group->isVisible()) {
        group->setMaximumHeight(target);
        if (folded) {
            setContentsVisible(group, false);
        }
        return;
    }

    auto* animation = new QVariantAnimation(group);
    animation->setObjectName(QStringLiteral("foldAnimation"));
    animation->setDuration(180);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    animation->setStartValue(group->height());
    animation->setEndValue(folded ? target : qMax(target == QWIDGETSIZE_MAX ? 0 : target, group->sizeHint().height()));
    QObject::connect(animation, &QVariantAnimation::valueChanged, group,
                     [group](const QVariant& value) { group->setMaximumHeight(value.toInt()); });
    QObject::connect(animation, &QVariantAnimation::finished, group, [group, target, folded] {
        group->setMaximumHeight(target);
        if (folded) {
            setContentsVisible(group, false);
        }
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

/// Shows what a group is about next to its title, so there is no need to open it to find out
class SummaryLabel : public QLabel {
   public:
    explicit SummaryLabel(QGroupBox* group) : QLabel(group), m_group(group)
    {
        setObjectName(QStringLiteral("groupSummary"));
        setTextFormat(Qt::PlainText);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        group->installEventFilter(this);
        place();
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        switch (event->type()) {
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::StyleChange:
            case QEvent::DynamicPropertyChange:
                place();
                break;
            default:
                break;
        }
        return QLabel::eventFilter(watched, event);
    }

   private:
    void place()
    {
        QFont titleFont = m_group->font();
        titleFont.setWeight(QFont::DemiBold);
        // Switch, title and some space on both sides
        const int left = (m_group->isCheckable() ? 60 : 16) + QFontMetrics(titleFont).horizontalAdvance(m_group->title()) + 24;
        const int width = m_group->width() - left - 14;
        const QString summary = m_group->property("summary").toString();
        setVisible(width > 60);
        setText(fontMetrics().elidedText(summary, Qt::ElideRight, qMax(0, width)));
        setGeometry(left, 1, qMax(0, width), foldedHeight(m_group) - 2);
    }

    QGroupBox* m_group;
};
}  // namespace

void foldUncheckedGroups(QWidget* root)
{
    for (auto* group : root->findChildren<QGroupBox*>()) {
        if (Graphite::active() != nullptr && group->property("summary").isValid() && group->findChild<QLabel*>(QStringLiteral("groupSummary"), Qt::FindDirectChildrenOnly) == nullptr) {
            new SummaryLabel(group);
        }
        if (!group->isCheckable() || group->property(s_foldingProperty).toBool()) {
            continue;
        }
        group->setProperty(s_foldingProperty, true);
        QObject::connect(group, &QGroupBox::toggled, group, [group](bool checked) { setFolded(group, !checked, true); });
        setFolded(group, !group->isChecked(), false);
    }
}
