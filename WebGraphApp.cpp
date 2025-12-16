#include "WebGraphApp.h"
#include "ui_WebGraphApp.h"

#ifdef NO_CHARTS

#else
#include <QChartView>
#include <QLineSeries>
#include <QChart>
#endif

#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QSettings>
#include <QMessageBox>
#include "WebServer.h"
#include <QMessageBox>
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QVector>
#include <QPointF>
#include <QDebug>
#include <cmath>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QSettings>
#include <QApplication>
#include <QFile>
#include <QTextStream>
#include <QDateTime>

WebGraphApp::WebGraphApp(QWidget *parent)
    : QMainWindow(parent),
    ui(new Ui::WebGraphApp),
    chartView(nullptr),
    series(nullptr),
    chart(nullptr),
    webServer(new WebServer(this)),
    currentUserId(-1),
    isUserLoggedIn(false),
    isServerRunning(false)
{
    ui->setupUi(this);

    initErrorLogger();

    QVBoxLayout *mainLayout = new QVBoxLayout(ui->centralwidget);

    QWidget *controlsWidget = new QWidget();
    QGridLayout *controlsLayout = new QGridLayout(controlsWidget);
    controlsLayout->addWidget(ui->usernameEdit, 0, 0, 1, 2);
    controlsLayout->addWidget(ui->passwordEdit, 1, 0, 1, 2);
    controlsLayout->addWidget(ui->registerButton, 2, 0);
    controlsLayout->addWidget(ui->loginButton, 2, 1);
    controlsLayout->addWidget(ui->serverStatusLabel, 4, 0, 1, 2);
    controlsLayout->addWidget(ui->portSpinBox, 5, 0);
    controlsLayout->addWidget(ui->startServerButton, 5, 1);
    controlsLayout->addWidget(ui->stopServerButton, 6, 1);

    mainLayout->addWidget(controlsWidget);

#ifndef NO_CHARTS
    series = new QLineSeries();
    chart = new QChart();
    chartView = new QChartView(chart);

    chart->addSeries(series);
    chart->createDefaultAxes();
    chart->setTitle("График функции");
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignBottom);

    chartView->setRenderHint(QPainter::Antialiasing);

    mainLayout->addWidget(chartView);
#endif

    ui->centralwidget->setLayout(mainLayout);

    setupDatabase();
    webServer->setDatabase(db);

    updateServerStatus();
}

WebGraphApp::~WebGraphApp()
{
#ifndef NO_CHARTS
    if (chartView) delete chartView;
    if (series) delete series;
#endif
    delete ui;
}

void WebGraphApp::initErrorLogger()
{
    QFile logFile("error_log.txt");
    if (logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(&logFile);
        stream << "\n=== Application started: " << QDateTime::currentDateTime().toString() << " ===\n";
        logFile.close();
    }
}

void WebGraphApp::logError(const QString &errorType, const QString &errorMessage, const QString &context)
{
    QString logEntry = QString("[%1] [%2] %3 | Context: %4\n")
    .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz"))
        .arg(errorType)
        .arg(errorMessage)
        .arg(context);

    QFile logFile("error_log.txt");
    if (logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(&logFile);
        stream << logEntry;
        logFile.close();
    }

    qDebug() << "ERROR:" << errorType << ":" << errorMessage << "| Context:" << context;
}

void WebGraphApp::setupDatabase()
{
    db = QSqlDatabase::addDatabase("QPSQL");

    QSettings settings("WebGraphApp", "PostgreSQL");

    QString hostname = settings.value("hostname", "localhost").toString();
    int port = settings.value("port", 5432).toInt();
    QString databaseName = settings.value("database", "webgraphapp").toString();
    QString username = settings.value("username", "postgres").toString();
    QString password = settings.value("password", "").toString();

    db.setHostName(hostname);
    db.setPort(port);
    db.setDatabaseName(databaseName);
    db.setUserName(username);
    db.setPassword(password);

    logError("INFO", QString("Подключение к PostgreSQL: Хост:%1 Порт:%2 База:%3 Пользователь:%4")
                         .arg(hostname).arg(port).arg(databaseName).arg(username),
             "setupDatabase");

    if (!db.open()) {
        QSqlError error = db.lastError();
        logError("DATABASE", QString("Ошибка подключения к PostgreSQL: %1 (Код: %2)")
                                 .arg(error.text()).arg(error.nativeErrorCode()),
                 "setupDatabase::open");

        QStringList drivers = QSqlDatabase::drivers();
        logError("INFO", QString("Доступные драйверы: %1").arg(drivers.join(", ")),
                 "setupDatabase::drivers");

        if (!drivers.contains("QPSQL")) {
            logError("CRITICAL", "Драйвер PostgreSQL (QPSQL) не найден", "setupDatabase::driverCheck");
            QMessageBox::critical(this, "Ошибка драйвера",
                                  "Драйвер PostgreSQL (QPSQL) не найден!\n\n"
                                  "Установите необходимые пакеты для Qt PostgreSQL:\n"
                                  "Для Ubuntu/Debian:\n"
                                  "  sudo apt install libqt6sql6-psql\n"
                                  "  sudo apt install postgresql-client libpq5\n\n"
                                  "Для Fedora/RHEL:\n"
                                  "  sudo dnf install qt6-psql\n"
                                  "  sudo dnf install postgresql-libs\n\n"
                                  "Для Windows:\n"
                                  "  Установите libpq.dll и добавьте в PATH");
            return;
        }

        QMessageBox::StandardButton reply;
        reply = QMessageBox::question(this, "Ошибка подключения к базе данных",
                                      QString("Не удалось подключиться к PostgreSQL:\n%1\n\nХотите изменить настройки подключения?")
                                          .arg(error.text()),
                                      QMessageBox::Yes | QMessageBox::No);

        if (reply == QMessageBox::Yes) {
            showDatabaseConfigDialog();
        } else {
            logError("CRITICAL", "Пользователь отказался от настройки подключения", "setupDatabase::configDialog");
            QMessageBox::critical(this, "Критическая ошибка",
                                  "Не удалось подключиться к базе данных PostgreSQL.\n\n"
                                  "Убедитесь, что:\n"
                                  "1. PostgreSQL установлен и запущен\n"
                                  "2. База данных '" + databaseName + "' создана\n"
                                                       "   (CREATE DATABASE webgraphapp;)\n"
                                                       "3. Пользователь имеет права на подключение\n"
                                                       "4. Настройки подключения корректны\n\n"
                                                       "Исправьте настройки и перезапустите приложение.");
        }
        return;
    }

    logError("INFO", "Успешное подключение к PostgreSQL", "setupDatabase::connected");

    QSqlQuery query;

    if (!db.tables().contains("users")) {
        logError("INFO", "Создаем таблицу users...", "setupDatabase::createTables");
        QString createUsersTable =
            "CREATE TABLE users ("
            "id SERIAL PRIMARY KEY, "
            "username VARCHAR(50) UNIQUE NOT NULL, "
            "password VARCHAR(128) NOT NULL, "
            "created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP"
            ")";

        if (!query.exec(createUsersTable)) {
            logError("DATABASE", QString("Не удалось создать таблицу пользователей: %1")
                                     .arg(query.lastError().text()),
                     "setupDatabase::createUsersTable");
            QMessageBox::warning(this, "Предупреждение",
                                 "Не удалось создать таблицу пользователей:\n" + query.lastError().text());
        } else {
            logError("INFO", "Таблица users создана успешно", "setupDatabase::usersTableCreated");
        }
    }

    if (!db.tables().contains("graphs")) {
        logError("INFO", "Создаем таблицу graphs...", "setupDatabase::createGraphsTable");
        QString createGraphsTable =
            "CREATE TABLE graphs ("
            "id SERIAL PRIMARY KEY, "
            "user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE, "
            "function VARCHAR(500), "
            "points TEXT, "
            "from_x DOUBLE PRECISION, "
            "to_x DOUBLE PRECISION, "
            "created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP"
            ")";

        if (!query.exec(createGraphsTable)) {
            logError("DATABASE", QString("Не удалось создать таблицу графиков: %1")
                                     .arg(query.lastError().text()),
                     "setupDatabase::createGraphsTable");
            QMessageBox::warning(this, "Предупреждение",
                                 "Не удалось создать таблицу графиков:\n" + query.lastError().text());
        } else {
            logError("INFO", "Таблица graphs создана успешно", "setupDatabase::graphsTableCreated");
        }

        if (!query.exec("CREATE INDEX idx_graphs_user_id ON graphs(user_id)")) {
            logError("DATABASE", QString("Не удалось создать индекс: %1")
                                     .arg(query.lastError().text()),
                     "setupDatabase::createIndex");
        }
    }
}

void WebGraphApp::showDatabaseConfigDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Настройка подключения PostgreSQL");
    dialog.setMinimumWidth(400);

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);

    QLabel *titleLabel = new QLabel("Настройки подключения к PostgreSQL");
    titleLabel->setStyleSheet("font-weight: bold; font-size: 14px;");
    mainLayout->addWidget(titleLabel);

    QFormLayout *formLayout = new QFormLayout();

    QLineEdit *hostEdit = new QLineEdit("localhost");
    QSpinBox *portSpinBox = new QSpinBox();
    portSpinBox->setRange(1, 65535);
    portSpinBox->setValue(5432);
    QLineEdit *databaseEdit = new QLineEdit("webgraphapp");
    QLineEdit *userEdit = new QLineEdit("postgres");
    QLineEdit *passwordEdit = new QLineEdit();
    passwordEdit->setEchoMode(QLineEdit::Password);

    formLayout->addRow("Хост:", hostEdit);
    formLayout->addRow("Порт:", portSpinBox);
    formLayout->addRow("База данных:", databaseEdit);
    formLayout->addRow("Пользователь:", userEdit);
    formLayout->addRow("Пароль:", passwordEdit);

    mainLayout->addLayout(formLayout);

    QLabel *infoLabel = new QLabel(
        "Перед подключением убедитесь:\n"
        "1. PostgreSQL установлен и запущен\n"
        "2. База данных '" + databaseEdit->text() + "' создана\n"
                                 "3. Пользователь '" + userEdit->text() + "' существует и имеет права\n\n"
                             "Создание базы данных через psql:\n"
                             "   CREATE DATABASE webgraphapp;\n"
                             "   \\c webgraphapp"
        );
    infoLabel->setWordWrap(true);
    infoLabel->setStyleSheet("background-color: #f8f9fa; padding: 10px; border-radius: 5px;");
    mainLayout->addWidget(infoLabel);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    mainLayout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        QSettings settings("WebGraphApp", "PostgreSQL");
        settings.setValue("hostname", hostEdit->text());
        settings.setValue("port", portSpinBox->value());
        settings.setValue("database", databaseEdit->text());
        settings.setValue("username", userEdit->text());
        settings.setValue("password", passwordEdit->text());

        logError("INFO", "Настройки базы данных сохранены", "showDatabaseConfigDialog");
        QMessageBox::information(this, "Настройки сохранены",
                                 "Настройки сохранены. Перезапустите приложение для применения изменений.");
    }
}

bool WebGraphApp::registerUser(const QString &username, const QString &password)
{
    logError("INFO", QString("Регистрация пользователя: %1").arg(username), "registerUser");

    QSqlQuery checkQuery;
    checkQuery.prepare("SELECT id FROM users WHERE username = :username");
    checkQuery.bindValue(":username", username);

    if (!checkQuery.exec()) {
        logError("DATABASE", QString("Ошибка проверки пользователя: %1")
                                 .arg(checkQuery.lastError().text()),
                 "registerUser::checkQuery");
        QMessageBox::warning(this, "Ошибка регистрации",
                             "Ошибка проверки пользователя:\n" + checkQuery.lastError().text());
        return false;
    }

    if (checkQuery.next()) {
        logError("WARNING", QString("Пользователь уже существует: %1").arg(username), "registerUser::userExists");
        QMessageBox::warning(this, "Ошибка регистрации",
                             "Пользователь с таким именем уже существует");
        return false;
    }

    QSqlQuery query;
    query.prepare("INSERT INTO users (username, password) VALUES (:username, :password)");

    QByteArray hash = QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256);
    QString hashStr = QString(hash.toHex());

    query.bindValue(":username", username);
    query.bindValue(":password", hashStr);

    if (!query.exec()) {
        logError("DATABASE", QString("Не удалось зарегистрировать пользователя: %1")
                                 .arg(query.lastError().text()),
                 "registerUser::insertQuery");
        QMessageBox::warning(this, "Ошибка регистрации",
                             "Не удалось зарегистрировать пользователя:\n" + query.lastError().text());
        return false;
    }

    logError("INFO", QString("Пользователь успешно зарегистрирован: %1").arg(username), "registerUser::success");
    return true;
}

bool WebGraphApp::loginUser(const QString &username, const QString &password)
{
    logError("INFO", QString("Попытка входа пользователя: %1").arg(username), "loginUser");

    QSqlQuery query;
    query.prepare("SELECT id, password FROM users WHERE username = :username");
    query.bindValue(":username", username);

    if (!query.exec()) {
        logError("DATABASE", QString("Ошибка запроса к базе данных: %1")
                                 .arg(query.lastError().text()),
                 "loginUser::selectQuery");
        QMessageBox::warning(this, "Ошибка входа",
                             "Ошибка запроса к базе данных:\n" + query.lastError().text());
        return false;
    }

    if (!query.next()) {
        logError("WARNING", QString("Пользователь не найден: %1").arg(username), "loginUser::userNotFound");
        QMessageBox::warning(this, "Ошибка входа", "Пользователь не найден");
        return false;
    }

    QString storedHash = query.value(1).toString();
    QByteArray hash = QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256);
    QString hashStr = QString(hash.toHex());

    if (storedHash != hashStr) {
        logError("WARNING", QString("Неверный пароль для пользователя: %1").arg(username), "loginUser::invalidPassword");
        QMessageBox::warning(this, "Ошибка входа", "Неверный пароль");
        return false;
    }

    currentUserId = query.value(0).toInt();
    isUserLoggedIn = true;

    logError("INFO", QString("Успешный вход пользователя: %1 (ID: %2)").arg(username).arg(currentUserId),
             "loginUser::success");
    QMessageBox::information(this, "Успех", "Вы вошли в систему");

    QVector<QPointF> points = loadGraphFromDB();


    return true;
}

void WebGraphApp::saveGraphToDB(const QVector<QPointF> &points)
{
    if (!isUserLoggedIn || currentUserId == -1) {
        logError("WARNING", "Попытка сохранения графика без авторизации", "saveGraphToDB::notLoggedIn");
        return;
    }

    QString pointsStr;
    for (const QPointF &p : points) {
        pointsStr += QString::number(p.x()) + "," + QString::number(p.y()) + ";";
    }

    QSqlQuery query;
    query.prepare("INSERT INTO graphs (user_id, points) VALUES (:user_id, :points)");
    query.bindValue(":user_id", currentUserId);
    query.bindValue(":points", pointsStr);

    if (!query.exec()) {
        logError("DATABASE", QString("Не удалось сохранить график: %1")
                                 .arg(query.lastError().text()),
                 "saveGraphToDB::insertQuery");
        QMessageBox::warning(this, "Ошибка сохранения графика",
                             "Не удалось сохранить график:\n" + query.lastError().text());
    } else {
        logError("INFO", QString("График сохранен для пользователя ID: %1, точек: %2")
                             .arg(currentUserId).arg(points.size()),
                 "saveGraphToDB::success");
    }
}

QVector<QPointF> WebGraphApp::loadGraphFromDB()
{
    QVector<QPointF> points;

    if (!isUserLoggedIn || currentUserId == -1) {
        logError("WARNING", "Попытка загрузки графика без авторизации", "loadGraphFromDB::notLoggedIn");
        return points;
    }

    logError("INFO", QString("Загрузка графика для пользователя ID: %1").arg(currentUserId),
             "loadGraphFromDB");

    QSqlQuery query;
    query.prepare("SELECT points FROM graphs WHERE user_id = :user_id ORDER BY id DESC LIMIT 1");
    query.bindValue(":user_id", currentUserId);

    if (!query.exec()) {
        logError("DATABASE", QString("Ошибка загрузки графика: %1")
                                 .arg(query.lastError().text()),
                 "loadGraphFromDB::selectQuery");
        QMessageBox::warning(this, "Ошибка загрузки графика",
                             "Ошибка загрузки графика:\n" + query.lastError().text());
        return points;
    }

    if (query.next()) {
        QString pointsStr = query.value(0).toString();
        QStringList pairs = pointsStr.split(";", Qt::SkipEmptyParts);
        for (const QString &pair : pairs) {
            QStringList xy = pair.split(",");
            if (xy.size() == 2) {
                bool okX, okY;
                double x = xy[0].toDouble(&okX);
                double y = xy[1].toDouble(&okY);
                if (okX && okY) {
                    points.append(QPointF(x, y));
                }
            }
        }
        logError("INFO", QString("Загружено %1 точек из базы данных").arg(points.size()),
                 "loadGraphFromDB::loaded");
    } else {
        logError("INFO", "Графики не найдены в базе данных", "loadGraphFromDB::notFound");
    }

    return points;
}

void WebGraphApp::on_registerButton_clicked()
{
    QString username = ui->usernameEdit->text();
    QString password = ui->passwordEdit->text();

    if (username.isEmpty() || password.isEmpty()) {
        logError("VALIDATION", "Пустое имя пользователя или пароль", "on_registerButton_clicked");
        QMessageBox::warning(this, "Ошибка", "Введите имя пользователя и пароль");
        return;
    }

    if (username.length() < 3) {
        logError("VALIDATION", "Имя пользователя слишком короткое", "on_registerButton_clicked");
        QMessageBox::warning(this, "Ошибка", "Имя пользователя должно содержать минимум 3 символа");
        return;
    }

    if (password.length() < 6) {
        logError("VALIDATION", "Пароль слишком короткий", "on_registerButton_clicked");
        QMessageBox::warning(this, "Ошибка", "Пароль должен содержать минимум 6 символов");
        return;
    }

    if (registerUser(username, password)) {
        logError("INFO", QString("Регистрация завершена успешно: %1").arg(username),
                 "on_registerButton_clicked::success");
        QMessageBox::information(this, "Успех", "Пользователь зарегистрирован");
        ui->usernameEdit->clear();
        ui->passwordEdit->clear();
    }
}

void WebGraphApp::on_loginButton_clicked()
{
    QString username = ui->usernameEdit->text();
    QString password = ui->passwordEdit->text();

    if (username.isEmpty() || password.isEmpty()) {
        logError("VALIDATION", "Пустое имя пользователя или пароль при входе", "on_loginButton_clicked");
        QMessageBox::warning(this, "Ошибка", "Введите имя пользователя и пароль");
        return;
    }

    loginUser(username, password);
}

void WebGraphApp::on_startServerButton_clicked()
{
    int port = ui->portSpinBox->value();
    logError("INFO", QString("Запуск веб-сервера на порту: %1").arg(port), "on_startServerButton_clicked");

    if (webServer->startServer(port)) {
        isServerRunning = true;
        updateServerStatus();
        logError("INFO", QString("Веб-сервер успешно запущен на порту %1").arg(port),
                 "on_startServerButton_clicked::success");
        QMessageBox::information(this, "Успех",
                                 QString("Веб-сервер запущен на порту %1\n"
                                         "Доступен по адресу:\n"
                                         "http://localhost:%1\n"
                                         "http://ваш-ip:%1").arg(port));
    } else {
        logError("NETWORK", QString("Не удалось запустить сервер: %1").arg(webServer->errorString()),
                 "on_startServerButton_clicked::failure");
        QMessageBox::critical(this, "Ошибка",
                              "Не удалось запустить сервер:\n" + webServer->errorString());
    }
}

void WebGraphApp::on_stopServerButton_clicked()
{
    logError("INFO", "Остановка веб-сервера", "on_stopServerButton_clicked");
    webServer->stopServer();
    isServerRunning = false;
    updateServerStatus();
    logError("INFO", "Веб-сервер остановлен", "on_stopServerButton_clicked::stopped");
    QMessageBox::information(this, "Информация", "Веб-сервер остановлен");
}

void WebGraphApp::updateServerStatus()
{
    if (isServerRunning) {
        ui->serverStatusLabel->setText("Статус: Сервер запущен");
        ui->serverStatusLabel->setStyleSheet("color: green; font-weight: bold;");
        ui->startServerButton->setEnabled(false);
        ui->stopServerButton->setEnabled(true);
    } else {
        ui->serverStatusLabel->setText("Статус: Сервер остановлен");
        ui->serverStatusLabel->setStyleSheet("color: red; font-weight: bold;");
        ui->startServerButton->setEnabled(true);
        ui->stopServerButton->setEnabled(false);
    }
}
