#include "ratesdata.h"
#include <QJsonValue>
#include <algorithm>

RateTable RateTable::fromApiJson(const QJsonObject& root, QString* error)
{
    const auto fail = [error](const QString& text) {
        if (error) *error = text;
        return RateTable();
        };

    if (root.isEmpty()) return fail(QStringLiteral("Пустой ответ сервиса курсов"));

    const QString result = root.value(QStringLiteral("result")).toString();
    if (!result.isEmpty() && result != QLatin1String("success"))
        return fail(QStringLiteral("Сервис вернул отказ: %1").arg(root.value(QStringLiteral("error-type")).toString()));

    const QJsonObject ratesObject = root.value(QStringLiteral("rates")).toObject();
    if (ratesObject.isEmpty()) return fail(QStringLiteral("В ответе нет объекта rates с курсами"));

    RateTable table;
    table.base = root.value(QStringLiteral("base_code")).toString();
    if (table.base.isEmpty()) return fail(QStringLiteral("В ответе не указана базовая валюта"));

    for (auto it = ratesObject.constBegin(); it != ratesObject.constEnd(); ++it) {
        const double value = it.value().toDouble(0.0);
        if (value > 0.0) table.rates.insert(it.key(), value);
    }
    if (table.rates.isEmpty()) return fail(QStringLiteral("Все курсы в ответе оказались непригодными"));

    const qint64 seconds = qint64(root.value(QStringLiteral("time_last_update_unix")).toDouble());
    table.updatedAt = seconds > 0 ? QDateTime::fromSecsSinceEpoch(seconds) : QDateTime::currentDateTime();
    table.fetchedAt = QDateTime::currentDateTime();
    table.valid = true;

    if (error) error->clear();
    return table;
}

QJsonObject RateTable::toJson() const
{
    QJsonObject ratesObject;
    for (auto it = rates.constBegin(); it != rates.constEnd(); ++it)
        ratesObject[it.key()] = it.value();

    QJsonObject object;
    object["formatVersion"] = 1;
    object["base"] = base;
    object["updatedAt"] = updatedAt.toString(Qt::ISODate);
    object["fetchedAt"] = fetchedAt.toString(Qt::ISODate);
    object["rates"] = ratesObject;
    return object;
}

RateTable RateTable::fromJson(const QJsonObject& object)
{
    RateTable table;
    if (object.value("formatVersion").toInt() != 1) return table;

    const QJsonObject ratesObject = object.value("rates").toObject();
    for (auto it = ratesObject.constBegin(); it != ratesObject.constEnd(); ++it) {
        const double value = it.value().toDouble(0.0);
        if (value > 0.0) table.rates.insert(it.key(), value);
    }
    table.base = object.value("base").toString();
    table.updatedAt = QDateTime::fromString(object.value("updatedAt").toString(), Qt::ISODate);
    table.fetchedAt = QDateTime::fromString(object.value("fetchedAt").toString(), Qt::ISODate);
    table.valid = !table.base.isEmpty() && !table.rates.isEmpty() && table.fetchedAt.isValid();
    return table;
}

QStringList RateTable::currencies() const
{
    QStringList list = rates.keys();
    std::sort(list.begin(), list.end());
    return list;
}

qint64 RateTable::ageSeconds() const
{
    if (!fetchedAt.isValid()) return -1;
    return fetchedAt.secsTo(QDateTime::currentDateTime());
}

bool RateTable::convert(double amount, const QString& from, const QString& to, double* result, double* usedRate, QString* error) const
{
    if (!valid) { if (error) *error = QStringLiteral("Курсы не загружены"); return false; }
    if (!rates.contains(from) || !rates.contains(to)) {
        if (error) *error = QStringLiteral("Нет курса для пары %1 → %2").arg(from, to);
        return false;
    }
    const double fromRate = rates.value(from);
    const double toRate = rates.value(to);
    if (fromRate <= 0.0) { if (error) *error = QStringLiteral("Курс исходной валюты неположительный"); return false; }

    const double cross = toRate / fromRate;
    if (usedRate) *usedRate = cross;
    if (result) *result = amount * cross;
    if (error) error->clear();
    return true;
}