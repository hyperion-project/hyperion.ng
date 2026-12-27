add_library(priority-muxer STATIC
	${CMAKE_SOURCE_DIR}/include/hyperion/PriorityMuxer.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/PriorityMuxer.cpp
)

target_link_libraries(priority-muxer
	PUBLIC
		hyperion-utils
		Qt${QT_VERSION_MAJOR}::Core
		Qt${QT_VERSION_MAJOR}::Gui
)

add_library(hyperion-interface STATIC
	${CMAKE_SOURCE_DIR}/include/hyperion/IHyperion.h
	${CMAKE_SOURCE_DIR}/include/hyperion/SmoothingConfigID.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/IHyperion.cpp
)

target_link_libraries(hyperion-interface
	PUBLIC
		priority-muxer
		hyperion-utils
		Qt${QT_VERSION_MAJOR}::Core
)

add_library(hyperion STATIC
	# Authorization Manager
	${CMAKE_SOURCE_DIR}/include/hyperion/AuthManager.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/AuthManager.cpp
	# Background Effect Handler
	${CMAKE_SOURCE_DIR}/include/hyperion/BGEffectHandler.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/BGEffectHandler.cpp
	# Capture Control class
	${CMAKE_SOURCE_DIR}/include/hyperion/CaptureCont.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/CaptureCont.cpp
	# Color Adjustment
	${CMAKE_SOURCE_DIR}/include/hyperion/ColorAdjustment.h
	# Component Register
	${CMAKE_SOURCE_DIR}/include/hyperion/ComponentRegister.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/ComponentRegister.cpp
	# Hyperion + Resources
	${CMAKE_SOURCE_DIR}/include/hyperion/HyperionUtils.h
	${CMAKE_SOURCE_DIR}/include/hyperion/Hyperion.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/Hyperion.cpp
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/resource.qrc
	# Instance Manager
	${CMAKE_SOURCE_DIR}/include/hyperion/HyperionIManager.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/HyperionIManager.cpp
	# Image Processor
	${CMAKE_SOURCE_DIR}/include/hyperion/ImageProcessor.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/ImageProcessor.cpp
	# ImageToLedsMap class
	${CMAKE_SOURCE_DIR}/include/hyperion/ImageToLedsMap.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/ImageToLedsMap.cpp
	# Led String
	${CMAKE_SOURCE_DIR}/include/hyperion/LedString.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/LedString.cpp
	# Linear Color Smoothing
	${CMAKE_SOURCE_DIR}/include/hyperion/LinearColorSmoothing.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/LinearColorSmoothing.cpp
	# Led Color Transform
	${CMAKE_SOURCE_DIR}/include/hyperion/MultiColorAdjustment.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/MultiColorAdjustment.cpp
	# Settings Manager
	${CMAKE_SOURCE_DIR}/include/hyperion/SettingsManager.h
	${CMAKE_SOURCE_DIR}/libsrc/hyperion/SettingsManager.cpp
)

target_link_libraries(hyperion
	PUBLIC
		hyperion-interface
		priority-muxer
		blackborder
		grabber-base
		events
		hyperion-utils
		leddevice
		database
		grabber-base
)

if(ENABLE_BOBLIGHT_SERVER)
	target_link_libraries(hyperion PUBLIC boblightserver)
endif()

if(ENABLE_EFFECTENGINE)
	target_link_libraries(hyperion PUBLIC effectengine)
endif()

if(ENABLE_FLATBUF_SERVER)
	target_link_libraries(hyperion PRIVATE flatbufserver)
endif()

if(ENABLE_FORWARDER)
	target_link_libraries(hyperion PRIVATE forwarder)
endif()
