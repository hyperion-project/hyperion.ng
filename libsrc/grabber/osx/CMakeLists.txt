add_library(osx-grabber STATIC
	${CMAKE_SOURCE_DIR}/include/grabber/osx/OsxFrameGrabber.h
	${CMAKE_SOURCE_DIR}/include/grabber/osx/OsxWrapper.h
	${CMAKE_SOURCE_DIR}/libsrc/grabber/osx/OsxFrameGrabber.mm
	${CMAKE_SOURCE_DIR}/libsrc/grabber/osx/OsxWrapper.cpp
)

target_link_libraries(osx-grabber
	PUBLIC
		grabber-base
	PRIVATE
		"-framework CoreGraphics"
		"-framework Foundation"
		# Required to process the frames delivered by ScreenCaptureKit
		"-framework CoreMedia"
		"-framework CoreVideo"
)

find_library(ScreenCaptureKit ScreenCaptureKit)
if(ScreenCaptureKit)
	target_compile_definitions(osx-grabber PRIVATE SDK_15_AVAILABLE)
	target_link_libraries(osx-grabber PRIVATE "${ScreenCaptureKit}")
endif()
