#pragma once
#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QStringList>
#include <array>

class AppController;

class Hotkeys final : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(QStringList bindings MEMBER labels_ NOTIFY changed)
    Q_PROPERTY(QString feedback MEMBER feedback_ NOTIFY changed)
    Q_PROPERTY(int recording MEMBER recording_ NOTIFY changed)
public:
    explicit Hotkeys(AppController& app);
    ~Hotkeys() override;
    Q_INVOKABLE void record(int index);
    Q_INVOKABLE void clear(int index);
    bool eventFilter(QObject*, QEvent*) override;
    bool nativeEventFilter(const QByteArray&, void*, qintptr*) override;
signals:
    void changed();
private:
    void assign(int index, unsigned code, const QString& label);
    AppController& app_;
    std::array<unsigned,5> codes_{};
    std::array<int,5> ids_{0,1,2,3,4};
    QStringList labels_{"Unassigned","Unassigned","Unassigned","Unassigned","Unassigned"};
    QString feedback_;
    int recording_ = -1;
};
