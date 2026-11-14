cmake_minimum_required(VERSION 4.0)
message("Including PhysX Component")
cmake_policy(SET CMP0169 OLD)

project(PhysxComponent)
include(FetchContent)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FetchContent_Declare(
    physx
    GIT_REPOSITORY https://github.com/NVIDIA-Omniverse/PhysX.git
    GIT_TAG        da950a3537927784951853c66618036f332ca0ce # version 5.9.1
    SOURCE_SUBDIR  "physx/compiler/public"
)

FetchContent_Populate(physx)

FetchContent_GetProperties(
    physx
    SOURCE_DIR PHYSX_ROOT_DIR
    BINARY_DIR PHYSX_BUILD_DIR)

#set(PHYSX_ROOT_DIR PATH INTERNAL ${PHYSX_ROOT_DIR})
FetchContent_MakeAvailable(physx)

file(
    GLOB_RECURSE PHYSX_SRC
    LIST_DIRECTORIES false
    ${PHYSX_ROOT_DIR}/physx/source/*.cpp
)

file(
    GLOB_RECURSE
    PHYSX_INCLUDES
    LIST_DIRECTORIES true
    ${PHYSX_ROOT_DIR}/physx/source/*/include
)

list(FILTER PHYSX_SRC EXCLUDE REGEX "unix")
list(FILTER PHYSX_SRC EXCLUDE REGEX "PxG")
list(FILTER PHYSX_SRC EXCLUDE REGEX "Gpu")
list(FILTER PHYSX_SRC EXCLUDE REGEX "cuda")
list(FILTER PHYSX_SRC EXCLUDE REGEX "gpucommon")
list(FILTER PHYSX_SRC EXCLUDE REGEX "gpusimulationcontroller")
list(FILTER PHYSX_SRC EXCLUDE REGEX "gpusolver")
list(FILTER PHYSX_SRC EXCLUDE REGEX "gpubroadphase")
list(FILTER PHYSX_SRC EXCLUDE REGEX "gpunarrowphase")
list(FILTER PHYSX_SRC EXCLUDE REGEX "gpuarticulation")
list(FILTER PHYSX_INCLUDES EXCLUDE REGEX "PxGpu.")

message(STATUS ${PHYSX_ROOT_DIR})
message(STATUS ${PHYSX_BUILD_DIR})
#message(STATUS ${PHYSX_SRC})
message(STATUS ${PHYSX_INCLUDES})

foreach(elem IN LISTS PHYSX_SRC)
    message("${elem}")
endforeach()

add_library(PhysxComponent
    "src/PhysicsDebugVis.cpp"
    "src/physicsutilities.cpp"
)

target_sources(
    PhysxComponent
    PRIVATE
    ${PHYSX_SRC}
)

target_compile_definitions(
    PhysxComponent
    PRIVATE
    PX_PHYSX_STATIC_LIB
    DISABLE_CUDA_PHYSX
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
    "${PHYSX_ROOT_DIR}/physx/include"
    ${PHYSX_INCLUDES}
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
