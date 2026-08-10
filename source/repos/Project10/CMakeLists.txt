cmake_minimum_required(VERSION 3.20)
project(Project10 VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(glfw3  CONFIG REQUIRED)
find_package(glad   CONFIG REQUIRED)
find_package(glm    CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(Project10
    src/main.cpp
)

# Include src/ so the embedded texture headers are found
target_include_directories(Project10 PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(Project10 PRIVATE
    glfw
    glad::glad
    glm::glm
    OpenGL::GL
)
