#Box3D Physics
cmake_minimum_required(VERSION 3.25)

project(TerrainRendering)
include(FetchContent)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BOX3D_DOUBLE_PRECISION ON)

FetchContent_Declare(
  box3d
  GIT_REPOSITORY https://github.com/erincatto/box3d.git
  GIT_TAG        336263320469e5e9febfe18697ab562488f7e97a # version 5.9.1
)

FetchContent_MakeAvailable(box3d)

add_executable(
    Box3DTest
    src/main.cpp
)

target_link_libraries(Box3DTest PRIVATE exampleframework objloader HighQualityRenderingComponent TextureStreaming AngelScriptComponents box3d::box3d)

if(NOT EXISTS ${PROJECT_BINARY_DIR}/assets)
    file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/assets)
endif()

file(COPY "${FLEX_ROOT}/shaders" DESTINATION ${PROJECT_BINARY_DIR}/assets)
file(COPY "${PROJECT_SOURCE_DIR}/assets" DESTINATION ${PROJECT_BINARY_DIR})

