// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_RHI_UT_TEST_ID 1

#include "RenderTest.hpp"

namespace edo::UT::RHI
{
	class HelloTriangleTest : public RenderTest
	{
		rhi::Shader vertexSH;
		rhi::Shader pixelSH;

	public:
		void Init() override final
		{
			vertexSH = rhi::Shader::CompileFromSource(device, { L"Resources/Shaders/Passes/HelloTriangle.hlsl", L"mainVS", L"vs_6_5" });
			pixelSH = rhi::Shader::CompileFromSource(device, { L"Resources/Shaders/Passes/HelloTriangle.hlsl", L"mainPS", L"ps_6_5" });
		}

		void Render(rhi::CommandList& _cmd) override final
		{
			(void)_cmd;
		}

		void Shutdown() override final
		{
			pixelSH.Destroy(device);
			vertexSH.Destroy(device);
		}
	};

	EDO_RENDER_TEST(HelloTriangleTest)
}
