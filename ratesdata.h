#ifndef RATESDATA_H
#define RATESDATA_H

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QStringList>

struct RateTable
{
    QString base;
    QHash<QString, double> rates;
    QDateTime updatedAt;
    QDateTime fetchedAt;
    bool valid = false;

    static RateTable fromApiJson(const QJsonObject& root, QString* error);
    QJsonObject toJson() const;
    static RateTable fromJson(const QJsonObject& object);
    QStringList currencies() const;
    qint64 ageSeconds() const;
    bool convert(double amount, const QString& from, const QString& to, double* result, double* usedRate, QString* error) const;
};

Q_DECLARE_METATYPE(RateTable)

#endif