if(USE_PRE_BUILT_DEPS)
	# Set LIBUSB_ROOT_DIR
	set(LIBUSB_ROOT_DIR ${PRE_BUILT_DEPS_DIR})

	# Set LIBFTDI1_ROOT_DIR
	set(LIBFTDI1_ROOT_DIR ${PRE_BUILT_DEPS_DIR})

	# Set paths for other dependencies
	foreach(BUILT_DEP "absl" "utf8_range" "hidapi" "qmdnsengine" "flatbuffers" "protobuf" "MbedTLS")
		set(${BUILT_DEP}_DIR "${PRE_BUILT_DEPS_DIR}/lib/cmake/${BUILT_DEP}")
	endforeach()
endif()

# LibFTDI or HIDAPI macOS configuration
if(CMAKE_SYSTEM_NAME MATCHES "Darwin" AND (ENABLE_DEV_USB_HID AND NOT USE_SYSTEM_HIDAPI_LIBS) OR (ENABLE_DEV_FTDI AND NOT USE_SYSTEM_LIBFTDI_LIBS))
	include(ExternalProject)
	set(APPLE_CONFIGURATION
		-DCMAKE_OSX_ARCHITECTURES:STRING=${CMAKE_OSX_ARCHITECTURES}
		-DCMAKE_OSX_SYSROOT:PATH=${CMAKE_OSX_SYSROOT}
		-DCMAKE_OSX_DEPLOYMENT_TARGET:STRING=${CMAKE_OSX_DEPLOYMENT_TARGET}
		-DCMAKE_MACOSX_RPATH:BOOL=${CMAKE_MACOSX_RPATH}
	)
endif()

# =============================================================================
# LibUSB (HIDAPI/LibFTDI need it)
# =============================================================================

if(ENABLE_DEV_USB_HID OR ENABLE_DEV_FTDI)
	if(USE_SYSTEM_LIBUSB_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(LibUSB REQUIRED)
	endif()

	if(NOT USE_SYSTEM_LIBUSB_LIBS)
		# Set compiler flags for libusb to suppress ALL warnings
		set(LIBUSB_C_FLAGS "${CMAKE_C_FLAGS}")
		if(MSVC)
			# Use /w to disable all warnings (stronger than /W0)
			set(LIBUSB_C_FLAGS "${LIBUSB_C_FLAGS} /w")
		elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
			set(LIBUSB_C_FLAGS "${LIBUSB_C_FLAGS} -w")
		endif()

		set(LIBUSB_PIC_CMAKE_ARGS "")
		if(CMAKE_SYSTEM_NAME MATCHES "Linux")
			set(LIBUSB_PIC_CMAKE_ARGS -DCMAKE_POSITION_INDEPENDENT_CODE:BOOL=ON)
		endif()

		set(LIBS_MSVC_RUNTIME_CMAKE_ARGS "")
		if(MSVC)
			set(LIBS_MSVC_RUNTIME_CMAKE_ARGS -DCMAKE_MSVC_RUNTIME_LIBRARY:STRING=MultiThreaded$<$<CONFIG:Debug>:Debug>DLL)
		endif()

		include(ExternalProject)
		ExternalProject_Add(libusb
			PREFIX				${CMAKE_CURRENT_BINARY_DIR}/external/libusb-cmake
			BUILD_ALWAYS		ON
			DOWNLOAD_COMMAND	""
			INSTALL_COMMAND		""
			SOURCE_DIR			${CMAKE_CURRENT_SOURCE_DIR}/external/libusb-cmake
			CMAKE_ARGS			-DBUILD_SHARED_LIBS:BOOL=OFF # Build libusb as static library
								-DLIBUSB_BUILD_TESTING:BOOL=OFF # Disable build of libusb tests
								-DLIBUSB_BUILD_EXAMPLES:BOOL=OFF # Disable build of libusb examples
								-DLIBUSB_INSTALL_TARGETS:BOOL=ON # Install libusb targets
								-DCMAKE_INSTALL_PREFIX:PATH=${CMAKE_INSTALL_PREFIX}
								-DCMAKE_INSTALL_PREFIX:PATH=${CMAKE_INSTALL_PREFIX}
								-DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
								-DCMAKE_C_FLAGS:STRING=${LIBUSB_C_FLAGS}
								-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}
								-DCMAKE_STATIC_LIBRARY_PREFIX:STRING=lib
								-DCMAKE_WARN_DEPRECATED:BOOL=OFF # Suppress warnings about "Compatibility with CMake < 3.5 will be removed from a future version of CMake"
								-DCMAKE_POLICY_VERSION_MINIMUM:STRING=3.5 # Allow configuring projects that declare very old minimum CMake versions
								${LIBS_MSVC_RUNTIME_CMAKE_ARGS}
								${LIBUSB_PIC_CMAKE_ARGS}
								${APPLE_CONFIGURATION}
			BUILD_BYPRODUCTS    <BINARY_DIR>/libusb-1.0${CMAKE_STATIC_LIBRARY_SUFFIX}
		)

		add_library(usb-1.0 STATIC IMPORTED GLOBAL)
		add_dependencies(usb-1.0 libusb)
		ExternalProject_Get_Property(libusb BINARY_DIR SOURCE_DIR)
		set_target_properties(usb-1.0 PROPERTIES
			IMPORTED_LOCATION ${BINARY_DIR}/libusb-1.0${CMAKE_STATIC_LIBRARY_SUFFIX}
			INTERFACE_INCLUDE_DIRECTORIES ${SOURCE_DIR}/libusb/libusb
		)

		if(CMAKE_SYSTEM_NAME MATCHES "Linux")
			find_package(Libudev REQUIRED)
			set_target_properties(usb-1.0 PROPERTIES
				INTERFACE_LINK_LIBRARIES Libudev
			)
		endif()
	endif()

	if(TARGET usb-1.0)
		# static libusb version detection
		if(NOT LibUSB_VERSION)
			get_build_interface_include_directory(TARGET usb-1.0 OUTPUT LIBUSB_INCLUDE_DIR)
			if(LIBUSB_INCLUDE_DIR AND EXISTS "${LIBUSB_INCLUDE_DIR}/version.h")
				file(READ "${LIBUSB_INCLUDE_DIR}/version.h" VERSIONHEADERDATA)
				string(REGEX MATCH "#define LIBUSB_MAJOR ([0-9]*)" _ ${VERSIONHEADERDATA})
				set(LIBUSB_VERSION_MAJOR ${CMAKE_MATCH_1})
				string(REGEX MATCH "#define LIBUSB_MINOR ([0-9]*)" _ ${VERSIONHEADERDATA})
				set(LIBUSB_VERSION_MINOR ${CMAKE_MATCH_1})
				string(REGEX MATCH "#define LIBUSB_MICRO ([0-9]*)" _ ${VERSIONHEADERDATA})
				set(LIBUSB_VERSION_MICRO ${CMAKE_MATCH_1})
				set(LibUSB_VERSION "${LIBUSB_VERSION_MAJOR}.${LIBUSB_VERSION_MINOR}.${LIBUSB_VERSION_MICRO}")
			endif()
		endif()

		if(LibUSB_VERSION)
			define_property(TARGET PROPERTY LIBUSB_VERSION_PROPERTY
				BRIEF_DOCS "Custom LibUSB version target property."
				FULL_DOCS "Custom LibUSB version target property."
			)

			set_target_properties(usb-1.0 PROPERTIES
				LIBUSB_VERSION_PROPERTY ${LibUSB_VERSION}
			)
		endif()
	endif()
endif()

# =============================================================================
# LibFTDI
# =============================================================================

if(ENABLE_DEV_FTDI)
	if(USE_SYSTEM_LIBFTDI_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(LibFTDI1 REQUIRED)
	endif()

	if(NOT USE_SYSTEM_LIBFTDI_LIBS)
		# Pass LibUSB include directory and library location to LibFTDI
		get_build_interface_include_directory(TARGET usb-1.0 OUTPUT LIBUSB_INCLUDE_DIR)
		set(LIBUSB_INCLUDE_DIR ${LIBUSB_INCLUDE_DIR} CACHE INTERNAL "")
		getTargetImportedLocation(LIBUSB_LIBRARIES usb-1.0)
		set(LIBUSB_LIBRARIES ${LIBUSB_LIBRARIES} CACHE INTERNAL "")

		# Set compiler flags for libftdi to suppress ALL warnings
		set(LIBFTDI_C_FLAGS "")
		if(MSVC)
			# Upstream libftdi appends -Wall after CMAKE_C_FLAGS. Disable the
			# resulting MSVC diagnostics explicitly so flag ordering is irrelevant.
			set(LIBFTDI_C_FLAGS "/wd4013 /wd4018 /wd4061 /wd4242 /wd4244 /wd4267 /wd4456 /wd4668 /wd4702 /wd4820 /wd4996 /wd5045 /wd5287")
		elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
			set(LIBFTDI_C_FLAGS "-w")
		endif()

		find_package(Git REQUIRED)
		include(ExternalProject)

		# Fedora (and many other Linux distros) link executables as PIE by default.
		# When linking a static library into a PIE executable, the objects in the
		# static archive must be position-independent. Ensure libftdi1 is built
		# with PIC on Linux to avoid:
		#   relocation R_X86_64_32S ... can not be used when making a PIE object
		set(LIBFTDI_PIC_CMAKE_ARGS "")
		if(CMAKE_SYSTEM_NAME MATCHES "Linux")
			set(LIBFTDI_PIC_CMAKE_ARGS -DCMAKE_POSITION_INDEPENDENT_CODE:BOOL=ON)
		endif()

		ExternalProject_Add(libftdi1
			DEPENDS             usb-1.0
			PREFIX              ${CMAKE_CURRENT_BINARY_DIR}/external/libftdi1
			URL                 https://www.intra2net.com/en/developer/libftdi/download/libftdi1-1.5.tar.bz2
			URL_HASH            SHA256=7c7091e9c86196148bd41177b4590dccb1510bfe6cea5bf7407ff194482eb049
			PATCH_COMMAND       ${GIT_EXECUTABLE} apply ${CMAKE_CURRENT_SOURCE_DIR}/patch/libftdi/linkage.diff
			BUILD_COMMAND       ${CMAKE_COMMAND} --build <BINARY_DIR> --target ftdi1-static --config $<CONFIG>
			INSTALL_COMMAND     ""
			CMAKE_ARGS          -DSTATICLIBS:BOOL=ON # Build LibFTDI as static library
								-DCMAKE_SUPPRESS_DEVELOPER_WARNINGS:BOOL=ON # Suppress developer warnings from the legacy LibFTDI project
								-DEXAMPLES:BOOL=OFF #  Disable build of LibFTDI example programs
								-DFTDI_EEPROM:BOOL=OFF # Disable building ftdi_eeprom
								-DLIBUSB_INCLUDE_DIR:PATH=${LIBUSB_INCLUDE_DIR} # LibUSB include directory
								-DLIBUSB_LIBRARIES:PATH=${LIBUSB_LIBRARIES} # LibUSB library location
								-DCMAKE_INSTALL_PREFIX:PATH=${CMAKE_INSTALL_PREFIX}
								-DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
								-DCMAKE_C_FLAGS:STRING=${LIBFTDI_C_FLAGS}
								-DCMAKE_C_FLAGS_DEBUG:STRING=${LIBFTDI_C_FLAGS}
								-DCMAKE_C_FLAGS_RELEASE:STRING=${LIBFTDI_C_FLAGS}
								-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}
								-DCMAKE_STATIC_LIBRARY_PREFIX_C:STRING=lib
								-DCMAKE_WARN_DEPRECATED:BOOL=OFF # Suppress warnings about "Compatibility with CMake < 3.5 will be removed from a future version of CMake"
								-DCMAKE_POLICY_VERSION_MINIMUM:STRING=3.5 # Allow configuring projects with a pre-3.5 minimum CMake version
								${LIBS_MSVC_RUNTIME_CMAKE_ARGS}
								${LIBFTDI_PIC_CMAKE_ARGS}
								${APPLE_CONFIGURATION}
			BUILD_BYPRODUCTS    <BINARY_DIR>/src/libftdi1${CMAKE_STATIC_LIBRARY_SUFFIX}
		)

		add_library(libftdi STATIC IMPORTED GLOBAL)
		add_dependencies(libftdi libftdi1)
		ExternalProject_Get_Property(libftdi1 BINARY_DIR SOURCE_DIR)
		file(MAKE_DIRECTORY ${SOURCE_DIR}/src)
		set_target_properties(libftdi PROPERTIES
			IMPORTED_LOCATION ${BINARY_DIR}/src/libftdi1${CMAKE_STATIC_LIBRARY_SUFFIX}
			INTERFACE_INCLUDE_DIRECTORIES ${SOURCE_DIR}/src
		)
	endif()

	if(EXISTS "${BINARY_DIR}/src/ftdi_version_i.h")
		file(STRINGS "${BINARY_DIR}/src/ftdi_version_i.h" version_str REGEX "#define FTDI_[A-Z]+_VERSION [0-9]+")
		string(REGEX REPLACE ".*#define FTDI_MAJOR_VERSION ([0-9]+).*" "\\1" major "${version_str}")
		string(REGEX REPLACE ".*#define FTDI_MINOR_VERSION ([0-9]+).*" "\\1" minor "${version_str}")
		string(REGEX REPLACE ".*#define FTDI_MICRO_VERSION ([0-9]+).*" "\\1" micro "${version_str}")
		set(LibFTDI1_VERSION "${major}.${minor}.${micro}")
	endif()

	if(TARGET libftdi AND LibFTDI1_VERSION)
		define_property(TARGET PROPERTY LIBFTDI_VERSION_PROPERTY
			BRIEF_DOCS "Custom libftdi version target property."
			FULL_DOCS "Custom libftdi version target property."
		)

		set_target_properties(libftdi PROPERTIES
			LIBFTDI_VERSION_PROPERTY ${LibFTDI1_VERSION}
		)
	endif()
endif()

# =============================================================================
# HIDAPI
# =============================================================================

if(ENABLE_DEV_USB_HID)
	if(USE_SYSTEM_HIDAPI_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(hidapi CONFIG QUIET)
		if(NOT hidapi_FOUND)
			find_package(hidapi REQUIRED)
		endif()
	endif()

	if(NOT USE_SYSTEM_HIDAPI_LIBS)
		# Build HIDAPI as static library
		set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build statically version of HIDAPI")

		# Suppress warnings about "Compatibility with CMake < 3.5 will be removed from a future version of CMake"
		set(CMAKE_WARN_DEPRECATED OFF CACHE INTERNAL "")

		# Use the libusb based implementation of HIDAPI (Linux only)
		if(CMAKE_SYSTEM_NAME MATCHES "Linux")
			set(HIDAPI_WITH_HIDRAW OFF CACHE BOOL "Build HIDRAW-based implementation of HIDAPI")
		endif()

		# Install HIDAPI targets
		set(HIDAPI_INSTALL_TARGETS ON CACHE BOOL "Enable the installation of HIDAPI targets")

		# Disable build of HIDAPI tests
		set(HIDAPI_BUILD_HIDTEST OFF CACHE BOOL "Disable small console test application hidtest")

		# Suppress ALL warnings in HIDAPI by adjusting compiler flags
		if(MSVC)
			# Use /w to disable all warnings (stronger than /W0)
			set(CMAKE_C_FLAGS_HIDAPI "${CMAKE_C_FLAGS} /w")
			set(CMAKE_CXX_FLAGS_HIDAPI "${CMAKE_CXX_FLAGS} /w")
		elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
			set(CMAKE_C_FLAGS_HIDAPI "${CMAKE_C_FLAGS} -w")
			set(CMAKE_CXX_FLAGS_HIDAPI "${CMAKE_CXX_FLAGS} -w")
		endif()

		# Temporarily override flags for HIDAPI subdirectory
		set(CMAKE_C_FLAGS_SAVE "${CMAKE_C_FLAGS}")
		set(CMAKE_CXX_FLAGS_SAVE "${CMAKE_CXX_FLAGS}")
		if(DEFINED CMAKE_C_FLAGS_HIDAPI)
			set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS_HIDAPI}")
			set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS_HIDAPI}")
		endif()

		# Add HIDAPI directory to the build
		add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/hidapi")

		# Restore original flags
		set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS_SAVE}")
		set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS_SAVE}")
	endif()

	if(TARGET hidapi::hidapi AND NOT TARGET hidapi)
		add_library(hidapi INTERFACE IMPORTED GLOBAL)
		set_target_properties(hidapi PROPERTIES
			INTERFACE_LINK_LIBRARIES hidapi::hidapi
		)
	endif()

	# Set HIDAPI version to the parent scope for configure summary
	if(hidapi_VERSION)
		set(hidapi_VERSION "${hidapi_VERSION}" PARENT_SCOPE)
	endif()
endif()

#=============================================================================
# Tinkerforge
#=============================================================================

if(ENABLE_DEV_TINKERFORGE)
	add_library(tinkerforge STATIC)
	target_sources(tinkerforge PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/include/tinkerforge/bricklet_led_strip.h
		${CMAKE_CURRENT_SOURCE_DIR}/include/tinkerforge/ip_connection.h
		${CMAKE_CURRENT_SOURCE_DIR}/libsrc/tinkerforge/bricklet_led_strip.c
		${CMAKE_CURRENT_SOURCE_DIR}/libsrc/tinkerforge/ip_connection.c
	)

	target_include_directories(tinkerforge PUBLIC
		"${CMAKE_CURRENT_SOURCE_DIR}/include/tinkerforge"
	)

	# Suppress ALL warnings for tinkerforge library
	if(MSVC)
		target_compile_options(tinkerforge PRIVATE /w)
	else()
		target_compile_options(tinkerforge PRIVATE -w)
	endif()
endif()

#=============================================================================
# rpi_ws281x
#=============================================================================

if(ENABLE_DEV_WS281XPWM)
	# Suppress warnings about "Compatibility with CMake < 3.5 will be removed from a future version of CMake"
	set(CMAKE_WARN_DEPRECATED OFF CACHE INTERNAL "")

	# Build rpi_ws281x as static library
	set(BUILD_SHARED OFF CACHE BOOL "Build statically version of rpi_ws281x")

	# Disable build of rpi_ws281x test application
	set(BUILD_TEST OFF CACHE BOOL "Build test application")

	# Add rpi_ws281x directory to the build
	add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/rpi_ws281x")

	# Restore CMAKE_WARN_DEPRECATED to its previous value
	unset(CMAKE_WARN_DEPRECATED CACHE)
endif()

#=============================================================================
#  QMdnsEngine
#=============================================================================

if(ENABLE_MDNS)
	if(USE_SYSTEM_QMDNS_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(qmdnsengine CONFIG QUIET)
		if(NOT qmdnsengine_FOUND)
			find_package(qmdnsengine REQUIRED)
		endif()
	endif()

	if(NOT USE_SYSTEM_QMDNS_LIBS)
		# Build QMdnsEngine as static library
		set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build statically version of QMdnsEngine")

		# Suppress warnings about "Compatibility with CMake < 3.5 will be removed from a future version of CMake"
		set(CMAKE_WARN_DEPRECATED OFF CACHE BOOL "" FORCE)

		# Add QMdnsEngine directory to the build
		add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/qmdnsengine")
	endif()

	if(TARGET qmdnsengine)
		# Suppress warnings from external qmdnsengine sources
		if(NOT USE_SYSTEM_QMDNS_LIBS)
			if(MSVC)
				target_compile_options(qmdnsengine PRIVATE /w)
			elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(qmdnsengine PRIVATE -w)
			endif()
		endif()

		if(NOT TARGET qmdns)
			add_library(qmdns INTERFACE IMPORTED GLOBAL)
			target_link_libraries(qmdns INTERFACE qmdnsengine)
		endif()

        if(NOT qmdnsengine_VERSION)
            get_target_property(qmdnsengine_VERSION qmdnsengine VERSION)
        endif()

		if(qmdnsengine_VERSION)
			define_property(TARGET PROPERTY INTERFACE_QMDNSENGINE_VERSION_PROPERTY
				BRIEF_DOCS "Custom QMdnsEngine version target property."
				FULL_DOCS "Custom QMdnsEngine version target property."
			)

			set_target_properties(qmdns PROPERTIES
				INTERFACE_QMDNSENGINE_VERSION_PROPERTY ${qmdnsengine_VERSION}
			)
		endif()
	endif()
endif()

#=============================================================================
# FlatBuffers
#=============================================================================

if(ENABLE_FLATBUF_SERVER OR ENABLE_FLATBUF_CONNECT)
	if(USE_SYSTEM_FLATBUFFERS_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(flatbuffers CONFIG QUIET NAMES flatbuffers Flatbuffers FlatBuffers)
		if(NOT flatbuffers_FOUND)
			find_package(Flatbuffers REQUIRED)
		endif()

		if(USE_PRE_BUILT_DEPS)
			unset(FLATC_EXECUTABLE CACHE)
			message(STATUS "Using pre-built dependencies path to find flatc compiler.")
			find_program(FLATC_EXECUTABLE flatc HINTS "${PRE_BUILT_DEPS_DIR}/bin")
		else()
			message(STATUS "Attempting to locate flatc compiler...")
			if(NOT FLATC_EXECUTABLE)
				message(STATUS "'flatc' target not found. Searching for executable...")
				if(TARGET flatbuffers::flatc)
					message(STATUS "'flatbuffers::flatc' target found. Getting location.")
					get_target_property(FLATC_EXECUTABLE flatbuffers::flatc LOCATION)
				else()
					message(STATUS "Searching for 'flatc' in system path.")
					find_program(FLATC_EXECUTABLE flatc)
				endif()
			endif()
		endif()

		if(FLATC_EXECUTABLE)
			message(STATUS "Found 'flatc' at: ${FLATC_EXECUTABLE}")
		else()
			message(WARNING "'flatc' executable not found in system path.")
		endif()
		set(FLATC_EXECUTABLE ${FLATC_EXECUTABLE} CACHE FILEPATH "Path to flatc compiler" FORCE)
	else()
		# Build Flatbuffers as static library
		set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared Flatbuffers library")
		# Disable build of Flatbuffers tests
		set(FLATBUFFERS_BUILD_TESTS OFF CACHE BOOL "Build Flatbuffers with tests")
		# Define the flatc import option
		set(IMPORT_FLATC "" CACHE STRING "Import the Flatbuffers compiler (flatc_export.cmake) from a native build")

		if(CMAKE_CROSSCOMPILING)
			# Disable Flatbuffers Compiler
			set(FLATBUFFERS_BUILD_FLATC OFF CACHE BOOL "Enable the build of the flatbuffers compiler")
		endif()

		# Add Flatbuffers directory to the build
		add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/flatbuffers")

		if(CMAKE_CROSSCOMPILING)
			if(IMPORT_FLATC)
				# Import the Flatbuffers Compiler from a native build ...
				include(${IMPORT_FLATC})
			else()
				# ... or build flatc nativly
				include(ExternalProject)
				ExternalProject_Add(flatc-host
					PREFIX				${CMAKE_BINARY_DIR}/dependencies/external/flatc-host
					BUILD_ALWAYS		OFF
					DOWNLOAD_COMMAND	""
					INSTALL_COMMAND     ""
					SOURCE_DIR			${CMAKE_CURRENT_SOURCE_DIR}/external/flatbuffers
					CMAKE_ARGS          -DFLATBUFFERS_BUILD_FLATLIB:BOOL=OFF
										-DFLATBUFFERS_INSTALL:BOOL=OFF
										-DBUILD_SHARED_LIBS:BOOL=${BUILD_SHARED_LIBS}
										-DFLATBUFFERS_BUILD_TESTS:BOOL=${FLATBUFFERS_BUILD_TESTS}
										-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}
										-Wno-dev # We don't want to be warned over unused variables
					BUILD_BYPRODUCTS    <BINARY_DIR>/flatc${CMAKE_EXECUTABLE_SUFFIX}
				)

				add_executable(flatc IMPORTED GLOBAL)
				ExternalProject_Get_Property(flatc-host BINARY_DIR)
				set_target_properties(flatc PROPERTIES
					IMPORTED_LOCATION ${BINARY_DIR}/flatc${CMAKE_EXECUTABLE_SUFFIX}
				)
				add_dependencies(flatc flatc-host)
			endif()
		else()
			# export the flatc compiler so it can be used when cross compiling
			export(TARGETS flatc FILE "${CMAKE_BINARY_DIR}/flatc_export.cmake")
		endif()
	endif()

	if(TARGET flatbuffers::flatbuffers OR TARGET flatbuffers::flatbuffers_shared OR TARGET FlatBuffers::FlatBuffers)
		if(NOT TARGET FlatBuffers)
			add_library(FlatBuffers INTERFACE IMPORTED GLOBAL)
			if(TARGET flatbuffers::flatbuffers)
				target_link_libraries(FlatBuffers INTERFACE flatbuffers::flatbuffers)
				get_build_interface_include_directory(TARGET flatbuffers::flatbuffers OUTPUT FLATBUFFERS_INCLUDE_DIR)
			elseif(TARGET flatbuffers::flatbuffers_shared)
				target_link_libraries(FlatBuffers INTERFACE flatbuffers::flatbuffers_shared)
				get_build_interface_include_directory(TARGET flatbuffers::flatbuffers_shared OUTPUT FLATBUFFERS_INCLUDE_DIR)
			else()
				target_link_libraries(FlatBuffers INTERFACE FlatBuffers::FlatBuffers)
				get_build_interface_include_directory(TARGET FlatBuffers::FlatBuffers OUTPUT FLATBUFFERS_INCLUDE_DIR)
			endif()
		else()
			get_build_interface_include_directory(TARGET FlatBuffers OUTPUT FLATBUFFERS_INCLUDE_DIR)
		endif()

		# flatbuffers version detection from: https://github.com/hyperledger-archives/iroha-ametsuchi/blob/master/cmake/Modules/Findflatbuffers.cmake
		if(FLATBUFFERS_INCLUDE_DIR AND EXISTS "${FLATBUFFERS_INCLUDE_DIR}/flatbuffers/base.h")
			file(STRINGS "${FLATBUFFERS_INCLUDE_DIR}/flatbuffers/base.h" flatbuffers_version_str REGEX "#define FLATBUFFERS_VERSION_[A-Z]+ ")
			string(REGEX REPLACE ".*#define FLATBUFFERS_VERSION_MAJOR ([0-9]+).*" "\\1" flatbuffers_MAJOR_VERSION "${flatbuffers_version_str}")
			string(REGEX REPLACE ".*#define FLATBUFFERS_VERSION_MINOR ([0-9]+).*" "\\1" flatbuffers_MINOR_VERSION "${flatbuffers_version_str}")
			string(REGEX REPLACE ".*#define FLATBUFFERS_VERSION_REVISION ([0-9]+).*" "\\1" flatbuffers_REVISION_VERSION "${flatbuffers_version_str}")
			set(Flatbuffers_VERSION "${flatbuffers_MAJOR_VERSION}.${flatbuffers_MINOR_VERSION}.${flatbuffers_REVISION_VERSION}")
		endif()

		if(Flatbuffers_VERSION)
			define_property(TARGET PROPERTY INTERFACE_FLATBUFFERS_VERSION_PROPERTY
				BRIEF_DOCS "Custom FlatBuffers version target property."
				FULL_DOCS "Custom FlatBuffers version target property."
			)

			set_target_properties(FlatBuffers PROPERTIES
				INTERFACE_FLATBUFFERS_VERSION_PROPERTY ${Flatbuffers_VERSION}
			)
		endif()
	endif()

	function(compile_flatbuffer_schema FBS_GENERATED)
		if(NOT ARGN)
			message(SEND_ERROR "compile_flatbuffer_schema() called without any files")
			return()
		endif()

		set(FLATC_DEP)
		if(TARGET flatc)
			set(FLATC_DEP flatc)
			if(NOT FLATC_EXECUTABLE)
				set(FLATC_EXECUTABLE "$<TARGET_FILE:flatc>")
			endif()
		endif()

		if(NOT FLATC_EXECUTABLE)
			message(FATAL_ERROR "FLATC_EXECUTABLE not found. Please install flatc or enable the build from source.")
		endif()

		set(${FBS_GENERATED})
		foreach(FIL ${ARGN})
			get_filename_component(FIL_WE ${FIL} NAME_WE)

			set(OUT_FILE "${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}_generated.h")
			list(APPEND ${FBS_GENERATED} ${OUT_FILE})

			add_custom_command(
				OUTPUT ${OUT_FILE}
				COMMAND ${FLATC_EXECUTABLE}
				ARGS -c --no-includes --gen-mutable --gen-object-api -o "${CMAKE_CURRENT_BINARY_DIR}" "${FIL}"
				DEPENDS ${FIL} ${FLATC_DEP}
				COMMENT "Running FlatBuffers Compiler '${FLATC_EXECUTABLE}' on '${FIL}'"
				VERBATIM
			)
			set_property(SOURCE ${OUT_FILE} PROPERTY SKIP_AUTOMOC ON)
		endforeach()

		set_source_files_properties(${${FBS_GENERATED}} PROPERTIES
			GENERATED TRUE
		)
		set(${FBS_GENERATED} ${${FBS_GENERATED}} PARENT_SCOPE)
	endfunction()
endif()

#=============================================================================
# Protocol Buffers
#=============================================================================

if(ENABLE_PROTOBUF_SERVER)
	if(USE_SYSTEM_PROTO_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(protobuf CONFIG QUIET NAMES protobuf Protobuf ProtoBuf)
		if(NOT protobuf_FOUND)
			find_package(Protobuf REQUIRED)
		endif()

		if(USE_PRE_BUILT_DEPS)
			unset(PROTOC_EXECUTABLE CACHE)
			message(STATUS "Using pre-built dependencies path to find protoc compiler.")
			find_program(PROTOC_EXECUTABLE protoc HINTS "${PRE_BUILT_DEPS_DIR}/bin")
		else()
			message(STATUS "Attempting to locate protoc compiler...")
			if(NOT PROTOC_EXECUTABLE)
				message(STATUS "'protoc' target not found. Searching for executable...")
				if(TARGET protobuf::protoc)
					message(STATUS "'protobuf::protoc' target found. Getting location.")
					get_target_property(PROTOC_EXECUTABLE protobuf::protoc LOCATION)
				else()
					message(STATUS "Searching for 'protoc' in system path.")
					find_program(PROTOC_EXECUTABLE protoc)
				endif()
			endif()
		endif()

		if(PROTOC_EXECUTABLE)
			message(STATUS "Found 'protoc' at: ${PROTOC_EXECUTABLE}")
		else()
			message(WARNING "'protoc' executable not found.")
		endif()
		set(PROTOC_EXECUTABLE ${PROTOC_EXECUTABLE} CACHE FILEPATH "Path to protoc compiler" FORCE)
	else()
		# Enable ProtoBuf verbose mode
		set(protobuf_VERBOSE OFF CACHE BOOL "Build protobuf verbose")
		# Build Protobuf as static library
		set(protobuf_BUILD_SHARED_LIBS OFF CACHE BOOL "Build protobuf shared")
		# Disable build of Protobuf tests
		set(protobuf_BUILD_TESTS OFF CACHE BOOL "Build protobuf with tests")
		# Disable build of Protobuf with zlib support
		set(protobuf_WITH_ZLIB OFF CACHE BOOL "Build protobuf with zlib support")
		# Enable build of libupb
		set(protobuf_BUILD_LIBUPB ON CACHE BOOL "Build libupb")
		# Build abeil (3rd party sub-module) with C++ version requirements
		set(ABSL_PROPAGATE_CXX_STD ON CACHE BOOL "Build abseil-cpp with C++ version requirements propagated")
		# Override debug prefix
		set(protobuf_DEBUG_POSTFIX "" CACHE STRING "Default debug postfix" FORCE)

		# Disable static linking of MSVC runtime libraries under Windows
		if(WIN32)
			set(protobuf_MSVC_STATIC_RUNTIME OFF CACHE BOOL "Build protobuf static")
			if(USE_PRE_BUILT_DEPS)
				set(CMAKE_INSTALL_CMAKEDIR "lib/cmake/protobuf")
			endif()
		endif()

		# Define the protoc import option
		set(IMPORT_PROTOC "" CACHE STRING "Import the Protobuf compiler (protoc_export.cmake) from a native build")

		if(CMAKE_CROSSCOMPILING)
			# Disable Protobuf Compiler
			set(protobuf_BUILD_PROTOC_BINARIES OFF CACHE BOOL "Build protobuf libraries and protoc compiler")
		endif()

		# Add Protobuf directory to the build
		add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/protobuf")

		# Suppress ALL warnings in protobuf generated code and dependencies
		if(TARGET libprotobuf)
			if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(libprotobuf PRIVATE -w)
			elseif(MSVC)
				target_compile_options(libprotobuf PRIVATE /w)
			endif()
		endif()

		if(TARGET libprotobuf-lite)
			if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(libprotobuf-lite PRIVATE -w)
			elseif(MSVC)
				target_compile_options(libprotobuf-lite PRIVATE /w)
			endif()
		endif()

		if(TARGET libprotoc)
			if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(libprotoc PRIVATE -w)
			elseif(MSVC)
				target_compile_options(libprotoc PRIVATE /w)
			endif()
		endif()

		if(TARGET protoc)
			if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(protoc PRIVATE -w)
			elseif(MSVC)
				target_compile_options(protoc PRIVATE /w)
			endif()
		endif()

		if(TARGET libupb)
			if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(libupb PRIVATE -w)
			elseif(MSVC)
				target_compile_options(libupb PRIVATE /w)
			endif()
		endif()

		# Suppress warnings in utf8_range (protobuf third-party dependency)
		if(TARGET utf8_validity)
			if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(utf8_validity PRIVATE -w)
			elseif(MSVC)
				target_compile_options(utf8_validity PRIVATE /w)
			endif()
		endif()

		if(TARGET utf8_range)
			if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
				target_compile_options(utf8_range PRIVATE -w)
			elseif(MSVC)
				target_compile_options(utf8_range PRIVATE /w)
			endif()
		endif()

		if(CMAKE_CROSSCOMPILING)
			if(IMPORT_PROTOC)
				# Import the Protobuf Compiler from a native build ...
				include(${IMPORT_PROTOC})
			else()
				# ... or build protoc natively
				include(ExternalProject)
				ExternalProject_Add(protoc-host
					PREFIX				${CMAKE_BINARY_DIR}/dependencies/external/protoc-host
					BUILD_ALWAYS		OFF
					DOWNLOAD_COMMAND	""
					INSTALL_COMMAND     ""
					SOURCE_DIR			${CMAKE_CURRENT_SOURCE_DIR}/external/protobuf
					CMAKE_ARGS          -Dprotobuf_BUILD_LIBPROTOC:BOOL=OFF
												-Dprotobuf_INSTALL:BOOL=OFF
												-Dprotobuf_BUILD_TESTS:BOOL=${protobuf_BUILD_TESTS}
												-Dprotobuf_BUILD_SHARED_LIBS:BOOL=${protobuf_BUILD_SHARED_LIBS}
												-Dprotobuf_WITH_ZLIB:BOOL=${protobuf_WITH_ZLIB}
												-DABSL_PROPAGATE_CXX_STD:BOOL=${ABSL_PROPAGATE_CXX_STD}
												-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}
												-Wno-dev # We don't want to be warned over unused variables
												-Wno-deprecated-declarations # We don't want to be warned about deprecated declarations
												-Wno-nonnull # We don't want to be warned about nonnull
												-Wno-lto-type-mismatch # We don't want to be warned about LTO type mismatches
					BUILD_BYPRODUCTS    <BINARY_DIR>/protoc${CMAKE_EXECUTABLE_SUFFIX}
				)

				add_executable(protoc IMPORTED GLOBAL)
				ExternalProject_Get_Property(protoc-host BINARY_DIR)
				set_target_properties(protoc PROPERTIES
					IMPORTED_LOCATION ${BINARY_DIR}/protoc${CMAKE_EXECUTABLE_SUFFIX}
				)
				add_dependencies(protoc protoc-host)
			endif()
		else()
			# export the protoc compiler so it can be used when cross compiling
			export(TARGETS protoc FILE "${CMAKE_BINARY_DIR}/protoc_export.cmake")
		endif()
	endif()

    if(TARGET protobuf::libprotobuf-lite)
        if(NOT TARGET ProtoBuf)
            add_library(ProtoBuf INTERFACE IMPORTED GLOBAL)
            target_link_libraries(ProtoBuf INTERFACE protobuf::libprotobuf-lite)
            # The Lite runtime includes utf8_validity.h from its private utf8_range dependency, and that include directory is only directory-scoped inside the Protobuf build tree.
            if(TARGET utf8_validity)
                target_link_libraries(ProtoBuf INTERFACE utf8_validity)
            elseif(protobuf_SOURCE_DIR AND EXISTS "${protobuf_SOURCE_DIR}/third_party/utf8_range/utf8_validity.h")
                target_include_directories(ProtoBuf SYSTEM INTERFACE
                    "${protobuf_SOURCE_DIR}/third_party/utf8_range")
            endif()
        endif()

		# protobuf version detection from: https://github.com/opencv/opencv/blob/4.x/cmake/OpenCVFindProtobuf.cmake
		get_build_interface_include_directory(TARGET protobuf::libprotobuf-lite OUTPUT PROTOBUF_INCLUDE_DIR)
		if(PROTOBUF_INCLUDE_DIR AND EXISTS "${PROTOBUF_INCLUDE_DIR}/google/protobuf/stubs/common.h")
			file(STRINGS "${PROTOBUF_INCLUDE_DIR}/google/protobuf/stubs/common.h" ver REGEX "#define GOOGLE_PROTOBUF_VERSION [0-9]+")
			string(REGEX MATCHALL "[0-9]+" ver ${ver})
			math(EXPR minor "${ver} / 1000 % 1000")
			math(EXPR patch "${ver} % 1000")
			set(Protobuf_VERSION "${minor}.${patch}")
		endif()

		if(Protobuf_VERSION)
			define_property(TARGET PROPERTY INTERFACE_PROTOBUF_VERSION_PROPERTY
				BRIEF_DOCS "Custom Protocol Buffers version target property."
				FULL_DOCS "Custom Protocol Buffers version target property."
			)

			set_target_properties(ProtoBuf PROPERTIES
				INTERFACE_PROTOBUF_VERSION_PROPERTY ${Protobuf_VERSION}
			)
		endif()
	endif()

	function(protobuf_generate_cpp SRCS HDRS)
		if(NOT ARGN)
			message(SEND_ERROR "Error: PROTOBUF_GENERATE_CPP() called without any proto files")
			return()
		endif()

		set(PROTOC_DEP)
		if(TARGET protoc)
			set(PROTOC_DEP protoc)
			if(NOT PROTOC_EXECUTABLE)
				set(PROTOC_EXECUTABLE "$<TARGET_FILE:protoc>")
			endif()
		endif()

		if(NOT PROTOC_EXECUTABLE)
			message(FATAL_ERROR "PROTOC_EXECUTABLE not found. Please install protoc or enable the build from source.")
		endif()

		if(PROTOBUF_GENERATE_CPP_APPEND_PATH)
			# Create an include path for each file specified
			foreach(FIL ${ARGN})
				get_filename_component(ABS_FIL ${FIL} ABSOLUTE)
				get_filename_component(ABS_PATH ${ABS_FIL} PATH)
				list(FIND _protobuf_include_path ${ABS_PATH} _contains_already)
				if(${_contains_already} EQUAL -1)
					list(APPEND _protobuf_include_path -I ${ABS_PATH})
				endif()
			endforeach()
		else()
			set(_protobuf_include_path -I ${CMAKE_CURRENT_SOURCE_DIR})
		endif()

		if(DEFINED PROTOBUF_IMPORT_DIRS)
			foreach(DIR ${PROTOBUF_IMPORT_DIRS})
				get_filename_component(ABS_PATH ${DIR} ABSOLUTE)
				list(FIND _protobuf_include_path ${ABS_PATH} _contains_already)
				if(${_contains_already} EQUAL -1)
					list(APPEND _protobuf_include_path -I ${ABS_PATH})
				endif()
			endforeach()
		endif()

		set(${SRCS})
		set(${HDRS})
		foreach(FIL ${ARGN})
			get_filename_component(ABS_FIL ${FIL} ABSOLUTE)
			get_filename_component(FIL_WE ${FIL} NAME_WE)

			list(APPEND ${SRCS} "${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}.pb.cc")
			list(APPEND ${HDRS} "${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}.pb.h")

			add_custom_command(
				OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}.pb.cc"
						"${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}.pb.h"
				COMMAND ${PROTOC_EXECUTABLE}
				ARGS --cpp_out ${CMAKE_CURRENT_BINARY_DIR} ${_protobuf_include_path} ${ABS_FIL}
				DEPENDS ${ABS_FIL} ${PROTOC_DEP}
				COMMENT "Running C++ Protocol Buffers Compiler '${PROTOC_EXECUTABLE}' on '${FIL}'"
				VERBATIM
			)
			set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}.pb.cc" PROPERTY SKIP_AUTOMOC ON)
			set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${FIL_WE}.pb.h" PROPERTY SKIP_AUTOMOC ON)
		endforeach()

		# disable warnings for auto generated proto files, we can't change the files ....
		if(CMAKE_COMPILER_IS_GNUCC OR CMAKE_COMPILER_IS_GNUCXX)
			set_source_files_properties(${${SRCS}} ${${HDRS}} ${ARGN} PROPERTIES
				COMPILE_FLAGS "-w -Wno-return-local-addr"
			)
		elseif(MSVC)
			set_source_files_properties(${${SRCS}} ${${HDRS}} ${ARGN} PROPERTIES
				COMPILE_FLAGS "/W0"
			)
		endif()

		set_source_files_properties(${${SRCS}} ${${HDRS}} PROPERTIES
			GENERATED TRUE
		)
		set(${SRCS} ${${SRCS}} PARENT_SCOPE)
		set(${HDRS} ${${HDRS}} PARENT_SCOPE)
	endfunction()
endif()

#=============================================================================
# MbedTLS
#=============================================================================

if(ENABLE_DEV_NETWORK)
	if(USE_SYSTEM_MBEDTLS_LIBS OR USE_PRE_BUILT_DEPS)
		find_package(MbedTLS CONFIG QUIET NAMES mbedtls mbedTLS MbedTLS)
		if(NOT MbedTLS_FOUND)
			find_package(MbedTLS REQUIRED)
		endif()
	endif()

	if(NOT USE_SYSTEM_MBEDTLS_LIBS)
		# Build MbedTLS as static library
		set(USE_SHARED_MBEDTLS_LIBRARY OFF CACHE BOOL "Disable MbedTLS shared libraries")
		set(USE_STATIC_MBEDTLS_LIBRARY ON CACHE BOOL "Enable MbedTLS static libraries")

		# Disable build of MbedTLS tests
		set(ENABLE_TESTING OFF CACHE BOOL "Build MbedTLS tests")

		# Disable fatal warnings
		option(MBEDTLS_FATAL_WARNINGS "Compiler warnings treated as errors" OFF)

		# Disable build of MbedTLS program building
		set(ENABLE_PROGRAMS OFF CACHE BOOL "Build MbedTLS programs")

		# Enable export
		set(DISABLE_PACKAGE_CONFIG_AND_INSTALL OFF CACHE INTERNAL "Disable package configuration, target export and installation")

		# Add MbedTLS directory to the build (disable AUTOMOC to prevent moc warnings/builds for pure C libraries)
		set(_CMAKE_AUTOMOC_BACKUP ${CMAKE_AUTOMOC})
		set(CMAKE_AUTOMOC OFF)
		if(CMAKE_HOST_WIN32)
			# Force mbedtls to generate files it expects in-tree
			set(GEN_FILES ON CACHE BOOL "Generate the auto-generated files as needed" FORCE)
		endif()
		add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/mbedtls")
		set(CMAKE_AUTOMOC ${_CMAKE_AUTOMOC_BACKUP})

		# Can be removed when the issue is resolved: https://github.com/Mbed-TLS/mbedtls/issues/9875
		if(CMAKE_C_COMPILER_ID MATCHES "GNU")
			if(TARGET mbedcrypto)
				target_compile_options(mbedcrypto PRIVATE -fomit-frame-pointer)
			elseif(TARGET tfpsacrypto)
				target_compile_options(tfpsacrypto PRIVATE -fomit-frame-pointer)
			endif()
		endif()
	endif()

	if(TARGET MbedTLS::mbedtls)
		if(NOT TARGET MbedTLS)
			add_library(MbedTLS INTERFACE IMPORTED GLOBAL)
			target_link_libraries(MbedTLS INTERFACE MbedTLS::mbedtls)
		endif()

		# static mbedtls version detection
		get_build_interface_include_directory(TARGET MbedTLS::mbedtls OUTPUT MBEDTLS_INCLUDE_DIRS)
		foreach(MBEDTLS_INCLUDE_DIR IN LISTS MBEDTLS_INCLUDE_DIRS)
			if(EXISTS "${MBEDTLS_INCLUDE_DIR}/mbedtls/build_info.h")
				file(STRINGS "${MBEDTLS_INCLUDE_DIR}/mbedtls/build_info.h" _MBEDTLS_VERSION_LINE REGEX "^#define[ \t]+MBEDTLS_VERSION_STRING[\t ].*")
				string(REGEX REPLACE ".*MBEDTLS_VERSION_STRING[\t ]+\"(.*)\"" "\\1" MbedTLS_VERSION ${_MBEDTLS_VERSION_LINE})
				if(MbedTLS_VERSION)
					break()
				endif()
			elseif(EXISTS "${MBEDTLS_INCLUDE_DIR}/mbedtls/version.h")
				file(STRINGS "${MBEDTLS_INCLUDE_DIR}/mbedtls/version.h" _MBEDTLS_VERSION_STRING REGEX "^#[\t ]*define[\t ]+MBEDTLS_VERSION_STRING[\t ]+\"[0-9]+.[0-9]+.[0-9]+\"")
				string(REGEX REPLACE "^.*MBEDTLS_VERSION_STRING.*([0-9]+.[0-9]+.[0-9]+).*" "\\1" MbedTLS_VERSION "${_MBEDTLS_VERSION_STRING}")
				if(MbedTLS_VERSION)
					break()
				endif()
			endif()
		endforeach()

		if(MbedTLS_VERSION)
			# Define and set custom INTERFACE_MBEDTLS_VERSION_PROPERTY and INTERFACE_MBEDTLS_MAJOR_VERSION_PROPERTY target property
			string(REGEX MATCH "[0-9]+|-([A-Za-z0-9_.]+)" MBEDTLS_MAJOR_VERSION ${MbedTLS_VERSION})
			define_property(TARGET PROPERTY INTERFACE_MBEDTLS_VERSION_PROPERTY INHERITED
				BRIEF_DOCS "Custom MbedTLS version target property."
				FULL_DOCS "Custom MbedTLS version target property."
			)
			define_property(TARGET PROPERTY INTERFACE_MBEDTLS_MAJOR_VERSION_PROPERTY INHERITED
				BRIEF_DOCS "Custom MbedTLS major version target property."
				FULL_DOCS "Custom MbedTLS major version target property."
			)

			set_target_properties(MbedTLS PROPERTIES
				INTERFACE_MBEDTLS_VERSION_PROPERTY ${MbedTLS_VERSION}
				INTERFACE_MBEDTLS_MAJOR_VERSION_PROPERTY ${MBEDTLS_MAJOR_VERSION}
			)
		endif()
	endif()
endif(ENABLE_DEV_NETWORK)
