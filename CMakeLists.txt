cmake_minimum_required(VERSION 3.10)
project(TodoList VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(TodoList
    src/main.cpp
    src/TodoWindow.cpp
    src/TaskManager.cpp
    src/Storage.cpp
    src/Settings.cpp
)

target_include_directories(TodoList PRIVATE src)

target_link_libraries(TodoList PRIVATE
    gdiplus
    gdi32
    advapi32
    shell32
    comctl32
    user32
    kernel32
)

if(MSVC)
    set_target_properties(TodoList PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
    target_sources(TodoList PRIVATE "${CMAKE_SOURCE_DIR}/resources/app.manifest")
elseif(MINGW)
    set_target_properties(TodoList PROPERTIES
        WIN32_EXECUTABLE TRUE
        LINK_FLAGS "-mwindows"
    )
endif()
