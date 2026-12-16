cmake_minimum_required(VERSION 3.21)

project(WinRAlter VERSION 3.23.10.26 LANGUAGES CXX RC)

if(NOT CMAKE_GENERATOR MATCHES "^Visual Studio" OR NOT MSVC)
    message(FATAL_ERROR "WinRAlter requires a Visual Studio generator with MSVC and MFC.")
endif()

set(CMAKE_MFC_FLAG 1)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(winralter WIN32
    src/combo_completion.cpp
    src/cwr_helper.cpp
    src/winralter.cpp
    src/winralter_dlg.cpp
    res/winralter.rc
)
target_compile_features(winralter PRIVATE cxx_std_17)
target_compile_definitions(winralter PRIVATE UNICODE _UNICODE)
target_compile_options(winralter PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
target_precompile_headers(winralter PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/stdafx.h>"
)
target_include_directories(winralter PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(winralter PRIVATE ole32 shell32 uuid)

install(TARGETS winralter RUNTIME DESTINATION ".")

set(CPACK_GENERATOR "NSIS")
set(CPACK_PACKAGE_NAME "WinRAlter")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "WinRAlter")
set(CPACK_PACKAGE_EXECUTABLES "winralter" "WinRAlter")
set(CPACK_NSIS_INSTALLED_ICON_NAME "winralter.exe")
set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/res/run.ico")

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
else()
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES")
endif()

set(CPACK_PACKAGE_FILE_NAME "WinRAlter-${PROJECT_VERSION}-${CMAKE_VS_PLATFORM_NAME}-Setup")
include(CPack)
