cmake_minimum_required(VERSION 3.25)

project(
	CorpseAim
	VERSION 0.1.1
	LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The core (corpse choice, settings) has no game headers: it builds anywhere and is unit-tested with
# tests/run_tests.bat (MSVC) or tests/run_tests.sh (Linux). The plugin only builds with MSVC.
if(MSVC)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
	add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
	add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/permissive->
	                    $<$<COMPILE_LANGUAGE:CXX>:/Zc:preprocessor>
	                    $<$<COMPILE_LANGUAGE:CXX>:/EHsc>
	                    /MP /bigobj /utf-8 /W3)
endif()

file(GLOB CA_CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/core/*.cpp")
add_library(ca_core STATIC ${CA_CORE_SOURCES})
target_include_directories(ca_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")

if(NOT MSVC)
	file(GLOB CA_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
	add_executable(ca_tests ${CA_TEST_SOURCES})
	target_include_directories(ca_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
	target_link_libraries(ca_tests PRIVATE ca_core)
	return()
endif()

# CommonLibSSE-NG (alandtse/CommonLibVR, ng branch): one DLL for SE 1.5.97, AE 1.6.x (and VR, untested).
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/CommonLibVR EXCLUDE_FROM_ALL)
if(NOT COMMAND add_commonlibsse_plugin)
	include("${CMAKE_CURRENT_SOURCE_DIR}/extern/CommonLibVR/cmake/CommonLibSSE.cmake")
endif()

file(GLOB CA_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
file(GLOB CA_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")

add_commonlibsse_plugin(
	${PROJECT_NAME}
	NAME "CorpseAim"
	AUTHOR "BiyasForge"
	VERSION ${PROJECT_VERSION}
	SOURCES ${CA_SOURCES} ${CA_HEADERS}
)

target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(${PROJECT_NAME} PRIVATE ca_core)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)
