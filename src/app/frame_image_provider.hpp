#pragma once

#include <QImage>
#include <QQuickImageProvider>

class AppController;

// Serves the newest annotated preview frame to QML through image://frame/.
class FrameImageProvider : public QQuickImageProvider {
public:
    explicit FrameImageProvider(AppController* controller);

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

private:
    AppController* controller_ = nullptr;
};
