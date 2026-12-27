add_library(dda-grabber STATIC
	${CMAKE_SOURCE_DIR}/include/grabber/dda/DDAGrabber.h
	${CMAKE_SOURCE_DIR}/include/grabber/dda/DDAWrapper.h
	${CMAKE_SOURCE_DIR}/libsrc/grabber/dda/DDAGrabber.cpp
	${CMAKE_SOURCE_DIR}/libsrc/grabber/dda/DDAWrapper.cpp
	${CMAKE_SOURCE_DIR}/libsrc/grabber/dda/VirtualDesktop.h
)

target_link_libraries(dda-grabber
	PUBLIC
		grabber-base
	PRIVATE
		d3d11.lib
		dxgi.lib
		d2d1.lib
)
