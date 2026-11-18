cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(dxBackend
	"src/DDSUtilities.cpp"
	"src/dxBackend.cpp"
	"src/dxPipelineBuilder.cpp"
	"src/dxContext.cpp"
    	"src/dxDescriptorSet.cpp"
	"src/dxRenderSystem.cpp"
    	"src/dxUpload.cpp"
	"src/dxPipelineState.cpp"
    	"src/dxVertexBufferSet.cpp"
	"src/Win32Graphics.cpp"
)

target_sources(
    dxBackend
    PUBLIC
        FILE_SET dxbackend_headers
        TYPE HEADERS
        BASE_DIRS "include"
        FILES
        "include/dxBackend.hpp"
        "include/Win32Graphics.hpp"
    PRIVATE
        FILE_SET privatedxbackend_headers
        TYPE HEADERS
        BASE_DIRS "src/"
        FILES
        "src/DDSUtilities.hpp"
	"src/dxPipelineBuilder.hpp"
        "src/dxContext.hpp"
        "src/dxDescriptorSet.hpp"
        "src/dxIndirectLayout.hpp"
        "src/dxFrameBufferedObjects.hpp"
        "src/dxRenderSystem.hpp"
        "src/dxUpload.hpp"
        "src/dxVertexBufferSet.hpp"
        "src/dxPipelineState.hpp"
)

#SET(D3DCORE_DLL ${VCPKG_INSTALLED_DIR}/x64-windows/bin/D3D12Core.dll)
#SET(DXIL_DLL ${VCPKG_INSTALLED_DIR}/x64-windows/bin/dxil.dll)

#add_library(DX3DCore UNKNOWN IMPORTED)
#SET_PROPERTY(TARGET DX3DCore PROPERTY IMPORTED_LOCATION   ${D3DCORE_DLL})

#message("D3D Libs")
#message(${D3DCORE_DLL})
#message(${DXIL_DLL})

#add_library(DXIL MODULE IMPORTED)
#SET_PROPERTY(TARGET DXIL PROPERTY IMPORTED_LOCATION     ${DXIL_DLL})

target_link_libraries(dxBackend PRIVATE flex BackendShared shaderpreprocessor)

#INSTALL(TARGETS dxBackend DESTINATION lib)
#INSTALL(IMPORTED_RUNTIME_ARTIFACTS DXIL DESTINATION runtime)
#INSTALL(IMPORTED_RUNTIME_ARTIFACTS DX3DCore DESTINATION runtime)

set(WINPIX_LOCATION "${FLEX_ROOT}/ThirdParty/pix/bin/x64/")
ADD_LIBRARY(WINPIX UNKNOWN IMPORTED)
SET_PROPERTY(TARGET WINPIX PROPERTY IMPORTED_IMPLIB     ${WINPIX_LOCATION}/WinPixEventRuntime.lib)
SET_PROPERTY(TARGET WINPIX PROPERTY IMPORTED_LOCATION   ${WINPIX_LOCATION}/WinPixEventRuntime.dll)

target_include_directories(dxBackend PUBLIC ${FLEX_ROOT}/ThirdParty/pix/Include/WinPixEventRuntime)    
target_link_libraries(dxBackend PUBLIC WINPIX)

add_library(dxHeaders INTERFACE)
target_include_directories(dxHeaders INTERFACE "src")

add_custom_command(TARGET dxBackend POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy ${FLEX_ROOT}/ThirdParty/Pix/bin/x64/WinPixEventRuntime.dll ${CMAKE_CURRENT_BINARY_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy ${VCPKG_INSTALLED_DIR}/x64-windows/bin/D3D12Core.dll ${CMAKE_CURRENT_BINARY_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy ${VCPKG_INSTALLED_DIR}/x64-windows/bin/dxil.dll ${CMAKE_CURRENT_BINARY_DIR}
    COMMAND_EXPAND_LISTS)

