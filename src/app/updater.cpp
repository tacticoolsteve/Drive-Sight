#include "updater.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QDateTime>
#include <QtEndian>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

namespace {
bool validSetup(const QByteArray& bytes, qint64 size, const QByteArray& digest) {
    if (bytes.size() != size || size < 256 || !bytes.startsWith("MZ")) return false;
    const auto offset = qFromLittleEndian<quint32>(bytes.constData() + 60);
    return offset >= 64 && offset <= size - 24 &&
        bytes.mid(offset, 4) == QByteArray("PE\0\0", 4) &&
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex() == digest;
}

void logUpdate(const QString& path, const QString& result) {
    QFile log(QFileInfo(path).dir().filePath("update.log"));
    if (log.open(QIODevice::Append | QIODevice::Text))
        log.write((QDateTime::currentDateTimeUtc().toString(Qt::ISODate) + " " +
                   path + " " + result + "\n").toUtf8());
}
}

void Updater::manual() {
    QDesktopServices::openUrl(QUrl("https://github.com/tacticoolsteve/Drive-Sight/releases/latest"));
}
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
        QFile input(path_);
        if (!input.open(QIODevice::ReadOnly) || input.size() != size_ ||
            !validSetup(input.readAll(), size_, digest_)) {
            logUpdate(path_, "Final verification failed: " + input.errorString());
            show(0, "Installer missing or changed. Download again.");
            return;
        }
        input.close();
#ifdef _WIN32
        const auto native = QDir::toNativeSeparators(path_).toStdWString();
        SHELLEXECUTEINFOW launch{};
        launch.cbSize = sizeof(launch);
        launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
        launch.lpFile = native.c_str();
        launch.lpVerb = L"open";
        launch.lpParameters = L"/DRIVESIGHTUPDATE=1";
        launch.nShow = SW_SHOWNORMAL;
        for (;;) {
            if (ShellExecuteExW(&launch)) break;
            const auto code = GetLastError();
            const auto reason = QString("ShellExecuteExW %1 (%2) %3")
                .arg(QString::fromWCharArray(launch.lpVerb)).arg(code)
                .arg(QString::fromStdString(std::system_category().message(code)));
            logUpdate(path_, reason);
            if (code == ERROR_ELEVATION_REQUIRED && launch.lpVerb[0] == L'o') {
                launch.lpVerb = L"runas";
                continue;
            }
            show(3, reason + ". Retry or use Manual download.");
            return;
        }
        const DWORD wait = launch.hProcess ? WaitForSingleObject(launch.hProcess, 300) : WAIT_OBJECT_0;
        if (wait == WAIT_FAILED) logUpdate(path_, QString("Wait failed %1").arg(GetLastError()));
        DWORD exitCode = 0;
        if (launch.hProcess && wait == WAIT_OBJECT_0 && GetExitCodeProcess(launch.hProcess, &exitCode))
            logUpdate(path_, QString("Installer exited early %1").arg(exitCode));
        const bool started = wait == WAIT_TIMEOUT;
        if (launch.hProcess) CloseHandle(launch.hProcess);
        logUpdate(path_, "ShellExecuteExW " + QString::fromWCharArray(launch.lpVerb) +
                  (started ? " started" : " no active process"));
        if (started) QCoreApplication::quit();
        else show(3, "Setup ended early. Retry or use Manual download.");
#else
        show(0, "Windows Setup requires Windows.");
#endif
        return;
    }
    if (stage_ == 2) {
        show(1, "Downloading installer…");
        const auto base = "https://github.com/tacticoolsteve/Drive-Sight/releases/download/v" + version_ + "/";
        const auto name = "Drive-Sight-" + version_ + "-Setup.exe";
        get(base + name, 256 * 1024 * 1024, [this](QByteArray data) {
            if (!validSetup(data, size_, digest_)) {
                show(0, "Installer checksum mismatch. Update cancelled.");
                return;
            }
            const auto folder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/Updates";
            path_ = folder + "/Drive-Sight-" + version_ + "-Setup.exe";
            QSaveFile output(path_);
            if (!QDir().mkpath(folder) || !output.open(QIODevice::WriteOnly) ||
                output.write(data) != data.size() || !output.commit()) {
                logUpdate(path_, output.errorString());
                show(0, "Cannot save Setup. " + output.errorString());
                return;
            }
            logUpdate(path_, "Verified size, PE and SHA-256");
            show(3, "Verified. Setup closes this app and installs a Windows copy. Portable folders stay unchanged.");
        });
        return;
    }
    notes_.clear();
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
            size_ = asset["size"].toInteger();
            if (size_ < 256 || size_ > 256 * 1024 * 1024) break;
            notes_ = release["body"].toString().left(12000);
            digest_ = digest.mid(7).toLatin1();
            show(2, "Version " + version_ + " available");
            return;
        }
        show(0, "No verifiable installer found.");
    });
}
