message(STATUS "************** Summary **************")

#-----------------------------------------------------------------------------
# General
#-----------------------------------------------------------------------------

hyperionOptionsSection("General:")
PrintMessage("CMake Version" ${CMAKE_VERSION})
PrintMessage("System" ${CMAKE_SYSTEM_NAME})
PrintMessage("C Compiler" ${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION})
PrintMessage("C++ Compiler" ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})

if(USE_COMPILER_CACHE)
	if(CACHE_PROG AND NOT CACHE_PROG MATCHES "-NOTFOUND$")
		PrintMessage("Compiler cache" ${CACHE_PROG})
	else()
		PrintMessage("Compiler cache" "No compiler cache found (ccache/buildcache)")
	endif()
endif()

if(CMAKE_BUILD_TYPE)
	PrintMessage("Build type" ${CMAKE_BUILD_TYPE})
endif()

PrintMessage("Target platform" ${PLATFORM})

find_package(OpenSSL QUIET)
if(OPENSSL_FOUND AND OPENSSL_VERSION)
	PrintMessage("OpenSSL version" ${OPENSSL_VERSION})
else()
	PrintMessage("OpenSSL version" "OpenSSL NOT found (https webserver will not work)")
endif()

if(ENABLE_EFFECTENGINE AND TARGET python)
	get_target_property(PYTHON_VERSION python PYTHON_VERSION_PROPERTY)
	if(PYTHON_VERSION)
		PrintMessage("Python version" ${PYTHON_VERSION})
	endif()
endif()

if(ENABLE_MDNS AND TARGET qmdns)
	get_target_property(QMDNS_VERSION qmdns INTERFACE_QMDNSENGINE_VERSION_PROPERTY)
	if(QMDNS_VERSION)
		PrintMessage("QMdnsEngine version" ${QMDNS_VERSION})
	endif()
endif()

if(ENABLE_PROTOBUF_SERVER AND TARGET ProtoBuf)
	get_target_property(PROTOBUF_VERSION ProtoBuf INTERFACE_PROTOBUF_VERSION_PROPERTY)
	if(PROTOBUF_VERSION)
		PrintMessage("Protocol Buffers version" ${PROTOBUF_VERSION})
	endif()
endif()

if((ENABLE_FLATBUF_SERVER OR ENABLE_FLATBUF_CONNECT) AND TARGET FlatBuffers)
	get_target_property(FLATBUFFERS_VERSION FlatBuffers INTERFACE_FLATBUFFERS_VERSION_PROPERTY)
	if(FLATBUFFERS_VERSION)
		PrintMessage("FlatBuffers version" ${FLATBUFFERS_VERSION})
	endif()
endif()

if(ENABLE_DEV_NETWORK AND TARGET MbedTLS)
	get_target_property(MBEDTLS_VERSION MbedTLS INTERFACE_MBEDTLS_VERSION_PROPERTY)
	if(MBEDTLS_VERSION)
		PrintMessage("mbedTLS version" ${MBEDTLS_VERSION})
	endif()
endif()

if(ENABLE_DEV_USB_HID)
	if(TARGET usb-1.0)
		get_target_property(LIBUSB_VERSION usb-1.0 LIBUSB_VERSION_PROPERTY)
		if(LIBUSB_VERSION)
			PrintMessage("LibUSB version" ${LIBUSB_VERSION})
		endif()
	endif()
	if(hidapi_VERSION)
		PrintMessage("HIDAPI version" ${hidapi_VERSION})
	endif()
endif()

if(ENABLE_DEV_FTDI AND TARGET libftdi)
	get_target_property(LIBFTDI_VERSION libftdi LIBFTDI_VERSION_PROPERTY)
	if(LIBFTDI_VERSION)
		PrintMessage("LibFTDI version" ${LIBFTDI_VERSION})
	endif()
endif()

if(ENABLE_DRM OR ENABLE_AMLOGIC)
	find_package(LibDRM 2.4.101 QUIET)
	if(LIBDRM_VERSION)
		PrintMessage("LibDRM version" ${LIBDRM_VERSION})
	endif()
endif()

if(ENABLE_AUDIO)
	find_package(ALSA QUIET)
	if(ALSA_FOUND)
		PrintMessage("ALSA version" ${ALSA_VERSION_STRING})
	endif()
endif()

if(ENABLE_CEC)
	find_package(CEC QUIET)
	if(CEC_FOUND)
		PrintMessage("libCEC version" ${CEC_VERSION})
	endif()
endif()

if((ENABLE_V4L2 OR ENABLE_MF) AND TARGET turbojpeg)
	get_target_property(TURBOJPEG_VERSION turbojpeg TURBOJPEG_VERSION_PROPERTY)
	if(TURBOJPEG_VERSION)
		PrintMessage("TurboJPEG version" ${TURBOJPEG_VERSION})
	endif()
endif()

if(DEFINED QTDIR)
	set(QTDIR_PATH "(QTDIR used: ${QTDIR})")
endif()
PrintMessage("Qt version" "${QT_VERSION} ${QTDIR_PATH}")

if(MSVC)
	PrintMessage("Windows SDK" "${WINDOWSSDK_LATEST_DIR} (${WINDOWSSDK_LATEST_NAME})")
	PrintMessage("MSVC version" ${MSVC_VERSION})
endif()

#-----------------------------------------------------------------------------
# Hyperion info
#-----------------------------------------------------------------------------

hyperionOptionsSection("Hyperion info:")
PrintMessage("Current Version" ${HYPERION_VERSION})
PrintMessage("Build" "(${HYPERION_BUILD_ID} - ${BUILD_TIMESTAMP})")
PrintMessage("Remote URL" ${HYPERION_GIT_REMOTE})

if(HYPERION_LIGHT_NOTES)
	PrintMessage("HYPERION_LIGHT" "${HYPERION_LIGHT} ${HYPERION_LIGHT_NOTES}")
else()
	PrintMessage("HYPERION_LIGHT" ${HYPERION_LIGHT})
endif()

#-----------------------------------------------------------------------------
# Grabber options
#-----------------------------------------------------------------------------

hyperionOptionsSection("Grabber options:")
PrintMessage("ENABLE_AMLOGIC" ${ENABLE_AMLOGIC})
PrintMessage("ENABLE_DISPMANX" ${ENABLE_DISPMANX})
PrintMessage("ENABLE_DDA" ${ENABLE_DDA})
if(ENABLE_AMLOGIC)
	PrintMessage("ENABLE_DRM" "ON (forced by ENABLE_AMLOGIC)")
else()
	PrintMessage("ENABLE_DRM" ${ENABLE_DRM})
endif()
PrintMessage("ENABLE_DX" ${ENABLE_DX})
if(ENABLE_AMLOGIC)
	PrintMessage("ENABLE_FB" "ON (forced by ENABLE_AMLOGIC)")
else()
	PrintMessage("ENABLE_FB" ${ENABLE_FB})
endif()
PrintMessage("ENABLE_MF" ${ENABLE_MF})
PrintMessage("ENABLE_OSX" ${ENABLE_OSX})
PrintMessage("ENABLE_QT" ${ENABLE_QT})
PrintMessage("ENABLE_V4L2" ${ENABLE_V4L2})
PrintMessage("ENABLE_X11" ${ENABLE_X11})
PrintMessage("ENABLE_XCB" ${ENABLE_XCB})
PrintMessage("ENABLE_WAYLAND" ${ENABLE_WAYLAND})
PrintMessage("ENABLE_GAMESCOPE" ${ENABLE_GAMESCOPE})
PrintMessage("ENABLE_AUDIO" ${ENABLE_AUDIO})

#-----------------------------------------------------------------------------
# Input options
#-----------------------------------------------------------------------------

hyperionOptionsSection("Input options:")
PrintMessage("ENABLE_BOBLIGHT_SERVER" ${ENABLE_BOBLIGHT_SERVER})
PrintMessage("ENABLE_CEC" ${ENABLE_CEC})
PrintMessage("ENABLE_FLATBUF_SERVER" ${ENABLE_FLATBUF_SERVER})
PrintMessage("ENABLE_PROTOBUF_SERVER" ${ENABLE_PROTOBUF_SERVER})

#-----------------------------------------------------------------------------
# Output options
#-----------------------------------------------------------------------------

hyperionOptionsSection("Output options:")
PrintMessage("ENABLE_FORWARDER" ${ENABLE_FORWARDER})
if(ENABLE_FORWARDER)
	PrintMessage("ENABLE_FLATBUF_CONNECT" "ON (forced by ENABLE_FORWARDER)")
else()
	PrintMessage("ENABLE_FLATBUF_CONNECT" ${ENABLE_FLATBUF_CONNECT})
endif()

#-----------------------------------------------------------------------------
# LED-Device options
#-----------------------------------------------------------------------------

hyperionOptionsSection("LED-Device options:")
PrintMessage("ENABLE_DEV_NETWORK" ${ENABLE_DEV_NETWORK})
PrintMessage("ENABLE_DEV_SERIAL" ${ENABLE_DEV_SERIAL})
PrintMessage("ENABLE_DEV_SPI" ${ENABLE_DEV_SPI})
PrintMessage("ENABLE_DEV_TINKERFORGE" ${ENABLE_DEV_TINKERFORGE})
PrintMessage("ENABLE_DEV_USB_HID" ${ENABLE_DEV_USB_HID})
PrintMessage("ENABLE_DEV_WS281XPWM" ${ENABLE_DEV_WS281XPWM})
PrintMessage("ENABLE_DEV_FTDI" ${ENABLE_DEV_FTDI})

#-----------------------------------------------------------------------------
# Services options
#-----------------------------------------------------------------------------

hyperionOptionsSection("Services options:")
PrintMessage("ENABLE_EFFECTENGINE" ${ENABLE_EFFECTENGINE})
PrintMessage("ENABLE_MDNS" ${ENABLE_MDNS})

#-----------------------------------------------------------------------------
# Standalone binaries
#-----------------------------------------------------------------------------

hyperionOptionsSection("Standalone binaries:")
PrintMessage("ENABLE_REMOTE_CTL" ${ENABLE_REMOTE_CTL})
if(ENABLE_FLATBUF_CONNECT)
	if(ENABLE_AMLOGIC)
		PrintMessage("ENABLE_AMLOGIC_EXT" ${ENABLE_AMLOGIC_EXT})
	endif()
	if(ENABLE_DISPMANX)
		PrintMessage("ENABLE_DISPMANX_EXT" ${ENABLE_DISPMANX_EXT})
	endif()
	if(ENABLE_DRM)
		PrintMessage("ENABLE_DRM_EXT" ${ENABLE_DRM_EXT})
	endif()
	if(ENABLE_FB)
		PrintMessage("ENABLE_FB_EXT" ${ENABLE_FB_EXT})
	endif()
	if(ENABLE_OSX)
		PrintMessage("ENABLE_OSX_EXT" ${ENABLE_OSX_EXT})
	endif()
	if(ENABLE_QT)
		PrintMessage("ENABLE_QT_EXT" ${ENABLE_QT_EXT})
	endif()
	if(ENABLE_V4L2)
		PrintMessage("ENABLE_V4L2_EXT" ${ENABLE_V4L2_EXT})
	endif()
	if(ENABLE_WAYLAND)
		PrintMessage("ENABLE_WAYLAND_EXT" ${ENABLE_WAYLAND_EXT})
	endif()
	if(ENABLE_X11)
		PrintMessage("ENABLE_X11_EXT" ${ENABLE_X11_EXT})
	endif()
	if(ENABLE_XCB)
		PrintMessage("ENABLE_XCB_EXT" ${ENABLE_XCB_EXT})
	endif()
endif()

#-----------------------------------------------------------------------------
# Dependencies
#-----------------------------------------------------------------------------

hyperionOptionsSection("Dependencies:")
PrintMessage("USE_PRE_BUILT_DEPS" ${USE_PRE_BUILT_DEPS})
PrintMessage("FETCH_PRE_BUILT_DEPS" ${FETCH_PRE_BUILT_DEPS})
if(PRE_BUILT_DEPS_DIR)
	PrintMessage("PRE_BUILT_DEPS_DIR" ${PRE_BUILT_DEPS_DIR})
endif()
if(ENABLE_DEV_USB_HID OR ENABLE_DEV_FTDI)
	PrintMessage("USE_SYSTEM_LIBUSB_LIBS" ${USE_SYSTEM_LIBUSB_LIBS})
endif()
if(ENABLE_DEV_FTDI)
	PrintMessage("USE_SYSTEM_LIBFTDI_LIBS" ${USE_SYSTEM_LIBFTDI_LIBS})
endif()
if(ENABLE_DEV_USB_HID)
	PrintMessage("USE_SYSTEM_HIDAPI_LIBS" ${USE_SYSTEM_HIDAPI_LIBS})
endif()
if(ENABLE_FLATBUF_SERVER OR ENABLE_FLATBUF_CONNECT)
	PrintMessage("USE_SYSTEM_FLATBUFFERS_LIBS" ${USE_SYSTEM_FLATBUFFERS_LIBS})
endif()
if(ENABLE_PROTOBUF_SERVER)
	PrintMessage("USE_SYSTEM_PROTO_LIBS" ${USE_SYSTEM_PROTO_LIBS})
endif()
PrintMessage("USE_SYSTEM_MBEDTLS_LIBS" ${USE_SYSTEM_MBEDTLS_LIBS})
if(ENABLE_MDNS)
	PrintMessage("USE_SYSTEM_QMDNS_LIBS" ${USE_SYSTEM_QMDNS_LIBS})
endif()

#-----------------------------------------------------------------------------
# Tests
#-----------------------------------------------------------------------------

hyperionOptionsSection("Tests:")
PrintMessage("ENABLE_TESTS" ${ENABLE_TESTS})

#-----------------------------------------------------------------------------
# Advanced features
#-----------------------------------------------------------------------------

hyperionOptionsSection("Advanced features:")
PrintMessage("ENABLE_DEPLOY_DEPENDENCIES" ${ENABLE_DEPLOY_DEPENDENCIES})
PrintMessage("ENABLE_JSONCHECKS" ${ENABLE_JSONCHECKS})
PrintMessage("ENABLE_EXPERIMENTAL" ${ENABLE_EXPERIMENTAL})
PrintMessage("ENABLE_PROFILER" ${ENABLE_PROFILER})
PrintMessage("ENABLE_GLOBAL_MEMORY_TRACKING" ${ENABLE_GLOBAL_MEMORY_TRACKING})
PrintMessage("ENABLE_TRACE_IMAGE_MEMORY" ${ENABLE_TRACE_IMAGE_MEMORY})
PrintMessage("ENABLE_TRACE_IMAGE_DATA_MEMORY" ${ENABLE_TRACE_IMAGE_DATA_MEMORY})

removeIndent()
message(STATUS "*************************************")
