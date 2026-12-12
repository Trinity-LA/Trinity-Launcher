set(CORE_HEADERS
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/version_manager.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/game_launcher.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/pack_installer.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/version_config.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/exporter.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/discord_manager.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/color_extractor.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/cinnabar_manager.hpp"
    "${TRINITY_INCLUDE_DIR}/TrinityLib/core/gdk_manager.hpp")

set(CORE_SOURCES version_manager.cpp game_launcher.cpp pack_installer.cpp
                 version_config.cpp exporter.cpp discord_manager.cpp
                 color_extractor.cpp cinnabar_manager.cpp gdk_manager.cpp)

add_library(TrinityCore STATIC ${CORE_SOURCES} ${CORE_HEADERS})

target_include_directories(TrinityCore
                           PUBLIC "$<BUILD_INTERFACE:${TRINITY_INCLUDE_DIR}>")

target_link_libraries(TrinityCore PUBLIC Qt6::Core Qt6::Widgets Qt6::Network Qt6::Gui)
