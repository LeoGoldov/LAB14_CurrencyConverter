#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDateTime>
#include <QList>
#include "ratesdata.h"
#include "exchangeio.h"

class QComboBox;
class QDoubleSpinBox;
class QPushButton;
class QLabel;
class QPlainTextEdit;
class QTableWidget;
class RatesClient;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void fetchRates();
    void convert();
    void saveCache();
    void loadCache();
    void exportJson();
    void exportXml();
    void exportCsv();
    void importJson();
    void importXml();
    void importCsv();
    void compareFormats();
    void onRatesReceived(const RateTable& table);
    void onRatesFailed(const QString& error);

private:
    void setupUi();
    void refreshCombos();
    void refreshJournal();
    void log(const QString& line);

    RateTable m_rates;
    QList<ConversionRecord> m_journal;
    RatesClient* m_client;

    QComboBox* m_fromCombo;
    QComboBox* m_toCombo;
    QDoubleSpinBox* m_amountSpin;
    QLabel* m_resultLabel;
    QPushButton* m_fetchBtn;
    QPushButton* m_convertBtn;
    QPushButton* m_saveCacheBtn;
    QPushButton* m_loadCacheBtn;
    QPushButton* m_exportJsonBtn;
    QPushButton* m_exportXmlBtn;
    QPushButton* m_exportCsvBtn;
    QPushButton* m_importJsonBtn;
    QPushButton* m_importXmlBtn;
    QPushButton* m_importCsvBtn;
    QPushButton* m_compareBtn;
    QLabel* m_statusLabel;
    QTableWidget* m_journalTable;
    QPlainTextEdit* m_log;
};

#endif