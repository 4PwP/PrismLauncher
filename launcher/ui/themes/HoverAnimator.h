// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QHash>
#include <QObject>

class QAbstractButton;
class QPaintEvent;
class QVariantAnimation;

/// Fades in the highlight of buttons below the cursor, which stylesheets can only switch on and off
class HoverAnimator : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;

    void attach(QAbstractButton* button);
    void detach(QAbstractButton* button);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void animate(QAbstractButton* button, qreal target);
    void paint(QAbstractButton* button, QPaintEvent* event);

    struct State {
        qreal progress = 0;
        QVariantAnimation* animation = nullptr;
    };
    QHash<QObject*, State> m_states;
    QObject* m_painting = nullptr;
};
