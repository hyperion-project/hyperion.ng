# - Try to find CEC
# Once done this will define
#
# CEC_FOUND - system has libcec
# CEC_INCLUDE_DIRS - the libcec include directory
# CEC_LIBRARIES - The libcec libraries

find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
	pkg_check_modules(PC_CEC QUIET libcec>=3.0.0)
endif()

find_path(CEC_INCLUDE_DIRS libcec/cec.h HINTS ${PC_CEC_INCLUDE_DIRS})
find_library(CEC_LIBRARIES cec HINTS ${PC_CEC_LIBRARY_DIRS})

if(PC_CEC_VERSION)
	set(CEC_VERSION "${PC_CEC_VERSION}")
elseif(CEC_INCLUDE_DIRS AND EXISTS "${CEC_INCLUDE_DIRS}/libcec/version.h")
	file(READ "${CEC_INCLUDE_DIRS}/libcec/version.h" _CEC_VERSION_H)
	string(REGEX MATCH "LIBCEC_VERSION_MAJOR[ \t]+([0-9]+)" _ "${_CEC_VERSION_H}")
	set(_MAJOR "${CMAKE_MATCH_1}")
	string(REGEX MATCH "LIBCEC_VERSION_MINOR[ \t]+([0-9]+)" _ "${_CEC_VERSION_H}")
	set(_MINOR "${CMAKE_MATCH_1}")
	string(REGEX MATCH "LIBCEC_VERSION_PATCH[ \t]+([0-9]+)" _ "${_CEC_VERSION_H}")
	set(_PATCH "${CMAKE_MATCH_1}")
	if(NOT "${_MAJOR}" STREQUAL "")
		set(CEC_VERSION "${_MAJOR}.${_MINOR}.${_PATCH}")
	endif()
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(CEC
	REQUIRED_VARS
		CEC_INCLUDE_DIRS
		CEC_LIBRARIES
	VERSION_VAR
		CEC_VERSION
)

list(APPEND CEC_DEFINITIONS -DHAVE_LIBCEC=1)
mark_as_advanced(CEC_INCLUDE_DIRS CEC_LIBRARIES CEC_DEFINITIONS CEC_VERSION)