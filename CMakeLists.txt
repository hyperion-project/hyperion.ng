#=============================================================================
# Minimum required CMake version is 3.10.0
#=============================================================================

cmake_minimum_required(VERSION 3.10.0)

#=============================================================================
# CMake policies
#=============================================================================

# Disable passing /W3 by default on MSVC
if(POLICY CMP0092)
	cmake_policy(SET CMP0092 NEW)
endif()

# Avoid warning about DOWNLOAD_EXTRACT_TIMESTAMP
if(POLICY CMP0135)
	cmake_policy(SET CMP0135 NEW)
endif()

#=============================================================================
# Append our cmake module path (for include, find, etc.)
# Include the helper macros/functions and parse semantic version
#=============================================================================

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(HelperMacros)
include(HelperFunctions)

file(STRINGS ".version" HYPERION_VERSION)
SetVersionNumber(HYPERION ${HYPERION_VERSION})

#=============================================================================
# Our main project :)
#=============================================================================

project(hyperion VERSION ${HYPERION_VERSION_MAJOR}.${HYPERION_VERSION_MINOR}.${HYPERION_VERSION_PATCH})

#=============================================================================
# Set the required Cxx standard
#=============================================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_COMPILER_IS_GNUCXX)
	add_compile_options(-Wno-psabi)
endif()

#=============================================================================
# Suppress warnings from external dependencies only
# Note: Project code warnings are NOT suppressed - use SYSTEM includes for external headers
#=============================================================================

if(MSVC)
	# Only suppress C4996 deprecation warnings for CRT functions (used across the project)
	# All other warnings from external headers are suppressed via SYSTEM include directories
	add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

#=============================================================================
# Instruct CMake to run moc automatically when needed and auto prepare .qrc files
#=============================================================================

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

#=============================================================================
# Use compiler cache (ccache or buildcache) as compiler launcher
#=============================================================================

option(USE_COMPILER_CACHE "Enable compiler cache (ccache or buildcache)" OFF)
if(USE_COMPILER_CACHE)
	find_program(CACHE_PROG ccache)
	if(NOT CACHE_PROG)
		find_program(CACHE_PROG buildcache)
	endif()
	if(CACHE_PROG)
		PrintMessage("Compiler cache" ${CACHE_PROG})
		set(CMAKE_C_COMPILER_LAUNCHER   ${CACHE_PROG})
		set(CMAKE_CXX_COMPILER_LAUNCHER ${CACHE_PROG})
	else()
		PrintMessage("Compiler cache" "No compiler cache found (ccache/buildcache)")
	endif()
endif()

#=============================================================================
# Set output directories and add the project/dependencies include directory
#=============================================================================

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

if(MSVC)
	foreach(CONFIG_TYPE "RELEASE" "DEBUG" "RELWITHDEBINFO" "MINSIZEREL")
		set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_TYPE} ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
		set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${CONFIG_TYPE} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY})
		set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${CONFIG_TYPE} ${CMAKE_ARCHIVE_OUTPUT_DIRECTORY})
	endforeach()
endif()

# Mark external dependencies as SYSTEM to suppress warnings from external headers
include_directories(SYSTEM ${CMAKE_SOURCE_DIR}/dependencies/include)
# Project includes - warnings are enabled
include_directories(${CMAKE_SOURCE_DIR}/include)

#=============================================================================
# Write version to default config and determine branch name / build id
#=============================================================================

set(DEFAULT_JSON_CONFIG_FILE ${CMAKE_CURRENT_SOURCE_DIR}/settings/hyperion.settings.json.default)
file(READ ${DEFAULT_JSON_CONFIG_FILE} DEFAULT_JSON_CONFIG_VAR)
string(REPLACE "configVersionValue" ${HYPERION_VERSION} DEFAULT_JSON_CONFIG_VAR "${DEFAULT_JSON_CONFIG_VAR}")
file(WRITE ${CMAKE_BINARY_DIR}/settings/hyperion.settings.json.default "${DEFAULT_JSON_CONFIG_VAR}")

include(GitVersion)

#=============================================================================
# Set build timestamp
#=============================================================================

# Get the current UTC time in a cross-platform way
string(TIMESTAMP BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S" UTC)
add_compile_definitions(BUILD_TIMESTAMP="${BUILD_TIMESTAMP}")

#=============================================================================
# Set default build variables
#=============================================================================

# Grabber
set(DEFAULT_AMLOGIC                     OFF)
set(DEFAULT_DISPMANX                    OFF)
set(DEFAULT_DDA                         OFF)
set(DEFAULT_DRM                         OFF)
set(DEFAULT_DX                          OFF)
set(DEFAULT_FB                          OFF)
set(DEFAULT_MF                          OFF)
set(DEFAULT_OSX                         OFF)
set(DEFAULT_QT                          ON)
set(DEFAULT_V4L2                        OFF)
set(DEFAULT_AUDIO                       ON)
set(DEFAULT_X11                         OFF)
set(DEFAULT_XCB                         OFF)
set(DEFAULT_WAYLAND                     OFF)
set(DEFAULT_GAMESCOPE                   OFF)

# Input
set(DEFAULT_BOBLIGHT_SERVER             ON)
set(DEFAULT_CEC                         OFF)
set(DEFAULT_FLATBUF_SERVER              ON)
set(DEFAULT_PROTOBUF_SERVER             ON)

# Output
set(DEFAULT_FORWARDER                   ON)
set(DEFAULT_FLATBUF_CONNECT             ON)

# LED-Devices
set(DEFAULT_DEV_NETWORK                 ON)
set(DEFAULT_DEV_SERIAL                  ON)
set(DEFAULT_DEV_SPI                     OFF)
set(DEFAULT_DEV_TINKERFORGE             OFF)
set(DEFAULT_DEV_USB_HID                 ON)
set(DEFAULT_DEV_WS281XPWM               OFF)
set(DEFAULT_DEV_FTDI                    ON)

# Services
set(DEFAULT_EFFECTENGINE                ON)
set(DEFAULT_MDNS                        ON)

# Standalone binaries
set(DEFAULT_REMOTE_CTL                  ON)
set(DEFAULT_AMLOGIC_EXT                 ON)
set(DEFAULT_DISPMANX_EXT                ON)
set(DEFAULT_DRM_EXT                     ON)
set(DEFAULT_FB_EXT                      ON)
set(DEFAULT_OSX_EXT                     ON)
set(DEFAULT_QT_EXT                      ON)
set(DEFAULT_V4L2_EXT                    ON)
set(DEFAULT_WAYLAND_EXT                 ON)
set(DEFAULT_X11_EXT                     ON)
set(DEFAULT_XCB_EXT                     ON)

# 3rd party libs
set(DEFAULT_USE_SYSTEM_LIBUSB_LIBS      OFF)
set(DEFAULT_USE_SYSTEM_LIBFTDI_LIBS     OFF)
set(DEFAULT_USE_SYSTEM_HIDAPI_LIBS      OFF)
set(DEFAULT_USE_SYSTEM_FLATBUFFERS_LIBS OFF)
set(DEFAULT_USE_SYSTEM_PROTO_LIBS       OFF)
set(DEFAULT_USE_SYSTEM_MBEDTLS_LIBS     OFF)
set(DEFAULT_USE_SYSTEM_QMDNS_LIBS       OFF)

# Tests
set(DEFAULT_TESTS                       OFF)

# Advanced features
set(DEFAULT_DEPLOY_DEPENDENCIES         ON)
set(DEFAULT_JSONCHECKS                  ON)
set(DEFAULT_EXPERIMENTAL                OFF)
set(DEFAULT_PROFILER                    OFF)
set(DEFAULT_GLOBAL_MEMORY_TRACKING      OFF)
set(DEFAULT_TRACE_IMAGE_MEMORY          OFF)
set(DEFAULT_TRACE_IMAGE_DATA_MEMORY     OFF)

# Build Hyperion with a reduced set of functionality, overwrites other default values
# HYPERION_LIGHT_NOTES shown next to HYPERION_LIGHT in the summary
set(DEFAULT_HYPERION_LIGHT              OFF)
set(HYPERION_LIGHT_NOTES                "")

# Build Hyperion with pre-build dependencies
set(DEFAULT_PRE_BUILT_DEPS              OFF)

#=============================================================================
# Determine/Evaluate the current platform
#=============================================================================

if(NOT DEFINED PLATFORM)
	set(PLATFORM)
	DeterminePlatform(PLATFORM)
	if(NOT PLATFORM)
		message(FATAL_ERROR "PLATFORM is not defined and could not be evaluated. Set -DPLATFORM=<rpi|amlogic|amlogic64|x11|osx|windows>")
	endif()
endif()

if("${PLATFORM}" MATCHES "osx")
	set(DEFAULT_OSX         ON)
	set(DEFAULT_AUDIO       OFF)
elseif("${PLATFORM}" MATCHES "windows")
	set(DEFAULT_DDA             ON)
	set(DEFAULT_MF              ON)
elseif(${CMAKE_SYSTEM_NAME} MATCHES "Linux")
	set(DEFAULT_DRM             ON)
	set(DEFAULT_FB              ON)
	set(DEFAULT_V4L2            ON)
	set(DEFAULT_DEV_SPI         ON)
	set(DEFAULT_DEV_TINKERFORGE ON)
	set(DEFAULT_CEC             ON)
	if("${PLATFORM}" MATCHES "rpi")
		set(DEFAULT_DISPMANX   ON)
		set(DEFAULT_DEV_WS281XPWM  ON)
	elseif("${PLATFORM}" MATCHES "^amlogic")
		set(DEFAULT_AMLOGIC     ON)
	elseif("${PLATFORM}" MATCHES "^x11")
		set(DEFAULT_WAYLAND    ON)
		set(DEFAULT_GAMESCOPE  ON)
		set(DEFAULT_X11        ON)
		set(DEFAULT_XCB        ON)
	endif()
endif()

#=============================================================================
# Set the build options
#=============================================================================

# --- Pre-built dependencies ---

option(USE_PRE_BUILT_DEPS "Build Hyperion with previously created dependencies (see also PRE_BUILT_DEPS_DIR)" ${DEFAULT_PRE_BUILT_DEPS})
option(FETCH_PRE_BUILT_DEPS "Download the pre-built dependencies if PRE_BUILT_DEPS_DIR is not set" ON)
set(PRE_BUILT_DEPS_DIR "" CACHE PATH "The folder in which the previously created dependencies are located")

if(USE_PRE_BUILT_DEPS AND NOT PRE_BUILT_DEPS_DIR)
	if(FETCH_PRE_BUILT_DEPS)
		include(cmake/FetchPreBuiltDeps.cmake)

		# Full build fallback
		if(NOT PRE_BUILT_DEPS_DIR)
			set(USE_PRE_BUILT_DEPS OFF)
		endif()
	else()
		message(FATAL_ERROR "The folder in which the previously created dependencies are located has not been defined. Please set PRE_BUILT_DEPS_DIR to this directory.")
	endif()
endif()

if(USE_PRE_BUILT_DEPS)
	# Handle expansion of the ~ to home directory
	if(PRE_BUILT_DEPS_DIR MATCHES "^~")
		string(REPLACE "~" "$ENV{HOME}" PRE_BUILT_DEPS_DIR "${PRE_BUILT_DEPS_DIR}")
	endif()

	# Check if the path is relative
	if(NOT IS_ABSOLUTE ${PRE_BUILT_DEPS_DIR})
		# Convert to absolute path based on the directory where CMake was executed
		get_filename_component(PRE_BUILT_DEPS_DIR "${CMAKE_SOURCE_DIR}/${PRE_BUILT_DEPS_DIR}" ABSOLUTE)
	endif()

	# Check if the directory exists
	if(NOT IS_DIRECTORY ${PRE_BUILT_DEPS_DIR})
		message(FATAL_ERROR "The specified PRE_BUILT_DEPS_DIR (${PRE_BUILT_DEPS_DIR}) does not exist.")
	endif()

	# Use pre-built dependencies
	set(DEFAULT_USE_SYSTEM_LIBUSB_LIBS      ON)
	set(DEFAULT_USE_SYSTEM_LIBFTDI_LIBS     ON)
	set(DEFAULT_USE_SYSTEM_HIDAPI_LIBS      ON)
	set(DEFAULT_USE_SYSTEM_FLATBUFFERS_LIBS ON)
	set(DEFAULT_USE_SYSTEM_PROTO_LIBS       ON)
	set(DEFAULT_USE_SYSTEM_MBEDTLS_LIBS     ON)
	set(DEFAULT_USE_SYSTEM_QMDNS_LIBS       ON)
endif()

# --- Hyperion Light Option ---

option(HYPERION_LIGHT "Build Hyperion with a reduced set of functionality" ${DEFAULT_HYPERION_LIGHT})

if(HYPERION_LIGHT)
	set(HYPERION_LIGHT_NOTES "(Hyperion is build with a reduced set of functionality.)")

	# Disable Screen/Video Grabbers
	set(DEFAULT_AMLOGIC                     OFF)
	set(DEFAULT_DDA                         OFF)
	set(DEFAULT_DISPMANX                    OFF)
	set(DEFAULT_DRM                         OFF)
	set(DEFAULT_DX                          OFF)
	set(DEFAULT_FB                          OFF)
	set(DEFAULT_GAMESCOPE                   OFF)
	set(DEFAULT_MF                          OFF)
	set(DEFAULT_OSX                         OFF)
	set(DEFAULT_QT                          OFF)
	set(DEFAULT_V4L2                        OFF)
	set(DEFAULT_WAYLAND                     OFF)
	set(DEFAULT_X11                         OFF)
	set(DEFAULT_XCB                         OFF)

	# Disable Audio Grabbers
	set(DEFAULT_AUDIO                       OFF)

	# Disable Input Servers
	set(DEFAULT_BOBLIGHT_SERVER             OFF)
	set(DEFAULT_CEC                         OFF)
	set(DEFAULT_FLATBUF_SERVER              OFF)
	set(DEFAULT_PROTOBUF_SERVER             OFF)

	# Disable Output Connectors
	set(DEFAULT_FORWARDER                   OFF)
	set(DEFAULT_FLATBUF_CONNECT             OFF)

	# Disable Services
	set(DEFAULT_EFFECTENGINE                OFF)
	set(DEFAULT_EXPERIMENTAL                OFF)
	set(DEFAULT_REMOTE_CTL                  OFF)

	set(DEFAULT_JSONCHECKS                  ON)
	set(DEFAULT_DEPLOY_DEPENDENCIES         ON)
endif()

# --- Grabber Options ---

option(ENABLE_AMLOGIC "Enable the AMLOGIC video grabber" ${DEFAULT_AMLOGIC})
option(ENABLE_DISPMANX "Enable the RPi dispmanx grabber" ${DEFAULT_DISPMANX})
option(ENABLE_DDA "Enable the DXGI DDA grabber" ${DEFAULT_DDA})
option(ENABLE_DRM "Enable the DRM grabber" ${DEFAULT_DRM})
if(ENABLE_AMLOGIC)
	set(ENABLE_DRM ON)
endif()
option(ENABLE_DX "Enable the DirectX grabber" ${DEFAULT_DX})
option(ENABLE_FB "Enable the framebuffer grabber" ${DEFAULT_FB})
if(ENABLE_AMLOGIC)
	set(ENABLE_FB ON)
endif()
option(ENABLE_MF "Enable the Media Foundation grabber" ${DEFAULT_MF})
option(ENABLE_OSX "Enable the OSX grabber" ${DEFAULT_OSX})
option(ENABLE_QT "Enable the Qt grabber" ${DEFAULT_QT})
option(ENABLE_V4L2 "Enable the V4L2 grabber" ${DEFAULT_V4L2})
option(ENABLE_X11 "Enable the X11 grabber" ${DEFAULT_X11})
option(ENABLE_XCB "Enable the XCB grabber" ${DEFAULT_XCB})
option(ENABLE_WAYLAND "Enable the Wayland grabber (xdg-desktop-portal)" ${DEFAULT_WAYLAND})
option(ENABLE_GAMESCOPE "Enable the Gamescope grabber (direct PipeWire, no portal)" ${DEFAULT_GAMESCOPE})
option(ENABLE_AUDIO "Enable the AUDIO grabber" ${DEFAULT_AUDIO})

# --- Input Options ---

option(ENABLE_BOBLIGHT_SERVER "Enable BOBLIGHT server" ${DEFAULT_BOBLIGHT_SERVER})
option(ENABLE_CEC "Enable the libcec and CEC control" ${DEFAULT_CEC})
option(ENABLE_FLATBUF_SERVER "Enable Flatbuffers server" ${DEFAULT_FLATBUF_SERVER})
option(ENABLE_PROTOBUF_SERVER "Enable Protocol Buffers server" ${DEFAULT_PROTOBUF_SERVER})

# --- Output Options ---

option(ENABLE_FORWARDER "Enable Hyperion forwarding" ${DEFAULT_FORWARDER})
option(ENABLE_FLATBUF_CONNECT "Enable Flatbuffers connecting remotely" ${DEFAULT_FLATBUF_CONNECT})
if(ENABLE_FORWARDER)
	set(ENABLE_FLATBUF_CONNECT ON)
endif()

# --- LED-Device Options ---

option(ENABLE_DEV_NETWORK "Enable the Network devices" ${DEFAULT_DEV_NETWORK})
option(ENABLE_DEV_SERIAL "Enable the Serial devices" ${DEFAULT_DEV_SERIAL})
option(ENABLE_DEV_SPI "Enable the SPI device" ${DEFAULT_DEV_SPI})
option(ENABLE_DEV_TINKERFORGE "Enable the TINKERFORGE device" ${DEFAULT_DEV_TINKERFORGE})
option(ENABLE_DEV_USB_HID "Enable the libusb and hid devices" ${DEFAULT_DEV_USB_HID})
option(ENABLE_DEV_WS281XPWM "Enable the WS281x-PWM device" ${DEFAULT_DEV_WS281XPWM})
option(ENABLE_DEV_FTDI "Enable the FTDI devices" ${DEFAULT_DEV_FTDI})

# --- Services Options ---

option(ENABLE_EFFECTENGINE "Enable Effect-Engine" ${DEFAULT_EFFECTENGINE})
option(ENABLE_MDNS "Enable mDNS (aka Zeroconf)" ${DEFAULT_MDNS})

# --- Standalone Binaries Options ---

option(ENABLE_REMOTE_CTL "Enable Hyperion remote control" ${DEFAULT_REMOTE_CTL})
if(ENABLE_FLATBUF_CONNECT)
	if(ENABLE_AMLOGIC)
		option(ENABLE_AMLOGIC_EXT "Enable standalone AMLOGIC video grabber" ${DEFAULT_AMLOGIC_EXT})
	endif()
	if(ENABLE_DISPMANX)
		option(ENABLE_DISPMANX_EXT "Enable standalone RPi dispmanx grabber" ${DEFAULT_DISPMANX_EXT})
	endif()
	if(ENABLE_DRM)
		option(ENABLE_DRM_EXT "Enable standalone DRM grabber" ${DEFAULT_DRM_EXT})
	endif()
	if(ENABLE_FB)
		option(ENABLE_FB_EXT "Enable standalone framebuffer grabber" ${DEFAULT_FB_EXT})
	endif()
	if(ENABLE_OSX)
		option(ENABLE_OSX_EXT "Enable standalone OSX grabber" ${DEFAULT_OSX_EXT})
	endif()
	if(ENABLE_QT)
		option(ENABLE_QT_EXT "Enable standalone Qt grabber" ${DEFAULT_QT_EXT})
	endif()
	if(ENABLE_V4L2)
		option(ENABLE_V4L2_EXT "Enable standalone V4L2 grabber" ${DEFAULT_V4L2_EXT})
	endif()
	if(ENABLE_WAYLAND)
		option(ENABLE_WAYLAND_EXT "Enable standalone Wayland grabber" ${DEFAULT_WAYLAND_EXT})
	endif()
	if(ENABLE_X11)
		option(ENABLE_X11_EXT "Enable standalone X11 grabber" ${DEFAULT_X11_EXT})
	endif()
	if(ENABLE_XCB)
		option(ENABLE_XCB_EXT "Enable standalone XCB grabber" ${DEFAULT_XCB_EXT})
	endif()
endif()

### --- Dependencies Options ---

if(ENABLE_DEV_USB_HID OR ENABLE_DEV_FTDI)
	option(USE_SYSTEM_LIBUSB_LIBS "Use LibUSB library from system" ${DEFAULT_USE_SYSTEM_LIBUSB_LIBS})
endif()

if(ENABLE_DEV_FTDI)
	option(USE_SYSTEM_LIBFTDI_LIBS "Use LibFTDI library from system" ${DEFAULT_USE_SYSTEM_LIBFTDI_LIBS})
endif()

if(ENABLE_DEV_USB_HID)
	option(USE_SYSTEM_HIDAPI_LIBS "Use HIDAPI library from system" ${DEFAULT_USE_SYSTEM_HIDAPI_LIBS})
endif()

if(ENABLE_FLATBUF_SERVER OR ENABLE_FLATBUF_CONNECT)
	option(USE_SYSTEM_FLATBUFFERS_LIBS "Use FlatBuffers library from system" ${DEFAULT_USE_SYSTEM_FLATBUFFERS_LIBS})
endif()

if(ENABLE_PROTOBUF_SERVER)
	option(USE_SYSTEM_PROTO_LIBS "Use Protocol Buffers library from system" ${DEFAULT_USE_SYSTEM_PROTO_LIBS})
endif()

option(USE_SYSTEM_MBEDTLS_LIBS "Use mbedTLS library from system" ${DEFAULT_USE_SYSTEM_MBEDTLS_LIBS})

if(ENABLE_MDNS)
	option(USE_SYSTEM_QMDNS_LIBS "Use QMdnsEngine library from system" ${DEFAULT_USE_SYSTEM_QMDNS_LIBS})
endif()

### --- Tests Options ---

option(ENABLE_TESTS "Compile additional test applications" ${DEFAULT_TESTS})

### --- Advanced Features Options ---

option(ENABLE_DEPLOY_DEPENDENCIES "Deploy with dependencies" ${DEFAULT_DEPLOY_DEPENDENCIES})
option(ENABLE_JSONCHECKS "Validate json schema files" ${DEFAULT_JSONCHECKS})
option(ENABLE_EXPERIMENTAL "Compile experimental features" ${DEFAULT_EXPERIMENTAL})
option(ENABLE_PROFILER "Enable profiler capabilities - NOT FOR RELEASE CODE" ${DEFAULT_PROFILER})
option(ENABLE_GLOBAL_MEMORY_TRACKING "Enable global memory tracking capabilities - NOT FOR RELEASE CODE" ${DEFAULT_GLOBAL_MEMORY_TRACKING})
option(ENABLE_TRACE_IMAGE_MEMORY "Enable Image memory tracking capabilities - NOT FOR RELEASE CODE" ${DEFAULT_TRACE_IMAGE_MEMORY})
option(ENABLE_TRACE_IMAGE_DATA_MEMORY "Enable ImageData memory tracking capabilities - NOT FOR RELEASE CODE" ${DEFAULT_TRACE_IMAGE_DATA_MEMORY})

#=============================================================================
# Configure the predefined header file to pass selected options to the code
#=============================================================================

configure_file("${PROJECT_SOURCE_DIR}/HyperionConfig.h.in" "${PROJECT_BINARY_DIR}/HyperionConfig.h")
include_directories(${PROJECT_BINARY_DIR})

# Setup header file cleanup job
if(NOT CMAKE_VERSION VERSION_LESS "3.15")
	set_directory_properties(PROPERTIES ADDITIONAL_CLEAN_FILES ${CMAKE_BINARY_DIR}/HyperionConfig.h)
else()
	set_directory_properties(PROPERTIES ADDITIONAL_MAKE_CLEAN_FILES ${CMAKE_BINARY_DIR}/HyperionConfig.h)
endif()

#=============================================================================
# Check JSON files/schemas
#=============================================================================

if(ENABLE_JSONCHECKS OR ENABLE_EFFECTENGINE)
	if(CMAKE_VERSION VERSION_LESS "3.12")
		set(Python_ADDITIONAL_VERSIONS 3.5)
		find_package(PythonInterp 3.5 REQUIRED)
	else()
		find_package(Python3 3.5 REQUIRED)
		set(PYTHON_EXECUTABLE ${Python3_EXECUTABLE})
	endif()
endif()

if(ENABLE_JSONCHECKS)
	# check all json files
	file(GLOB_RECURSE HYPERION_SCHEMAS RELATIVE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/libsrc/*schema*.json)
	set(JSON_FILES ${CMAKE_BINARY_DIR}/settings/hyperion.settings.json.default	${HYPERION_SCHEMAS})

	execute_process(
		COMMAND ${PYTHON_EXECUTABLE} test/jsonchecks/checkjson.py ${JSON_FILES}
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		RESULT_VARIABLE CHECK_JSON_FAILED
	)

	if(${CHECK_JSON_FAILED})
		message(FATAL_ERROR "check of json files failed")
	endif()

	if(ENABLE_EFFECTENGINE)
		execute_process(
			COMMAND ${PYTHON_EXECUTABLE} test/jsonchecks/checkeffects.py effects effects/schema
			WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
			RESULT_VARIABLE CHECK_EFFECTS_FAILED
		)
		if(${CHECK_EFFECTS_FAILED})
			message(FATAL_ERROR "check of json effect files failed")
		endif()
	endif()

	execute_process(
		COMMAND ${PYTHON_EXECUTABLE} test/jsonchecks/checkschema.py ${CMAKE_BINARY_DIR}/settings/hyperion.settings.json.default libsrc/hyperion/schema/schema-settings-default.json
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		RESULT_VARIABLE CHECK_CONFIG_FAILED
	)

	if(${CHECK_CONFIG_FAILED})
		message(FATAL_ERROR "check of json default config failed")
	endif()
endif()

#=============================================================================
# Platform-specific tasks
#=============================================================================

# Search for Windows SDK
if(MSVC)
	find_package(WindowsSDK REQUIRED)
endif()

# If Hyperion is deployed with all dependencies under Linux
# it is necessary to deactivate the linker option dtag
if(ENABLE_DEPLOY_DEPENDENCIES AND CMAKE_SYSTEM MATCHES "Linux")
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--disable-new-dtags")
	set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,--disable-new-dtags")
	set(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} -Wl,--disable-new-dtags")
	set(CMAKE_SKIP_BUILD_RPATH OFF)
	set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
	set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib")
	set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
endif()

#=============================================================================
# Allow to overwrite QT base directory
# Either supply QTDIR as -DQTDIR=<path> to cmake or set and environment variable QTDIR pointing to the Qt installation
# For Windows and macOS, the default Qt installation path are tried to resolved automatically
#=============================================================================

if(NOT DEFINED QTDIR)
	if(DEFINED ENV{QTDIR})
		set(QTDIR $ENV{QTDIR})
	else()
		if(MSVC)
			FIRSTSUBDIR(SUBDIRQT "C:/Qt")
			if(NOT ${SUBDIRQT} STREQUAL "")
				if(${CMAKE_SYSTEM_PROCESSOR} MATCHES "aarch64|ARM64|arm64")
					set(QTDIR "${SUBDIRQT}/msvc2019_arm64")
				else()
					set(QTDIR "${SUBDIRQT}/msvc2019_64")
				endif()
			endif()
		elseif("${PLATFORM}" MATCHES "osx")
			foreach(QT_VERSION 6 5)
				execute_process(
					COMMAND brew --prefix qt@${QT_VERSION}
					RESULT_VARIABLE DETECT_QT
					OUTPUT_VARIABLE QT_LOCATION
					ERROR_QUIET
					OUTPUT_STRIP_TRAILING_WHITESPACE
				)
				if(${DETECT_QT} EQUAL 0 AND EXISTS ${QT_LOCATION})
					set(QTDIR ${QT_LOCATION})
					break()
				endif()
			endforeach()
		endif()
	endif()
endif()

if(DEFINED QTDIR)
	list(PREPEND CMAKE_PREFIX_PATH
		${QTDIR}
		${QTDIR}/lib
	)
endif()

# find QT libs
find_package(QT NAMES Qt6 Qt5 COMPONENTS Core Gui Network Sql Widgets REQUIRED)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
	set(QT_MIN_VERSION "6.2.2")
else()
	set(QT_MIN_VERSION "5.9.0")
endif()

if("${QT_VERSION}" VERSION_LESS "${QT_MIN_VERSION}")
	message(FATAL_ERROR "Your Qt version is to old! Minimum required ${QT_MIN_VERSION}")
endif()

# Pseydo target WrapVulkanHeaders::WrapVulkanHeaders for Qt6
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6 AND NOT TARGET WrapVulkanHeaders::WrapVulkanHeaders)
	add_library(WrapVulkanHeaders::WrapVulkanHeaders INTERFACE IMPORTED)
endif()

find_package(Qt${QT_VERSION_MAJOR} ${QT_VERSION} COMPONENTS Core Gui Network Sql Widgets REQUIRED)

#=============================================================================
# Disable QT debug output for release builds
#=============================================================================
add_compile_definitions($<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT>)

#=============================================================================
# Add our Code
#=============================================================================

# Add the source/lib directories
add_subdirectory(dependencies)
add_subdirectory(resources)
add_subdirectory(libsrc)
add_subdirectory(src)
if(ENABLE_TESTS)
	add_subdirectory(test)
endif()

#=============================================================================
# Create uninstall target
#=============================================================================

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/cmake_uninstall.cmake.in" "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake" IMMEDIATE @ONLY)
add_custom_target(uninstall COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake)

#=============================================================================
# Add Packaging
#=============================================================================

include(Packaging)
include(Summary)
