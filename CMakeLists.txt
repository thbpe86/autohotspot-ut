cmake_minimum_required(VERSION 3.16)
project(autohotspot C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Click package name. Change the part after the dot to your own namespace
# before publishing; the daemon and the app both derive their paths from it.
set(APP_ID "autohotspot.thbpe86")

find_package(Qt5 REQUIRED COMPONENTS Core DBus Gui Qml Quick)

# Clickable passes the framework and architecture through the environment.
if(DEFINED ENV{SDK_FRAMEWORK})
    set(CLICK_FRAMEWORK "$ENV{SDK_FRAMEWORK}")
else()
    set(CLICK_FRAMEWORK "ubuntu-touch-24.04-1.x")
endif()

if(DEFINED ENV{ARCH})
    set(CLICK_ARCH "$ENV{ARCH}")
else()
    execute_process(COMMAND dpkg-architecture -qDEB_HOST_ARCH
                    OUTPUT_VARIABLE CLICK_ARCH
                    OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()

add_compile_definitions(APP_ID="${APP_ID}" QT_NO_KEYWORDS)

# --- shared code (used by the daemon, the app and the tests) ---
add_library(autohotspot-common STATIC
    src/common/Config.cpp
    src/common/BluetoothMonitor.cpp
    src/common/HotspotController.cpp
    src/common/HotspotPolicy.cpp
)
target_include_directories(autohotspot-common PUBLIC src/common)
target_link_libraries(autohotspot-common PUBLIC Qt5::Core Qt5::DBus)

# --- background daemon ---
add_executable(autohotspotd src/daemon/main.cpp)
target_link_libraries(autohotspotd PRIVATE autohotspot-common)

# --- settings UI ---
add_executable(autohotspot
    src/app/main.cpp
    src/app/Backend.cpp
    qml/qml.qrc
)
target_link_libraries(autohotspot PRIVATE autohotspot-common Qt5::Gui Qt5::Qml Qt5::Quick)

# --- packaging ---
configure_file(manifest.json.in ${CMAKE_CURRENT_BINARY_DIR}/manifest.json)
configure_file(autohotspot.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/autohotspot.desktop)

install(TARGETS autohotspot autohotspotd RUNTIME DESTINATION ${CMAKE_INSTALL_PREFIX})
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/manifest.json
    ${CMAKE_CURRENT_BINARY_DIR}/autohotspot.desktop
    autohotspot.apparmor
    data/autohotspot.service.in
    DESTINATION ${CMAKE_INSTALL_PREFIX})
install(DIRECTORY assets DESTINATION ${CMAKE_INSTALL_PREFIX})

# --- tests (`clickable test`) ---
include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 REQUIRED COMPONENTS Test)
    add_executable(tst_policy tests/tst_policy.cpp)
    target_link_libraries(tst_policy PRIVATE autohotspot-common Qt5::Test)
    add_test(NAME tst_policy COMMAND tst_policy)
endif()
