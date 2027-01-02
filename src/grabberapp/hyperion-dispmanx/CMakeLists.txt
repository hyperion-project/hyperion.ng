cmake_minimum_required(VERSION 3.10.0)
project(hyperion-dispmanx VERSION ${PROJECT_VERSION})

add_executable(${PROJECT_NAME}
	DispmanxWrapper.h
	DispmanxWrapper.cpp
	DispmanxGrabberOptions.h
	DispmanxGrabberCli.h
	DispmanxGrabberCli.cpp
	DispmanxGrabberTraits.h
	DispmanxGrabberTraits.cpp
	hyperion-dispmanx.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${GRABBERAPP_INCLUDE_DIR})

target_link_libraries(${PROJECT_NAME}
	PRIVATE
		commandline
		hyperion-utils
		flatbufconnect
		dispmanx-grabber
		Qt${QT_VERSION_MAJOR}::Widgets
)

if(ENABLE_MDNS)
	target_link_libraries(${PROJECT_NAME} PRIVATE mdns)
else()
	target_link_libraries(${PROJECT_NAME} PRIVATE ssdp)
endif()

install(TARGETS ${PROJECT_NAME} DESTINATION "share/hyperion/bin" COMPONENT "hyperion_dispmanx" OPTIONAL)

if(CMAKE_HOST_UNIX)
	install(CODE "execute_process(COMMAND ln -sf \"../share/hyperion/bin/${PROJECT_NAME}\" \"${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}\")" COMPONENT  "hyperion_dispmanx")
	install(FILES "${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}" DESTINATION "bin" RENAME "${PROJECT_NAME}" COMPONENT "hyperion_dispmanx")
	install(CODE "file (REMOVE ${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME})" COMPONENT  "hyperion_dispmanx")
endif()
