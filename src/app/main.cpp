#include "app_controller.hpp"
#include "updater.hpp"
#include "hotkeys.hpp"
#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>
#endif
#include "frame_image_provider.hpp"

#include <QEventLoop>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
#ifdef _WIN32
    _putenv_s("OPENCV_VIDEOIO_MSMF_ENABLE_HW_TRANSFORMS", "0");
#endif
    bool smokeTest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke-test") {
            smokeTest = true;
        }
    }

    if (smokeTest) {
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
            qputenv("QT_QPA_PLATFORM", "offscreen");
        }
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    } else if (qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen" ||
               qEnvironmentVariable("DRIVESIGHT_SOFTWARE_RENDERER") == "1") {
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCoreApplication::setOrganizationName(QStringLiteral("DriveSight"));
    QCoreApplication::setApplicationName(QStringLiteral("Drive-Sight"));
    QCoreApplication::setApplicationVersion(QStringLiteral(DRIVESIGHT_VERSION));

    QGuiApplication application(argc, argv);
    application.setWindowIcon(QIcon(QStringLiteral(":/icons/DriveSight.png")));

    if (smokeTest) {
        try {
            const auto path = QDir(application.applicationDirPath()).filePath(
                "assets/models/face_detection_yunet_2023mar.onnx");
            drivesight::vision::FaceDetector detector(path.toStdString());
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            return 2;
        }
    }
    AppController controller;
    Hotkeys hotkeys(controller);
    Updater updater;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("updates", &updater);
    engine.rootContext()->setContextProperty("hotkeys", &hotkeys);
    engine.addImageProvider(QStringLiteral("frame"), new FrameImageProvider(&controller));
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);

    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        std::cerr << "Drive-Sight failed to load its QML interface\n";
        return 1;
    }

#ifdef _WIN32
    if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
        const auto hwnd = reinterpret_cast<HWND>(window->winId());
        const BOOL dark = TRUE;
        const COLORREF caption = RGB(12, 16, 22);
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &caption, sizeof(caption));
    }
#endif
    if (smokeTest) {
        const QByteArray smokePlatform = qgetenv("QT_QPA_PLATFORM");
        std::cout << "Drive-Sight QML smoke test started; window loaded using "
                  << (smokePlatform.isEmpty() ? "default" : smokePlatform.constData())
                  << " platform\n";
        const QString screenshotPath = qEnvironmentVariable("DRIVESIGHT_SMOKE_SCREENSHOT");
        if (!screenshotPath.isEmpty()) {
            const QString page = qEnvironmentVariable("DRIVESIGHT_SMOKE_PAGE");
            QTimer::singleShot(900, &application, [&engine, &application, screenshotPath, page]() {
                if (!engine.rootObjects().isEmpty()) {
                    if (auto* rootWindow = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
                        if (!page.isEmpty()) {
                            rootWindow->setProperty("currentPage", page.toInt());
                        }
                        // Keep the screenshot at the designed window size even on
                        // small virtual displays (for example a CI runner).
                        if (qEnvironmentVariableIsSet("DRIVESIGHT_SMOKE_COMPACT"))
                            rootWindow->resize(1000, 660);
                        else rootWindow->resize(1480, 920);
                        QCoreApplication::processEvents(QEventLoop::AllEvents, 300);
                        const QImage image = rootWindow->grabWindow();
                        if (!image.isNull()) {
                            image.save(screenshotPath);
                        }
                    }
                }
                application.quit();
            });
        } else {
            QTimer::singleShot(1500, &application, &QCoreApplication::quit);
        }
    }

    const int result = application.exec();
    if (smokeTest) {
        std::cout << "Drive-Sight QML smoke test finished with exit code " << result << '\n';
    }
    return result;
}

#ifdef _WIN32
#include <windows.h>

// CMake builds DriveSight as a Windows GUI application, so the MSVC linker
// looks for WinMain rather than the standard console entry point.
int WINAPI WinMain(HINSTANCE /*instance*/, HINSTANCE /*previous*/, LPSTR /*commandLine*/, int /*show*/) {
    return main(__argc, __argv);
}
#endif
