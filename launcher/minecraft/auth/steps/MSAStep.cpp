// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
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
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "MSAStep.h"

#include <QAbstractOAuth2>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QOAuthHttpServerReplyHandler>
#include <QOAuthOobReplyHandler>

#include "Application.h"
#include "BuildConfig.h"
#include "FileSystem.h"

#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

bool isSchemeHandlerRegistered()
{
#ifdef Q_OS_LINUX
    QProcess process;
    process.start("xdg-mime", { "query", "default", "x-scheme-handler/" + BuildConfig.LAUNCHER_APP_BINARY_NAME });
    process.waitForFinished();
    QString output = process.readAllStandardOutput().trimmed();

    return output.contains(APPLICATION->desktopFileName());

#elif defined(Q_OS_WIN)
    QString regPath = QString("HKEY_CURRENT_USER\\Software\\Classes\\%1").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
    QSettings settings(regPath, QSettings::NativeFormat);

    const QString registeredRunCommand = settings.value("shell/open/command/.").toString().replace("\\", "/");
    return registeredRunCommand.contains(QCoreApplication::applicationFilePath());
#endif
    return true;
}

class CustomOAuthOobReplyHandler : public QOAuthOobReplyHandler {
    Q_OBJECT

   public:
    explicit CustomOAuthOobReplyHandler(QObject* parent = nullptr) : QOAuthOobReplyHandler(parent)
    {
        connect(APPLICATION, &Application::oauthReplyRecieved, this, &QOAuthOobReplyHandler::callbackReceived);
    }
    ~CustomOAuthOobReplyHandler() override
    {
        disconnect(APPLICATION, &Application::oauthReplyRecieved, this, &QOAuthOobReplyHandler::callbackReceived);
    }
    QString callback() const override { return BuildConfig.LAUNCHER_APP_BINARY_NAME + "://oauth/microsoft"; }

   protected:
    void networkReplyFinished(QNetworkReply* reply) override
    {
        if (reply->error() != QNetworkReply::NoError) {
            qWarning() << "OAuth2 request failed:" << reply->readAll();
        }

        QOAuthOobReplyHandler::networkReplyFinished(reply);
    }
};

class LoggingOAuthHttpServerReplyHandler final : public QOAuthHttpServerReplyHandler {
    Q_OBJECT

   public:
    explicit LoggingOAuthHttpServerReplyHandler(QObject* parent = nullptr) : QOAuthHttpServerReplyHandler(parent) {}

   protected:
    void networkReplyFinished(QNetworkReply* reply) override
    {
        if (reply->error() != QNetworkReply::NoError) {
            qWarning() << "OAuth2 request failed:" << reply->readAll();
        }

        QOAuthHttpServerReplyHandler::networkReplyFinished(reply);
    }
};

namespace {
/// What the browser shows after signing in. Everything is part of the page, as nothing else gets served.
QString successPage()
{
    QString page = QStringLiteral(R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>@title@</title>
<style>
:root {
  color-scheme: light dark;
  --surface: #f8f9ff; --container: #eceef8; --on-surface: #191b23; --on-variant: #444756;
  --primary: #2b46d8; --primary-container: #dfe1ff; --on-primary-container: #07186e; --shape: #dfe1ff;
}
@media (prefers-color-scheme: dark) {
  :root {
    --surface: #111319; --container: #1d2027; --on-surface: #e2e2ec; --on-variant: #c5c6d6;
    --primary: #bac3ff; --primary-container: #2c3a8c; --on-primary-container: #dfe1ff; --shape: #1a2044;
  }
}
* { box-sizing: border-box; margin: 0; }
body {
  min-height: 100vh; display: grid; place-items: center; padding: 24px; overflow: hidden;
  background: var(--surface); color: var(--on-surface); font-family: "Google Sans", Roboto, "IBM Plex Sans", system-ui, sans-serif;
}
body::before, body::after { content: ""; position: fixed; z-index: -1; background: var(--shape); }
body::before { width: 46vmax; height: 46vmax; border-radius: 50%; top: -22vmax; right: -14vmax; }
body::after { width: 34vmax; height: 34vmax; border-radius: 9vmax; bottom: -18vmax; left: -10vmax; transform: rotate(24deg); }
main {
  width: 100%; max-width: 440px; padding: 40px 32px 32px; border-radius: 28px; background: var(--container); text-align: center;
  animation: enter .5s cubic-bezier(.05, .7, .1, 1) both;
}
.badge {
  width: 96px; height: 96px; margin: 0 auto 24px; display: grid; place-items: center; border-radius: 32px;
  background: var(--primary-container); color: var(--on-primary-container);
}
.badge path { stroke-dasharray: 30; animation: draw .45s .3s cubic-bezier(.2, 0, 0, 1) both; }
h1 { font-size: 28px; line-height: 36px; font-weight: 500; margin-bottom: 8px; }
p { font-size: 16px; line-height: 24px; color: var(--on-variant); }
.name { margin-top: 28px; font-size: 14px; line-height: 20px; font-weight: 500; color: var(--primary); }
@keyframes enter { from { opacity: 0; transform: translateY(24px) scale(.97); } }
@keyframes draw { from { stroke-dashoffset: 30; } to { stroke-dashoffset: 0; } }
@media (prefers-reduced-motion: reduce) { * { animation: none !important; } }
</style>
</head>
<body>
<main>
<div class="badge"><svg width="52" height="52" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4"
 stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path id="mark" d="M5 12.5l4.6 4.6L19.2 7.4"/></svg></div>
<h1 id="title">@title@</h1>
<p id="text">@text@</p>
<div class="name">@name@</div>
</main>
<script>
if (new URLSearchParams(location.search).has("error")) {
  document.title = document.getElementById("title").textContent = "@failed@";
  document.getElementById("text").textContent = "@retry@";
  document.getElementById("mark").setAttribute("d", "M6.5 6.5l11 11M17.5 6.5l-11 11");
}
history.replaceState(null, "", "/");
</script>
</body>
</html>
)HTML");
    // The code in the address isn't needed anymore, hence the script
    page.replace("@title@", MSAStep::tr("You're signed in").toHtmlEscaped());
    page.replace("@text@", MSAStep::tr("You can close this tab and go back to %1.").arg(BuildConfig.LAUNCHER_DISPLAYNAME).toHtmlEscaped());
    page.replace("@failed@", "Sign-in didn't work");
    page.replace("@retry@", QString("Go back to %1 to try again.").arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    page.replace("@name@", BuildConfig.LAUNCHER_DISPLAYNAME.toHtmlEscaped());
    return page;
}
}  // namespace

MSAStep::MSAStep(AccountData* data, bool silent) : AuthStep(data), m_silent(silent)
{
    m_clientId = APPLICATION->getMSAClientID();
    // Microsoft only redirects to addresses registered for the client ID, which doesn't include the scheme of every fork
    if (!BuildConfig.MSA_CUSTOM_SCHEME || QCoreApplication::applicationFilePath().startsWith("/tmp/.mount_") ||
        APPLICATION->isPortable() || !isSchemeHandlerRegistered()) {
        auto replyHandler = new LoggingOAuthHttpServerReplyHandler(this);
        replyHandler->setCallbackText(successPage());
        m_oauth2.setReplyHandler(replyHandler);
    } else {
        m_oauth2.setReplyHandler(new CustomOAuthOobReplyHandler(this));
    }
    m_oauth2.setAuthorizationUrl(QUrl("https://login.microsoftonline.com/consumers/oauth2/v2.0/authorize"));
    m_oauth2.setAccessTokenUrl(QUrl("https://login.microsoftonline.com/consumers/oauth2/v2.0/token"));
    m_oauth2.setScope("XboxLive.SignIn XboxLive.offline_access");
    m_oauth2.setClientIdentifier(m_clientId);
    m_oauth2.setNetworkAccessManager(APPLICATION->network());

    connect(&m_oauth2, &QOAuth2AuthorizationCodeFlow::granted, this, [this] {
        m_data->msaClientID = m_oauth2.clientIdentifier();
        m_data->msaToken.issueInstant = QDateTime::currentDateTimeUtc();
        m_data->msaToken.notAfter = m_oauth2.expirationAt();
        m_data->msaToken.extra = m_oauth2.extraTokens();
        m_data->msaToken.refresh_token = m_oauth2.refreshToken();
        m_data->msaToken.token = m_oauth2.token();
        emit finished(AccountTaskState::STATE_WORKING, tr("Got MSA token"));
    });
    connect(&m_oauth2, &QOAuth2AuthorizationCodeFlow::authorizeWithBrowser, this, &MSAStep::authorizeWithBrowser);
    connect(&m_oauth2, &QOAuth2AuthorizationCodeFlow::requestFailed, this, [this, silent](const QAbstractOAuth2::Error err) {
        auto state = AccountTaskState::STATE_FAILED_HARD;
        if (m_oauth2.status() == QAbstractOAuth::Status::Granted || silent) {
            if (err == QAbstractOAuth2::Error::NetworkError) {
                state = AccountTaskState::STATE_OFFLINE;
            } else {
                state = AccountTaskState::STATE_FAILED_SOFT;
            }
        }
        auto message = tr("Microsoft user authentication failed.");
        if (silent) {
            message = tr("Failed to refresh token.");
        }
        qWarning() << message;
        emit finished(state, message);
    });
    connect(&m_oauth2, &QOAuth2AuthorizationCodeFlow::error, this,
            [this](const QString& error, const QString& errorDescription, const QUrl& uri) {
                qWarning() << "Failed to login because" << error << errorDescription;
                emit finished(AccountTaskState::STATE_FAILED_HARD,
                              !errorDescription.isEmpty() ? errorDescription : tr("Microsoft user authentication failed."));
            });

    connect(&m_oauth2, &QOAuth2AuthorizationCodeFlow::extraTokensChanged, this,
            [this](const QVariantMap& tokens) { m_data->msaToken.extra = tokens; });

    connect(&m_oauth2, &QOAuth2AuthorizationCodeFlow::clientIdentifierChanged, this,
            [this](const QString& clientIdentifier) { m_data->msaClientID = clientIdentifier; });
}

QString MSAStep::describe()
{
    return tr("Logging in with Microsoft account.");
}

void MSAStep::perform()
{
    if (m_silent) {
        if (m_data->msaClientID != m_clientId) {
            emit finished(AccountTaskState::STATE_DISABLED,
                          tr("Microsoft user authentication failed - client identification has changed."));
            return;
        }
        if (m_data->msaToken.refresh_token.isEmpty()) {
            emit finished(AccountTaskState::STATE_DISABLED, tr("Microsoft user authentication failed - refresh token is empty."));
            return;
        }
        m_oauth2.setRefreshToken(m_data->msaToken.refresh_token);
        m_oauth2.refreshAccessToken();
    } else {
        m_oauth2.setModifyParametersFunction(
            [](QAbstractOAuth::Stage stage, QMultiMap<QString, QVariant>* map) { map->insert("prompt", "select_account"); });

        *m_data = AccountData();
        m_data->msaClientID = m_clientId;
        m_oauth2.grant();
    }
}

#include "MSAStep.moc"
