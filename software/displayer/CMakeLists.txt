cmake_minimum_required(VERSION 3.22)
project(displayer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()

qt_add_executable(displayer main.cpp)
target_link_libraries(displayer PRIVATE Qt6::Widgets)

add_custom_command(TARGET displayer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        $<TARGET_FILE:displayer> 
        ${CMAKE_CURRENT_SOURCE_DIR}/../linux/project-spec/meta-user/recipes-apps/displayer/files
)
