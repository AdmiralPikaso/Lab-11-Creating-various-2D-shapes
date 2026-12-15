cmake_minimum_required(VERSION 3.24)
project(Lab11Shapes LANGUAGES CXX)

find_package(OpenGL REQUIRED)
find_package(SFML 3.0.2 CONFIG QUIET COMPONENTS Window)

if(NOT TARGET SFML::Window)
    include(FetchContent)
    option(BUILD_SHARED_LIBS "Build shared libraries" OFF)
    set(SFML_BUILD_GRAPHICS OFF)
    set(SFML_BUILD_AUDIO OFF)
    set(SFML_BUILD_NETWORK OFF)

    FetchContent_Declare(SFML
        URL https://codeload.github.com/SFML/SFML/tar.gz/refs/tags/3.0.2
        URL_HASH SHA256=0034e05f95509e5d3fb81b1625713e06da7b068f210288ce3fd67106f8f46995
    )
    FetchContent_MakeAvailable(SFML)
endif()

add_executable(Lab11Shapes main.cpp)
target_compile_features(Lab11Shapes PRIVATE cxx_std_17)
target_link_libraries(Lab11Shapes PRIVATE SFML::Window OpenGL::GL)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Lab11Shapes)
