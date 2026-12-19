cmake_minimum_required(VERSION 3.22)
project(oscilloscope LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()

qt_add_executable(oscilloscope main.cpp plotter.cpp)
target_link_libraries(oscilloscope PRIVATE Qt6::Widgets)

add_custom_command(TARGET oscilloscope POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        $<TARGET_FILE:oscilloscope> 
        ${CMAKE_CURRENT_SOURCE_DIR}/../linux/project-spec/meta-user/recipes-apps/oscilloscope/files
)
