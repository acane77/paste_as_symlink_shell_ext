cmake_minimum_required(VERSION 3.20)
project(SymlinkContextMenu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT WIN32)
    message(FATAL_ERROR "This project targets Windows only.")
endif()

add_library(SymlinkContextMenu SHARED
    src/dllmain.cpp
    src/ClassFactory.cpp
    src/SymlinkContextMenu.cpp
    src/Register.cpp
    src/guid.cpp
    src/SymlinkContextMenu.def
)
target_include_directories(SymlinkContextMenu PRIVATE src)
target_precompile_headers(SymlinkContextMenu PRIVATE src/pch.h)
target_link_libraries(SymlinkContextMenu PRIVATE
    shell32 ole32 oleaut32 uuid advapi32 shlwapi
)

add_executable(SymlinkHelper src/SymlinkHelper.cpp)
target_precompile_headers(SymlinkHelper PRIVATE src/pch.h)
target_link_libraries(SymlinkHelper PRIVATE shell32 shlwapi)

add_executable(Install src/Install.cpp)
target_precompile_headers(Install PRIVATE src/pch.h)
target_link_libraries(Install PRIVATE shell32 ole32 shlwapi advapi32)

if(MSVC)
    target_compile_options(SymlinkContextMenu PRIVATE /W4)
    target_compile_options(SymlinkHelper PRIVATE /W4)
    target_compile_options(Install PRIVATE /W4)
endif()
