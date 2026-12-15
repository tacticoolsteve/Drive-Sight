cmake_minimum_required(VERSION 3.24)

project(DriveSight VERSION 0.3.1 LANGUAGES CXX)
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    enable_language(C)
    add_library(NPClient64 SHARED client/NPClient.c)
    set_target_properties(NPClient64 PROPERTIES C_STANDARD 11 PREFIX "" MSVC_RUNTIME_LIBRARY MultiThreaded)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CTest)
include(GNUInstallDirs)

option(DRIVESIGHT_BUILD_VISION "Build the OpenCV vision and camera libraries" ON)
option(DRIVESIGHT_BUILD_APPS "Build the Qt desktop application" ON)
option(DRIVESIGHT_BUILD_TESTS "Build automated tests" ON)

if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
    enable_language(RC)
endif()

function(drivesight_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Core: tracking math, filtering, calibration, protocols. No UI dependencies.
# ---------------------------------------------------------------------------
add_library(drivesight_core STATIC
    src/core/src/rotation.cpp
    src/core/src/response_curve.cpp
    src/core/src/one_euro_filter.cpp
    src/core/src/tracking_pipeline.cpp
    src/core/src/protocol.cpp
)
target_include_directories(drivesight_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/include"
)
target_compile_features(drivesight_core PUBLIC cxx_std_20)
drivesight_enable_warnings(drivesight_core)
if(WIN32)
    target_link_libraries(drivesight_core PUBLIC ws2_32)
endif()

# Copy runtime assets next to the build tree. They are small and versioned.
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/assets/models"
     DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/assets")

# ---------------------------------------------------------------------------
# Vision: webcam capture, YuNet landmark detection, PnP head pose estimation.
# ---------------------------------------------------------------------------
set(DRIVESIGHT_HAVE_VISION OFF)
if(DRIVESIGHT_BUILD_VISION)
    find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs calib3d objdetect videoio)
    if(OpenCV_FOUND)
        message(STATUS "Drive-Sight OpenCV: ${OpenCV_VERSION}")
        set(DRIVESIGHT_HAVE_VISION ON)
        add_library(drivesight_vision STATIC
            src/vision/src/camera.cpp
            src/vision/src/eyes.cpp
            src/vision/src/face_detector.cpp
            src/vision/src/head_pose_solver.cpp
            src/vision/src/tracking_engine.cpp
        )
        target_include_directories(drivesight_vision PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/src/vision/include"
            ${OpenCV_INCLUDE_DIRS}
        )
        target_link_libraries(drivesight_vision PUBLIC drivesight_core ${OpenCV_LIBS})
        drivesight_enable_warnings(drivesight_vision)
        if(WIN32)
            target_link_libraries(drivesight_vision PUBLIC mf mfplat mfreadwrite mfuuid ole32 propsys)
        endif()
    else()
        message(WARNING "OpenCV was not found. Vision and desktop application targets are disabled.")
    endif()
endif()

# ---------------------------------------------------------------------------
# Native Qt Quick application
# ---------------------------------------------------------------------------
set(DRIVESIGHT_HAVE_APP OFF)
if(DRIVESIGHT_BUILD_APPS AND DRIVESIGHT_HAVE_VISION)
    find_package(Qt6 6.8 QUIET COMPONENTS Network Quick Gui Qml QuickControls2)
    if(Qt6_FOUND)
        message(STATUS "Drive-Sight Qt: ${Qt6_VERSION}")
        set(DRIVESIGHT_HAVE_APP ON)
        set(CMAKE_AUTOMOC ON)
        set(CMAKE_AUTORCC ON)

        add_executable(drive_sight WIN32
            src/app/main.cpp
            src/app/hotkeys.cpp
            src/app/hotkeys.hpp
            src/app/updater.hpp
            src/app/updater.cpp
            src/app/app_controller.hpp
            src/app/app_controller.cpp
            src/app/frame_image_provider.hpp
            src/app/frame_image_provider.cpp
            src/app/resources.qrc
        )
        set_target_properties(drive_sight PROPERTIES OUTPUT_NAME "DriveSight")
        if(WIN32)
            file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/app/assets/DriveSight.ico" DRIVESIGHT_ICON_PATH_RAW)
            string(REPLACE "\\" "\\\\" DRIVESIGHT_ICON_PATH "${DRIVESIGHT_ICON_PATH_RAW}")
            configure_file("${CMAKE_CURRENT_SOURCE_DIR}/src/app/windows_app.rc.in"
                           "${CMAKE_CURRENT_BINARY_DIR}/windows_app.rc" @ONLY)
            target_link_libraries(drive_sight PRIVATE dwmapi iphlpapi shell32 user32)
            target_sources(drive_sight PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows_app.rc")
        endif()
        target_include_directories(drive_sight PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
        )
        target_link_libraries(drive_sight PRIVATE
            drivesight_vision
            drivesight_core
            Qt6::Quick
            Qt6::Network
            Qt6::QuickControls2
            Qt6::Gui
            Qt6::Qml
        )
        target_compile_definitions(drive_sight PRIVATE
            DRIVESIGHT_VERSION="${PROJECT_VERSION}"
        )
        drivesight_enable_warnings(drive_sight)

        if(WIN32)
            add_custom_command(TARGET drive_sight POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
                    "$<TARGET_FILE_DIR:drive_sight>/assets"
            )
        endif()
    else()
        message(WARNING "Qt 6 (Quick, Gui, Qml, QuickControls2) was not found. The desktop application is disabled.")
    endif()
endif()

# ---------------------------------------------------------------------------
# Tools
# ---------------------------------------------------------------------------
add_executable(drive_sight_udp_receiver src/tools/udp_receiver.cpp)
target_link_libraries(drive_sight_udp_receiver PRIVATE drivesight_core)
drivesight_enable_warnings(drive_sight_udp_receiver)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(DRIVESIGHT_BUILD_TESTS)
    if(TARGET NPClient64)
        add_executable(client_tests tests/client_tests.cpp)
        target_link_libraries(client_tests PRIVATE drivesight_core)
        add_dependencies(client_tests NPClient64)
        add_test(NAME client_tests COMMAND client_tests)
    endif()
    add_executable(drive_sight_core_tests tests/core_tests.cpp)
    target_link_libraries(drive_sight_core_tests PRIVATE drivesight_core)
    drivesight_enable_warnings(drive_sight_core_tests)
    add_test(NAME drive_sight_core_tests COMMAND drive_sight_core_tests)

    if(DRIVESIGHT_HAVE_VISION)
        add_executable(drive_sight_vision_tests tests/vision_tests.cpp)
        target_link_libraries(drive_sight_vision_tests PRIVATE drivesight_vision)
        drivesight_enable_warnings(drive_sight_vision_tests)
        set(DRIVESIGHT_TEST_MODEL
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/face_detection_yunet_2023mar.onnx")
        set(DRIVESIGHT_TEST_IMAGE "${CMAKE_CURRENT_SOURCE_DIR}/assets/testdata/portrait.jpg")
        add_test(NAME drive_sight_vision_tests
                 COMMAND drive_sight_vision_tests "${DRIVESIGHT_TEST_MODEL}" "${DRIVESIGHT_TEST_IMAGE}")
    endif()
endif()
