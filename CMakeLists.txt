cmake_minimum_required(VERSION 3.22)
project(StellarVM VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(STELLARVM_BUILD_TESTS "Build tests" ON)
option(STELLARVM_ENABLE_VNC "Enable VNC console support" ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Xml LinguistTools)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBVIRT REQUIRED libvirt)

if(STELLARVM_ENABLE_VNC)
  pkg_check_modules(LIBVNCCLIENT libvncclient)
  if(NOT LIBVNCCLIENT_FOUND)
    message(WARNING "libvncclient not found; VNC console will be disabled")
    set(STELLARVM_ENABLE_VNC OFF)
  endif()
endif()

add_library(stellarvm_core STATIC
  src/utils/Logger.cpp
  src/utils/LibvirtError.cpp
  src/backend/LibvirtConnection.cpp
  src/backend/HostCapabilityService.cpp
  src/backend/LibvirtStorageService.cpp
  src/backend/DomainXmlBuilder.cpp
  src/backend/LibvirtDomainService.cpp
  src/backend/LibvirtNetworkService.cpp
  src/core/VMDefinition.cpp
  src/core/VMHardwareConfig.cpp
  src/core/VMStateManager.cpp
  src/core/VMValidationService.cpp
  src/core/VMTaskManager.cpp
  src/core/VMManager.cpp
)

target_include_directories(stellarvm_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${LIBVIRT_INCLUDE_DIRS}
)

target_link_libraries(stellarvm_core
  PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Xml
    ${LIBVIRT_LINK_LIBRARIES}
)

target_compile_definitions(stellarvm_core PUBLIC
  STELLARVM_VERSION="${PROJECT_VERSION}"
)

target_sources(stellarvm_core PRIVATE src/display/VMDisplayService.cpp)
if(STELLARVM_ENABLE_VNC)
  target_sources(stellarvm_core PRIVATE src/display/VncConsoleWidget.cpp)
  target_include_directories(stellarvm_core PUBLIC ${LIBVNCCLIENT_INCLUDE_DIRS})
  target_link_libraries(stellarvm_core PUBLIC ${LIBVNCCLIENT_LINK_LIBRARIES})
  target_compile_definitions(stellarvm_core PUBLIC STELLARVM_HAS_VNC=1)
else()
  target_compile_definitions(stellarvm_core PUBLIC STELLARVM_HAS_VNC=0)
endif()

target_compile_options(stellarvm_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(stellarvm
  src/main.cpp
  src/ui/MainWindow.cpp
  src/ui/VMDashboard.cpp
  src/ui/VMCreationWizard.cpp
  src/ui/VMSettingsDialog.cpp
  src/ui/VMConsolePage.cpp
  resources/resources.qrc
)

target_link_libraries(stellarvm PRIVATE stellarvm_core Qt6::Widgets Qt6::Gui Qt6::Core Qt6::Network)
target_include_directories(stellarvm PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(stellarvm PRIVATE -Wall -Wextra -Wpedantic)

if(STELLARVM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

install(TARGETS stellarvm RUNTIME DESTINATION bin)
install(FILES packaging/debian/stellarvm.desktop DESTINATION share/applications)
install(FILES resources/icons/stellarvm.svg DESTINATION share/icons/hicolor/scalable/apps)

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Administrador gráfico de máquinas virtuales QEMU/KVM")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Stellar VM")
set(CPACK_DEBIAN_PACKAGE_SECTION "admin")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qemu-utils, qt6-svg-plugins | libqt6svg6, qt6-qpa-plugins")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qemu-system-x86, libvirt-daemon-system, libvirt-daemon-driver-qemu, ovmf")
include(CPack)
