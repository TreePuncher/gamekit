#Editor
cmake_minimum_required(VERSION 3.23)

if(WIN32)
	project(Editor LANGUAGES CXX VERSION 0.0.1)

	set(CMAKE_CXX_STANDARD 23)
	set(CMAKE_CXX_STANDARD_REQUIRED ON)

	set(CMAKE_AUTOMOC ON)
	set(CMAKE_AUTORCC ON)
	set(CMAKE_AUTOUIC ON)

	find_package(pxr CONFIG REQUIRED)
	find_package(Qt6 REQUIRED COMPONENTS Core Widgets GUI)
	find_package(boost_process CONFIG REQUIRED)
	find_package(boost_json CONFIG REQUIRED)

	set(CMAKE_AUTOUIC_SEARCH_PATHS ui)

	qt_standard_project_setup()

	file (GLOB CPP_FILES "src/*.cpp")
	file (GLOB HPP_FILES "include/*.hpp")
	file (GLOB resources_FILES "EditorResources/*")

	set(CMAKE_AUTOMOC ON)
	set(CMAKE_AUTOUIC ON)
	set(CMAKE_AUTORCC ON)

	qt_add_executable(editor
		${CPP_FILES}
	)

	target_sources(
		editor
		PUBLIC
		FILE_SET editor_headers
		TYPE HEADERS
		FILES
		${HPP_FILES}
	)

	target_include_directories(editor PRIVATE "${FLEX_ROOT}/ThirdParty/cmp/include")
	target_include_directories(editor PRIVATE $<BUILD_INTERFACE:${AUTOGEN_INCLUDE_DIR}>)
	target_include_directories(editor PRIVATE ./include)

	target_link_libraries(editor PRIVATE flex Qt::Core Qt::Widgets Qt::Gui)
	target_link_libraries(editor PRIVATE EditorReflection)
	target_link_libraries(editor PRIVATE ar arch gf js tf kind pcp plug sdf tf ts usd usdProc vt work sdr)
	target_link_libraries(editor PRIVATE Boost::process)
	target_link_libraries(editor PRIVATE dxBackend AngelScriptComponents PhysxComponent HighQualityRenderingComponent TextureStreaming)
	target_link_libraries(editor PRIVATE Boost::json)

	#set_target_properties(editor PROPERTIES UNITY_BUILD ON)
	#set_target_properties(editor PROPERTIES WIN32_EXECUTABLE ON)
	target_compile_definitions(editor PUBLIC UNICODE)
    target_compile_options(editor PUBLIC /UTF-8 /bigobj)

	if(${CMAKE_BUILD_TYPE} STREQUAL "Debug")
		target_link_libraries(editor PRIVATE ${FLEX_ROOT}/ThirdParty/cmp/lib/bin/x64/CMP_Core_MDd.lib)
	elseif(${CMAKE_BUILD_TYPE} STREQUAL "Release")
		target_link_libraries(editor PRIVATE ${FLEX_ROOT}/ThirdParty/cmp/lib/bin/x64/CMP_Core_MD.lib)
	elseif(${CMAKE_BUILD_TYPE} STREQUAL "RelWithDebInfo")
		target_link_libraries(editor PRIVATE ${FLEX_ROOT}/ThirdParty/cmp/lib/bin/x64/CMP_Core_MD.lib)
	endif()

	qt_generate_deploy_app_script(
		TARGET editor
		OUTPUT_SCRIPT deploy_script
		NO_UNSUPPORTED_PLATFORM_ERROR
	)
	install(SCRIPT ${deploy_script})

	add_dependencies(editor ASSETS)

	Flex_LinkAssets(editor)
	Flex_CopyReflectionLibraries(editor)

	find_program(WINDEPLOYQT_EXECUTABLE NAMES windeployqt windeployqt.exe
		HINTS "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/qt6/bin")

	add_custom_command(
		TARGET editor POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/Resources $<TARGET_FILE_DIR:editor>/Resources
		COMMAND Qt6::windeployqt ARGS $<TARGET_FILE:editor>)

	if(NOT EXISTS ${PROJECT_BINARY_DIR}/assets)
		file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/assets)
	endif()

	file(COPY "${FLEX_ROOT}/shaders" DESTINATION ${PROJECT_BINARY_DIR}/assets)
	endif()
