add_library(boblightserver STATIC
	${CMAKE_SOURCE_DIR}/include/boblightserver/BoblightServer.h
	${CMAKE_SOURCE_DIR}/libsrc/boblightserver/BoblightServer.cpp
	${CMAKE_SOURCE_DIR}/include/boblightserver/BoblightClientConnection.h
	${CMAKE_SOURCE_DIR}/libsrc/boblightserver/BoblightClientConnection.cpp
)

target_link_libraries(boblightserver
	PUBLIC
		hyperion-utils
		Qt${QT_VERSION_MAJOR}::Network
	PRIVATE
		hyperion-interface
		$<$<BOOL:${ENABLE_MDNS}>:mdns>
)
