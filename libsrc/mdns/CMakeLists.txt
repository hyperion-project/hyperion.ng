add_library(mdns STATIC
	${CMAKE_SOURCE_DIR}/include/mdns/MdnsServiceRegister.h
	${CMAKE_SOURCE_DIR}/include/mdns/MdnsNetUtils.h
	${CMAKE_SOURCE_DIR}/include/mdns/MdnsBrowser.h
	${CMAKE_SOURCE_DIR}/include/mdns/MdnsProvider.h
	${CMAKE_SOURCE_DIR}/libsrc/mdns/MdnsBrowser.cpp
	${CMAKE_SOURCE_DIR}/libsrc/mdns/MdnsProvider.cpp
)

target_link_libraries(mdns
	PUBLIC
		hyperion-utils
		qmdns
		Qt${QT_VERSION_MAJOR}::Network
	PRIVATE
		$<$<BOOL:${WIN32}>:bcrypt.lib>
)
