# Common cmake definition for external video grabber

set(MF-grabber mediafoundation)
set(V4L2-grabber v4l2)

if(ENABLE_MF)
	set(GRABBER_TARGET mf-grabber)
	set(grabber_project MF)
	set(MediaFoundationSourceReaderCallBack ${CMAKE_SOURCE_DIR}/libsrc/grabber/video/mediafoundation/MFSourceReaderCB.h)
elseif(ENABLE_V4L2)
	set(GRABBER_TARGET v4l2-grabber)
	set(grabber_project V4L2)
	set(V4L2GrabberDebug ${CMAKE_SOURCE_DIR}/include/grabber/video/v4l2/V4L2GrabberDebug.h)
endif()

if(ENABLE_V4L2 OR ENABLE_MF)
	add_library(${GRABBER_TARGET} STATIC
		${CMAKE_SOURCE_DIR}/include/grabber/video/EncoderThread.h
		${CMAKE_SOURCE_DIR}/include/grabber/video/VideoWrapper.h
		${CMAKE_SOURCE_DIR}/libsrc/grabber/video/EncoderThread.cpp
		${CMAKE_SOURCE_DIR}/libsrc/grabber/video/VideoWrapper.cpp
		${CMAKE_SOURCE_DIR}/include/grabber/video/${${grabber_project}-grabber}/${grabber_project}Grabber.h
		${CMAKE_SOURCE_DIR}/libsrc/grabber/video/${${grabber_project}-grabber}/${grabber_project}Grabber.cpp
		${MediaFoundationSourceReaderCallBack}
		${V4L2GrabberDebug}
	)

	target_link_libraries(${GRABBER_TARGET}
		PUBLIC
			grabber-base
	)

	if(ENABLE_MF AND USE_PRE_BUILT_DEPS)
		set(TURBOJPEG_ROOT_DIR ${PRE_BUILT_DEPS_DIR})
	endif()

	find_package(TurboJPEG)
	if(TurboJPEG_FOUND AND TARGET turbojpeg)
		target_compile_definitions(${GRABBER_TARGET} PRIVATE HAVE_TURBO_JPEG)
		target_link_libraries(${GRABBER_TARGET} PUBLIC turbojpeg)
	else ()
		message(STATUS "TurboJPEG library not found, MJPEG camera format won't work.")
	endif()
endif()


