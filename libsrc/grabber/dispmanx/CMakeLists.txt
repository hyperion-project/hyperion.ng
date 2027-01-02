add_library(dispmanx-grabber STATIC
	${CMAKE_SOURCE_DIR}/include/grabber/dispmanx/DispmanxFrameGrabber.h
	${CMAKE_SOURCE_DIR}/include/grabber/dispmanx/DispmanxWrapper.h
	${CMAKE_SOURCE_DIR}/libsrc/grabber/dispmanx/DispmanxFrameGrabber.cpp
	${CMAKE_SOURCE_DIR}/libsrc/grabber/dispmanx/DispmanxWrapper.cpp
)

# Find the BCM-package (VC control)
if("${PLATFORM}" MATCHES rpi)
	find_package(BCM)
	if(BCM_FOUND)
		target_compile_definitions(dispmanx-grabber PRIVATE BCM_FOUND)
	endif()
else()
	set(BCM_INCLUDE_DIR "")
	set(BCM_LIBRARY "")
endif()

target_compile_definitions(dispmanx-grabber PRIVATE BCM_LIBRARY="${BCM_LIBRARY}")

target_link_libraries(dispmanx-grabber
	PUBLIC
		grabber-base
	PRIVATE
		${CMAKE_DL_LIBS}
)

target_include_directories(dispmanx-grabber
	PUBLIC
		${BCM_INCLUDE_DIR}
)
