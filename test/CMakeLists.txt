# Needed for testing non-public components
include_directories(../libsrc)

find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Widgets REQUIRED)

macro(link_to_hyperion TARGET)
	target_link_libraries(${TARGET}
		PRIVATE
			blackborder
			leddevice
			jsonserver
			hyperion-utils
			hyperion
		)
	if(ENABLE_EFFECTENGINE)
		target_link_libraries(${TARGET}  PRIVATE effectengine)
	endif()
endmacro()

if(ENABLE_DEV_SPI)
	# Add the simple test executable 'TestSpi'
	add_executable(test_spi TestSpi.cpp)
	target_link_libraries(test_spi
		PRIVATE
			leddevice
			hyperion-utils
			hyperion
		)
	add_executable(spidev_test spidev_test.c)
	add_executable(gpio2spi switchPinCtrl.c)
endif(ENABLE_DEV_SPI)

add_executable(test_configfile TestConfigFile.cpp)
link_to_hyperion(test_configfile)

add_executable(test_ImageRgb TestRgbImage.cpp)
link_to_hyperion(test_ImageRgb hyperion-utils)

add_executable(test_imageresampler TestImageResampler.cpp)
target_link_libraries(test_imageresampler PRIVATE hyperion-utils)

if(ENABLE_EFFECTENGINE)
	add_executable(test_effectfilehandler TestEffectFileHandler.cpp)
	target_link_libraries(test_effectfilehandler PRIVATE effectengine)
endif()

add_executable(test_rgbtorgbw TestRgbToRgbw.cpp)
target_link_libraries(test_rgbtorgbw PRIVATE hyperion-utils)

add_executable(test_leddevice_lifecycle TestLedDeviceLifecycle.cpp)
link_to_hyperion(test_leddevice_lifecycle)

add_executable(test_threadutils TestThreadUtils.cpp)
target_link_libraries(test_threadutils PRIVATE Qt${QT_VERSION_MAJOR}::Core)

add_executable(test_websocket_lifecycle TestWebSocketLifecycle.cpp)
target_link_libraries(test_websocket_lifecycle PRIVATE webserver)

add_executable(test_blackborderdetector TestBlackBorderDetector.cpp)
link_to_hyperion(test_blackborderdetector)

add_executable(test_qregexp TestQRegExp.cpp)
target_link_libraries(test_qregexp PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

add_executable(test_qtscreenshot TestQtScreenshot.cpp)
target_link_libraries(test_qtscreenshot PRIVATE Qt${QT_VERSION_MAJOR}::Widgets hyperion-utils)

if(ENABLE_DEV_USB_HID)
	add_executable(test_usbrgb TestUsbRgb.cpp
		../libsrc/leddevice/dev_hid/UsbRgbController.cpp
		../libsrc/leddevice/dev_hid/UsbRgbAsrockPolychrome.cpp
		../libsrc/leddevice/dev_hid/UsbRgbAsusAura.cpp
		../libsrc/leddevice/dev_hid/UsbRgbGigabyteFusion2.cpp
		../libsrc/leddevice/dev_hid/UsbRgbMsiMysticLight.cpp)
	target_link_libraries(test_usbrgb PRIVATE hyperion-utils)
endif()

if(ENABLE_DDA)
	add_executable(test_dda_virtual_desktop TestDDAVirtualDesktop.cpp)
	target_link_libraries(test_dda_virtual_desktop PRIVATE Qt${QT_VERSION_MAJOR}::Core hyperion-utils)
endif()

if(ENABLE_X11)
	find_package(X11 REQUIRED)
	add_executable(test_x11performance TestX11Performance.cpp)
	target_link_libraries(test_x11performance PRIVATE ${X11_LIBRARIES} Qt${QT_VERSION_MAJOR}::Widgets hyperion-utils)
endif(ENABLE_X11)

add_executable(test_leddevice_switchon_retry TestLedDeviceSwitchOnRetry.cpp)
link_to_hyperion(test_leddevice_switchon_retry)

add_executable(test_versions TestVersions.cpp)
target_link_libraries(test_versions PRIVATE Qt${QT_VERSION_MAJOR}::Core)

if(ENABLE_V4L2)
	add_executable(test_v4l2_control_options
		TestV4L2ControlOptions.cpp
		../src/grabberapp/hyperion-v4l2/V4L2ControlOptions.cpp)
	target_link_libraries(test_v4l2_control_options PRIVATE Qt${QT_VERSION_MAJOR}::Core)
endif()

add_executable(test_image2ledsmap TestImage2LedsMap.cpp "${CMAKE_BINARY_DIR}/resources.qrc")
link_to_hyperion(test_image2ledsmap PRIVATE hyperion-utils)

if(NOT WIN32)
	add_executable(test_decipher_trace TestDecipherTrace.cpp)
	target_link_libraries(test_decipher_trace PRIVATE hyperion-utils)

	if(ENABLE_PROTOBUF_SERVER AND ENABLE_FLATBUF_SERVER)
		add_executable(test_proto_flatbuffer_client_reset TestProtoFlatbufferClientReset.cpp)
		target_link_libraries(test_proto_flatbuffer_client_reset PRIVATE protoserver flatbufserver)
	endif()
endif()

######### These tests are broken. May they fix someone ##########

#if(ENABLE_DISPMANX)
#	add_subdirectory(dispmanx2png)
#endif (ENABLE_DISPMANX)

###################################################
