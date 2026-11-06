cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FetchContent_Declare(
  nvidia-physx
  GIT_REPOSITORY https://github.com/NVIDIA-Omniverse/PhysX.git
  GIT_TAG        da950a3537927784951853c66618036f332ca0ce # version 5.9.1
)

FetchContent_MakeAvailable(nvidia-physx)

add_library(PhysxComponent
    "src/PhysicsDebugVis.cpp"
    "src/physicsutilities.cpp"
)

target_sources(
    PhysxComponent
    PUBLIC
    FILE_SET physxcomponent_headers
    TYPE HEADERS
    FILES
    "include/PhysicsUtilities.hpp"
    "include/PhysicsDebugVis.hpp"
)

target_include_directories(PhysxComponent
    PUBLIC
    "include"
    "PhysX/include"
    PRIVATE
    "src"
)

target_link_libraries(PhysxComponent 
    PUBLIC 
    flex
    #PhysXExtensions_static_64
    #PhysX_static_64
    #PhysXPvdSDK_static_64
    #PhysXCommon_static_64
    #PhysXFoundation_static_64
)

install(TARGETS PhysxComponent FILE_SET physxcomponent_headers)
install(TARGETS PhysxComponent DESTINATION lib)
