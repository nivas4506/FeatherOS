cmake_minimum_required(VERSION 3.22)
project(featheros-link VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus Network)
find_package(Qt6Keychain REQUIRED)
find_package(OpenSSL 3 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(OPUS REQUIRED IMPORTED_TARGET opus)
include(GNUInstallDirs)

# The protocol and the service, shared by the daemon and featheros-link-peer.
add_library(linkcore STATIC
    src/beacon.cpp src/beacon.h
    src/callaudio.cpp src/callaudio.h
    src/clipboard.cpp src/clipboard.h
    src/connection.cpp src/connection.h
    src/crypto.cpp src/crypto.h
    src/findme.cpp src/findme.h
    src/hotspot.cpp src/hotspot.h
    src/media.cpp src/media.h
    src/notifications.cpp src/notifications.h
    src/packet.cpp src/packet.h
    src/pairing.cpp src/pairing.h
    src/payload.cpp src/payload.h
    src/service.cpp src/service.h
    src/share.cpp src/share.h
    src/store.cpp src/store.h
    src/telephony.cpp src/telephony.h
)
target_link_libraries(linkcore PUBLIC Qt6::Core Qt6::DBus Qt6::Network qt6keychain OpenSSL::Crypto OpenSSL::SSL PkgConfig::OPUS)

add_executable(featheros-link src/main.cpp)
target_link_libraries(featheros-link PRIVATE linkcore)

add_executable(featheros-link-peer tools/peer.cpp)
target_link_libraries(featheros-link-peer PRIVATE linkcore)

# Phone approval for root actions: the checker the PAM side runs, and the
# registry of phones allowed to approve (installed under two names).
add_executable(featheros-link-approve tools/approve.cpp)
target_link_libraries(featheros-link-approve PRIVATE linkcore)
add_executable(featheros-link-approvers tools/approvers.cpp)
target_link_libraries(featheros-link-approvers PRIVATE linkcore)

# "Send to your phone" in Share menus, on the desktop only.
find_package(Qt6 COMPONENTS Gui QUIET)
find_package(KF6Purpose QUIET)
find_package(KF6CoreAddons QUIET)
if(KF6Purpose_FOUND AND KF6CoreAddons_FOUND)
    add_library(featheroslinkplugin MODULE purpose/featheroslinkplugin.cpp)
    set_target_properties(featheroslinkplugin PROPERTIES PREFIX "")
    target_link_libraries(featheroslinkplugin PRIVATE KF6::Purpose KF6::CoreAddons Qt6::DBus)
    install(TARGETS featheroslinkplugin DESTINATION ${CMAKE_INSTALL_LIBDIR}/qt6/plugins/kf6/purpose)
endif()

# phone:/ for Files, on the desktop only.
find_package(KF6KIO QUIET)
if(KF6KIO_FOUND)
    add_library(kio_phone MODULE kio/phoneworker.cpp)
    set_target_properties(kio_phone PROPERTIES PREFIX "" OUTPUT_NAME phone)
    target_link_libraries(kio_phone PRIVATE KF6::KIOCore Qt6::DBus)
    install(TARGETS kio_phone DESTINATION ${CMAKE_INSTALL_LIBDIR}/qt6/plugins/kf6/kio)
endif()

install(TARGETS featheros-link DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/featheros)
install(TARGETS featheros-link-peer DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS featheros-link-approve DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/featheros)
install(PROGRAMS $<TARGET_FILE:featheros-link-approvers> DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/featheros RENAME featheros-link-approvers-add)
install(PROGRAMS $<TARGET_FILE:featheros-link-approvers> DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/featheros RENAME featheros-link-approvers-remove)
install(FILES data/org.featheros.link.policy DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
install(FILES data/org.featheros.Link.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/interfaces)
install(FILES data/featheros-link.service DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)
install(FILES data/org.featheros.Link.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
# NetworkManager ignores a profile anyone but root can read.
install(FILES data/phone-link-usb.nmconnection DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/NetworkManager/system-connections
    PERMISSIONS OWNER_READ OWNER_WRITE)

option(BUILD_TESTING "Build the self-test" ON)
if(BUILD_TESTING)
    enable_testing()
    add_executable(featheros-link-selftest tests/selftest.cpp)
    target_link_libraries(featheros-link-selftest PRIVATE linkcore)
    add_test(NAME selftest COMMAND featheros-link-selftest)
endif()
