// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_RHI_UT_TEST_ID 2

#include "RenderTest.hpp"

namespace edo::UT::RHI
{
	class HelloCubeTest : public RenderTest
	{
	public:
		void Init() override final
		{
		}

		void Render(rhi::CommandList& _cmd) override final
		{
			(void)_cmd;
		}

		void Shutdown() override final
		{
		}
	};

	EDO_RENDER_TEST(HelloCubeTest)
}
