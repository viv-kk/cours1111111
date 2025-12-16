#ifndef WEBSERVER_H
#define WEBSERVER_H

#include <QObject>
#include <QSqlDatabase>
#include <QHash>
#include <QString>
#include <QTcpSocket>

QT_BEGIN_NAMESPACE
class QTcpServer;
class QTcpSocket;
QT_END_NAMESPACE

class WebServer : public QObject
{
    Q_OBJECT

public:
    explicit WebServer(QObject *parent = nullptr);
    ~WebServer();

    QString errorString() const;
    bool startServer(quint16 port = 8080);
    void stopServer();
    bool isRunning() const;
    quint16 currentPort() const;

    void setDatabase(const QSqlDatabase &db);

private slots:
    void handleNewConnection();
    void readClientData();
    void clientDisconnected();

private:
    QTcpServer *server;
    QSqlDatabase db;
    QHash<QTcpSocket*, QString> clientSessions;


    QString handleCalculate(const QJsonObject &data);
    QString handleRequest(const QString &request, QTcpSocket *client);
    QString handleApiRequest(const QString &method, const QString &path,
                             const QString &body, QTcpSocket *client);
    QString generateHtmlResponse(const QString &content, const QString &contentType = "text/html");
    QString generateJsonResponse(const QJsonObject &json);
    QString handleDerivative(const QJsonObject &data);

    QString handleLogin(const QJsonObject &data, QTcpSocket *client);
    QString handleRegister(const QJsonObject &data);
    QString handlePlotGraph(const QJsonObject &data, const QString &sessionId);
    QString handleGetHistory(const QString &sessionId);
    QString handleLogout(QTcpSocket *client);
    QString handleDeleteGraph(const QJsonObject &data, const QString &sessionId);
    QString handleClearHistory(const QString &sessionId);

    QString createSession(const QString &username);
    bool validateSession(const QString &sessionId, QString &username);

    QHash<QTcpSocket*, QByteArray> requestBuffers;

    void initErrorLogger();
    void logError(const QString &errorType, const QString &errorMessage, const QString &context);
};

#endif
