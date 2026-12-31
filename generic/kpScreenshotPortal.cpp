/*
   SPDX-FileCopyrightText: 2026 Emir SARI <emir_sari@icloud.com>

   SPDX-License-Identifier: BSD-2-Clause
*/

#include "generic/kpScreenshotPortal.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QImage>
#include <QUrl>
#include <QUuid>

#include <KLocalizedString>

static QString portalService()
{
    return QStringLiteral("org.freedesktop.portal.Desktop");
}

static QString requestInterface()
{
    return QStringLiteral("org.freedesktop.portal.Request");
}

//---------------------------------------------------------------------

kpScreenshotPortal::kpScreenshotPortal(QObject *parent)
    : QObject(parent)
{
}

//---------------------------------------------------------------------

// public
void kpScreenshotPortal::start()
{
    const QString token = QLatin1String("kolourpaint_") + QUuid::createUuid().toString(QUuid::Id128);

    // Subscribe before making the call, otherwise the response could be missed.
    // The path is specified by the org.freedesktop.portal.Request documentation.
    const QString sender = QDBusConnection::sessionBus().baseService().mid(1).replace(QLatin1Char('.'), QLatin1Char('_'));
    listenTo(QLatin1String("/org/freedesktop/portal/desktop/request/") + sender + QLatin1Char('/') + token);

    QDBusMessage message = QDBusMessage::createMethodCall(portalService(),
                                                          QStringLiteral("/org/freedesktop/portal/desktop"),
                                                          QStringLiteral("org.freedesktop.portal.Screenshot"),
                                                          QStringLiteral("Screenshot"));
    // No parent window: the main window is usually hidden at this point.
    message << QString() << QVariantMap{{QStringLiteral("handle_token"), token}, {QStringLiteral("interactive"), false}};

    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();

        const QDBusPendingReply<QDBusObjectPath> reply = *call;
        if (reply.isError()) {
            stopListening();
            Q_EMIT failed(reply.error().message());
            return;
        }

        // Empty if the response has already arrived.
        // Otherwise, old portals may use a different path to the one we expected.
        const QString path = reply.value().path();
        if (!m_requestPath.isEmpty() && path != m_requestPath) {
            stopListening();
            listenTo(path);
        }
    });
}

//---------------------------------------------------------------------

// private slot
void kpScreenshotPortal::slotResponse(uint response, const QVariantMap &results)
{
    stopListening();

    // 0: success, 1: cancelled by the user, 2: ended in some other way
    if (response == 1) {
        Q_EMIT cancelled();
        return;
    }

    if (response != 0) {
        Q_EMIT failed(i18n("The desktop environment did not provide a screenshot."));
        return;
    }

    const QString fileName = QUrl(results.value(QStringLiteral("uri")).toString()).toLocalFile();
    QImage image(fileName);
    if (image.isNull()) {
        Q_EMIT failed(i18n("Could not read the screenshot file \"%1\".", fileName));
        return;
    }

    // SYNC: kpDocument expects this format - see kpDocument::getPixmapFromFile().
    image.convertTo(QImage::Format_ARGB32_Premultiplied);
    Q_EMIT captured(image);
}

//---------------------------------------------------------------------

// private
void kpScreenshotPortal::listenTo(const QString &requestPath)
{
    m_requestPath = requestPath;
    QDBusConnection::sessionBus()
        .connect(portalService(), m_requestPath, requestInterface(), QStringLiteral("Response"), this, SLOT(slotResponse(uint, QVariantMap)));
}

//---------------------------------------------------------------------

// private
void kpScreenshotPortal::stopListening()
{
    QDBusConnection::sessionBus()
        .disconnect(portalService(), m_requestPath, requestInterface(), QStringLiteral("Response"), this, SLOT(slotResponse(uint, QVariantMap)));
    m_requestPath.clear();
}

//---------------------------------------------------------------------

#include "moc_kpScreenshotPortal.cpp"
