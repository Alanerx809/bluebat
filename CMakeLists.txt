cmake_minimum_required(VERSION 3.21)

project(BlueBat VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_PREFIX_PATH "C:/msys64/ucrt64")

if(NOT WIN32)
    message(FATAL_ERROR "Windows only!")
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg)

qt_standard_project_setup()

qt_add_executable(BlueBat
    src/main.cpp

    src/bluetooth/DeviceTypes.h
    src/bluetooth/BluetoothManager.h
    src/bluetooth/BluetoothManager.cpp

    src/battery/BatteryReader.h
    src/battery/BatteryReader.cpp

    src/settings/SettingsWindow.h
    src/settings/SettingsWindow.cpp

    src/taskbar/TaskbarWidget.h
    src/taskbar/TaskbarWidget.cpp
)

qt_add_resources(BlueBat "icons"
    PREFIX "/icons"
    BASE "resources/icons"
    FILES
        resources/icons/icon.svg
        resources/icons/headphones.svg
        resources/icons/mouse.svg
        resources/icons/keyboard.svg
        resources/icons/gamepad.svg
        resources/icons/device.svg
        resources/icons/battery-low.svg
        resources/icons/battery-medium.svg
        resources/icons/battery-full.svg

)

target_include_directories(BlueBat PRIVATE src)

target_link_libraries(BlueBat PRIVATE
    Qt6::Widgets
    Qt6::Svg
    bthprops
    setupapi
    hid
    advapi32
)