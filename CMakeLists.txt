cmake_minimum_required(VERSION 3.20)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" BRICK_VERSION LIMIT_COUNT 1)
# project() accepts only the numeric part of 0.3.0-dev or 0.3.0-rc.1.
string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+" BRICK_VERSION_NUMBER "${BRICK_VERSION}")
project(brick_framework VERSION ${BRICK_VERSION_NUMBER} LANGUAGES CXX)

# Tests default to ON only when BRICK is the top-level project, not when an
# application pulls it in with add_subdirectory().
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(BRICK_TOP_LEVEL ON)
else()
  set(BRICK_TOP_LEVEL OFF)
endif()
option(BRICK_BUILD_TESTS "Build BRICK PC tests" ${BRICK_TOP_LEVEL})
option(BRICK_BUILD_PC "Build the PC platform and simulator" ON)
option(BRICK_PC_SDL2 "Use SDL2 for the simulator window when it is available" ON)

add_library(brick_interfaces INTERFACE)
add_library(BRICK::Interfaces ALIAS brick_interfaces)
target_include_directories(brick_interfaces INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/interfaces/include")

add_library(brick_core STATIC
    libs/core/src/AudioBuffer.cpp
    libs/core/src/AssetBundle.cpp
    libs/core/src/AssetStreamer.cpp
    libs/core/src/BeepSequence.cpp
    libs/core/src/BmpDecoder.cpp
    libs/core/src/CaptiveDns.cpp
    libs/core/src/DocumentStore.cpp
    libs/core/src/DragSlider.cpp
    libs/core/src/FirmwareImage.cpp
    libs/core/src/FirmwareInstaller.cpp
    libs/core/src/HttpProbe.cpp
    libs/core/src/HttpServer.cpp
    libs/core/src/Ipv4.cpp
    libs/core/src/JsonReader.cpp
    libs/core/src/MqttClient.cpp
    libs/core/src/MqttTopic.cpp
    libs/core/src/NorFlashStorage.cpp
    libs/core/src/NetworkSelector.cpp
    libs/core/src/NorFirmwareUpdate.cpp
    libs/core/src/NorFlashCatalog.cpp
    libs/core/src/PcmSource.cpp
    libs/core/src/PeriodicAudioPlayer.cpp
    libs/core/src/PeriodicTimer.cpp
    libs/core/src/RemoteNetworkDevice.cpp
    libs/core/src/RemoteNetworkHost.cpp
    libs/core/src/SerialLogger.cpp
    libs/core/src/SerialPacketLink.cpp
    libs/core/src/Sha256.cpp
    libs/core/src/TouchMapper.cpp
    libs/core/src/UpdateRecord.cpp
    libs/core/src/WavDecoder.cpp
    libs/core/src/WifiCredentialStore.cpp
    libs/core/src/WifiManager.cpp
    libs/core/src/WifiNetworkChoice.cpp
    libs/core/src/WifiScanList.cpp
    libs/core/src/WifiSetupPortal.cpp)
add_library(BRICK::Core ALIAS brick_core)
target_include_directories(brick_core INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/core/include")
target_include_directories(brick_core PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/core/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/interfaces/include")
target_link_libraries(brick_core PUBLIC BRICK::Interfaces)

# brick::ui: the framework's own light GUI (drawing, fonts, images, widgets).
add_library(brick_ui STATIC
    libs/ui/src/Animator.cpp
    libs/ui/src/Canvas.cpp
    libs/ui/src/DirtyRegion.cpp
    libs/ui/src/DisplayOutput.cpp
    libs/ui/src/Font.cpp
    libs/ui/src/FrameBufferOutput.cpp
    libs/ui/src/LayoutPass.cpp
    libs/ui/src/Motion.cpp
    libs/ui/src/Surface.cpp
    libs/ui/src/TouchRouter.cpp
    libs/ui/src/Transitions.cpp
    libs/ui/src/TreeWalk.cpp
    libs/ui/src/Ui.cpp
    libs/ui/src/Widget.cpp
    libs/ui/src/widgets/Bar.cpp
    libs/ui/src/widgets/Box.cpp
    libs/ui/src/widgets/Button.cpp
    libs/ui/src/widgets/Divider.cpp
    libs/ui/src/widgets/Icon.cpp
    libs/ui/src/widgets/Label.cpp
    libs/ui/src/widgets/ListItem.cpp
    libs/ui/src/widgets/Pressable.cpp
    libs/ui/src/widgets/Scrim.cpp
    libs/ui/src/widgets/ScrollView.cpp
    libs/ui/src/widgets/Segmented.cpp
    libs/ui/src/widgets/Shade.cpp
    libs/ui/src/widgets/Slider.cpp
    libs/ui/src/widgets/Switch.cpp)
add_library(BRICK::Ui ALIAS brick_ui)
target_compile_features(brick_ui PUBLIC cxx_std_17)
target_compile_options(brick_ui PRIVATE -Wall -Wextra -Werror)
target_include_directories(brick_ui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/ui/include")
target_link_libraries(brick_ui PUBLIC BRICK::Core)

add_library(brick_platform_esp32 INTERFACE)
add_library(BRICK::PlatformESP32 ALIAS brick_platform_esp32)
target_include_directories(brick_platform_esp32 INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/platforms/esp32/include")
target_link_libraries(brick_platform_esp32 INTERFACE BRICK::Core)

add_library(brick_platform_stm32 INTERFACE)
add_library(BRICK::PlatformSTM32 ALIAS brick_platform_stm32)
target_include_directories(brick_platform_stm32 INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/platforms/stm32/include")
target_link_libraries(brick_platform_stm32 INTERFACE BRICK::Core)

add_library(brick_boards INTERFACE)
add_library(BRICK::Boards ALIAS brick_boards)
target_include_directories(brick_boards INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/boards/include")
target_link_libraries(brick_boards INTERFACE BRICK::Interfaces)

# LVGL adapters. Their sources are compiled into the consumer, which must also
# link an LVGL v9 target.
add_library(brick_lvgl INTERFACE)
add_library(BRICK::Lvgl ALIAS brick_lvgl)
target_include_directories(brick_lvgl INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/lvgl/include")
target_sources(brick_lvgl INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/lvgl/src/LvglDisplayAdapter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/lvgl/src/LvglImagePresenter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/lvgl/src/LvglTouchAdapter.cpp")
target_link_libraries(brick_lvgl INTERFACE BRICK::Interfaces)

add_library(brick_mocks INTERFACE)
add_library(BRICK::Mocks ALIAS brick_mocks)
target_include_directories(brick_mocks INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/mocks/include")
target_link_libraries(brick_mocks INTERFACE BRICK::Interfaces)

if(BRICK_BUILD_PC)
  add_library(brick_platform_pc STATIC
      platforms/pc/src/PcFileSystem.cpp
      platforms/pc/src/PcFrameBufferDisplay.cpp
      platforms/pc/src/PcSockets.cpp
      platforms/pc/src/PcWifi.cpp
      platforms/pc/src/Simulator.cpp
      platforms/pc/src/WebScreen.cpp
      platforms/pc/src/WebSocketFrames.cpp)
  add_library(BRICK::PlatformPC ALIAS brick_platform_pc)
  target_compile_features(brick_platform_pc PUBLIC cxx_std_17)
  target_compile_options(brick_platform_pc PRIVATE -Wall -Wextra -Werror)
  # Boards are included so that brick/boards/pc/SimulatorBoard.h resolves.
  target_include_directories(brick_platform_pc PUBLIC
      "${CMAKE_CURRENT_SOURCE_DIR}/platforms/pc/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/boards/include")
  target_link_libraries(brick_platform_pc PUBLIC BRICK::Core)
  # Sockets: Winsock on Windows; DNS lookups run on a worker thread.
  find_package(Threads REQUIRED)
  target_link_libraries(brick_platform_pc PUBLIC Threads::Threads)
  if(WIN32)
    target_link_libraries(brick_platform_pc PUBLIC ws2_32)
  endif()
  set(BRICK_PC_HAS_SDL2 0)
  if(BRICK_PC_SDL2)
    find_package(SDL2 CONFIG QUIET)
    if(TARGET SDL2::SDL2)
      target_link_libraries(brick_platform_pc PRIVATE SDL2::SDL2)
      # MinGW SDL2 exports the toolchain include directory; as -isystem it
      # breaks #include_next in libstdc++.
      set_target_properties(brick_platform_pc PROPERTIES NO_SYSTEM_FROM_IMPORTED ON)
      set(BRICK_PC_HAS_SDL2 1)
    endif()
  endif()
  target_compile_definitions(brick_platform_pc PRIVATE BRICK_PC_HAS_SDL2=${BRICK_PC_HAS_SDL2})
  if(BRICK_PC_HAS_SDL2)
    message(STATUS "BRICK PC simulator: SDL2 window enabled")
  else()
    message(STATUS "BRICK PC simulator: SDL2 not found, headless only")
  endif()
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BrickSimulator.cmake")
endif()

if(BRICK_BUILD_TESTS)
  enable_testing()
  add_executable(brick_core_tests tests/brick/brick_core_tests.cpp)
  target_compile_features(brick_core_tests PRIVATE cxx_std_17)
  target_compile_options(brick_core_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_core_tests PRIVATE BRICK::Core BRICK::Mocks)
  add_test(NAME brick_core_tests COMMAND brick_core_tests)
  add_executable(brick_json_tests tests/brick/brick_json_tests.cpp)
  target_compile_features(brick_json_tests PRIVATE cxx_std_17)
  target_compile_options(brick_json_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_json_tests PRIVATE BRICK::Core)
  add_test(NAME brick_json_tests COMMAND brick_json_tests)
  add_executable(brick_mqtt_tests tests/brick/brick_mqtt_tests.cpp)
  target_compile_features(brick_mqtt_tests PRIVATE cxx_std_17)
  target_compile_options(brick_mqtt_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_mqtt_tests PRIVATE BRICK::Core BRICK::Mocks)
  add_test(NAME brick_mqtt_tests COMMAND brick_mqtt_tests)
  add_executable(brick_storage_tests tests/brick/brick_storage_tests.cpp)
  target_compile_features(brick_storage_tests PRIVATE cxx_std_17)
  target_compile_options(brick_storage_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_storage_tests PRIVATE BRICK::Core)
  add_test(NAME brick_storage_tests COMMAND brick_storage_tests)
  add_executable(brick_update_tests tests/brick/brick_update_tests.cpp)
  target_compile_features(brick_update_tests PRIVATE cxx_std_17)
  target_compile_options(brick_update_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_update_tests PRIVATE BRICK::Core)
  add_test(NAME brick_update_tests COMMAND brick_update_tests)
  add_executable(brick_network_tests tests/brick/brick_network_tests.cpp)
  target_compile_features(brick_network_tests PRIVATE cxx_std_17)
  target_compile_options(brick_network_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_network_tests PRIVATE BRICK::Core BRICK::Mocks)
  add_test(NAME brick_network_tests COMMAND brick_network_tests)
  add_executable(brick_remote_network_tests tests/brick/brick_remote_network_tests.cpp)
  target_compile_features(brick_remote_network_tests PRIVATE cxx_std_17)
  target_compile_options(brick_remote_network_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_remote_network_tests PRIVATE BRICK::Core BRICK::Mocks)
  add_test(NAME brick_remote_network_tests COMMAND brick_remote_network_tests)
  add_executable(brick_pcm_tests tests/brick/brick_pcm_tests.cpp)
  target_compile_features(brick_pcm_tests PRIVATE cxx_std_17)
  target_compile_options(brick_pcm_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_pcm_tests PRIVATE BRICK::Core)
  add_test(NAME brick_pcm_tests COMMAND brick_pcm_tests)
  add_executable(brick_setup_portal_tests tests/brick/brick_setup_portal_tests.cpp)
  target_compile_features(brick_setup_portal_tests PRIVATE cxx_std_17)
  target_compile_options(brick_setup_portal_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_setup_portal_tests PRIVATE BRICK::Core BRICK::Mocks)
  add_test(NAME brick_setup_portal_tests COMMAND brick_setup_portal_tests)
  add_executable(brick_ui_tests tests/brick/brick_ui_tests.cpp)
  target_compile_features(brick_ui_tests PRIVATE cxx_std_17)
  target_compile_options(brick_ui_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_ui_tests PRIVATE BRICK::Ui)
  add_test(NAME brick_ui_tests COMMAND brick_ui_tests)
  add_executable(brick_ui_widget_tests tests/brick/brick_ui_widget_tests.cpp)
  target_compile_features(brick_ui_widget_tests PRIVATE cxx_std_17)
  target_compile_options(brick_ui_widget_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_ui_widget_tests PRIVATE BRICK::Ui BRICK::Mocks)
  add_test(NAME brick_ui_widget_tests COMMAND brick_ui_widget_tests)
  add_executable(brick_ui_motion_tests tests/brick/brick_ui_motion_tests.cpp)
  target_compile_features(brick_ui_motion_tests PRIVATE cxx_std_17)
  target_compile_options(brick_ui_motion_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_ui_motion_tests PRIVATE BRICK::Ui)
  add_test(NAME brick_ui_motion_tests COMMAND brick_ui_motion_tests)
  add_executable(brick_ui_layout_tests tests/brick/brick_ui_layout_tests.cpp)
  target_compile_features(brick_ui_layout_tests PRIVATE cxx_std_17)
  target_compile_options(brick_ui_layout_tests PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(brick_ui_layout_tests PRIVATE BRICK::Ui)
  add_test(NAME brick_ui_layout_tests COMMAND brick_ui_layout_tests)
  if(BRICK_BUILD_PC)
    brick_add_simulator(brick_pc_tests tests/pc/pc_platform_tests.cpp)
    target_compile_options(brick_pc_tests PRIVATE -Wall -Wextra -Werror)
    add_test(NAME brick_pc_tests COMMAND brick_pc_tests WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    brick_add_simulator(brick_pc_network_tests tests/pc/pc_network_tests.cpp)
    target_compile_options(brick_pc_network_tests PRIVATE -Wall -Wextra -Werror)
    add_test(NAME brick_pc_network_tests COMMAND brick_pc_network_tests)
    brick_add_simulator(brick_pc_web_screen_tests tests/pc/pc_web_screen_tests.cpp)
    target_compile_options(brick_pc_web_screen_tests PRIVATE -Wall -Wextra -Werror)
    # The WebSocket helpers are internal to the platform; the test checks them directly.
    target_include_directories(brick_pc_web_screen_tests PRIVATE platforms/pc/src)
    add_test(NAME brick_pc_web_screen_tests COMMAND brick_pc_web_screen_tests)
  endif()
endif()
