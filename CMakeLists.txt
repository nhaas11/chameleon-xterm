cmake_minimum_required(VERSION 3.20)
project(chameleon-xterm VERSION 0.2 LANGUAGES CXX)

set(QT_MIN_VERSION 6.5)
set(KF_MIN_VERSION 6.0)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Widgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS CoreAddons Parts Wallet)

add_library(chameleon-xterm-servers STATIC src/servers.cpp)
target_link_libraries(chameleon-xterm-servers PUBLIC Qt6::Core)

add_executable(chameleon-xterm src/main.cpp src/mainwindow.cpp src/linenumbers.cpp)
target_compile_definitions(chameleon-xterm PRIVATE CHAMELEON_XTERM_VERSION="${PROJECT_VERSION}")
target_link_libraries(chameleon-xterm PRIVATE chameleon-xterm-servers Qt6::Widgets KF6::CoreAddons KF6::Parts KF6::Wallet)

install(TARGETS chameleon-xterm ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES chameleon-xterm.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES chameleon-xterm.svg DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)

if(BUILD_TESTING)
    add_executable(test-servers tests/test_servers.cpp)
    target_link_libraries(test-servers PRIVATE chameleon-xterm-servers)
    add_test(NAME servers COMMAND test-servers)
    add_executable(test-linenumbers tests/test_linenumbers.cpp)
    target_link_libraries(test-linenumbers PRIVATE Qt6::Widgets)
    add_test(NAME linenumbers COMMAND test-linenumbers)
endif()
