cmake_minimum_required(VERSION 3.31)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(CBT)

target_sources(CBT
    PRIVATE
    "src/CBT.cpp"
    "src/HalfEdgeMesh.cpp"
    "src/CBTTerrain.cpp"
    "src/PlanetComponent.cpp"
)

target_sources(
    CBT
    PUBLIC
    FILE_SET cbt_headers
    TYPE HEADERS
    BASE_DIRS "includes"
    FILES
    "includes/CBT.hpp"
    "includes/HalfEdgeMesh.hpp"
    "includes/CBTTerrain.hpp"
    "includes/PlanetComponent.hpp"
)

target_link_libraries(CBT PRIVATE flex MathUtilities)
