cmake_minimum_required(VERSION 3.10)
project(client)

# Установка путей для MSYS2
set(MSYS2_PREFIX "H:/msys2/mingw64")  # или "C:/msys64/ucrt64" в зависимости от вашего окружения

# Настройка компилятора
set(CMAKE_C_COMPILER "${MSYS2_PREFIX}/bin/gcc.exe")
set(CMAKE_CXX_COMPILER "${MSYS2_PREFIX}/bin/g++.exe")

set(CMAKE_GENERATOR "MSYS Makefiles" CACHE INTERNAL "")

set(CMAKE_CXX_STANDARD 17)  # GStreamer и Qt 5/6 требуют C++17
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt5 COMPONENTS Core Widgets OpenGL REQUIRED)

# Пути для pkg-config
set(ENV{PKG_CONFIG_PATH} "${MSYS2_PREFIX}/lib/pkgconfig")
find_package(PkgConfig REQUIRED)
pkg_check_modules(GSTREAMER REQUIRED gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0 gstreamer-rtp-1.0 gstreamer-plugins-bad-1.0)

add_executable(heartbeat ${CMAKE_SOURCE_DIR}/heartbeat.cpp)
add_executable(text_server ${CMAKE_SOURCE_DIR}/text_client.cpp)

add_executable(client
    ${CMAKE_SOURCE_DIR}/main.cpp
    ${CMAKE_SOURCE_DIR}/src/client.cpp
    ${CMAKE_SOURCE_DIR}/src/video_widget.cpp
    ${CMAKE_SOURCE_DIR}/src/main_window.cpp
    ${CMAKE_SOURCE_DIR}/src/keyboard_handler.cpp
    ${CMAKE_SOURCE_DIR}/include/video_widget.h
    ${CMAKE_SOURCE_DIR}/include/keyboard_handler.h
    ${CMAKE_SOURCE_DIR}/include/main_window.h
    ${CMAKE_SOURCE_DIR}/include/client.h
)

target_link_libraries(client
    PRIVATE
    Qt5::Core
    Qt5::Widgets
    ${GSTREAMER_LIBRARIES}
)

target_link_libraries(heartbeat ${GSTREAMER_LIBRARIES})
target_link_libraries(text_server ${GSTREAMER_LIBRARIES})

if(WIN32)
    target_link_libraries(heartbeat ws2_32)
    
    # Для MSYS2/MinGW нужен pthread
    target_link_libraries(heartbeat pthread)
endif()

# Linux специфичные настройки
if(UNIX AND NOT APPLE)
    target_link_libraries(heartbeat pthread)
endif()

target_include_directories(client PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GSTREAMER_INCLUDE_DIRS}
    ${Qt5_INCLUDE_DIRS}
)

target_include_directories(heartbeat PRIVATE ${GSTREAMER_INCLUDE_DIRS})
target_include_directories(text_server PRIVATE ${GSTREAMER_INCLUDE_DIRS})

target_compile_definitions(heartbeat PRIVATE ${GSTREAMER_CFLAGS_OTHER})
target_compile_definitions(text_server PRIVATE ${GSTREAMER_CFLAGS_OTHER})
target_compile_options(client PRIVATE ${GSTREAMER_CFLAGS_OTHER})