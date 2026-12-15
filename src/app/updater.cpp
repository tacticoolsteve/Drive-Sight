#include "updater.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QVersionNumber>

void Updater::show(int stage, QString text) {
    stage_ = stage;
    message_ = std::move(text);
    emit changed();
}

void Updater::get(const QString& url, qint64 limit, std::function<void(QByteArray)> callback) {
    QNetworkRequest request{QUrl(url)};
    request.setRawHeader("User-Agent", "Drive-Sight-Updater");
    request.setTransferTimeout(30000);
    auto* reply = network_.get(request);
    connect(reply, &QNetworkReply::downloadProgress, this, [this, reply, limit](qint64 n, qint64 total) {
        if (n > limit || total > limit) { reply->abort(); return; }
        if (limit > 2000000 && total > 0) show(1, QString("Downloading %1%").arg(n * 100 / total));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, limit, callback] {
        reply->deleteLater();
        if (reply->error() || reply->bytesAvailable() > limit ||
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
            show(0, "Update request failed. Check your connection and retry.");
            return;
        }
        callback(reply->readAll());
    });
}

void Updater::advance() {
    if (stage_ == 1) return;
    if (stage_ == 3) {
        if (!file_->seek(0) || QCryptographicHash::hash(file_->readAll(), QCryptographicHash::Sha256).toHex() != digest_) {
            show(0, "Installer verification failed.");
            return;
        }
        const auto path = file_->fileName();
        file_->close();
        if (!QProcess::startDetached(path, QStringList{})) {
            show(0, "Could not open Setup.");
            return;
        }
        file_->setAutoRemove(false);
        QCoreApplication::quit();
        return;
    }
    if (stage_ == 2) {
        show(1, "Downloading installer…");
        const auto base = "https://github.com/tacticoolsteve/Drive-Sight/releases/download/v" + version_ + "/";
        const auto name = "Drive-Sight-" + version_ + "-Setup.exe";
        get(base + name, 256 * 1024 * 1024, [this](QByteArray data) {
            if (QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != digest_) {
                show(0, "Installer checksum mismatch. Update cancelled.");
                return;
            }
            file_ = std::make_unique<QTemporaryFile>(QDir::tempPath() + "/Drive-Sight-XXXXXX.exe");
            if (!file_->open() || file_->write(data) != data.size() || !file_->flush()) {
                show(0, "Could not save the installer.");
                return;
            }
            show(3, "Verified. Setup closes this app and installs a Windows copy. Portable folders stay unchanged.");
        });
        return;
    }
    show(1, "Checking GitHub…");
    get("https://api.github.com/repos/tacticoolsteve/Drive-Sight/releases/latest", 2000000, [this](QByteArray data) {
        const auto release = QJsonDocument::fromJson(data).object();
        const auto tag = release["tag_name"].toString();
        if (!QRegularExpression("^v[0-9]+[.][0-9]+[.][0-9]+$").match(tag).hasMatch() ||
            release["draft"].toBool(true) || release["prerelease"].toBool(true)) {
            show(0, "No valid stable release found.");
            return;
        }
        version_ = tag.mid(1);
        if (QVersionNumber::fromString(version_) <= QVersionNumber::fromString(QCoreApplication::applicationVersion())) {
            show(0, "No newer stable release.");
            return;
        }
        const auto name = "Drive-Sight-" + version_ + "-Setup.exe";
        for (const auto& item : release["assets"].toArray()) {
            const auto asset = item.toObject();
            if (asset["name"].toString() != name) continue;
            const auto digest = asset["digest"].toString();
            if (!QRegularExpression("^sha256:[0-9a-f]{64}$").match(digest).hasMatch()) break;
            digest_ = digest.mid(7).toLatin1();
            show(2, "Version " + version_ + " available");
            return;
        }
        show(0, "No verifiable installer found.");
    });
}
