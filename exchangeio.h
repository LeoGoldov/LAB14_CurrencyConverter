#ifndef EXCHANGEIO_H
#define EXCHANGEIO_H

#include <QDateTime>
#include <QList>
#include <QString>

struct ConversionRecord
{
    QDateTime at;
    QString from;
    QString to;
    double amount = 0.0;
    double rate = 0.0;
    double result = 0.0;
};

struct IoStats
{
    qint64 bytes = 0;
    qint64 microseconds = 0;
    int records = 0;
    int skipped = 0;
};

class ExchangeIO
{
public:
    static bool saveJson(const QList<ConversionRecord>& records, const QString& path, IoStats* stats, QString* error);
    static bool loadJson(const QString& path, QList<ConversionRecord>* records, IoStats* stats, QString* error);
    static bool saveXml(const QList<ConversionRecord>& records, const QString& path, IoStats* stats, QString* error);
    static bool loadXml(const QString& path, QList<ConversionRecord>* records, IoStats* stats, QString* error);
    static bool saveCsv(const QList<ConversionRecord>& records, const QString& path, IoStats* stats, QString* error);
    static bool loadCsv(const QString& path, QList<ConversionRecord>* records, IoStats* stats, QString* error);
};

#endif