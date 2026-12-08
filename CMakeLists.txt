cmake_minimum_required(VERSION 3.24)

project(ASHBURN
    VERSION 0.0.1
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(EMSCRIPTEN)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
else()
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
endif()

set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

include(FetchContent)

FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.0
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(SDL3)

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glm)

add_library(glad STATIC
    External/glad/src/gl.c
)

target_include_directories(glad
    PUBLIC
    External/glad/include
)

add_executable(ASHBURN
    Engine/Core/main.cpp
    Engine/Renderer/Renderer.cpp
    Engine/Renderer/Camera.cpp
    Engine/Renderer/Shader.cpp
    Engine/Renderer/Mesh.cpp
    Engine/Renderer/Texture.cpp
    Engine/Gameplay/Fighter.cpp
    Engine/Renderer/HudRenderer.cpp
    Engine/Renderer/SpriteRenderer.cpp
    Engine/Renderer/SkinnedMesh.cpp
    External/ufbx/ufbx.c
)

target_include_directories(ASHBURN
    PRIVATE
    Engine
    External/stb
    External/tinyobj
    External/ufbx
)

target_link_libraries(ASHBURN
    PRIVATE
    SDL3::SDL3
    glad
    glm::glm
)

if(EMSCRIPTEN)
    set_target_properties(ASHBURN PROPERTIES
        OUTPUT_NAME "index"
        SUFFIX ".html"
    )
    target_link_options(ASHBURN PRIVATE
        "-sUSE_WEBGL2=1"
        "-sFULL_ES3=1"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sINITIAL_MEMORY=134217728"
        "--preload-file" "${CMAKE_SOURCE_DIR}/Assets@/Assets"
        "--shell-file" "${CMAKE_SOURCE_DIR}/Templates/shell.html"
    )
else()
    target_link_libraries(ASHBURN PRIVATE opengl32)

    if(MSVC)
        target_compile_options(ASHBURN PRIVATE /W4 /permissive-)
    endif()

    if(WIN32)
        add_custom_command(
            TARGET ASHBURN POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SDL3::SDL3>"
                "$<TARGET_FILE_DIR:ASHBURN>"
            VERBATIM
        )
    endif()

    add_custom_command(
        TARGET ASHBURN POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/Assets"
            "$<TARGET_FILE_DIR:ASHBURN>/Assets"
        VERBATIM
    )
endif()

message(STATUS "ASHBURN configuration complete!")