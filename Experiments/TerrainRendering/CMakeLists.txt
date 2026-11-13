#Terrain Rendering

project(TerrainRendering)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(
    TerrainRenderingExample
    src/main.cpp
)


target_link_libraries(TerrainRenderingExample PRIVATE exampleframework objloader HighQualityRenderingComponent TextureStreaming AngelScriptComponents CBT)

if(NOT EXISTS ${PROJECT_BINARY_DIR}/assets)
    file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/assets)
endif()

file(COPY "${FLEX_ROOT}/shaders" DESTINATION ${PROJECT_BINARY_DIR}/assets)
file(COPY "${PROJECT_SOURCE_DIR}/assets" DESTINATION ${PROJECT_BINARY_DIR})

