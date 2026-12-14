// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2024 Leia uwu <leia@tutamail.com>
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
 */

#include "PrintServers.h"
#include "QHostInfo"

PrintServers::PrintServers(LaunchTask* parent, const QStringList& servers) : LaunchStep(parent)
{
    m_servers = servers;
}

void PrintServers::executeTask()
{
    for (const QString& server : m_servers) {
        QHostInfo::lookupHost(server, this, &PrintServers::resolveServer);
    }
}

void PrintServers::resolveServer(const QHostInfo& host_info)
{
    QString server = host_info.hostName();
    const auto found = host_info.addresses();
    QString addresses = server + ": " + (found.isEmpty() ? QStringLiteral("not found") : found.first().toString());
    if (found.size() > 1) {
        addresses += QString(" and %1 more").arg(found.size() - 1);
    }

    m_server_to_address.insert(server, addresses);

    // print server info in order once all servers are resolved
    if (m_server_to_address.size() >= m_servers.size()) {
        QString text = "Servers:";
        for (const QString& serv : m_servers) {
            text += "\n  " + m_server_to_address.value(serv);
        }
        emit logLine(text + "\n", MessageLevel::Launcher);
        emitSucceeded();
    }
}

bool PrintServers::canAbort() const
{
    return true;
}
