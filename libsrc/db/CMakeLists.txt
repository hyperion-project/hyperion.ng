add_library(database STATIC
	${CMAKE_SOURCE_DIR}/include/db/AuthTable.h
	${CMAKE_SOURCE_DIR}/include/db/DBManager.h
	${CMAKE_SOURCE_DIR}/include/db/DBConfigManager.h
	${CMAKE_SOURCE_DIR}/include/db/DBMigrationManager.h
	${CMAKE_SOURCE_DIR}/include/db/InstanceTable.h
	${CMAKE_SOURCE_DIR}/include/db/MetaTable.h
	${CMAKE_SOURCE_DIR}/include/db/SettingsTable.h
	${CMAKE_SOURCE_DIR}/libsrc/db/AuthTable.cpp
	${CMAKE_SOURCE_DIR}/libsrc/db/DBManager.cpp
	${CMAKE_SOURCE_DIR}/libsrc/db/DBConfigManager.cpp
	${CMAKE_SOURCE_DIR}/libsrc/db/DBMigrationManager.cpp
	${CMAKE_SOURCE_DIR}/libsrc/db/InstanceTable.cpp
	${CMAKE_SOURCE_DIR}/libsrc/db/MetaTable.cpp
	${CMAKE_SOURCE_DIR}/libsrc/db/SettingsTable.cpp
)

target_link_libraries(database
	PUBLIC
		hyperion-utils
	PRIVATE
		Qt${QT_VERSION_MAJOR}::Sql
		Qt${QT_VERSION_MAJOR}::Network
)
