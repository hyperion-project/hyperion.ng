find_package(CEC REQUIRED)

add_library(cechandler STATIC
	${CMAKE_SOURCE_DIR}/include/cec/CECHandler.h
	${CMAKE_SOURCE_DIR}/libsrc/cec/CECHandler.cpp
)

if(CEC_FOUND)
	list(GET CEC_LIBRARIES 0 CEC_LIBRARIES)
	target_compile_definitions(cechandler PRIVATE CEC_LIBRARY="${CEC_LIBRARIES}")
else()
	message(FATAL_ERROR "libCEC not found")
endif()

target_link_libraries(cechandler
	PUBLIC
		Qt${QT_VERSION_MAJOR}::Core
	PRIVATE
		${CMAKE_DL_LIBS}
)
