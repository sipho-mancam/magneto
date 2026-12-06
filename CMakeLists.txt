cmake_minimum_required(VERSION 3.16)

project(Magneto LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Find Qt6 and required modules (Core, Gui, Quick for QML)
find_package(Qt6 COMPONENTS Core Gui Quick REQUIRED)

add_executable(Magneto main.cpp)

# Link the executable against the necessary Qt libraries
target_link_libraries(Magneto PRIVATE Qt6::Core Qt6::Gui Qt6::Quick)