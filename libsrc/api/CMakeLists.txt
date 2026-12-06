add_library(hyperion-api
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
	include_directories(${DIRECTX9_INCLUDE_DIRS})
	target_link_libraries(hyperion-api ${DIRECTX9_LIBRARIES})
endif(ENABLE_DX)

if(ENABLE_DRM)
	include_directories(${LIBDRM_INCLUDE_DIRS})
	target_link_libraries(hyperion-api drm-grabber)
endif(ENABLE_DRM)

target_link_libraries(hyperion-api
	hyperion
	hyperion-utils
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
