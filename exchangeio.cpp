#include "exchangeio.h"
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringConverter>
#include <QTextStream>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace {
    void setError(QString* error, const QString& text) { if (error) *error = text; }
    void fillStats(IoStats* stats, qint64 bytes, qint64 nanoseconds, int records, int skipped) {
        if (!stats) return;
        stats->bytes = bytes;
        stats->microseconds = nanoseconds / 1000;
        stats->records = records;
        stats->skipped = skipped;
    }
    QString numberToString(double value, int precision) { return QString::number(value, 'f', precision); }
    bool parseRecordFields(const QString& at, const QString& from, const QString& to, const QString& amount, const QString& rate, const QString& result, ConversionRecord* record) {
        bool okAmount = false, okRate = false, okResult = false;
        ConversionRecord parsed;
        parsed.at = QDateTime::fromString(at, Qt::ISODate);
        parsed.from = from; parsed.to = to;
        parsed.amount = amount.toDouble(&okAmount);
        parsed.rate = rate.toDouble(&okRate);
        parsed.result = result.toDouble(&okResult);
        if (!parsed.at.isValid() || !okAmount || !okRate || !okResult) return false;
        if (record) *record = parsed;
        return true;
    }
}

bool ExchangeIO::saveJson(const QList<ConversionRecord>& records, const QString& path, IoStats* stats, QString* error)
{
    QElapsedTimer timer; timer.start();
    QJsonArray array;
    for (const auto& r : records) {
        QJsonObject obj;
        obj["at"] = r.at.toString(Qt::ISODate); obj["from"] = r.from; obj["to"] = r.to;
        obj["amount"] = r.amount; obj["rate"] = r.rate; obj["result"] = r.result;
        array.append(obj);
    }
    QJsonObject root; root["formatVersion"] = 1; root["records"] = array;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { setError(error, file.errorString()); return false; }
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    file.write(data); file.close();
    fillStats(stats, data.size(), timer.nsecsElapsed(), records.size(), 0);
    return true;
}

bool ExchangeIO::loadJson(const QString& path, QList<ConversionRecord>* records, IoStats* stats, QString* error)
{
    QElapsedTimer timer; timer.start();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { setError(error, file.errorString()); return false; }
    const QByteArray data = file.readAll(); file.close();
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        setError(error, QStringLiteral("Ошибка разбора JSON: %1").arg(parseError.errorString())); return false;
    }
    const QJsonObject root = doc.object();
    if (root.value("formatVersion").toInt() != 1) { setError(error, QStringLiteral("Неподдерживаемая версия формата")); return false; }
    QList<ConversionRecord> loaded; int skipped = 0;
    for (const auto& val : root.value("records").toArray()) {
        const QJsonObject obj = val.toObject();
        ConversionRecord r;
        if (!parseRecordFields(obj["at"].toString(), obj["from"].toString(), obj["to"].toString(),
            QString::number(obj["amount"].toDouble()), QString::number(obj["rate"].toDouble()),
            QString::number(obj["result"].toDouble()), &r)) {
            ++skipped; continue;
        }
        loaded.append(r);
    }
    if (records) *records = loaded;
    fillStats(stats, data.size(), timer.nsecsElapsed(), loaded.size(), skipped);
    return true;
}

bool ExchangeIO::saveXml(const QList<ConversionRecord>& records, const QString& path, IoStats* stats, QString* error)
{
    QElapsedTimer timer; timer.start();
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { setError(error, file.errorString()); return false; }
    QXmlStreamWriter writer(&file);
    writer.setAutoFormatting(true); writer.writeStartDocument();
    writer.writeStartElement("conversions"); writer.writeAttribute("formatVersion", "1");
    for (const auto& r : records) {
        writer.writeStartElement("conversion");
        writer.writeTextElement("at", r.at.toString(Qt::ISODate));
        writer.writeTextElement("from", r.from); writer.writeTextElement("to", r.to);
        writer.writeTextElement("amount", numberToString(r.amount, 4));
        writer.writeTextElement("rate", numberToString(r.rate, 6));
        writer.writeTextElement("result", numberToString(r.result, 4));
        writer.writeEndElement();
    }
    writer.writeEndElement(); writer.writeEndDocument(); file.close();
    fillStats(stats, file.size(), timer.nsecsElapsed(), records.size(), 0);
    return true;
}

bool ExchangeIO::loadXml(const QString& path, QList<ConversionRecord>* records, IoStats* stats, QString* error)
{
    QElapsedTimer timer; timer.start();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { setError(error, file.errorString()); return false; }
    QXmlStreamReader reader(&file);
    QList<ConversionRecord> loaded; int skipped = 0;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.tokenType() == QXmlStreamReader::StartElement && reader.name() == QLatin1String("conversion")) {
            QString at, from, to, amount, rate, result;
            while (!(reader.tokenType() == QXmlStreamReader::EndElement && reader.name() == QLatin1String("conversion")) && !reader.atEnd()) {
                reader.readNext();
                if (reader.tokenType() == QXmlStreamReader::StartElement) {
                    const QString name = reader.name().toString(); const QString text = reader.readElementText();
                    if (name == "at") at = text; else if (name == "from") from = text; else if (name == "to") to = text;
                    else if (name == "amount") amount = text; else if (name == "rate") rate = text; else if (name == "result") result = text;
                }
            }
            ConversionRecord r;
            if (!parseRecordFields(at, from, to, amount, rate, result, &r)) { ++skipped; continue; }
            loaded.append(r);
        }
    }
    if (reader.hasError()) { setError(error, QStringLiteral("Ошибка XML: %1").arg(reader.errorString())); return false; }
    if (records) *records = loaded;
    fillStats(stats, file.size(), timer.nsecsElapsed(), loaded.size(), skipped);
    return true;
}

bool ExchangeIO::saveCsv(const QList<ConversionRecord>& records, const QString& path, IoStats* stats, QString* error)
{
    QElapsedTimer timer; timer.start();
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { setError(error, file.errorString()); return false; }
    QTextStream out(&file); out.setEncoding(QStringConverter::Utf8);
    out << "at,from,to,amount,rate,result\n";
    for (const auto& r : records) {
        out << r.at.toString(Qt::ISODate) << "," << r.from << "," << r.to << ","
            << numberToString(r.amount, 4) << "," << numberToString(r.rate, 6) << "," << numberToString(r.result, 4) << "\n";
    }
    out.flush(); file.close();
    fillStats(stats, file.size(), timer.nsecsElapsed(), records.size(), 0);
    return true;
}

bool ExchangeIO::loadCsv(const QString& path, QList<ConversionRecord>* records, IoStats* stats, QString* error)
{
    QElapsedTimer timer; timer.start();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) { setError(error, file.errorString()); return false; }
    QTextStream in(&file); in.setEncoding(QStringConverter::Utf8);
    QList<ConversionRecord> loaded; int skipped = 0; bool header = true;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        if (header) { header = false; continue; }
        const QStringList parts = line.split(',');
        if (parts.size() != 6) { ++skipped; continue; }
        ConversionRecord r;
        if (!parseRecordFields(parts[0], parts[1], parts[2], parts[3], parts[4], parts[5], &r)) { ++skipped; continue; }
        loaded.append(r);
    }
    file.close();
    if (records) *records = loaded;
    fillStats(stats, file.size(), timer.nsecsElapsed(), loaded.size(), skipped);
    return true;
}