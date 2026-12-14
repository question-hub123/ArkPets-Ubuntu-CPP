cmake_minimum_required(VERSION 3.16)
project(siege_pet LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 1. Fetch only spine-cpp from official spine-runtimes (3.8 branch, sparse checkout ~2MB)
set(SPINE_RUNTIMES_DIR "${CMAKE_BINARY_DIR}/_deps/spine_runtimes-src")
set(SPINE_CPP_DIR "${SPINE_RUNTIMES_DIR}/spine-cpp/spine-cpp")
if(NOT EXISTS "${SPINE_CPP_DIR}/include/spine/spine.h")
    find_package(Git REQUIRED)
    message(STATUS "Sparse-cloning spine-cpp from spine-runtimes (3.8 branch)...")
    file(REMOVE_RECURSE "${SPINE_RUNTIMES_DIR}")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" clone --depth 1 --branch 3.8 --filter=blob:none --sparse
                https://github.com/EsotericSoftware/spine-runtimes.git "${SPINE_RUNTIMES_DIR}"
        RESULT_VARIABLE _git_clone_res
    )
    if(NOT _git_clone_res EQUAL 0)
        message(FATAL_ERROR "Failed to sparse-clone spine-runtimes (3.8 branch)")
    endif()
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${SPINE_RUNTIMES_DIR}" sparse-checkout set spine-cpp
        RESULT_VARIABLE _git_sparse_res
    )
    if(NOT _git_sparse_res EQUAL 0)
        message(FATAL_ERROR "Failed to sparse-checkout spine-cpp")
    endif()
endif()

file(GLOB SPINE_CPP_SOURCES
    "${SPINE_CPP_DIR}/src/spine/*.cpp"
)
add_library(spine-cpp STATIC ${SPINE_CPP_SOURCES})
target_include_directories(spine-cpp PUBLIC
    "${SPINE_CPP_DIR}/include"
)

# 2. Locate or download stb_image.h (single-header PNG loader)
find_path(STB_INCLUDE_DIR stb_image.h PATH_SUFFIXES stb)
if(NOT STB_INCLUDE_DIR)
    set(STB_INCLUDE_DIR "${CMAKE_BINARY_DIR}/_deps/stb")
    file(MAKE_DIRECTORY "${STB_INCLUDE_DIR}")
    if(NOT EXISTS "${STB_INCLUDE_DIR}/stb_image.h")
        message(STATUS "Downloading stb_image.h...")
        file(DOWNLOAD
            "https://raw.githubusercontent.com/nothings/stb/master/stb_image.h"
            "${STB_INCLUDE_DIR}/stb_image.h"
            TLS_VERIFY ON
        )
    endif()
endif()

# 3. System packages: OpenGL, GLFW3, X11 (+ Xext for click-through shape)
find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(X11 REQUIRED)

if(NOT X11_Xshape_FOUND)
    find_library(XEXT_LIB Xext REQUIRED)
else()
    set(XEXT_LIB ${X11_Xext_LIB})
endif()

# 4. Executable
add_executable(siege_pet
    src/main.cpp
    src/SpineRenderer.cpp
    src/ContextMenu.cpp
    src/PetApp.cpp
)

target_include_directories(siege_pet PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${STB_INCLUDE_DIR}"
    ${X11_INCLUDE_DIR}
)

target_link_libraries(siege_pet PRIVATE
    spine-cpp
    glfw
    OpenGL::GL
    ${X11_LIBRARIES}
    ${XEXT_LIB}
)

# Copy models folder next to the built binary for convenience
add_custom_command(TARGET siege_pet POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/models"
        "$<TARGET_FILE_DIR:siege_pet>/models"
)
