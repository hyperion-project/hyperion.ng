add_library(forwarder STATIC
	${CMAKE_SOURCE_DIR}/include/forwarder/MessageForwarder.h
	${CMAKE_SOURCE_DIR}/libsrc/forwarder/MessageForwarder.cpp
)

target_link_libraries(forwarder
	PUBLIC
		hyperion-interface
		hyperion-utils
		hyperion-netutils
		Qt${QT_VERSION_MAJOR}::Network
		$<$<BOOL:${ENABLE_MDNS}>:mdns>
	PRIVATE
		$<$<BOOL:${ENABLE_FLATBUF_CONNECT}>:flatbufconnect>
)
