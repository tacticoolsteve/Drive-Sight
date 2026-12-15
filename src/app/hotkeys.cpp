#include "hotkeys.hpp"
#include "app_controller.hpp"
#include <QCoreApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QSettings>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
constexpr int base = 0x4510;
QString setting(int index) { return QString("hotkeys/%1/").arg(index); }
}

Hotkeys::Hotkeys(AppController& app) : app_(app) {
    auto* instance = QCoreApplication::instance();
    instance->installEventFilter(this);
    instance->installNativeEventFilter(this);
    QSettings settings;
    QStringList unavailable;
    for (int i = 0; i < 5; ++i) {
        const auto code = settings.value(setting(i)+"code").toUInt();
        const auto text = settings.value(setting(i)+"label").toString();
        if (!code) continue;
        assign(i, code, text);
        if (!codes_[i]) unavailable.append(text);
    }
    if (!unavailable.empty()) feedback_ = "Unavailable at startup: " + unavailable.join(", ");
}

Hotkeys::~Hotkeys() {
    QCoreApplication::instance()->removeNativeEventFilter(this);
    QCoreApplication::instance()->removeEventFilter(this);
#ifdef _WIN32
    for (int i = 0; i < 5; ++i) if (codes_[i]) UnregisterHotKey(nullptr, base+ids_[i]);
#endif
}

void Hotkeys::record(int i) {
    recording_ = i >= 0 && i < 5 ? i : -1;
    feedback_ = recording_ < 0 ? "" : "Press a key or combination. Escape cancels.";
    emit changed();
}

void Hotkeys::clear(int i) { assign(i, 0, "Unassigned"); }

void Hotkeys::assign(int i, unsigned code, const QString& label) {
    if (i < 0 || i >= 5) return;
    recording_ = -1;
    feedback_.clear();
#ifdef _WIN32
    if (codes_[i] != code) {
        for (int j = 0; code && j < 5; ++j) {
            if (codes_[j] == code) {
                feedback_ = label + " is already assigned.";
                emit changed();
                return;
            }
        }
        const int next = ids_[i] == i ? i+5 : i;
        if (code && !RegisterHotKey(nullptr, base+next, (code >> 16) | MOD_NOREPEAT, code & 0xffff)) {
            const auto error = GetLastError();
            feedback_ = error == ERROR_ACCESS_DENIED
                ? "Windows denied global shortcut registration. Previous binding kept."
                : label + QString(" is reserved or unavailable (Windows %1). Previous binding kept.").arg(error);
            emit changed();
            return;
        }
        if (codes_[i]) UnregisterHotKey(nullptr, base+ids_[i]);
        ids_[i] = next;
    }
    codes_[i] = code;
    labels_[i] = label;
    QSettings settings;
    settings.setValue(setting(i)+"code", code);
    settings.setValue(setting(i)+"label", label);
#else
    feedback_ = "Global bindings require Windows.";
#endif
    emit changed();
}

bool Hotkeys::eventFilter(QObject*, QEvent* event) {
    if (recording_ < 0) return false;
    if (event->type() == QEvent::ApplicationDeactivate) record(-1);
    if (event->type() == QEvent::ShortcutOverride) { event->accept(); return true; }
    if (event->type() != QEvent::KeyPress) return false;
    auto* key = static_cast<QKeyEvent*>(event);
    if (key->isAutoRepeat()) return true;
    if (key->key() == Qt::Key_Escape) { record(-1); return true; }
#ifdef _WIN32
    const auto vk = key->nativeVirtualKey();
    if (!vk || vk > 255 || (vk >= VK_SHIFT && vk <= VK_MENU) ||
        (vk >= VK_LSHIFT && vk <= VK_RMENU) || vk == VK_LWIN || vk == VK_RWIN) return true;
    const auto m = key->modifiers();
    const unsigned mods = ((m & Qt::ControlModifier) ? MOD_CONTROL : 0) |
        ((m & Qt::ShiftModifier) ? MOD_SHIFT : 0) | ((m & Qt::AltModifier) ? MOD_ALT : 0) |
        ((m & Qt::MetaModifier) ? MOD_WIN : 0);
    assign(recording_, (mods << 16) | vk, QKeySequence(key->keyCombination()).toString(QKeySequence::NativeText));
#endif
    return true;
}

bool Hotkeys::nativeEventFilter(const QByteArray&, void* message, qintptr*) {
#ifdef _WIN32
    const auto* msg = static_cast<MSG*>(message);
    if (msg->message != WM_HOTKEY) return false;
    const int id = static_cast<int>(msg->wParam) - base;
    const int i = id % 5;
    if (id < 0 || id >= 10 || ids_[i] != id || !codes_[i]) return false;
    if (recording_ >= 0) {
        feedback_ = "That shortcut is already assigned.";
        recording_ = -1;
        emit changed();
    } else app_.shortcut(i);
    return true;
#else
    Q_UNUSED(message)
    return false;
#endif
}
