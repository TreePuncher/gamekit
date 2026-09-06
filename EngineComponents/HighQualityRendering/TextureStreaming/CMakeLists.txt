cmake_minimum_required(VERSION 3.31)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(TextureStreaming)

target_sources(TextureStreaming
    PRIVATE
	TextureStreamingUtilities.cpp
	PUBLIC 
	FILE_SET texturestreaming_headers
    TYPE HEADERS
    FILES
	TextureStreamingUtilities.hpp
)

target_link_libraries(TextureStreaming PUBLIC flex HighQualityRenderingComponent)
