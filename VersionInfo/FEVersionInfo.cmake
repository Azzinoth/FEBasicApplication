# Usage:
#   fe_add_version_info(FocalEngineEditor FE_EDITOR_ 0.1.7)
#
# An optional 4th argument sets another folder for the generated header.

# CMAKE_CURRENT_LIST_DIR inside of a function is the folder of the caller, so it is saved here.
set(FE_VERSION_INFO_DIR ${CMAKE_CURRENT_LIST_DIR} CACHE INTERNAL "")

function(fe_add_version_info TARGET_NAME PREFIX VERSION)
	if(NOT VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
		message(FATAL_ERROR "fe_add_version_info: version must look like 1.2.3, got '${VERSION}'.")
	endif()
	set(VERSION_MAJOR ${CMAKE_MATCH_1})
	set(VERSION_MINOR ${CMAKE_MATCH_2})
	set(VERSION_PATCH ${CMAKE_MATCH_3})

	set(HEADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/VersionInfo)
	if(ARGC GREATER 3)
		set(HEADER_DIR ${ARGV3})
	endif()

	# Git is started in this folder, so it must exist.
	file(MAKE_DIRECTORY ${HEADER_DIR})

	set(VERSION_ARGS
		-D PROJECT_VERSION_PREFIX=${PREFIX}
		-D PROJECT_VERSION_MAJOR=${VERSION_MAJOR}
		-D PROJECT_VERSION_MINOR=${VERSION_MINOR}
		-D PROJECT_VERSION_PATCH=${VERSION_PATCH}
		-D PROJECT_VERSION_DIR=${HEADER_DIR}
		-P ${FE_VERSION_INFO_DIR}/UpdateProjectVersion.cmake
	)

	# Generate version header at configure time so it exists before any compilation begins.
	# Observed with the Emscripten + Ninja build: dependent targets get compiled in parallel
	# with the sources of a library and race the PRE_BUILD step, which fails with "..._Version.h not found" on a clean build.
	execute_process(COMMAND ${CMAKE_COMMAND} ${VERSION_ARGS})

	add_custom_command(TARGET ${TARGET_NAME} PRE_BUILD
		COMMAND ${CMAKE_COMMAND} ${VERSION_ARGS}
	)
endfunction()
