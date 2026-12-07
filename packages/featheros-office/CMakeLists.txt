cmake_minimum_required(VERSION 3.25)
project(featheros-office VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets DBus Qml Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)

# The start screen: featheros-office, run as featheros-write, featheros-tables or
# featheros-slides
# (src/main.cpp), which hands any file straight to LibreOffice.
set(OFFICE_DATA ${CMAKE_INSTALL_FULL_DATADIR}/featheros-office)
qt_add_executable(featheros-office src/main.cpp)
target_compile_definitions(featheros-office PRIVATE
    FEATHEROS_OFFICE_VERSION="${PROJECT_VERSION}"
    FEATHEROS_OFFICE_DATA="${OFFICE_DATA}"
    QT_NO_KEYWORDS)

file(GLOB QML_SOURCES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} qml/*.qml)
foreach(file ${QML_SOURCES})
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()

qt_add_qml_module(featheros-office
    URI FeatherOS.Office
    QML_FILES ${QML_SOURCES}
    RESOURCES data/org.featheros.write.svg data/org.featheros.tables.svg data/org.featheros.slides.svg
    SOURCES src/office.cpp src/office.h
)
target_include_directories(featheros-office PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(featheros-office PRIVATE Qt6::Widgets Qt6::Gui Qt6::DBus Qt6::Qml Qt6::Quick Qt6::QuickControls2)

install(TARGETS featheros-office RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
foreach(link featheros-write featheros-tables featheros-slides)
    install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink featheros-office \$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}/${link})")
endforeach()
install(FILES data/org.featheros.write.svg data/org.featheros.tables.svg data/org.featheros.slides.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

# Templates with their card pictures, and the blank document each app
# starts from (templates/make-templates.py makes them all).
install(DIRECTORY templates/write templates/tables templates/default
    DESTINATION ${OFFICE_DATA}/templates
    FILES_MATCHING PATTERN "*.ott" PATTERN "*.ots" PATTERN "*.png")

set(LO ${CMAKE_INSTALL_PREFIX}/lib/libreoffice)

# The bundled configuration layer: LibreOffice reads every .xcd in
# share/registry, ordered by each file's dependencies.
# featheros.xcd names only LibreOffice's core. What needs Writer, Calc or Impress
# is in a file of its own, which debian/rules puts in that app's package:
# LibreOffice does not start if a layer names a part that is not installed.
install(FILES lo/registry/featheros.xcd lo/registry/featheros-write.xcd lo/registry/featheros-tables.xcd lo/registry/featheros-slides.xcd
    DESTINATION ${LO}/share/registry)
# The FeatherOS ribbons sit beside LibreOffice's own under new names, so
# LibreOffice updates never overwrite them.
install(FILES lo/ui/swriter/notebookbar_featheros.ui DESTINATION ${LO}/share/config/soffice.cfg/modules/swriter/ui)
install(FILES lo/ui/scalc/notebookbar_featheros.ui DESTINATION ${LO}/share/config/soffice.cfg/modules/scalc/ui)
install(FILES lo/ui/simpress/notebookbar_featheros.ui DESTINATION ${LO}/share/config/soffice.cfg/modules/simpress/ui)
# The File button's menu, which the ribbon names in its featheros-file-menu
# property.
install(FILES lo/popupmenu/swriter/featherosfile.xml DESTINATION ${LO}/share/config/soffice.cfg/modules/swriter/popupmenu)
install(FILES lo/popupmenu/scalc/featherosfile.xml DESTINATION ${LO}/share/config/soffice.cfg/modules/scalc/popupmenu)
install(FILES lo/popupmenu/simpress/featherosfile.xml DESTINATION ${LO}/share/config/soffice.cfg/modules/simpress/popupmenu)
# The Print dialog laid out as on the WritePrint board. LibreOffice reads it
# only from this path, which libreoffice-uiconfig-common owns, so the
# package diverts LibreOffice's copy (debian/preinst, debian/postrm).
install(FILES lo/ui/vcl/printdialog.ui DESTINATION ${LO}/share/config/soffice.cfg/vcl/ui)

# The FeatherOS icon themes, built from the line icons in lo/icons. LibreOffice
# finds icon themes as images_*.zip in share/config; featheros.xcd selects one.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB ICON_SOURCES CONFIGURE_DEPENDS lo/icons/svg/*.svg lo/icons/lucide/*.svg)
set(ICON_THEMES
    ${CMAKE_CURRENT_BINARY_DIR}/icons/images_featheros_svg.zip
    ${CMAKE_CURRENT_BINARY_DIR}/icons/images_featheros_dark_svg.zip)
add_custom_command(OUTPUT ${ICON_THEMES}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen-icons.py ${CMAKE_CURRENT_BINARY_DIR}/icons
    DEPENDS tools/gen-icons.py lo/icons/icons.txt ${ICON_SOURCES}
    VERBATIM)
add_custom_target(icon-themes ALL DEPENDS ${ICON_THEMES})
install(FILES ${ICON_THEMES} DESTINATION ${LO}/share/config)

# Unpacked bundled extensions in share/extensions are registered at start.
# This one carries the Basic library that sets the window titles, and in
# registry/ the commands' short UK names for the ribbons: LibreOffice reads
# an extension's settings after its language packs, whose own names would
# otherwise win. tools/gen-ribbons.py --label-files regenerates them.
install(DIRECTORY lo/extension/featheros-office DESTINATION ${LO}/share/extensions)

# Launchers under LibreOffice's own ids, so its windows, recent files and
# file types all find Write, Tables and Slides. featheros-app-names copies them into
# /usr/share/featheros/applications, ahead of the stock ones.
install(FILES launchers/libreoffice-writer.desktop launchers/libreoffice-calc.desktop launchers/libreoffice-impress.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/featheros/launchers)
install(FILES environment.d/70-featheros-office.conf DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/environment.d)

# Translations: i18n/<package>_<lang>.ts, compiled to .qm and loaded by
# FeatherOS.UI for the language chosen in Settings.
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
file(GLOB TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/i18n/*.ts)
set(QM_FILES)
foreach(ts ${TS_FILES})
    get_filename_component(name ${ts} NAME_WE)
    set(qm ${CMAKE_CURRENT_BINARY_DIR}/i18n/${name}.qm)
    add_custom_command(OUTPUT ${qm}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/i18n
        COMMAND Qt6::lrelease -silent ${ts} -qm ${qm}
        DEPENDS ${ts} VERBATIM)
    list(APPEND QM_FILES ${qm})
endforeach()
add_custom_target(translations ALL DEPENDS ${QM_FILES})
install(FILES ${QM_FILES} DESTINATION ${CMAKE_INSTALL_DATADIR}/featheros/translations)
