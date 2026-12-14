#include "ratesclient.h"
#include <QUrl>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>

RatesClient::RatesClient(QObject* parent) : QObject(parent)
{
    m_manager = new QNetworkAccessManager(this);
}

void RatesClient::fetchRates(const QString& baseCurrency)
{
    QUrl url(QStringLiteral("https://open.er-api.com/v6/latest/") + baseCurrency);
    QNetworkRequest request(url);
    QNetworkReply* reply = m_manager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit ratesFailed(reply->errorString());
            return;
        }
        QJsonParseError parseError{};
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            emit ratesFailed(QStringLiteral("Ошибка разбора JSON: %1").arg(parseError.errorString()));
            return;
        }
        QString error;
        RateTable table = RateTable::fromApiJson(doc.object(), &error);
        if (!table.valid) { emit ratesFailed(error); return; }
        emit ratesReceived(table);
        });
}