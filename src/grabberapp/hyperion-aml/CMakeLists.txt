cmake_minimum_required(VERSION 3.10.0)
project(hyperion-aml VERSION ${PROJECT_VERSION})

add_executable(${PROJECT_NAME}
	AmlogicWrapper.h
	AmlogicWrapper.cpp
	AmlogicGrabberOptions.h
	AmlogicGrabberCli.h
	AmlogicGrabberCli.cpp
	AmlogicGrabberTraits.h
	AmlogicGrabberTraits.cpp
	hyperion-aml.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${GRABBERAPP_INCLUDE_DIR})

target_link_libraries(${PROJECT_NAME}
	PRIVATE
		commandline
		hyperion-utils
		flatbufconnect
		amlogic-grabber
		framebuffer-grabber
		Qt${QT_VERSION_MAJOR}::Widgets
		dl
)

if(ENABLE_MDNS)
	target_link_libraries(${PROJECT_NAME} PRIVATE mdns)
else()
	target_link_libraries(${PROJECT_NAME} PRIVATE ssdp)
endif()

install(TARGETS ${PROJECT_NAME} DESTINATION "share/hyperion/bin" COMPONENT "hyperion_aml" OPTIONAL)

if(CMAKE_HOST_UNIX)
	install(CODE "execute_process(COMMAND ln -sf \"../share/hyperion/bin/${PROJECT_NAME}\" \"${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}\")" COMPONENT "hyperion_aml")
	install(FILES "${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME}" DESTINATION "bin" RENAME "${PROJECT_NAME}" COMPONENT "hyperion_aml")
	install(CODE "file (REMOVE ${CMAKE_BINARY_DIR}/symlink_${PROJECT_NAME})" COMPONENT "hyperion_aml")
endif()
