#  FindTurboJPEG.cmake
#  TURBOJPEG_FOUND
#  TurboJPEG_INCLUDE_DIR
#  TurboJPEG_LIBRARY

set(TURBOJPEG_ROOT_DIR "${TURBOJPEG_ROOT_DIR}" CACHE PATH "Root directory to search for TurboJPEG")

find_path(TurboJPEG_INCLUDE_DIR
	NAMES
		turbojpeg.h
	PATHS
		"C:/libjpeg-turbo64"
	HINTS
		${TURBOJPEG_ROOT_DIR}
	PATH_SUFFIXES
		include
)

find_library(TurboJPEG_LIBRARY
	NAMES
		turbojpeg-static
		turbojpeg
		libturbojpeg-static
		libturbojpeg
	PATHS
		"C:/libjpeg-turbo64"
	HINTS
		${TURBOJPEG_ROOT_DIR}
	PATH_SUFFIXES
		bin
		lib
)

find_path(TurboJPEG_CONFIG_INCLUDE_DIR
	NAMES
		jconfig.h
	HINTS
		${TurboJPEG_INCLUDE_DIR}
)

if(TurboJPEG_CONFIG_INCLUDE_DIR)
	file(STRINGS "${TurboJPEG_CONFIG_INCLUDE_DIR}/jconfig.h" _turbojpeg_version_line
		REGEX "^#define[ \t]+LIBJPEG_TURBO_VERSION[ \t]"
	)
	if(_turbojpeg_version_line MATCHES "LIBJPEG_TURBO_VERSION[ \t]+([0-9.]+)")
		set(TurboJPEG_VERSION "${CMAKE_MATCH_1}")
	endif()
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(TurboJPEG
	FOUND_VAR
		TurboJPEG_FOUND
	REQUIRED_VARS
		TurboJPEG_LIBRARY
		TurboJPEG_INCLUDE_DIR
	VERSION_VAR
		TurboJPEG_VERSION
)

if(TurboJPEG_FOUND)
	if(NOT TARGET turbojpeg)
		add_library(turbojpeg UNKNOWN IMPORTED GLOBAL)
		set_target_properties(turbojpeg PROPERTIES
			INTERFACE_INCLUDE_DIRECTORIES "${TurboJPEG_INCLUDE_DIR}"
			IMPORTED_LOCATION "${TurboJPEG_LIBRARY}"
		)
	endif()

	if(TurboJPEG_VERSION)
		define_property(TARGET PROPERTY TURBOJPEG_VERSION_PROPERTY
			BRIEF_DOCS "TurboJPEG version property."
			FULL_DOCS "TurboJPEG version property."
		)

		set_target_properties(turbojpeg PROPERTIES
			TURBOJPEG_VERSION_PROPERTY ${TurboJPEG_VERSION}
		)
	endif()
endif()
