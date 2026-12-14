// SPDX-License-Identifier: GPL-3.0-only

#include "AccountTextures.h"

#include <QFileInfo>
#include <QPointer>

#include "Application.h"
#include "FileSystem.h"
#include "net/NetJob.h"
#include "settings/SettingsObject.h"

namespace AccountTextures {

QImage skin(const MinecraftAccount& account)
{
    return QImage::fromData(const_cast<MinecraftAccount&>(account).accountData()->minecraftProfile.skin.data, "PNG");
}

bool isSlim(const MinecraftAccount& account)
{
    return const_cast<MinecraftAccount&>(account).accountData()->minecraftProfile.skin.variant.compare("SLIM", Qt::CaseInsensitive) == 0;
}

void withCape(const MinecraftAccount& account, QObject* context, const std::function<void(const QImage&)>& receiver)
{
    const auto& profile = const_cast<MinecraftAccount&>(account).accountData()->minecraftProfile;
    const auto cape = profile.capes.value(profile.currentCape);
    if (profile.currentCape.isEmpty() || cape.id.isEmpty()) {
        receiver({});
        return;
    }
    if (const auto image = QImage::fromData(cape.data, "PNG"); !image.isNull()) {
        receiver(image);
        return;
    }

    // Shared with the dialog to manage skins
    const QString path = FS::PathCombine(APPLICATION->settings()->get("SkinsDir").toString(), "capes", cape.id + ".png");
    if (const QImage image(path); !image.isNull()) {
        receiver(image);
        return;
    }
    receiver({});
    if (cape.url.isEmpty()) {
        return;
    }

    auto* job = new NetJob(QObject::tr("Download cape"), APPLICATION->network());
    job->addNetAction(Net::Request::makeFile(cape.url, path));
    QObject::connect(job, &Task::succeeded, context, [receiver, path] { receiver(QImage(path)); });
    QObject::connect(job, &Task::finished, job, &QObject::deleteLater);
    job->start();
}

}  // namespace AccountTextures
