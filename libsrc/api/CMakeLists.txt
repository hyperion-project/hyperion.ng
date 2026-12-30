add_library(hyperion-api STATIC
	${CMAKE_SOURCE_DIR}/include/api/apiStructs.h
	${CMAKE_SOURCE_DIR}/include/api/API.h
	${CMAKE_SOURCE_DIR}/include/api/JsonAPI.h
	${CMAKE_SOURCE_DIR}/include/api/JsonCallbacks.h
	${CMAKE_SOURCE_DIR}/include/api/JsonApiCommand.h
	${CMAKE_SOURCE_DIR}/include/api/JsonApiSubscription.h
	${CMAKE_SOURCE_DIR}/include/api/JsonInfo.h
	${CMAKE_SOURCE_DIR}/libsrc/api/JsonAPI.cpp
	${CMAKE_SOURCE_DIR}/libsrc/api/API.cpp
	${CMAKE_SOURCE_DIR}/libsrc/api/JsonCallbacks.cpp
	${CMAKE_SOURCE_DIR}/libsrc/api/JsonInfo.cpp
	${CMAKE_SOURCE_DIR}/libsrc/api/JSONRPC_schemas.qrc
)

if(ENABLE_DX)
	target_include_directories(hyperion-api PRIVATE ${DIRECTX9_INCLUDE_DIRS})
	target_link_libraries(hyperion-api PRIVATE ${DIRECTX9_LIBRARIES})
endif()

if(ENABLE_DRM)
	target_include_directories(hyperion-api PRIVATE ${LIBDRM_INCLUDE_DIRS})
	target_link_libraries(hyperion-api PRIVATE drm-grabber)
endif()

if(ENABLE_MDNS)
	target_link_libraries(hyperion-api PRIVATE mdns)
else()
	target_link_libraries(hyperion-api PRIVATE ssdp)
endif()

target_link_libraries(hyperion-api
	PUBLIC
		hyperion
		hyperion-utils
	PRIVATE
		Qt${QT_VERSION_MAJOR}::Network
		$<$<BOOL:${ENABLE_AMLOGIC}>:amlogic-grabber>
		$<$<BOOL:${ENABLE_DISPMANX}>:dispmanx-grabber>
		$<$<BOOL:${ENABLE_DX}>:directx-grabber>
		$<$<BOOL:${ENABLE_DDA}>:dda-grabber>
		$<$<AND:$<BOOL:${ENABLE_FB}>,$<NOT:$<BOOL:${ENABLE_AMLOGIC}>>>:framebuffer-grabber>
		$<$<BOOL:${ENABLE_MF}>:mf-grabber>
		$<$<BOOL:${ENABLE_OSX}>:osx-grabber>
		$<$<BOOL:${ENABLE_QT}>:qt-grabber>
		$<$<BOOL:${ENABLE_V4L2}>:v4l2-grabber>
		$<$<BOOL:${ENABLE_X11}>:x11-grabber>
		$<$<BOOL:${ENABLE_XCB}>:xcb-grabber>
		$<$<BOOL:${ENABLE_WAYLAND}>:wayland-grabber>
		$<$<BOOL:${ENABLE_GAMESCOPE}>:gamescope-grabber>
		$<$<BOOL:${ENABLE_AUDIO}>:audio-grabber>
)
