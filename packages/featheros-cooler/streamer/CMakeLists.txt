# featheros-cooler-faces: draws the chosen face on the cooler's screen from the
# person's session. Built as part of featheros-cooler, after faces/.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui DBus OpenGL Qml Quick)
find_package(KF6Config REQUIRED)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6IdleTime REQUIRED)

qt_add_executable(featheros-cooler-faces-streamer
    main.cpp
    streamer.cpp streamer.h
    session.cpp session.h
    games.cpp games.h
    ../faces/render/facerenderer.cpp ../faces/render/facerenderer.h
)
# The target is named apart from the faces' QML module; the program is not.
set_target_properties(featheros-cooler-faces-streamer PROPERTIES
    OUTPUT_NAME featheros-cooler-faces
    QT_QML_MODULE_NO_IMPORT_SCAN TRUE
)
qt_add_resources(featheros-cooler-faces-streamer "streamer"
    PREFIX /featheros-cooler-faces
    FILES Theme.qml
)
target_include_directories(featheros-cooler-faces-streamer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../faces/render)
target_compile_definitions(featheros-cooler-faces-streamer PRIVATE QT_NO_KEYWORDS)
target_link_libraries(featheros-cooler-faces-streamer PRIVATE
    Qt6::Gui Qt6::DBus Qt6::OpenGL Qt6::Qml Qt6::Quick
    KF6::ConfigCore KF6::CoreAddons KF6::IdleTime
    featheros-cooler-facesplugin featheros-cooler-client featheros-cooler-sensors
)

install(TARGETS featheros-cooler-faces-streamer RUNTIME DESTINATION libexec/featheros)
install(FILES featheros-cooler-faces.service DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)
