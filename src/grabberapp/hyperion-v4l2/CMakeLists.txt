cmake_minimum_required(VERSION 3.10.0)
project(hyperion-v4l2 VERSION ${PROJECT_VERSION})

add_executable(${PROJECT_NAME}
	ScreenshotHandler.h
	ScreenshotHandler.cpp
	V4L2ControlOptions.h
	V4L2ControlOptions.cpp
	V4L2GrabberOptions.h
	V4L2GrabberCli.h
	V4L2GrabberCli.cpp
	V4L2GrabberTraits.h
	V4L2GrabberTraits.cpp
	V4L2Wrapper.h
	V4L2Wrapper.cpp
	hyperion-v4l2.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${GRABBERAPP_INCLUDE_DIR})

target_link_libraries(${PROJECT_NAME}
	PRIVATE
		v4l2-grabber
		commandline
		flatbufconnect
		Qt${QT_VERSION_MAJOR}::Widgets
)

if(ENABLE_MDNS)
	target_link_libraries(${PROJECT_NAME} PRIVATE mdns)
else()
	target_link_libraries(${PROJECT_NAME} PRIVATE ssdp)
endif()

target_link_libraries(${PROJECT_NAME}
	PRIVATE
		hyperion-utils
)

if(USE_PRE_BUILT_DEPS)
	set(TURBOJPEG_ROOT_DIR ${PRE_BUILT_DEPS_DIR})
endif()

find_package(TurboJPEG)
if(TurboJPEG_FOUND AND TARGET turbojpeg)
	target_compile_definitions(${PROJECT_NAME} PRIVATE HAVE_TURBO_JPEG)
	target_link_libraries(${PROJECT_NAME} PRIVATE turbojpeg)
else ()
	message(STATUS "TurboJPEG library not found, MJPEG camera format won't work.")
endif()

install(TARGETS ${PROJECT_NAME} DESTINATION "share/hyperion/bin" COMPONENT "hyperion_v4l2" OPTIONAL)

if(CMAKE_HOST_UNIX)
	install(CODE "execute_process(COMMAND ln -sf \"../share/hyperion/bin/${PROJECT_NAME}\" \"${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}\")" COMPONENT "hyperion_v4l2")
	install(FILES "${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}" DESTINATION "bin" RENAME "${PROJECT_NAME}" COMPONENT "hyperion_v4l2")
	install(CODE "file (REMOVE ${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME})" COMPONENT "hyperion_v4l2")
endif()
