cmake_minimum_required(VERSION 3.10.0)
project(hyperion-xcb VERSION ${PROJECT_VERSION})

add_executable(${PROJECT_NAME}
	XcbWrapper.h
	XcbWrapper.cpp
	XcbGrabberOptions.h
	XcbGrabberCli.h
	XcbGrabberCli.cpp
	XcbGrabberTraits.h
	XcbGrabberTraits.cpp
	hyperion-xcb.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${GRABBERAPP_INCLUDE_DIR})

target_link_libraries(${PROJECT_NAME}
	PRIVATE
		commandline
		flatbufconnect
		xcb-grabber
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

install(TARGETS ${PROJECT_NAME} DESTINATION "share/hyperion/bin" COMPONENT "hyperion_xcb" OPTIONAL)

if(CMAKE_HOST_UNIX)
	install(CODE "execute_process(COMMAND ln -sf \"../share/hyperion/bin/${PROJECT_NAME}\" \"${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}\")" COMPONENT "hyperion_xcb")
	install(FILES "${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}" DESTINATION "bin" RENAME "${PROJECT_NAME}" COMPONENT "hyperion_xcb")
	install(CODE "file (REMOVE ${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME})" COMPONENT "hyperion_xcb")
endif()
