cmake_minimum_required(VERSION 3.20)
project(slick_toolbox LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
set(JSON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party")

if(NOT EXISTS "${IMGUI_DIR}/imgui.h" OR NOT EXISTS "${JSON_DIR}/nlohmann/json.hpp")
    include(FetchContent)
    if(NOT EXISTS "${IMGUI_DIR}/imgui.h")
        FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG master)
        FetchContent_MakeAvailable(imgui)
        set(IMGUI_DIR "${imgui_SOURCE_DIR}")
    endif()
    if(NOT EXISTS "${JSON_DIR}/nlohmann/json.hpp")
        FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/latest/download/json.hpp DOWNLOAD_NO_EXTRACT TRUE)
        FetchContent_MakeAvailable(json)
        set(JSON_DIR "${json_SOURCE_DIR}")
    endif()
endif()

file(GLOB_RECURSE TOOLBOX_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
)

add_executable(slick_toolbox WIN32
    ${TOOLBOX_SOURCES}
    ${IMGUI_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/res/app.rc"
)

set_target_properties(slick_toolbox PROPERTIES OUTPUT_NAME "slick toolbox")

target_include_directories(slick_toolbox PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${JSON_DIR}"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
)

target_compile_definitions(slick_toolbox PRIVATE
    UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN $<$<CONFIG:Release>:NDEBUG>
)

if(MSVC)
    target_compile_options(slick_toolbox PRIVATE /utf-8 /W3 /O2 /EHsc /MP)
    target_link_options(slick_toolbox PRIVATE /SUBSYSTEM:WINDOWS /MANIFEST:NO)
endif()

target_link_libraries(slick_toolbox PRIVATE
    d3d11 dxgi dwmapi pdh winhttp shell32 ole32 oleaut32 advapi32
    user32 gdi32 comdlg32 shlwapi wbemuuid ntdll iphlpapi setupapi
    powrprof psapi uuid version windowscodecs
)
