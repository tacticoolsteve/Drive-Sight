#pragma once
#include <QNetworkAccessManager>
#include <QObject>
#include <QTemporaryFile>
#include <functional>
#include <memory>

class Updater final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(int stage READ stage NOTIFY changed)
public:
    QString message() const { return message_; }
    int stage() const { return stage_; }
    Q_INVOKABLE void advance();
signals:
    void changed();
private:
    void show(int stage, QString text);
    void get(const QString& url, qint64 limit, std::function<void(QByteArray)> callback);
    QNetworkAccessManager network_;
    QString message_;
    QString version_;
    QByteArray digest_;
    std::unique_ptr<QTemporaryFile> file_;
    int stage_ = 0;
};
