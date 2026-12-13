cmake_minimum_required(VERSION 3.25)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(FMT_MODULE OFF CACHE BOOL "" FORCE)
if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(GDL VERSION 2.0.0)

file(GLOB SOURCES
	src/*.cpp
	api/api.cpp
)

if (WIN32)
	list(APPEND SOURCES
		api/PageManager.cpp
		api/stringPatch.cpp
	)
endif()

add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (PROJECT_IS_TOP_LEVEL)
    target_compile_definitions(${PROJECT_NAME} PRIVATE GDLAPI_EXPORTING)
endif()

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

target_include_directories(${PROJECT_NAME} PRIVATE libs src api)

add_subdirectory(libs/utf8)
if (WIN32)
	add_subdirectory(libs/zydis)
endif()
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

target_link_libraries(${PROJECT_NAME} utf8cpp)
if (WIN32)
	target_link_libraries(${PROJECT_NAME} Zydis)
endif()

setup_geode_mod(${PROJECT_NAME})
