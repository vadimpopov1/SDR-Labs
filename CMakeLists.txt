cmake_minimum_required(VERSION 3.16)
project(PlutoSDR C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

set(SDR_PREFIX "${CMAKE_SOURCE_DIR}/install" CACHE PATH "Prefix with SoapySDR")

find_library(SOAPYSDR_LIB SoapySDR PATHS "${SDR_PREFIX}/lib" NO_DEFAULT_PATH REQUIRED)
find_path(SOAPYSDR_INC SoapySDR/Device.h PATHS "${SDR_PREFIX}/include" NO_DEFAULT_PATH REQUIRED)
find_package(OpenGL REQUIRED)

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.5)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(implot GIT_REPOSITORY https://github.com/epezent/implot.git GIT_TAG v0.16)
FetchContent_MakeAvailable(implot)

add_library(imgui_implot STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
)
target_include_directories(imgui_implot PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
)
target_link_libraries(imgui_implot PUBLIC glfw OpenGL::GL)

add_executable(main
    src/main.cpp
    src/tx.cpp
    src/gui.cpp
)

target_include_directories(main PRIVATE "${SOAPYSDR_INC}")
target_link_libraries(main PRIVATE "${SOAPYSDR_LIB}" imgui_implot)

set_target_properties(main PROPERTIES
    BUILD_RPATH "${SDR_PREFIX}/lib"
    INSTALL_RPATH "${SDR_PREFIX}/lib"
)