cmake_minimum_required(VERSION 3.22)
project(samsara LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(IMGUI third_party/imgui)
add_library(imgui STATIC
    ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp
    ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp
    ${IMGUI}/backends/imgui_impl_opengl3.cpp)
target_compile_options(imgui PRIVATE -Os -g0 -ffunction-sections -fdata-sections)

target_include_directories(imgui PUBLIC ${IMGUI} ${IMGUI}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_ES3)
add_library(samsara_ui SHARED platform/Bridge.cpp entity/EntityReader.cpp entity/FeatureRuntime.cpp entity/Version73.cpp)
target_link_options(samsara_ui PRIVATE "-Wl,--gc-sections")
target_compile_options(samsara_ui PRIVATE -Os -g0 -fno-strict-aliasing -ffunction-sections -fdata-sections -Wall -Wextra -Wno-missing-field-initializers)
target_link_libraries(samsara_ui PRIVATE imgui GLESv3 android jnigraphics log)
include(EmbeddedFonts.cmake)

if(ANDROID_ABI STREQUAL "arm64-v8a")
    target_sources(samsara_ui PRIVATE
        entity/features/current_combat.cpp entity/features/combat_extensions.cpp
        entity/features/mojing_ports.cpp entity/features/current_spawn.cpp
        entity/features/self_damage.cpp entity/features/anchor_debug.cpp
        entity/features/feature_vm_core.cpp)
    target_include_directories(samsara_ui PRIVATE third_party/dobby/include entity/features)
    add_library(dobby STATIC IMPORTED)
    set_target_properties(dobby PROPERTIES IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dobby/arm64-v8a/libdobby.a")
    target_link_libraries(samsara_ui PRIVATE dobby)
    add_library(samsara_sky SHARED entity/features/sky/sky_replace_animated.cpp)
    target_link_libraries(samsara_sky PRIVATE dobby log dl)
    target_link_options(samsara_sky PRIVATE "-Wl,-z,max-page-size=16384")
endif()
target_link_libraries(samsara_ui PRIVATE dl)
