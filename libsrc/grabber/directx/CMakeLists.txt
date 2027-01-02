find_package(DirectX9 REQUIRED)

add_library(directx-grabber STATIC
	${CMAKE_SOURCE_DIR}/include/grabber/directx/DirectXGrabber.h
	${CMAKE_SOURCE_DIR}/include/grabber/directx/DirectXWrapper.h
	${CMAKE_SOURCE_DIR}/libsrc/grabber/directx/DirectXGrabber.cpp
	${CMAKE_SOURCE_DIR}/libsrc/grabber/directx/DirectXWrapper.cpp
)

target_link_libraries(directx-grabber
	PUBLIC
		grabber-base
	PRIVATE
		directx9
)
