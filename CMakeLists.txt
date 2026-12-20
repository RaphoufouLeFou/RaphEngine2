cmake_minimum_required(VERSION 3.21.2)

project(RaphEngine2 VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(FetchContent)

option(RAPHENGINE2_ENABLE_ASAN "Build RaphEngine2 with AddressSanitizer" OFF)
option(RAPHENGINE2_STATIC "Static engine, pinned static dependencies and static C++ runtime (release builds)" OFF)

# Release builds: everything is fetched at a pinned version and linked statically
if(RAPHENGINE2_STATIC)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(RAPHENGINE2_LIB_TYPE STATIC)
    if(WIN32 AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
else()
    set(RAPHENGINE2_LIB_TYPE SHARED)
endif()

file(GLOB RaphEngine2_SRC
     "src/*.cpp"
     "src/*/*.cpp"
     "src/*/*/*.cpp"
)

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/imgui)

if(NOT EXISTS ${IMGUI_DIR}/imgui.cpp)
    message(FATAL_ERROR "imgui not found at ${IMGUI_DIR} - did you clone it into the project root?")
endif()

file(GLOB IMGUI_CORE_SRC "${IMGUI_DIR}/*.cpp")

set(IMGUI_BACKEND_SRC
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    ${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp
    # ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
    # ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
    # ${IMGUI_DIR}/backends/imgui_impl_dx12.cpp
    # ${IMGUI_DIR}/backends/imgui_impl_win32.cpp   # needed alongside DX backends on Windows
)

list(APPEND RaphEngine2_SRC ${IMGUI_CORE_SRC} ${IMGUI_BACKEND_SRC})

add_library(RaphEngine2 ${RAPHENGINE2_LIB_TYPE} ${RaphEngine2_SRC})

target_compile_definitions(RaphEngine2
    PRIVATE
        RAPHENGINE_EXPORTS
        GLFW_INCLUDE_NONE
)

target_compile_features(RaphEngine2 PUBLIC cxx_std_20)

set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

if(WIN32)
    target_compile_options(RaphEngine2 PRIVATE /W4 /permissive- /wd4251 /arch:AVX2)
    # windows.h (chunk.cpp) defines min/max macros that break std::min and glm::min
    target_compile_definitions(RaphEngine2 PRIVATE NOMINMAX)
elseif(ANDROID)
    target_compile_options(RaphEngine2 PRIVATE -pedantic -fPIC -O3)
else()
    target_compile_options(RaphEngine2 PRIVATE -Wall -Wextra -Werror -pedantic -fPIC -mavx2 -mfma -O3 -g)
endif()

# The consumer links the C++ runtime statically too, so the game has no libstdc++ dependency
if(RAPHENGINE2_STATIC)
    target_compile_definitions(RaphEngine2 PUBLIC RAPHENGINE_STATIC)
    if(NOT WIN32)
        target_link_options(RaphEngine2 INTERFACE -static-libstdc++ -static-libgcc)
    endif()
endif()


if(RAPHENGINE2_ENABLE_ASAN AND NOT WIN32)
    target_compile_options(RaphEngine2 PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
    target_link_options(RaphEngine2 PRIVATE -fsanitize=address -g)
endif()

target_include_directories(RaphEngine2
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/RaphEngine2>
        $<INSTALL_INTERFACE:include>
)

set_target_properties(RaphEngine2 PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 1
)


# ========================
# dependencies
# ========================

# Version resources of glew (Latin-1 text) and assimp ("\xA9" escape) are rejected by llvm-rc,
# and resources inside a static library never reach the game anyway
function(raphengine2_drop_static_rc target)
    if(NOT WIN32)
        return()
    endif()
    get_target_property(_type ${target} TYPE)
    if(_type STREQUAL "STATIC_LIBRARY")
        get_target_property(_sources ${target} SOURCES)
        list(FILTER _sources EXCLUDE REGEX "\\.rc$")
        set_target_properties(${target} PROPERTIES SOURCES "${_sources}")
    endif()
endfunction()

# TBB: tbb::parallel_for is used directly (terrain, texture baking), on every platform
if(RAPHENGINE2_STATIC)
    set(TBB_TEST OFF CACHE BOOL "" FORCE)
    set(TBB_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(TBB_STRICT OFF CACHE BOOL "" FORCE)
    set(TBB_INSTALL OFF CACHE BOOL "" FORCE)
    set(TBBMALLOC_BUILD OFF CACHE BOOL "" FORCE)
    set(TBB_DISABLE_HWLOC_AUTOMATIC_SEARCH ON CACHE BOOL "" FORCE)

    FetchContent_Declare(
        tbb
        GIT_REPOSITORY https://github.com/uxlfoundation/oneTBB.git
        GIT_TAG v2023.1.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(tbb)
    target_link_libraries(RaphEngine2 PUBLIC TBB::tbb)
elseif(NOT WIN32)
    find_package(TBB REQUIRED)
    target_link_libraries(RaphEngine2 PUBLIC TBB::tbb)
endif()

#imgui

target_include_directories(RaphEngine2
    PUBLIC
        $<BUILD_INTERFACE:${IMGUI_DIR}>
        $<BUILD_INTERFACE:${IMGUI_DIR}/backends>
)

# glm
if(NOT RAPHENGINE2_STATIC)
    find_package(glm QUIET)
endif()

if(NOT glm_FOUND)
    FetchContent_Declare(
        glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG 0af55ccecd98d4e5a8d1fad7de25ba429d60e863
    )
    FetchContent_MakeAvailable(glm)
endif()

target_link_libraries(RaphEngine2 PRIVATE glm::glm)

# miniaudio
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.25
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR does-not-exist
)
FetchContent_MakeAvailable(miniaudio)

add_library(miniaudio INTERFACE)
target_include_directories(miniaudio INTERFACE ${miniaudio_SOURCE_DIR})

if(UNIX AND NOT APPLE)
    target_link_libraries(miniaudio INTERFACE pthread m dl)
endif()

# nlohmann json
if(NOT RAPHENGINE2_STATIC)
    find_package(nlohmann_json QUIET)
endif()

if(nlohmann_json_FOUND)
    target_link_libraries(RaphEngine2 PUBLIC nlohmann_json::nlohmann_json)
else()
    FetchContent_Declare(
        nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.12.0
    )
    FetchContent_MakeAvailable(nlohmann_json)

    target_link_libraries(RaphEngine2 PRIVATE nlohmann_json::nlohmann_json)

    target_include_directories(RaphEngine2 PUBLIC
        $<BUILD_INTERFACE:${nlohmann_json_SOURCE_DIR}/include>
    )
endif()

# GLEW
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(RAPHENGINE2_STATIC)
    set(glew-cmake_BUILD_SHARED OFF CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
    glew
    GIT_REPOSITORY https://github.com/Perlmint/glew-cmake.git
    GIT_TAG glew-cmake-2.2.0
    #    PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/patch-glew-getstring.cmake
)

# EGL only exists on Linux/Android
if(NOT WIN32)
    add_compile_definitions(GLEW_EGL)
endif()
FetchContent_MakeAvailable(glew)

raphengine2_drop_static_rc(libglew_static)

target_link_libraries(RaphEngine2 PRIVATE libglew_static)
if(NOT WIN32)
    target_link_libraries(RaphEngine2 PRIVATE EGL)
endif()

# GLFW
if(NOT RAPHENGINE2_STATIC)
    find_package(glfw3 QUIET)
endif()

if(NOT glfw3_FOUND)
	set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
	set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
	set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)

	if(RAPHENGINE2_STATIC)
		set(_glfw_tag 3.4)
		set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

		# Wayland backend only when the build image has its headers and scanner
		if(NOT WIN32)
			find_program(_wayland_scanner wayland-scanner)
			find_package(PkgConfig QUIET)
			if(PkgConfig_FOUND)
				pkg_check_modules(_wayland QUIET wayland-client wayland-cursor wayland-egl xkbcommon)
			endif()
			if(NOT _wayland_scanner OR NOT _wayland_FOUND)
				message(STATUS "GLFW: Wayland backend disabled (headers or wayland-scanner missing)")
				set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
			endif()
		endif()
	else()
		set(_glfw_tag 3.3.9)
	endif()

	FetchContent_Declare(
		glfw3
		GIT_REPOSITORY https://github.com/glfw/glfw.git
		GIT_TAG ${_glfw_tag}
	)

	# Termux reports Android and GLFW needs to be told it's Linux, never on Windows
	if(WIN32)
		FetchContent_MakeAvailable(glfw3)
	else()
		set(_real_system_name "${CMAKE_SYSTEM_NAME}")
		set(CMAKE_SYSTEM_NAME "Linux")
		FetchContent_MakeAvailable(glfw3)
		set(CMAKE_SYSTEM_NAME "${_real_system_name}")
		unset(_real_system_name)
	endif()

endif()

target_link_libraries(RaphEngine2 PRIVATE glfw)

# freetype
if(NOT RAPHENGINE2_STATIC)
    find_package(Freetype QUIET)
endif()

if(NOT Freetype_FOUND)

    set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)

    FetchContent_Declare(
        freetype
        GIT_REPOSITORY https://github.com/freetype/freetype.git
        GIT_TAG VER-2-13-3
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(freetype)

    if(NOT TARGET Freetype::Freetype)
        add_library(Freetype::Freetype ALIAS freetype)
    endif()
endif()

# RmlUi
FetchContent_Declare(
    rmlui
    GIT_REPOSITORY https://github.com/mikke89/RmlUi.git
    GIT_TAG 6.2
)

target_compile_definitions(RaphEngine2 PRIVATE RMLUI_NUM_MSAA_SAMPLES=0)
set(_rmlui_saved_cmake_version "${CMAKE_VERSION}")
set(CMAKE_VERSION "3.20.0")
FetchContent_MakeAvailable(rmlui)
set(CMAKE_VERSION "${_rmlui_saved_cmake_version}")
unset(_rmlui_saved_cmake_version)

target_link_libraries(RaphEngine2 PRIVATE $<BUILD_INTERFACE:RmlUi::RmlUi>)

target_link_libraries(RaphEngine2 PRIVATE miniaudio)

set(RMLUI_BACKEND_DIR ${rmlui_SOURCE_DIR}/Backends)

target_sources(RaphEngine2 PRIVATE
    ${RMLUI_BACKEND_DIR}/RmlUi_Platform_GLFW.cpp
    ${RMLUI_BACKEND_DIR}/RmlUi_Renderer_GL3.cpp
)

if(NOT WIN32)
    set_source_files_properties(
        ${RMLUI_BACKEND_DIR}/RmlUi_Platform_GLFW.cpp
        ${RMLUI_BACKEND_DIR}/RmlUi_Renderer_GL3.cpp
        PROPERTIES COMPILE_OPTIONS "-Wno-error"
    )
endif()

target_include_directories(RaphEngine2 PRIVATE ${RMLUI_BACKEND_DIR})
target_compile_definitions(RaphEngine2 PRIVATE
    "RMLUI_GL3_CUSTOM_LOADER=<GL/glew.h>"
)

# stb_image
FetchContent_Declare(
    stb_image
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
)

FetchContent_MakeAvailable(stb_image)

target_include_directories(RaphEngine2 PRIVATE ${stb_image_SOURCE_DIR})

# assimp
if(NOT RAPHENGINE2_STATIC)
    find_package(assimp QUIET)
endif()

if(NOT assimp_FOUND)
    set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)

    if(RAPHENGINE2_STATIC)
        set(_assimp_tag v6.0.5)
        set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
        set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
        set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
    else()
        set(_assimp_tag v5.2.5)
    endif()

    FetchContent_Declare(
        assimp
        GIT_REPOSITORY https://github.com/assimp/assimp.git
        GIT_TAG ${_assimp_tag}
    )
    FetchContent_MakeAvailable(assimp)
    raphengine2_drop_static_rc(assimp)
endif()

target_link_libraries(RaphEngine2 PRIVATE assimp::assimp)

# ========================
# Install
# ========================

# Release builds link the engine straight into the game, nothing to install
if(NOT RAPHENGINE2_STATIC)

install(TARGETS RaphEngine2
    EXPORT RaphEngine2Targets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/RaphEngine2ConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/RaphEngine2Config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/RaphEngine2Config.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/RaphEngine2
)

install(EXPORT RaphEngine2Targets
    FILE RaphEngine2Targets.cmake
    NAMESPACE RaphEngine2::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/RaphEngine2
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/RaphEngine2Config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/RaphEngine2ConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/RaphEngine2
)

endif()

# add_subdirectory(editor)
