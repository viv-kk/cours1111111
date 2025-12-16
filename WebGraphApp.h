#ifndef WEBGRAPHAPP_H
#define WEBGRAPHAPP_H

#include <QMainWindow>
#include <QSqlDatabase>

QT_BEGIN_NAMESPACE
namespace Ui {
class WebGraphApp;
}
QT_END_NAMESPACE

class QChartView;
class QLineSeries;
class QChart;
class WebServer;
class QDialog;
class QFormLayout;

class WebGraphApp : public QMainWindow
{
    Q_OBJECT

public:
    explicit WebGraphApp(QWidget *parent = nullptr);
    ~WebGraphApp();

private slots:
    void on_registerButton_clicked();
    void on_loginButton_clicked();
    void on_startServerButton_clicked();
    void on_stopServerButton_clicked();

private:
    Ui::WebGraphApp *ui;

    QChartView *chartView;
    QLineSeries *series;
    QChart *chart;

    QSqlDatabase db;
    WebServer *webServer;
    int currentUserId = -1;
    bool isUserLoggedIn = false;
    bool isServerRunning = false;

    void initErrorLogger();
    void logError(const QString &errorType, const QString &errorMessage, const QString &context);

    void showDatabaseConfigDialog();
    void setupDatabase();
    bool registerUser(const QString &username, const QString &password);
    bool loginUser(const QString &username, const QString &password);
    void saveGraphToDB(const QVector<QPointF> &points);
    QVector<QPointF> loadGraphFromDB();
    void updateServerStatus();
};

#endif
