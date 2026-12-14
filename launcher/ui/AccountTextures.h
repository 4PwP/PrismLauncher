// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QImage>
#include <functional>

#include "minecraft/auth/MinecraftAccount.h"

namespace AccountTextures {

/// @return the skin of the account, or a null image if it isn't known
QImage skin(const MinecraftAccount& account);
bool isSlim(const MinecraftAccount& account);

/// Passes the cape that the account currently wears to @p receiver, or a null image if there is none.
/// That happens right away if possible, and once it has been downloaded otherwise, unless @p context is gone by then.
void withCape(const MinecraftAccount& account, QObject* context, const std::function<void(const QImage&)>& receiver);

}  // namespace AccountTextures
