// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#pragma once

#ifndef EDO_RHI_RENDER_TEST_GUARD
#define EDO_RHI_RENDER_TEST_GUARD

#include "RendererTest.hpp"

namespace edo::UT::RHI
{
	class RenderTest
	{
	public:
		virtual void Init() = 0;
		virtual void Render(rhi::CommandList& _cmd) = 0;
		virtual void Shutdown() = 0;

		void LoopRender();
	};
}

/**
* Select only one RenderTest to be compiled and run for easier local development.
*/
#ifndef EDO_RHI_UT_SELECT_TEST
	#define EDO_RHI_UT_SELECT_TEST -1
#endif

#define EDO_RHI_UT_RT_CONCAT_I(_id, _class, _gfx, _win) t##_id##_##_class##_##_gfx##_##_win
#define EDO_RHI_UT_RT_CONCAT(_id, _class, _gfx, _win) EDO_RHI_UT_RT_CONCAT_I(_id, _class, _gfx, _win)
#define EDO_RHI_RTS_NAME(_class) EDO_RHI_UT_RT_CONCAT(EDO_RHI_UT_TEST_ID, _class, EDO_RHI_UT_GFX_NAME, EDO_RHI_UT_WINDOW_NAME)


#define EDO_RENDER_TEST(_class)\
	_class rtest;\
	TEST(EDO_RHI_RTS_NAME(_class), Init) { rtest.Init(); }\
	TEST(EDO_RHI_RTS_NAME(_class), Render) { rtest.LoopRender(); }\
	TEST(EDO_RHI_RTS_NAME(_class), Shutdown) { rtest.Shutdown(); }\


#if defined(EDO_RHI_UT_SELECT_TEST) && EDO_RHI_UT_SELECT_TEST != -1 && EDO_RHI_UT_SELECT_TEST != EDO_RHI_UT_TEST_ID
	#undef EDO_RENDER_TEST
	#define EDO_RENDER_TEST(_class)
#endif

#endif // EDO_RHI_RENDER_TEST_GUARD
