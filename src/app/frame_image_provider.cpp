#include "frame_image_provider.hpp"

#include "app_controller.hpp"

FrameImageProvider::FrameImageProvider(AppController* controller)
    : QQuickImageProvider(QQuickImageProvider::Image), controller_(controller) {}

QImage FrameImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    Q_UNUSED(id);
    if (!controller_) {
        return {};
    }
    QImage image = controller_->previewImage();
    if (image.isNull()) {
        return {};
    }
    if (requestedSize.isValid() && requestedSize.width() > 0 && requestedSize.height() > 0) {
        image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (size) {
        *size = image.size();
    }
    return image;
}
