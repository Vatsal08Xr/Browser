cmake_minimum_required(VERSION 3.20)
project(WinterWin VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32)
    add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

# Fetch WebView2 NuGet / header package or use local SDK if provided
include(FetchContent)
FetchContent_Declare(
    webview2
    URL https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.4022.49
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(webview2)

add_executable(Search WIN32
    src/main.cpp
    src/BrowserWindow.cpp
    src/Tab.cpp
    src/Omnibox.cpp
    src/Session.cpp
    src/Settings.cpp
    src/Storage.cpp
    src/BookmarkPopup.cpp
    src/ContextMenuPopup.cpp
    src/FindOverlay.cpp
    resources/app.rc
)

target_include_directories(Search PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${webview2_SOURCE_DIR}/build/native/include
)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(WEBVIEW2_ARCH "x64")
else()
    set(WEBVIEW2_ARCH "x86")
endif()

if(MINGW)
    # WebView2.h includes "EventToken.h" (mixed case), while MinGW-w64 provides
    # lowercase "eventtoken.h". Generate a tiny forwarding header so MinGW builds
    # succeed on case-sensitive filesystems (e.g., Linux CI runners).
    set(MINGW_COMPAT_DIR "${CMAKE_CURRENT_BINARY_DIR}/mingw-compat")
    file(MAKE_DIRECTORY "${MINGW_COMPAT_DIR}")
    file(WRITE "${MINGW_COMPAT_DIR}/EventToken.h" "#pragma once\n#include_next <eventtoken.h>\n")
    target_include_directories(Search PRIVATE "${MINGW_COMPAT_DIR}")

    target_link_libraries(Search PRIVATE
        ${webview2_SOURCE_DIR}/build/native/${WEBVIEW2_ARCH}/WebView2Loader.dll.lib
    )
    target_link_options(Search PRIVATE -municode -static -static-libgcc -static-libstdc++)
    add_custom_command(TARGET Search POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${webview2_SOURCE_DIR}/build/native/${WEBVIEW2_ARCH}/WebView2Loader.dll"
        "$<TARGET_FILE_DIR:Search>/WebView2Loader.dll"
    )
else()
    target_link_libraries(Search PRIVATE
        ${webview2_SOURCE_DIR}/build/native/${WEBVIEW2_ARCH}/WebView2LoaderStatic.lib
    )
endif()

add_custom_command(TARGET Search POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Search>/resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/Yellowtail-Regular.ttf"
    "$<TARGET_FILE_DIR:Search>/resources/Yellowtail-Regular.ttf"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/GreatVibes-Regular.ttf"
    "$<TARGET_FILE_DIR:Search>/resources/GreatVibes-Regular.ttf"
)

target_link_libraries(Search PRIVATE
    user32
    gdi32
    d2d1
    dwrite
    windowscodecs
    comctl32
    dwmapi
    uxtheme
    ole32
    oleaut32
    shlwapi
    shell32
    advapi32
)

if(MSVC)
    target_compile_options(Search PRIVATE /W4 /utf-8 $<$<CONFIG:Release>:/O1 /GL>)
    target_link_options(Search PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)
else()
    target_compile_options(Search PRIVATE -Wall -Wextra $<$<CONFIG:Release>:-O2>)
    if(MINGW)
        target_link_options(Search PRIVATE $<$<CONFIG:Release>:-s>)
    endif()
endif()
