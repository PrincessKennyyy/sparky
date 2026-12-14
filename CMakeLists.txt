
cmake_minimum_required(VERSION 3.19)

project(sparky LANGUAGES CXX)

find_package(
    Qt6 6.5 REQUIRED
    COMPONENTS
        Core
        Widgets
        WebEngineWidgets
        WebChannel
        Network
)

qt_standard_project_setup()

set(CMAKE_AUTORCC ON)

qt_add_executable(sparky
    WIN32 MACOSX_BUNDLE

    main.cpp
    mainwindow.cpp
    mainwindow.h

    map/skymapwidget.cpp
    map/skymapwidget.h

    map/mapbridge.cpp
    map/mapbridge.h

    map/services/objectresolver.cpp
    map/services/objectresolver.h

    resources/sparky.qrc
)

target_compile_features(sparky PRIVATE cxx_std_20)

set_target_properties(sparky PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(sparky
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::WebEngineWidgets
        Qt6::WebChannel
        Qt6::Network
)

install(TARGETS sparky
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET sparky
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)

install(SCRIPT ${deploy_script})
