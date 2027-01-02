add_library(hyperion-netutils STATIC
	${CMAKE_SOURCE_DIR}/include/netutils/NetUtils.h
	${CMAKE_SOURCE_DIR}/include/netutils/HostResolver.h
	${CMAKE_SOURCE_DIR}/libsrc/netutils/HostResolver.cpp
	${CMAKE_SOURCE_DIR}/include/netutils/NetOrigin.h
	${CMAKE_SOURCE_DIR}/libsrc/netutils/NetOrigin.cpp
	${CMAKE_SOURCE_DIR}/include/netutils/MdnsUtils.h
)

target_link_libraries(hyperion-netutils
	PUBLIC
		hyperion-utils
		Qt${QT_VERSION_MAJOR}::Network
	PRIVATE
		$<$<BOOL:${ENABLE_MDNS}>:mdns>
)
