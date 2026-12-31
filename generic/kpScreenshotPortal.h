/*
   SPDX-FileCopyrightText: 2026 Emir SARI <emir_sari@icloud.com>

   SPDX-License-Identifier: BSD-2-Clause
*/

#ifndef kpScreenshotPortal_H
#define kpScreenshotPortal_H

#include <QObject>
#include <QString>
#include <QVariantMap>

class QImage;

//
// Takes a screenshot of the entire screen using the XDG desktop portal.
//
// Wayland does not let clients read the contents of the screen, so
// QScreen::grabWindow() does not work there.
//
// Emits exactly one of the signals per call to start().
//
class kpScreenshotPortal : public QObject
{
    Q_OBJECT

public:
    explicit kpScreenshotPortal(QObject *parent = nullptr);

    void start();

Q_SIGNALS:
    void captured(const QImage &image);
    void cancelled();
    void failed(const QString &errorMessage);

private Q_SLOTS:
    void slotResponse(uint response, const QVariantMap &results);

private:
    void listenTo(const QString &requestPath);
    void stopListening();

    QString m_requestPath;
};

#endif // kpScreenshotPortal_H
