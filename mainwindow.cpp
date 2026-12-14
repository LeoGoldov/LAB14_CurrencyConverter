#include "mainwindow.h"
#include "ratesclient.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTableWidget>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QDebug>
#include <QFormLayout>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    m_client = new RatesClient(this);
    connect(m_client, &RatesClient::ratesReceived, this, &MainWindow::onRatesReceived);
    connect(m_client, &RatesClient::ratesFailed, this, &MainWindow::onRatesFailed);
    setupUi();
    log(QStringLiteral("Добро пожаловать! Нажмите «Загрузить курсы» или «Из кэша»."));
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Currency Converter (JSON/XML/CSV)"));
    resize(1000, 700);
    auto* central = new QWidget(this); setCentralWidget(central);
    auto* root = new QVBoxLayout(central);

    auto* form = new QFormLayout();
    m_fromCombo = new QComboBox(this); m_toCombo = new QComboBox(this);
    m_amountSpin = new QDoubleSpinBox(this); m_amountSpin->setRange(0, 1000000); m_amountSpin->setValue(100);
    m_resultLabel = new QLabel("—", this);
    form->addRow("Из:", m_fromCombo); form->addRow("В:", m_toCombo);
    form->addRow("Сумма:", m_amountSpin); form->addRow("Результат:", m_resultLabel);
    root->addLayout(form);

    auto* row1 = new QHBoxLayout();
    m_fetchBtn = new QPushButton("Загрузить курсы", this);
    m_loadCacheBtn = new QPushButton("Из кэша", this);
    m_saveCacheBtn = new QPushButton("В кэш", this);
    m_convertBtn = new QPushButton("Конвертировать", this);
    row1->addWidget(m_fetchBtn); row1->addWidget(m_loadCacheBtn); row1->addWidget(m_saveCacheBtn); row1->addWidget(m_convertBtn);
    root->addLayout(row1);

    auto* row2 = new QHBoxLayout();
    m_exportJsonBtn = new QPushButton("Экспорт JSON", this);
    m_exportXmlBtn = new QPushButton("Экспорт XML", this);
    m_exportCsvBtn = new QPushButton("Экспорт CSV", this);
    m_importJsonBtn = new QPushButton("Импорт JSON", this);
    m_importXmlBtn = new QPushButton("Импорт XML", this);
    m_importCsvBtn = new QPushButton("Импорт CSV", this);
    m_compareBtn = new QPushButton("Сравнить форматы", this);
    row2->addWidget(m_exportJsonBtn); row2->addWidget(m_exportXmlBtn); row2->addWidget(m_exportCsvBtn);
    row2->addWidget(m_importJsonBtn); row2->addWidget(m_importXmlBtn); row2->addWidget(m_importCsvBtn);
    row2->addWidget(m_compareBtn);
    root->addLayout(row2);

    m_journalTable = new QTableWidget(this);
    m_journalTable->setColumnCount(4);
    m_journalTable->setHorizontalHeaderLabels({ "Время", "Из", "В", "Результат" });
    m_journalTable->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(m_journalTable, 1);

    m_statusLabel = new QLabel("Готово", this); root->addWidget(m_statusLabel);
    m_log = new QPlainTextEdit(this); m_log->setReadOnly(true); m_log->setMaximumHeight(140); root->addWidget(m_log);

    connect(m_fetchBtn, &QPushButton::clicked, this, &MainWindow::fetchRates);
    connect(m_loadCacheBtn, &QPushButton::clicked, this, &MainWindow::loadCache);
    connect(m_saveCacheBtn, &QPushButton::clicked, this, &MainWindow::saveCache);
    connect(m_convertBtn, &QPushButton::clicked, this, &MainWindow::convert);
    connect(m_exportJsonBtn, &QPushButton::clicked, this, &MainWindow::exportJson);
    connect(m_exportXmlBtn, &QPushButton::clicked, this, &MainWindow::exportXml);
    connect(m_exportCsvBtn, &QPushButton::clicked, this, &MainWindow::exportCsv);
    connect(m_importJsonBtn, &QPushButton::clicked, this, &MainWindow::importJson);
    connect(m_importXmlBtn, &QPushButton::clicked, this, &MainWindow::importXml);
    connect(m_importCsvBtn, &QPushButton::clicked, this, &MainWindow::importCsv);
    connect(m_compareBtn, &QPushButton::clicked, this, &MainWindow::compareFormats);
}

void MainWindow::log(const QString& line) { m_log->appendPlainText(line); qDebug().noquote() << line; }
void MainWindow::refreshCombos() { m_fromCombo->clear(); m_toCombo->clear(); if (!m_rates.valid) return; const QStringList currencies = m_rates.currencies(); m_fromCombo->addItems(currencies); m_toCombo->addItems(currencies); }
void MainWindow::refreshJournal() { m_journalTable->setRowCount(m_journal.size()); for (int i = 0; i < m_journal.size(); ++i) { const auto& r = m_journal[i]; m_journalTable->setItem(i, 0, new QTableWidgetItem(r.at.toString("hh:mm:ss"))); m_journalTable->setItem(i, 1, new QTableWidgetItem(QString("%1 %2").arg(r.amount).arg(r.from))); m_journalTable->setItem(i, 2, new QTableWidgetItem(r.to)); m_journalTable->setItem(i, 3, new QTableWidgetItem(QString::number(r.result, 'f', 4))); } m_statusLabel->setText(QString("Записей в журнале: %1").arg(m_journal.size())); }

void MainWindow::fetchRates() { m_statusLabel->setText("Запрос курсов..."); m_client->fetchRates("USD"); }
void MainWindow::onRatesReceived(const RateTable& table) { m_rates = table; refreshCombos(); const qint64 age = m_rates.ageSeconds(); m_statusLabel->setText(QString("Курсы загружены (%1 валют, возраст %2 сек)").arg(m_rates.rates.size()).arg(age)); log(QString("[RATES] base=%1, валют=%2, возраст=%3 сек").arg(m_rates.base).arg(m_rates.rates.size()).arg(age)); }
void MainWindow::onRatesFailed(const QString& error) { m_statusLabel->setText(QString("Ошибка: %1").arg(error)); log(QString("[ERROR] %1").arg(error)); }

void MainWindow::convert()
{
    if (!m_rates.valid) { m_statusLabel->setText("Курсы не загружены"); return; }
    const QString from = m_fromCombo->currentText(); const QString to = m_toCombo->currentText(); const double amount = m_amountSpin->value();
    double result = 0.0, rate = 0.0; QString error;
    if (!m_rates.convert(amount, from, to, &result, &rate, &error)) { m_statusLabel->setText(error); return; }
    m_resultLabel->setText(QString("%1 %2 = %3 %4 (курс %5)").arg(amount).arg(from).arg(result, 0, 'f', 4).arg(to).arg(rate, 0, 'f', 6));
    ConversionRecord rec; rec.at = QDateTime::currentDateTime(); rec.from = from; rec.to = to; rec.amount = amount; rec.rate = rate; rec.result = result;
    m_journal.append(rec); refreshJournal();
}

void MainWindow::saveCache()
{
    if (!m_rates.valid) { m_statusLabel->setText("Нечего сохранять"); return; }
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); QDir().mkpath(dir);
    const QString path = QDir(dir).filePath("rates_cache.json");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { log("[CACHE] ошибка записи: " + file.errorString()); return; }
    file.write(QJsonDocument(m_rates.toJson()).toJson()); file.close();
    log("[CACHE] сохранён: " + path); m_statusLabel->setText("Кэш сохранён");
}

void MainWindow::loadCache()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString path = QDir(dir).filePath("rates_cache.json");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { log("[CACHE] нет файла кэша"); return; }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll()); file.close();
    const RateTable cached = RateTable::fromJson(doc.object());
    if (!cached.valid) { log("[CACHE] файл повреждён"); return; }
    const qint64 age = cached.ageSeconds(); m_rates = cached; refreshCombos();
    m_statusLabel->setText(QString("Из кэша (возраст %1 мин)").arg(age / 60));
    log(QString("[CACHE] загружен, возраст %1 сек").arg(age));
    if (age > 3600) log("[CACHE] ВНИМАНИЕ: кэш устарел (> 1 часа)");
}

void MainWindow::exportJson() { const QString path = QFileDialog::getSaveFileName(this, "Экспорт JSON", "", "JSON (*.json)"); if (path.isEmpty()) return; IoStats stats; QString error; if (ExchangeIO::saveJson(m_journal, path, &stats, &error)) log(QString("[EXPORT-JSON] %1 записей, %2 байт, %3 мкс").arg(stats.records).arg(stats.bytes).arg(stats.microseconds)); else log("[ERROR] " + error); }
void MainWindow::exportXml() { const QString path = QFileDialog::getSaveFileName(this, "Экспорт XML", "", "XML (*.xml)"); if (path.isEmpty()) return; IoStats stats; QString error; if (ExchangeIO::saveXml(m_journal, path, &stats, &error)) log(QString("[EXPORT-XML] %1 записей, %2 байт, %3 мкс").arg(stats.records).arg(stats.bytes).arg(stats.microseconds)); else log("[ERROR] " + error); }
void MainWindow::exportCsv() { const QString path = QFileDialog::getSaveFileName(this, "Экспорт CSV", "", "CSV (*.csv)"); if (path.isEmpty()) return; IoStats stats; QString error; if (ExchangeIO::saveCsv(m_journal, path, &stats, &error)) log(QString("[EXPORT-CSV] %1 записей, %2 байт, %3 мкс").arg(stats.records).arg(stats.bytes).arg(stats.microseconds)); else log("[ERROR] " + error); }

void MainWindow::importJson() { const QString path = QFileDialog::getOpenFileName(this, "Импорт JSON", "", "JSON (*.json)"); if (path.isEmpty()) return; IoStats stats; QString error; QList<ConversionRecord> loaded; if (ExchangeIO::loadJson(path, &loaded, &stats, &error)) { m_journal = loaded; refreshJournal(); log(QString("[IMPORT-JSON] %1 записей, пропущено %2, %3 мкс").arg(stats.records).arg(stats.skipped).arg(stats.microseconds)); } else log("[ERROR] " + error); }
void MainWindow::importXml() { const QString path = QFileDialog::getOpenFileName(this, "Импорт XML", "", "XML (*.xml)"); if (path.isEmpty()) return; IoStats stats; QString error; QList<ConversionRecord> loaded; if (ExchangeIO::loadXml(path, &loaded, &stats, &error)) { m_journal = loaded; refreshJournal(); log(QString("[IMPORT-XML] %1 записей, пропущено %2, %3 мкс").arg(stats.records).arg(stats.skipped).arg(stats.microseconds)); } else log("[ERROR] " + error); }
void MainWindow::importCsv() { const QString path = QFileDialog::getOpenFileName(this, "Импорт CSV", "", "CSV (*.csv)"); if (path.isEmpty()) return; IoStats stats; QString error; QList<ConversionRecord> loaded; if (ExchangeIO::loadCsv(path, &loaded, &stats, &error)) { m_journal = loaded; refreshJournal(); log(QString("[IMPORT-CSV] %1 записей, пропущено %2, %3 мкс").arg(stats.records).arg(stats.skipped).arg(stats.microseconds)); } else log("[ERROR] " + error); }

void MainWindow::compareFormats()
{
    if (m_journal.isEmpty()) { log("[COMPARE] журнал пуст — добавьте записи"); return; }
    const QString dir = QDir::tempPath();
    const QString jsonPath = dir + "/test.json"; const QString xmlPath = dir + "/test.xml"; const QString csvPath = dir + "/test.csv";
    IoStats jsonStats, xmlStats, csvStats; QString error;
    ExchangeIO::saveJson(m_journal, jsonPath, &jsonStats, &error);
    ExchangeIO::saveXml(m_journal, xmlPath, &xmlStats, &error);
    ExchangeIO::saveCsv(m_journal, csvPath, &csvStats, &error);
    log("=== СРАВНЕНИЕ ФОРМАТОВ ===");
    log(QString("JSON: %1 байт, %2 мкс").arg(jsonStats.bytes).arg(jsonStats.microseconds));
    log(QString("XML:  %1 байт, %2 мкс").arg(xmlStats.bytes).arg(xmlStats.microseconds));
    log(QString("CSV:  %1 байт, %2 мкс").arg(csvStats.bytes).arg(csvStats.microseconds));
    log("==========================");
}