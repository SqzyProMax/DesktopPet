cmake_minimum_required(VERSION 3.15)
project(DesktopPet VERSION 3.6.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PET_SOURCES
    src/main.cpp
    src/UiScale.cpp
    src/DesktopPet.cpp
    src/Win32LayeredWindow.cpp
    src/VectorPetRenderer.cpp
    src/ImagePetRenderer.cpp
    src/QuickPanelUi.cpp
    src/QuickPanel.cpp
    src/PluginHost.cpp
    src/Plugins.cpp
    src/PetProfile.cpp
    src/PetSettings.cpp
    src/InputBox.cpp
)

# MSVC 下把应用图标资源一起编进 exe（MinGW 见 README 的 windres 说明）
if(MSVC)
    list(APPEND PET_SOURCES resources/DesktopPet.rc)
endif()

add_executable(DesktopPet WIN32 ${PET_SOURCES})

target_include_directories(DesktopPet PRIVATE include)
target_link_libraries(DesktopPet PRIVATE gdiplus user32 gdi32 shell32 advapi32 winhttp)

if(MSVC)
    target_compile_options(DesktopPet PRIVATE /utf-8 /W4)
    # 让 rc.exe 能在 resources/ 下找到 app.ico
    set_source_files_properties(resources/DesktopPet.rc PROPERTIES
        COMPILE_FLAGS "/I \"${CMAKE_CURRENT_SOURCE_DIR}/resources\"")
endif()

# 构建后把素材复制到 exe 同目录，保证构建产物可以直接运行
add_custom_command(TARGET DesktopPet POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:DesktopPet>/assets"
)

# ---------------------------------------------------------------------------
# 第三方插件示例（可选）：生成 plugins/ExamplePlugin.dll
# 默认关闭；打开方式：cmake -DPET_BUILD_EXAMPLE_PLUGIN=ON ..
option(PET_BUILD_EXAMPLE_PLUGIN "Build the example DLL plugin" OFF)
if(PET_BUILD_EXAMPLE_PLUGIN)
    add_library(ExamplePlugin SHARED plugins/ExamplePlugin.cpp)
    target_include_directories(ExamplePlugin PRIVATE include)
    target_compile_definitions(ExamplePlugin PRIVATE PET_PLUGIN_EXPORTS)
    target_compile_options(ExamplePlugin PRIVATE /utf-8)
    set_target_properties(ExamplePlugin PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:DesktopPet>/plugins")
endif()
