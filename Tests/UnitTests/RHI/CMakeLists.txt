# Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

file(GLOB_RECURSE EDO_UT_RHI_SOURCES "*.cpp")

# ===== Graphics APIs =====
set(EDO_TEST_RHI_LIST)

## DX12
option(EDO_TEST_DX12_OPT "Should create DirectX12 targets for tests" ON)
if(EDO_TEST_DX12_OPT)
	if(WIN32)
		set(EDO_TEST_RHI_LIST ${EDO_TEST_RHI_LIST};DX12)
	else()
		set(EDO_TEST_DX12_OPT OFF)
	endif()
endif()


## VK
option(EDO_TEST_VK_OPT "Should create Vulkan targets for tests" ON)
if(EDO_TEST_VK_OPT)
	find_package(Vulkan COMPONENTS dxc)

	if(${Vulkan_FOUND})
		set(EDO_TEST_RHI_LIST ${EDO_TEST_RHI_LIST};VK)
	else()
		message(AUTHOR_WARNING "Vulkan SDK and/or required components not found: disabling Vulkan targets. Vulkan SDK installation required.")
		set(EDO_TEST_VK_OPT OFF)
	endif()
endif()


## GL
option(EDO_TEST_GL_OPT "Should create OpenGL targets for tests" OFF)
if(EDO_TEST_GL_OPT)
	set(EDO_TEST_RHI_LIST ${EDO_TEST_RHI_LIST};GL)
endif()

function(EDO_UT_LinkGL _target)
	target_compile_definitions(${_target} PRIVATE EDO_UT_RHI_GL=1)
endfunction()


## CPU
option(EDO_TEST_GCPU_OPT "Should create CPU as GPU targets for tests" OFF)
if(EDO_TEST_GCPU_OPT)
	set(EDO_TEST_RHI_LIST ${EDO_TEST_RHI_LIST};CPU)
endif()



# ===== Targets =====
function(EDO_CreateRHI_UT _gfx _win)
	set(_target Edo_UT_RHI_${_gfx}_${_win})
	
	add_executable(${_target} "../main.cpp" ${EDO_UT_RHI_SOURCES})

	target_link_libraries(${_target} PRIVATE EdoBase GTest::gtest_main)

	# Link GFX API
	if("${_gfx}" STREQUAL "DX12")
		target_compile_definitions(${_target} PUBLIC EDO_RHI_UT_DX12=1)

		target_link_libraries(${_target}
			PRIVATE d3d12.lib dxgi.lib dxguid.lib dxcompiler.lib comctl32.lib
		)

		EDO_CopyDXCRuntimeBinaries(${_target})
	elseif("${_gfx}" STREQUAL "VK")
		target_compile_definitions(${_target} PUBLIC EDO_RHI_UT_VK=1)

		target_link_libraries(${_target}
			PRIVATE Vulkan::Vulkan Vulkan::dxc_lib
		)
	elseif("${_gfx}" STREQUAL "GL")
		target_compile_definitions(${_target} PUBLIC EDO_RHI_UT_GL=1)
	elseif("${_gfx}" STREQUAL "CPU")
		target_compile_definitions(${_target} PUBLIC EDO_RHI_UT_CPU=1)
	endif()


	# Link WIN API
	if("${_win}" STREQUAL "SDL3")
		target_link_libraries(${_target} PUBLIC SDL3::SDL3)
		target_compile_definitions(${_target} PRIVATE EDO_RHI_UT_SDL3=1)
	elseif("${_win}" STREQUAL "GLFW")
		target_link_libraries(${_target} PUBLIC glfw)
		target_compile_definitions(${_target} PRIVATE EDO_RHI_UT_GLFW=1)
	elseif("${_win}" STREQUAL "SFML")
		target_link_libraries(${_target} PUBLIC SFML::Window)
		target_compile_definitions(${_target} PRIVATE EDO_RHI_UT_SFML=1)
	endif()

	EDO_CopyTestsResources(${_target})
	gtest_discover_tests(${_target})

endfunction()

foreach(GFX ${EDO_TEST_RHI_LIST})
	foreach(WIN ${EDO_TEST_WIN_LIST})
		EDO_CreateRHI_UT(${GFX} ${WIN})
	endforeach()
endforeach()
