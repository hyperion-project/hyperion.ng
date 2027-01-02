add_subdirectory(base)

add_library(grabber STATIC
	${CMAKE_SOURCE_DIR}/include/grabber/GrabberTrace.h
	${CMAKE_SOURCE_DIR}/libsrc/grabber/GrabberTrace.cpp
)

target_link_libraries(grabber
	PUBLIC
		Qt${QT_VERSION_MAJOR}::Core
)

target_include_directories(grabber
	PUBLIC
		${CMAKE_SOURCE_DIR}/include
)

if(ENABLE_AMLOGIC)
	add_subdirectory(amlogic)
endif (ENABLE_AMLOGIC)

if(ENABLE_DISPMANX)
	add_subdirectory(dispmanx)
endif (ENABLE_DISPMANX)

if(ENABLE_DDA)
	add_subdirectory(dda)
endif(ENABLE_DDA)

if(ENABLE_DRM)
	add_subdirectory(drm)
endif(ENABLE_DRM)

if(ENABLE_DX)
	add_subdirectory(directx)
endif(ENABLE_DX)

if (ENABLE_FB)
	add_subdirectory(framebuffer)
endif (ENABLE_FB)

if(ENABLE_QT)
	add_subdirectory(qt)
endif(ENABLE_QT)

if(ENABLE_OSX)
	add_subdirectory(osx)
endif(ENABLE_OSX)

if(ENABLE_V4L2 OR ENABLE_MF)
	add_subdirectory(video)
endif()

if(ENABLE_X11)
	add_subdirectory(x11)
endif(ENABLE_X11)

if(ENABLE_XCB)
	add_subdirectory(xcb)
endif(ENABLE_XCB)

if(ENABLE_WAYLAND OR ENABLE_GAMESCOPE)
	add_subdirectory(pipewire)
endif()

if(ENABLE_AUDIO)
	add_subdirectory(audio)
endif()

