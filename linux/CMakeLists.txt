# Esp-32-S3-Teclado-Mouse — app para Linux
# Copyright (c) 2026 Alexandre Ferreira
# https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
# Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.19)
project(esp32-teclado-mouse VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Bluetooth DBus Gui)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
pkg_get_variable(PROTOCOLOS_WAYLAND wayland-protocols pkgdatadir)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)

# Gera o código C dos protocolos do Wayland usados para prender o cursor.
set(PROTOCOLOS_GERADOS)
foreach(nome IN ITEMS pointer-constraints relative-pointer)
    set(xml ${PROTOCOLOS_WAYLAND}/unstable/${nome}/${nome}-unstable-v1.xml)
    set(base ${CMAKE_CURRENT_BINARY_DIR}/${nome}-unstable-v1)
    add_custom_command(
        OUTPUT ${base}-client-protocol.h ${base}-protocol.c
        COMMAND ${WAYLAND_SCANNER} client-header ${xml} ${base}-client-protocol.h
        COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${base}-protocol.c
        DEPENDS ${xml})
    list(APPEND PROTOCOLOS_GERADOS ${base}-client-protocol.h ${base}-protocol.c)
endforeach()
qt_standard_project_setup()

qt_add_executable(esp32-teclado-mouse
    src/main.cpp
    src/protocolo.h
    src/bluez.h src/bluez.cpp
    src/conexao.h src/conexao.cpp
    src/areacontrole.h src/areacontrole.cpp
    src/janelaprincipal.h src/janelaprincipal.cpp
    src/travaponteiro.h src/travaponteiro.cpp
    ${PROTOCOLOS_GERADOS}
)
target_include_directories(esp32-teclado-mouse PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(esp32-teclado-mouse PRIVATE APP_VERSION="${PROJECT_VERSION}")

qt_add_resources(esp32-teclado-mouse "icone"
    PREFIX "/"
    BASE "resources"
    FILES resources/esp32-teclado-mouse.svg
)

target_compile_options(esp32-teclado-mouse PRIVATE -Wall -Wextra)
target_link_libraries(esp32-teclado-mouse PRIVATE Qt6::Widgets Qt6::Bluetooth Qt6::DBus Qt6::GuiPrivate PkgConfig::WAYLAND)

include(GNUInstallDirs)
install(TARGETS esp32-teclado-mouse RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/esp32-teclado-mouse.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES resources/esp32-teclado-mouse.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
