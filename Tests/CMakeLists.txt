# Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

set(EDO_TESTS_RESOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Resources)

function(EDO_CopyTestsResources _target)
	add_custom_command(
		TARGET ${_target}
		POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_directory
		${EDO_TESTS_RESOURCE_DIR}
		$<TARGET_FILE_DIR:${_target}>/Resources
	)
endfunction()


# ===== Window Modules =====
set(EDO_TEST_WIN_LIST)

## SDL
option(EDO_TEST_SDL3_OPT "Should fetch and add SDL3 for tests" OFF)
if(EDO_TEST_SDL3_OPT)
	EDO_FFIPackage(
		CMAKE_TARGET		SDL3
		GIT_REPOSITORY		https://github.com/libsdl-org/SDL
		GIT_TAG				main
		PACKAGE_NAME		SDL3
		REPO_FULL_NAME		"SDL3"
	)

set(EDO_TEST_WIN_LIST ${EDO_TEST_WIN_LIST};SDL3)
endif()

## GLFW
option(EDO_TEST_GLFW_OPT "Should fetch and add GLFW for tests" OFF)
if(EDO_TEST_GLFW_OPT)
	EDO_FFIPackage(
		CMAKE_TARGET		glfw
		GIT_REPOSITORY		https://github.com/glfw/glfw
		GIT_TAG				master
		PACKAGE_NAME		glfw3
		PACKAGE_VERSION		3.5
		REPO_FULL_NAME		"GLFW3"
	)

set(EDO_TEST_WIN_LIST ${EDO_TEST_WIN_LIST};GLFW)
endif()

## SFML
option(EDO_TEST_SFML_OPT "Should fetch and add SFML for tests" OFF)
if(EDO_TEST_SFML_OPT)
	EDO_FFIPackage(
		CMAKE_TARGET		sfml
		GIT_REPOSITORY		https://github.com/SFML/SFML
		GIT_TAG				master
		PACKAGE_NAME		sfml
		REPO_FULL_NAME		"SFML"
	)

set(EDO_TEST_WIN_LIST ${EDO_TEST_WIN_LIST};SFML)
endif()



# ===== Entrypoints =====
add_subdirectory(Samples)
add_subdirectory(UnitTests)
