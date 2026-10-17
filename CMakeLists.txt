cmake_minimum_required(VERSION 3.20)
project(mesmer CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)

file(GLOB SCENES CONFIGURE_DEPENDS src/scenes/*.cpp)

add_executable(mesmer
  src/main.cpp
  src/app.cpp
  src/term.cpp
  src/screen.cpp
  src/canvas.cpp
  src/physics.cpp
  src/scene.cpp
  src/synth.cpp
  src/audio.cpp
  ${SCENES}
)

target_include_directories(mesmer PRIVATE src)
target_compile_options(mesmer PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(mesmer PRIVATE SDL3::SDL3)

install(TARGETS mesmer RUNTIME DESTINATION bin)
