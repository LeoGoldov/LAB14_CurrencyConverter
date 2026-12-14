#ifndef RATESCLIENT_H
#define RATESCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include "ratesdata.h"

class RatesClient : public QObject
{
    Q_OBJECT
public:
    explicit RatesClient(QObject* parent = nullptr);
    void fetchRates(const QString& baseCurrency = "USD");
signals:
    void ratesReceived(const RateTable& table);
    void ratesFailed(const QString& error);
private:
    QNetworkAccessManager* m_manager;
};

#endif