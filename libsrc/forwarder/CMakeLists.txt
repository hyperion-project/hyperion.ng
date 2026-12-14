add_library(forwarder
	${CMAKE_SOURCE_DIR}/include/forwarder/MessageForwarder.h
	${CMAKE_SOURCE_DIR}/libsrc/forwarder/MessageForwarder.cpp
)

target_link_libraries(forwarder
	hyperion-interface
	hyperion-utils
	database
	$<$<BOOL:${ENABLE_MDNS}>:mdns>
	$<$<BOOL:${ENABLE_FLATBUF_CONNECT}>:flatbufconnect>
)
