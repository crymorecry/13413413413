cmake_minimum_required(VERSION 3.16)
project(MusicPlayer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Найти SDL2
find_package(SDL2 REQUIRED)
find_package(SDL2_mixer REQUIRED)

# Добавить исполняемый файл
add_executable(music_player main.cpp)

# Подключить SDL2
target_include_directories(music_player PRIVATE ${SDL2_INCLUDE_DIRS})
target_link_libraries(music_player PRIVATE SDL2::SDL2 SDL2::SDL2_mixer)

# Копировать папку samples в директорию сборки
configure_file(${CMAKE_SOURCE_DIR}/samples ${CMAKE_BINARY_DIR}/samples COPYONLY)
