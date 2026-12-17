cmake_minimum_required(VERSION 3.24)

project(ParticleLife
    VERSION 3.0.0
    DESCRIPTION "GPU-Accelerated Particle Life"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

find_package(OpenGL REQUIRED)

set(GLAD_ROOT "${PROJECT_SOURCE_DIR}/glad")

foreach(FILE glad.c glad.h khrplatform.h)
    if(NOT EXISTS "${GLAD_ROOT}/${FILE}")
        message(FATAL_ERROR
            "Arquivo GLAD ausente: glad/${FILE}"
        )
    endif()
endforeach()

set(GLAD_COMPAT_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/glad_compat"
)

file(MAKE_DIRECTORY
    "${GLAD_COMPAT_DIR}/KHR"
)

configure_file(
    "${GLAD_ROOT}/khrplatform.h"
    "${GLAD_COMPAT_DIR}/KHR/khrplatform.h"
    COPYONLY
)

add_library(glad STATIC
    "${GLAD_ROOT}/glad.c"
)

target_include_directories(glad PUBLIC
    "${PROJECT_SOURCE_DIR}"
    "${GLAD_ROOT}"
    "${GLAD_COMPAT_DIR}"
)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9b
    GIT_SHALLOW TRUE
)

FetchContent_GetProperties(imgui)

if(NOT imgui_POPULATED)
    FetchContent_Populate(imgui)
endif()

add_library(imgui_core STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp

    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui_core PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

target_compile_definitions(imgui_core PUBLIC
    GLFW_INCLUDE_NONE
)

target_link_libraries(imgui_core PUBLIC
    glfw
    OpenGL::GL
)

add_executable(ParticleLife
    src/main.cpp
    src/Simulation.cpp
    src/Renderer.cpp
)

target_include_directories(ParticleLife PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
)

target_compile_definitions(ParticleLife PRIVATE
    GLFW_INCLUDE_NONE
)

target_link_libraries(ParticleLife PRIVATE
    glad
    glfw
    imgui_core
    OpenGL::GL
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ParticleLife PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set_target_properties(ParticleLife PROPERTIES
    OUTPUT_NAME "particle-life"
)

message(STATUS "")
message(STATUS "====================================")
message(STATUS "       PARTICLE LIFE GPU")
message(STATUS "====================================")
message(STATUS "C++20")
message(STATUS "OpenGL 4.3 Core")
message(STATUS "GLFW 3.4")
message(STATUS "Dear ImGui 1.91.9b")
message(STATUS "GLAD 1")
message(STATUS "Compute Shader enabled")
message(STATUS "SSBO enabled")
message(STATUS "====================================")
message(STATUS "")