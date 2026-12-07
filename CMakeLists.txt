cmake_minimum_required(VERSION 3.20)
project(game C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Szukamy raylib zainstalowanej w MSYS2
find_package(raylib 5.0 REQUIRED)

add_executable(game main.c gpt_client.c npc.c shader.c sky.c terrain.c text.c)
target_link_libraries(game PRIVATE raylib)

if (WIN32)
  target_link_libraries(game PRIVATE winmm gdi32 opengl32 winhttp)
endif()
