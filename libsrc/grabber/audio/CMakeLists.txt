if(WIN32)
	set(AUDIO_GRABBER_SOURCES
		${CMAKE_SOURCE_DIR}/include/grabber/audio/AudioGrabberWindows.h
		${CMAKE_SOURCE_DIR}/libsrc/grabber/audio/AudioGrabberWindows.cpp
	)
elseif(CMAKE_SYSTEM_NAME MATCHES "Linux")
	set(AUDIO_GRABBER_SOURCES
		${CMAKE_SOURCE_DIR}/include/grabber/audio/AudioGrabberLinux.h
		${CMAKE_SOURCE_DIR}/libsrc/grabber/audio/AudioGrabberLinux.cpp
	)
endif()

add_library(audio-grabber STATIC
	${CMAKE_SOURCE_DIR}/include/grabber/audio/AudioGrabber.h
	${CMAKE_SOURCE_DIR}/include/grabber/audio/AudioWrapper.h
	${CMAKE_SOURCE_DIR}/libsrc/grabber/audio/AudioGrabber.cpp
	${CMAKE_SOURCE_DIR}/libsrc/grabber/audio/AudioWrapper.cpp
	${AUDIO_GRABBER_SOURCES}
)

if(WIN32)
	target_compile_definitions(audio-grabber PRIVATE UNICODE _UNICODE)
	set(AUDIO_LIBS DSound)
elseif(CMAKE_SYSTEM_NAME MATCHES "Linux")
	set(THREADS_PREFER_PTHREAD_FLAG ON)
	find_package(ALSA REQUIRED)
	find_package(Threads REQUIRED)
	set(AUDIO_LIBS ${ALSA_LIBRARIES} Threads::Threads)
	target_include_directories(audio-grabber PUBLIC ${ALSA_INCLUDE_DIRS})
endif()

target_link_libraries(audio-grabber
	PUBLIC
		grabber-base
		${AUDIO_LIBS}
)
