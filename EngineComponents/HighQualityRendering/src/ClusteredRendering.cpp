#pragma once

#include "AnimationComponents.hpp"
#include "AnimationRendering.hpp"
#include "CameraComponent.hpp"
#include "ClusteredRendering.hpp"
#include "WorldRender.hpp"
#include <numeric>
#include <ranges>
#include <bit>
#include <print>

#include "../include/RenderSystemInterface.hpp"
#include "directx/d3d12.h"

namespace FlexKit
{   /************************************************************************************************/
	using namespace std::views;


	LoadPipelineStateRes ClusteredRender::CreateGBufferPassPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
	            AddVertexShader("Forward_VS",		R"(assets\shaders\forward\GBuffer.hlsl)", { .hlsl2021 = true, .enableDebug = true }).
	            AddPixelShader("GBufferFill_PS",	R"(assets\shaders\forward\GBuffer.hlsl)").
			    AddInputTopology(ETopology::EIT_TRIANGLE).
                AddInputLayout({ .inputs =
					{	{ "POSITION",	0, DeviceFormat::R32G32B32_FLOAT, 0, 0,	EInputClassification::PerVertex, 0 },
                        { "NORMAL",		0, DeviceFormat::R32G32B32_FLOAT, 1, 0,	EInputClassification::PerVertex, 0 },
			            { "TANGENT",	0, DeviceFormat::R32G32B32_FLOAT, 2, 0,	EInputClassification::PerVertex, 0 },
			            { "TEXCOORD",	0, DeviceFormat::R32G32_FLOAT,	  3, 0,	EInputClassification::PerVertex, 0 } },
                    .count = 4 }).
                AddDepthStencilState({
                    .depthEnable	= true,
					.depthFunc		= EComparison::LESS
                }).
			    AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
		    	AddRasterizerState({ .CullMode = ECullMode::BACK }).
	            AddRenderTargetState({
			        .targetCount	= 3,
				    .targetFormats	= {
						DeviceFormat::R8G8B8A8_UNORM,
						DeviceFormat::R8G8B8A8_UNORM,
						DeviceFormat::R16G16_FLOAT,
			    }}).
	            AddBlendState({
						.renderTarget = {
						    { .blendEnable = false }
						}
					}).
			    SetDebugName("GBufferPassPSO").
	            Build(renderSystem, allocator);
	}

	LoadPipelineStateRes ClusteredRender::CreateGBufferWireframePassPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddVertexShader("Forward_VS", R"(assets\shaders\forward\GBuffer.hlsl)", { .hlsl2021 = true, .enableDebug = true }).
			AddPixelShader("GBufferFill_PS", R"(assets\shaders\forward\GBuffer.hlsl)").
			AddInputTopology(ETopology::EIT_TRIANGLE).
			AddInputLayout({ .inputs =
				{	{ "POSITION",	0, DeviceFormat::R32G32B32_FLOAT, 0, 0,	EInputClassification::PerVertex, 0 },
					{ "NORMAL",		0, DeviceFormat::R32G32B32_FLOAT, 1, 0,	EInputClassification::PerVertex, 0 },
					{ "TANGENT",	0, DeviceFormat::R32G32B32_FLOAT, 2, 0,	EInputClassification::PerVertex, 0 },
					{ "TEXCOORD",	0, DeviceFormat::R32G32_FLOAT,	  3, 0,	EInputClassification::PerVertex, 0 } },
				.count = 4 }).
			AddDepthStencilState({
				.depthEnable	= true,
				.depthFunc		= EComparison::LESS
				}).
			AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
			AddRasterizerState({ .fill = EFillMode::WIREFRAME, .CullMode = ECullMode::NONE, }).
			AddRenderTargetState({
				.targetCount	= 3,
				.targetFormats	= {
					DeviceFormat::R8G8B8A8_UNORM,
					DeviceFormat::R8G8B8A8_UNORM,
					DeviceFormat::R16G16_FLOAT,
			} }).
			AddBlendState({
					.renderTarget = {
						{ .blendEnable = false }
					}
				}).
			SetDebugName("GBufferPassPSO").
			Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateGBufferSkinnedPassPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		auto DrawRectVShader = RS.LoadShader("ForwardSkinned_VS",    "vs_6_0",	"assets\\shaders\\forwardRender.hlsl");
		auto DrawRectPShader = RS.LoadShader("GBufferFill_PS",       "ps_6_0",	"assets\\shaders\\forwardRender.hlsl");


		/*
		typedef struct D3D12_INPUT_ELEMENT_DESC
		{
		LPCSTR SemanticName;
		UINT SemanticIndex;
		DXGI_FORMAT Format;
		UINT InputSlot;
		UINT AlignedByteOffset;
		D3D12_INPUT_CLASSIFICATION InputSlotClass;
		UINT InstanceDataStepRate;
		} 	D3D12_INPUT_ELEMENT_DESC;
		*/

		D3D12_INPUT_ELEMENT_DESC InputElements[] = {
			{ "POSITION",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "NORMAL",		0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 1, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "TANGENT",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 2, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32_FLOAT,	 3, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },

			{ "BLENDWEIGHT",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT,	4, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "BLENDINDICES",	0, DXGI_FORMAT::DXGI_FORMAT_R16G16B16A16_UINT,	5, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },

			{ "BLENDPOS",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT,	6, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "BLENDNORM",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT,	7, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "BLENDTAN",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT,	8, 0, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		};


		D3D12_RASTERIZER_DESC		Rast_Desc	= CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		D3D12_DEPTH_STENCIL_DESC	Depth_Desc	= CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		Depth_Desc.DepthFunc	= D3D12_COMPARISON_FUNC::D3D12_COMPARISON_FUNC_LESS;
		Depth_Desc.DepthEnable	= true;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC	PSO_Desc = {}; {
			PSO_Desc.pRootSignature			= RS.Library(ROOTLIBRARYSIG::RS6CBVs4SRVs)->GetAPIObject();
			PSO_Desc.VS						= Shader2ByteCode(DrawRectVShader);
			PSO_Desc.PS						= Shader2ByteCode(DrawRectPShader);
			PSO_Desc.RasterizerState		= Rast_Desc;
			PSO_Desc.BlendState				= CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			PSO_Desc.SampleMask				= UINT_MAX;
			PSO_Desc.PrimitiveTopologyType	= D3D12_PRIMITIVE_TOPOLOGY_TYPE::D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			PSO_Desc.NumRenderTargets		= 3;
			PSO_Desc.RTVFormats[0]			= DXGI_FORMAT_R8G8B8A8_UNORM; // Albedo
			PSO_Desc.RTVFormats[1]			= DXGI_FORMAT_R8G8B8A8_UNORM; // Specular
			PSO_Desc.RTVFormats[2]			= DXGI_FORMAT_R16G16_FLOAT; // Normal
			PSO_Desc.SampleDesc.Count		= 1;
			PSO_Desc.SampleDesc.Quality		= 0;
			PSO_Desc.DSVFormat				= DXGI_FORMAT_D32_FLOAT;
			PSO_Desc.InputLayout			= { InputElements, sizeof(InputElements)/sizeof(*InputElements) };
			PSO_Desc.DepthStencilState		= Depth_Desc;
			PSO_Desc.BlendState.RenderTarget[0].BlendEnable = false;
		}

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateGraphicsPipelineState(&PSO_Desc, IID_PPV_ARGS(&PSO));
		if (FAILED(HR))
			return {};

		SETDEBUGNAME(PSO, "GBufferSkinnedPassPSO");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RS6CBVs4SRVs) };
#endif

		return PipelineBuilder{ renderSystem, allocator }.
	            AddVertexShader("ForwardSkinned_VS",	R"(assets\shaders\forward\GBuffer.hlsl)").
	            AddPixelShader("GBufferFill_PS",		R"(assets\shaders\forward\GBuffer.hlsl)").
			    AddInputTopology(ETopology::EIT_TRIANGLE).
                AddInputLayout({ .inputs =
					{	{ "POSITION",		0, DeviceFormat::R32G32B32_FLOAT,	0, 0, EInputClassification::PerVertex, 0 },
                        { "NORMAL",			0, DeviceFormat::R32G32B32_FLOAT,	1, 0, EInputClassification::PerVertex, 0 },
			            { "TANGENT",		0, DeviceFormat::R32G32B32_FLOAT,	2, 0, EInputClassification::PerVertex, 0 },
			            { "TEXCOORD",		0, DeviceFormat::R32G32_FLOAT,		3, 0, EInputClassification::PerVertex, 0 },

                        { "BLENDWEIGHT",	0, DeviceFormat::R32G32B32_FLOAT,	4, 0, EInputClassification::PerVertex, 0 },
			            { "BLENDINDICES",	0, DeviceFormat::R16G16B16A16_UINT,	5, 0, EInputClassification::PerVertex, 0 },

			            { "BLENDPOS",		0, DeviceFormat::R32G32B32_FLOAT,	6, 0, EInputClassification::PerVertex, 0 },
			            { "BLENDNORM",		0, DeviceFormat::R32G32B32_FLOAT,	7, 0, EInputClassification::PerVertex, 0 },
			            { "BLENDTAN",		0, DeviceFormat::R32G32B32_FLOAT,	8, 0, EInputClassification::PerVertex, 0 },
					},
                    .count = 9 }).
                AddDepthStencilState({
                    .depthEnable	= true,
					.depthFunc		= EComparison::LESS
                }).
			    AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
	            AddRenderTargetState({
			        .targetCount	= 3,
				    .targetFormats	= {
						DeviceFormat::R8G8B8A8_UNORM,
						DeviceFormat::R8G8B8A8_UNORM,
						DeviceFormat::R16G16_FLOAT }}).
	            AddBlendState({
						.renderTarget = {
						    {	.blendEnable = false	}
						}
			    }).
			    SetDebugName("GBufferSkinnedPassPSO").
	            Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateDeferredShadingPassPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		auto VShader = RS.LoadShader("ShadingPass_VS",     "vs_6_0",	"assets\\shaders\\ClusteredShading\\deferredRender.hlsl");
		auto PShader = RS.LoadShader("DeferredShade_PS",   "ps_6_0",	"assets\\shaders\\ClusteredShading\\deferredRender.hlsl");

		D3D12_INPUT_ELEMENT_DESC InputElements[] = {
			{ "POSITION",	0, DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,	D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		};

		D3D12_RASTERIZER_DESC		Rast_Desc	= CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		D3D12_DEPTH_STENCIL_DESC	Depth_Desc	= CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		Depth_Desc.DepthFunc					= D3D12_COMPARISON_FUNC::D3D12_COMPARISON_FUNC_LESS;
		Depth_Desc.DepthEnable					= false;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC	PSO_Desc = {}; {
			PSO_Desc.pRootSignature			= *rootSignature;
			PSO_Desc.VS						= Shader2ByteCode(VShader);
			PSO_Desc.PS						= Shader2ByteCode(PShader);
			PSO_Desc.RasterizerState		= Rast_Desc;
			PSO_Desc.BlendState				= CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			PSO_Desc.SampleMask				= UINT_MAX;
			PSO_Desc.PrimitiveTopologyType	= D3D12_PRIMITIVE_TOPOLOGY_TYPE::D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			PSO_Desc.NumRenderTargets		= 1;
			PSO_Desc.RTVFormats[0]			= DXGI_FORMAT_R16G16B16A16_FLOAT; // swapChain
			PSO_Desc.SampleDesc.Count		= 1;
			PSO_Desc.SampleDesc.Quality		= 0;
			PSO_Desc.DSVFormat				= DXGI_FORMAT_D32_FLOAT;
			PSO_Desc.InputLayout			= { InputElements, sizeof(InputElements) / sizeof(*InputElements) };
			PSO_Desc.DepthStencilState		= Depth_Desc;

			PSO_Desc.BlendState.RenderTarget[0].BlendEnable = true;
			PSO_Desc.BlendState.RenderTarget[0].BlendOp		= D3D12_BLEND_OP::D3D12_BLEND_OP_ADD;

			PSO_Desc.BlendState.RenderTarget[0].DestBlend	= D3D12_BLEND::D3D12_BLEND_ONE;
			PSO_Desc.BlendState.RenderTarget[0].SrcBlend	= D3D12_BLEND::D3D12_BLEND_ONE;

			PSO_Desc.BlendState.RenderTarget[0].SrcBlendAlpha	= D3D12_BLEND::D3D12_BLEND_ONE;
			PSO_Desc.BlendState.RenderTarget[0].DestBlendAlpha	= D3D12_BLEND::D3D12_BLEND_ONE;
		}

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateGraphicsPipelineState(&PSO_Desc, IID_PPV_ARGS(&PSO));
		FK_ASSERT(SUCCEEDED(HR));

		SETDEBUGNAME(PSO, "DeferredShadingPSO");

		return { PSO, rootSignature };
#endif
	    return PipelineBuilder{ renderSystem, allocator }.
                AddRootSignature(rootSignature).
	            AddVertexShader("ShadingPass_VS", "assets\\shaders\\ClusteredShading\\deferredRender.hlsl").
	            AddPixelShader("DeferredShade_PS", "assets\\shaders\\ClusteredShading\\deferredRender.hlsl").
                AddInputTopology(ETopology::EIT_TRIANGLE).
                AddInputLayout({ .inputs =
					{	{ "POSITION",	0, DeviceFormat::R32G32B32_FLOAT, 0, 0,	EInputClassification::PerVertex, 0 },
					},
                    .count = 1 }).
                AddDepthStencilState({
                    .depthEnable = false,
                }).
	            AddRenderTargetState({
			        .targetCount = 1,
				    .targetFormats = {
				    DeviceFormat::R16G16B16A16_FLOAT}}).
	            AddBlendState({
						.renderTarget = {
						    {
						        .blendEnable = true,
								.srcBlend = EBlend::ONE,
								.dstBlend = EBlend::ONE,
								.blendOp = EBlendOP::ADD,

								.srcBlendAlpha = EBlend::ONE,
								.dstBlendAlpha = EBlend::ONE
						    }
						}
			    }).
			    SetDebugName("DeferredShadingPSO").
	            Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateDeferredShadingPassComputePSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			    AddComputeShader("ClusteredShading", "assets\\shaders\\ClusteredShading\\ClusteredShading.hlsl").
		        SetDebugName("DeferredShadingComputePSO").
			    Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateClearClusterCountersPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			    AddComputeShader("ClearCounters", "assets\\shaders\\ClusteredShading\\ClusteredShading.hlsl").
		        SetDebugName("ClearClusteredCounters").
			    Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateLight_DEBUGARGSVIS_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		auto VShader = RS.LoadShader("VMain", "vs_6_0", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");
		auto PShader = RS.LoadShader("PMain", "ps_6_1", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");
		auto GShader = RS.LoadShader("GMain3", "gs_6_0", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");

		D3D12_RASTERIZER_DESC		Rast_Desc	= CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		D3D12_DEPTH_STENCIL_DESC	Depth_Desc	= CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);

		Depth_Desc.DepthFunc = D3D12_COMPARISON_FUNC::D3D12_COMPARISON_FUNC_EQUAL;
		Depth_Desc.DepthEnable = false;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC	PSO_Desc = {}; {
			PSO_Desc.pRootSignature			= RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject();
			PSO_Desc.VS						= Shader2ByteCode(VShader);
			PSO_Desc.PS						= Shader2ByteCode(PShader);
			PSO_Desc.GS						= Shader2ByteCode(GShader);
			PSO_Desc.RasterizerState		= Rast_Desc;
			PSO_Desc.BlendState				= CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			PSO_Desc.SampleMask				= UINT_MAX;
			PSO_Desc.PrimitiveTopologyType	= D3D12_PRIMITIVE_TOPOLOGY_TYPE::D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
			PSO_Desc.NumRenderTargets		= 1;
			PSO_Desc.RTVFormats[0]			= DXGI_FORMAT_R16G16B16A16_FLOAT; // swapChain
			PSO_Desc.SampleDesc.Count		= 1;
			PSO_Desc.SampleDesc.Quality		= 0;
			PSO_Desc.DSVFormat				= DXGI_FORMAT_D32_FLOAT;
			PSO_Desc.InputLayout			= { nullptr, 0 };
			PSO_Desc.DepthStencilState		= Depth_Desc;
		}

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateGraphicsPipelineState(&PSO_Desc, IID_PPV_ARGS(&PSO));
		FK_ASSERT(SUCCEEDED(HR));

		SETDEBUGNAME(PSO, "CreateLightBuffers_DEBUGVIS");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
			    AddVertexShader("VMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			    AddGeometryShader("GMain3", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			    AddPixelShader("PMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
                AddInputTopology(ETopology::EIT_POINT).
			    AddDepthStencilState({
				    .depthEnable = false }).
			    AddRenderTargetState({
			    	.targetCount = 1,
					.targetFormats = {
					DeviceFormat::R16G16B16A16_FLOAT} }).
			    SetDebugName("CreateLightBuffers_DEBUGVIS").
			    Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateLightBVH_PHASE1_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateLightBVH_PHASE1", "cs_6_0", R"(assets\shaders\ClusteredShading\LightBVH.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateLightBVH_PHASE1");

		return { PSO, RS.Library(ROOTLIBRARYSIG::ComputeSignature) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateLightBVH_PHASE1", "assets\\shaders\\ClusteredShading\\LightBVH.hlsl").
				SetDebugName("CreateLightBVH_PHASE1").
				Build(renderSystem, allocator);
	}

	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateLightBVH_PHASE2_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateLightBVH_PHASE2", "cs_6_0", R"(assets\shaders\ClusteredShading\LightBVH.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateLightBVH_PHASE2");

		return { PSO, RS.Library(ROOTLIBRARYSIG::ComputeSignature) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
			    AddComputeShader("CreateLightBVH_PHASE1", R"(assets\shaders\ClusteredShading\LightBVH.hlsl)").
			    SetDebugName("CreateLightBVH_PHASE2").
			    Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateLightBVH_DEBUGVIS_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		auto VShader = RS.LoadShader("VMain", "vs_6_0", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");
		auto PShader = RS.LoadShader("PMain", "ps_6_1", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");
		auto GShader = RS.LoadShader("GMain", "gs_6_0", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");

		D3D12_RASTERIZER_DESC		Rast_Desc	= CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		D3D12_DEPTH_STENCIL_DESC	Depth_Desc	= CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);

		Depth_Desc.DepthFunc	= D3D12_COMPARISON_FUNC::D3D12_COMPARISON_FUNC_EQUAL;
		Depth_Desc.DepthEnable	= false;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC	PSO_Desc = {}; {
			PSO_Desc.pRootSignature			= RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject();
			PSO_Desc.VS						= Shader2ByteCode(VShader);
			PSO_Desc.PS						= Shader2ByteCode(PShader);
			PSO_Desc.GS						= Shader2ByteCode(GShader);
			PSO_Desc.RasterizerState		= Rast_Desc;
			PSO_Desc.BlendState				= CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			PSO_Desc.SampleMask				= UINT_MAX;
			PSO_Desc.PrimitiveTopologyType	= D3D12_PRIMITIVE_TOPOLOGY_TYPE::D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
			PSO_Desc.NumRenderTargets		= 1;
			PSO_Desc.RTVFormats[0]			= DXGI_FORMAT_R16G16B16A16_FLOAT; // swapChain
			PSO_Desc.SampleDesc.Count		= 1;
			PSO_Desc.SampleDesc.Quality		= 0;
			PSO_Desc.DSVFormat				= DXGI_FORMAT_D32_FLOAT;
			PSO_Desc.InputLayout			= { nullptr, 0 };
			PSO_Desc.DepthStencilState		= Depth_Desc;
		}

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateGraphicsPipelineState(&PSO_Desc, IID_PPV_ARGS(&PSO));
		FK_ASSERT(SUCCEEDED(HR));

		SETDEBUGNAME(PSO, "CreateLightBVH_DEBUGVIS");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
			AddVertexShader("VMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			AddGeometryShader("GMain3", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			AddPixelShader("PMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			AddInputTopology(ETopology::EIT_POINT).
			AddDepthStencilState({
				    .depthEnable = false,
				}).
	        AddRenderTargetState({
					.targetCount = 1,
					.targetFormats = {
					DeviceFormat::R16G16B16A16_FLOAT} }).
					SetDebugName("CreateLightBVH_DEBUGVIS").
            AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
			Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateCluster_DEBUGARGSVIS_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateArguments", "cs_6_0", R"(assets\shaders\ClusteredShading\ClusterArgsDebugVis.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateClusterArguments");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateArguments", R"(assets\shaders\ClusteredShading\ClusterArgsDebugVis.hlsl)").
				SetDebugName("CreateClusterArguments").
				Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateLightListArgs_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateLightListArguents", "cs_6_0", R"(assets\shaders\ClusteredShading\LightListArguementIndirect.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateLightListArgs");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateLightListArguents", R"(assets\shaders\ClusteredShading\LightListArguementIndirect.hlsl)").
				SetDebugName("CreateLightListArgs").
				Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateClusterLightListsPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateClustersLightLists", "cs_6_0", R"(assets\shaders\ClusteredShading\lightListConstruction.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateLightLists");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateClustersLightLists", R"(assets\shaders\ClusteredShading\lightListConstruction.hlsl)").
				SetDebugName("CreateLightLists").
				Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateResolutionMatch_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("ResolutionMatch", "cs_6_0", R"(assets\shaders\ResolutionMatch.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "ResolutionMatch_UNUSED");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateClustersLightLists", R"(assets\shaders\ClusteredShading\lightListConstruction.hlsl)").
				SetDebugName("CreateLightLists").
				Build(renderSystem, allocator);
	}

	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateClearResolutionMatch_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("Clear", "cs_6_0", R"(assets\shaders\ResolutionMatch.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "ResolutionMatchClear_UNUSED");

		return { PSO, RS.Library(ROOTLIBRARYSIG::ComputeSignature) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("Clear", R"(assets\shaders\ResolutionMatch.hlsl)").
				SetDebugName("ResolutionMatchClear_UNUSED").
				Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateClustersPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateClusters", "cs_6_0", R"(assets\shaders\ClusteredShading\ClusteredRendering.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateClusters");

		return { PSO, RS.Library(ROOTLIBRARYSIG::ComputeSignature) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateClusters", R"(assets\shaders\ClusteredShading\ClusteredRendering.hlsl)").
				SetDebugName("CreateClusters").
				Build(renderSystem, allocator);
	}

	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateCluster_DEBUGVIS_PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		auto VShader = RS.LoadShader("VMain", "vs_6_0", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");
		auto PShader = RS.LoadShader("PMain", "ps_6_1", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");
		auto GShader = RS.LoadShader("GMain2", "gs_6_0", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl");

		D3D12_RASTERIZER_DESC		Rast_Desc	= CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		D3D12_DEPTH_STENCIL_DESC	Depth_Desc	= CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);

		Depth_Desc.DepthFunc	= D3D12_COMPARISON_FUNC::D3D12_COMPARISON_FUNC_EQUAL;
		Depth_Desc.DepthEnable	= false;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC	PSO_Desc = {}; {
			PSO_Desc.pRootSignature			= RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject();
			PSO_Desc.VS						= Shader2ByteCode(VShader);
			PSO_Desc.PS						= Shader2ByteCode(PShader);
			PSO_Desc.GS						= Shader2ByteCode(GShader);
			PSO_Desc.RasterizerState		= Rast_Desc;
			PSO_Desc.BlendState				= CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			PSO_Desc.SampleMask				= UINT_MAX;
			PSO_Desc.PrimitiveTopologyType	= D3D12_PRIMITIVE_TOPOLOGY_TYPE::D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
			PSO_Desc.NumRenderTargets		= 1;
			PSO_Desc.RTVFormats[0]			= DXGI_FORMAT_R16G16B16A16_FLOAT; // swapChain
			PSO_Desc.SampleDesc.Count		= 1;
			PSO_Desc.SampleDesc.Quality		= 0;
			PSO_Desc.DSVFormat				= DXGI_FORMAT_D32_FLOAT;
			PSO_Desc.InputLayout			= { nullptr, 0 };
			PSO_Desc.DepthStencilState		= Depth_Desc;
		}

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateGraphicsPipelineState(&PSO_Desc, IID_PPV_ARGS(&PSO));
		FK_ASSERT(SUCCEEDED(HR));

		SETDEBUGNAME(PSO, "CreateClusters");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
			    AddVertexShader("VMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			    AddGeometryShader("GMain2", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			    AddPixelShader("PMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			    AddInputTopology(ETopology::EIT_POINT).
			    AddDepthStencilState({
					    .depthEnable = false,
				    }).
				    AddRenderTargetState({
					    .targetCount = 1,
					    .targetFormats = {
					        DeviceFormat::R16G16B16A16_FLOAT} }).
	            SetDebugName("CreateClusters").
			    AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
			    Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateBVHDEBUG(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		auto VShader = RS.LoadShader("VMain", "vs_6_0", "assets\\shaders\\ClusteredShading\\DebugVISBVH.hlsl");
		auto GShader = RS.LoadShader("GMain", "gs_6_0", "assets\\shaders\\ClusteredShading\\DebugVISBVH.hlsl");
		auto PShader = RS.LoadShader("PMain", "ps_6_0", "assets\\shaders\\ClusteredShading\\DebugVISBVH.hlsl");

		D3D12_INPUT_ELEMENT_DESC InputElements[] = {
			{ "MIN", 0,     DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,	 D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "MAX", 0,     DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0,   DXGI_FORMAT::DXGI_FORMAT_R32G32B32_FLOAT, 0, 32, D3D12_INPUT_CLASSIFICATION::D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		};

		D3D12_RASTERIZER_DESC		Rast_Desc = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		D3D12_DEPTH_STENCIL_DESC	Depth_Desc = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		Depth_Desc.DepthFunc = D3D12_COMPARISON_FUNC::D3D12_COMPARISON_FUNC_EQUAL;
		Depth_Desc.DepthEnable = false;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC	PSO_Desc = {}; {
			PSO_Desc.pRootSignature = RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject();
			PSO_Desc.VS = Shader2ByteCode(VShader);
			PSO_Desc.PS = Shader2ByteCode(PShader);
			PSO_Desc.GS = Shader2ByteCode(GShader);
			PSO_Desc.RasterizerState = Rast_Desc;
			PSO_Desc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			PSO_Desc.SampleMask = UINT_MAX;
			PSO_Desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE::D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
			PSO_Desc.NumRenderTargets = 1;
			PSO_Desc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT; // swapChain
			PSO_Desc.SampleDesc.Count = 1;
			PSO_Desc.SampleDesc.Quality = 0;
			PSO_Desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
			PSO_Desc.InputLayout = { InputElements, sizeof(InputElements) / sizeof(*InputElements) };
			PSO_Desc.DepthStencilState = Depth_Desc;
		}

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateGraphicsPipelineState(&PSO_Desc, IID_PPV_ARGS(&PSO));
		FK_ASSERT(SUCCEEDED(HR));

		SETDEBUGNAME(PSO, "CreateBVH_DEBUGVIS");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
			AddVertexShader("VMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			AddGeometryShader("GMain2", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			AddPixelShader("PMain", "assets\\shaders\\ClusteredShading\\lightBVH_DEBUGVIS.hlsl").
			AddInputTopology(ETopology::EIT_POINT).
			AddDepthStencilState({
					.depthEnable = false,
				}).
				AddRenderTargetState({
						.targetCount = 1,
						.targetFormats = {
							DeviceFormat::R16G16B16A16_FLOAT} }).
							SetDebugName("CreateClusters").
			AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
			Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateGBufferDEBUG(IRenderSystem& RS, iAllocator& allocator)
	{
		return PipelineBuilder{ RS, allocator }.
			    AddVertexShader("FullscreenQuad",	R"(assets\shaders\FullscreenQuad.hlsl)").
			    AddPixelShader(	"GBufferDebug",		R"(assets\shaders\ClusteredShading\GBufferDebugVis.hlsl)").
			    AddInputTopology(ETopology::EIT_TRIANGLE).
			    AddDepthStencilState({
					    .depthEnable = false,
				    }).
			    AddRenderTargetState({
					    .targetCount	= 1,
					    .targetFormats	= {
						    DeviceFormat::R16G16B16A16_FLOAT} }).
	            SetDebugName("GBufferDebug").
			    Build(RS, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateClusterBufferPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("CreateClusterBuffer", "cs_6_0", R"(assets\shaders\ClusteredShading\ClusterBuffer.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::ComputeSignature)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateClusterBuffer");

		return { PSO, RS.Library(ROOTLIBRARYSIG::ComputeSignature) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("CreateClusterBuffer", R"(assets\shaders\ClusteredShading\ClusterBuffer.hlsl)").
				SetDebugName("CreateClusterBuffer").
				Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateComputeTiledDeferredPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
#if 0
		auto& RS = static_cast<RenderSystem&>(irs);

		Shader computeShader = RS.LoadShader("csmain", "cs_6_0", R"(assets\shaders\ClusteredShading\computedeferredtiledshading.hlsl)");

		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
			RS.Library(ROOTLIBRARYSIG::RSDefault)->GetAPIObject(),
			Shader2ByteCode(computeShader)
		};

		ID3D12PipelineState* PSO = nullptr;
		auto HR = RS.pDevice->CreateComputePipelineState(&desc, IID_PPV_ARGS(&PSO));

		FK_ASSERT(SUCCEEDED(HR), "Failed to create PSO");

		SETDEBUGNAME(PSO, "CreateComputeTiledDeferred");

		return { PSO, RS.Library(ROOTLIBRARYSIG::RSDefault) };
#endif
		return PipelineBuilder{ renderSystem, allocator }.
				AddComputeShader("csmain", R"(assets\shaders\ClusteredShading\computedeferredtiledshading.hlsl)").
				SetDebugName("CreateComputeTiledDeferred").
				Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateOcclusionQueryPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
		        AddInputTopology(ETopology::EIT_TRIANGLE).
		        AddVertexShader("VMain", R"(assets\shaders\OcclusionCulling\QueryDepth.hlsl)").
		        AddRasterizerState({
					.fill		= EFillMode::SOLID,
				    .CullMode	= ECullMode::NONE,
			    }).
		        AddDepthStencilState({
				    .depthEnable	= true,
				    .depthWriteMask = EDepthWriteMask::Zero,
					.depthFunc		= EComparison::LESS,
				    .stencilEnable	= false,
			    }).
		        AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
		        SetDebugName("OcclusionQueryPSO").
	            Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateOcclusionQueryInstancedPSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
        return PipelineBuilder{ renderSystem, allocator }.
		        AddInputTopology(ETopology::EIT_TRIANGLE).
		        AddInputLayout({
			        .inputs = {
				        InputElement{
					        .name				= "POSITION",
					        .index				= 0,
					        .format				= DeviceFormat::R32G32B32_FLOAT,
					        .slot				= 0,
					        .alignedByteOffset	= 0,
					        .inputSlotClass		= EInputClassification::PerInstance,
					        .instanceStepRate	= 16
				        },
				        InputElement{
					        .name				= "TARGET",
					        .index				= 0,
					        .format				= DeviceFormat::R32_UINT,
					        .slot				= 0,
					        .alignedByteOffset	= 12,
					        .inputSlotClass		= EInputClassification::PerInstance,
					        .instanceStepRate	= 16
				        },
			        },
			        .count = 2, }).
		        AddVertexShader("VMainInstanced",	R"(assets\shaders\OcclusionCulling\QueryDepth.hlsl)").
		        AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
		        AddDepthStencilState({
				    .depthEnable	= true,
				    .depthWriteMask = EDepthWriteMask::Zero,
				    .stencilEnable	= false	}).
		        AddPixelShader("PMain",			R"(assets\shaders\OcclusionCulling\QueryDepth.hlsl)").
	            Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	LoadPipelineStateRes ClusteredRender::CreateOcclusionCullingReducePSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("Reduce", R"(assets\shaders\OcclusionCulling\Reduce.hlsl)", { .hlsl2021 = true, .enableDebug = true }).
			SetDebugName("OcclusionReduceReduce").
			Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	GBuffer::GBuffer(const uint2 WH, IRenderSystem& RS_IN) :
		albedo			{ RS_IN.CreateGPUResource(GPUResourceDesc::RenderTarget(WH, DeviceFormat::R8G8B8A8_UNORM)) },
		MRIA			{ RS_IN.CreateGPUResource(GPUResourceDesc::RenderTarget(WH, DeviceFormat::R8G8B8A8_UNORM)) },
		normal			{ RS_IN.CreateGPUResource(GPUResourceDesc::RenderTarget(WH, DeviceFormat::R16G16_FLOAT)) }
	{
		RS_IN.SetDebugName(albedo,	"Albedo");
		RS_IN.SetDebugName(MRIA,	"MRIA");
		RS_IN.SetDebugName(normal,	"Normal");

		for (auto&& [idx, dSet] : enumerate(descriptors))
		{
			auto descriptorAllocation = RS_IN.CreateDescriptorRange(3);
			if (!descriptorAllocation.has_value())
				throw std::runtime_error{ "Failed to allocate descriptor set!" };

			dSet = descriptorAllocation.value();

			RS_IN.CreateTextureView(albedo, dSet[0], { .idx = (uint8_t)idx });
			RS_IN.CreateTextureView(MRIA,	dSet[1], { .idx = (uint8_t)idx });
			RS_IN.CreateTextureView(normal, dSet[2], { .idx = (uint8_t)idx });
		}
	}


	/************************************************************************************************/


	GBuffer::~GBuffer()
	{
		auto& RS = IRenderSystem::GetInstance();
		RS.ReleaseResource(albedo);
		RS.ReleaseResource(MRIA);
		RS.ReleaseResource(normal);
	}


	/************************************************************************************************/


	void GBuffer::Resize(const uint2 WH)
	{
		auto& RS = IRenderSystem::GetInstance();

		auto previousWH = RS.GetResourceWH(albedo);
		if (WH == previousWH)
			return;

		RS.ReleaseResource(albedo);
		RS.ReleaseResource(MRIA);
		RS.ReleaseResource(normal);

		albedo  = RS.CreateGPUResource(GPUResourceDesc::RenderTarget(WH, DeviceFormat::R8G8B8A8_UNORM));
		MRIA    = RS.CreateGPUResource(GPUResourceDesc::RenderTarget(WH, DeviceFormat::R8G8B8A8_UNORM));
		normal  = RS.CreateGPUResource(GPUResourceDesc::RenderTarget(WH, DeviceFormat::R16G16_FLOAT));

		for (auto&& [idx, dSet] : enumerate(descriptors))
		{
			auto descriptorAllocation = RS.CreateDescriptorRange(3);
			if (!descriptorAllocation.has_value())
				throw std::runtime_error{ "Failed to allocate descriptor set!" };

			dSet = descriptorAllocation.value();

			RS.CreateTextureView(albedo,	dSet[0], { .idx = (uint8_t)idx });
			RS.CreateTextureView(MRIA,		dSet[1], { .idx = (uint8_t)idx });
			RS.CreateTextureView(normal,	dSet[2], { .idx = (uint8_t)idx });
		}

		RS.SetDebugName(albedo,	"Albedo");
		RS.SetDebugName(MRIA,	"MRIA");
		RS.SetDebugName(normal,	"Normal");
	}

	uint32_t GBuffer::GetBufferedIdx() const noexcept
	{
		auto& RS = IRenderSystem::GetInstance();
		return RS.GetBufferedIndex(albedo);
	}

	DescriptorRange	GBuffer::GetView() const noexcept
	{
		auto idx = GetBufferedIdx();
		return descriptors[idx];
	}


	/************************************************************************************************/


	void ClearGBuffer(FrameGraph& frameGraph, GBuffer& gbuffer)
	{
		struct GBufferClear
		{
			FrameResourceHandle albedo;
			FrameResourceHandle MRIA;
			FrameResourceHandle normal;
		};

		auto& clear = frameGraph.AddNode<GBufferClear>(
			GBufferClear{},
			[&](FrameGraphNodeBuilder& builder, GBufferClear& data)
			{
				auto temp = builder.GetRenderSystem().GetDeviceResource(gbuffer.albedo);

				data.albedo  = builder.RenderTarget(gbuffer.albedo);
				data.MRIA    = builder.RenderTarget(gbuffer.MRIA);
				data.normal  = builder.RenderTarget(gbuffer.normal);
			},
			[&gbuffer](GBufferClear& data, ResourceHandler& resources, IDirectContext& ctx, iAllocator&)
			{
				auto temp = resources.renderSystem().GetDeviceResource(gbuffer.albedo);

				ctx.BeginEvent_DEBUG("Clear GBuffer");

				ctx.ClearRenderTarget(gbuffer.albedo);
				ctx.ClearRenderTarget(gbuffer.MRIA);
				ctx.ClearRenderTarget(gbuffer.normal);

				ctx.EndEvent_DEBUG();
			});
	}


	/************************************************************************************************/


	ClusteredRender::ClusteredRender(IRenderSystem& renderSystem, iAllocator& persistent) :
		dispatch				{ renderSystem.CreateIndirectLayout({ { IndirectLayoutEntryType::DispatchCall } },	&persistent) },
		draw					{ renderSystem.CreateIndirectLayout({ { IndirectLayoutEntryType::DrawCall } },		&persistent) }
	{
		renderSystem.RegisterPSOLoader(COMPUTETILEDSHADINGPASS,		CreateComputeTiledDeferredPSO);

		renderSystem.RegisterPSOLoader(CREATECLUSTERS,				CreateClustersPSO);
		renderSystem.RegisterPSOLoader(CREATECLUSTERBUFFER,			CreateClusterBufferPSO);
		renderSystem.RegisterPSOLoader(CREATECLUSTERLIGHTLISTS,		CreateClusterLightListsPSO);
		renderSystem.RegisterPSOLoader(CREATELIGHTBVH_PHASE1,		CreateLightBVH_PHASE1_PSO);
		renderSystem.RegisterPSOLoader(CREATELIGHTBVH_PHASE2,		CreateLightBVH_PHASE2_PSO);
		renderSystem.RegisterPSOLoader(CREATELIGHTLISTARGS_PSO,		CreateLightListArgs_PSO);
		renderSystem.RegisterPSOLoader(CLEARCOUNTERSPSO,			CreateClearClusterCountersPSO);

		renderSystem.RegisterPSOLoader(LIGHTBVH_DEBUGVIS_PSO,		CreateLightBVH_DEBUGVIS_PSO);
		renderSystem.RegisterPSOLoader(CLUSTER_DEBUGVIS_PSO,		CreateCluster_DEBUGVIS_PSO);
		renderSystem.RegisterPSOLoader(CLUSTER_DEBUGARGSVIS_PSO,	CreateCluster_DEBUGARGSVIS_PSO);
		renderSystem.RegisterPSOLoader(CREATELIGHTDEBUGVIS_PSO,		CreateLight_DEBUGARGSVIS_PSO);
		renderSystem.RegisterPSOLoader(RESOLUTIONMATCHSHADOWMAPS,	CreateResolutionMatch_PSO);
		renderSystem.RegisterPSOLoader(CLEARSHADOWRESOLUTIONBUFFER,	CreateClearResolutionMatch_PSO);

		renderSystem.RegisterPSOLoader(GBUFFERPASSSTATIC,			CreateGBufferPassPSO);
		renderSystem.RegisterPSOLoader(GBUFFERPASSSTATICWIREFRAME,	CreateGBufferWireframePassPSO);
		//renderSystem.RegisterPSOLoader(GBUFFERPASSSKINNED,			CreateGBufferSkinnedPassPSO);
		renderSystem.RegisterPSOLoader(SHADINGPASS,					{ this, &ClusteredRender::CreateDeferredShadingPassPSO });
		renderSystem.RegisterPSOLoader(SHADINGPASSCOMPUTE,			CreateDeferredShadingPassComputePSO);

		renderSystem.RegisterPSOLoader(DEBUG_DrawBVH,				CreateBVHDEBUG);
		renderSystem.RegisterPSOLoader(DEBUG_GBuffer,				CreateGBufferDEBUG);

		renderSystem.RegisterPSOLoader(OCCLUSIONQUERYPSO,			CreateOcclusionQueryPSO);
		renderSystem.RegisterPSOLoader(OCCLUSIONINSTANCEDQUERYPSO,	CreateOcclusionQueryInstancedPSO);
		renderSystem.RegisterPSOLoader(OCCLUSIONQUERYREDUCEPSO,		CreateOcclusionCullingReducePSO);


#if 0
		RootSignatureBuilder builder{ renderSystem, persistent };

		DescriptorSetLayout<16> DescriptorHeapSRV1;
		DescriptorHeapSRV1.SetParameterAsSRV(0, 0, -1, 0);
		DescriptorSetLayout<16> DescriptorHeapSRV2;
		DescriptorHeapSRV2.SetParameterAsSRV(0, 0, -1, 1);

		builder.AllowIA = true;
		builder.SetParameterAsCBV(0, 0, 0, PIPELINE::PIPELINE_DEST_PS);
		builder.SetParameterAsCBV(1, 1, 0, PIPELINE::PIPELINE_DEST_PS);
		builder.SetParameterAsCBV(2, 2, 0, PIPELINE::PIPELINE_DEST_PS);
		builder.SetParameterAsCBV(3, 3, 0, PIPELINE::PIPELINE_DEST_PS);
		builder.SetParameterAsDescriptorTable(4, DescriptorHeapSRV1, -1, PIPELINE::PIPELINE_DEST_PS);
		builder.SetParameterAsDescriptorTable(5, DescriptorHeapSRV2, -1, PIPELINE::PIPELINE_DEST_PS);
		rootSignature = builder.Build(renderSystem, persistent);
		FK_ASSERT(rootSignature != nullptr, "Failed to create feedbackPassRootSignature");
		rootSignature->SetDebugName("ClusteredShading");

		markClustersSignature = builder.LoadSignatureFromFile(R"(assets\shaders\MLAB\MLAB_MarkClusters.hlsl)", "rootSig", renderSystem, persistent);
		FK_ASSERT(markClustersSignature != nullptr, "Failed to create feedbackPassRootSignature");
		renderSystem.SetDebugName(*markClustersSignature, "markClustersSignature");
#endif
	}


	/************************************************************************************************/


	FlexKit::TypeErasedCallable<void (FrameGraph&), 64> ClusteredRender::CreateClusterBuffer(IRenderSystem& renderSystem, uint2 WH, CameraHandle camera, PoolAllocatorInterface& UAVPool)
	{
		return
			[&, camera = camera, WH = WH](FrameGraph& frameGraph)
			{
				if (clusterBuffer != InvalidHandle)
					UAVPool.Release(clusterBuffer, false, false);

				struct GPUCluster { float4 min, max; };

				const uint2 XY		{ (Vect2{ WH } / 32.0f).Ceil() };
				const uint2 dim		{ (Vect2{ XY } / 32.0f).Ceil() };
				const uint bufferSize	= XY.Product() * sizeof(GPUCluster) * 24;

				auto [resource, overlap] = UAVPool.Acquire(GPUResourceDesc::UAVResource(bufferSize), false);

				clusterBuffer = resource;

				renderSystem.SetDebugName(resource, "ClusterBuffer");

				struct _CreateClusterBuffer_Desc
				{
					FrameResourceHandle clusterBuffer;
				};

				frameGraph.AddNode<_CreateClusterBuffer_Desc>(
					_CreateClusterBuffer_Desc{},
					[&](FrameGraphNodeBuilder& builder, _CreateClusterBuffer_Desc& data)
					{
						data.clusterBuffer = builder.UnorderedAccess(resource);
					},
					[=](_CreateClusterBuffer_Desc& data, ResourceHandler& resources, IDirectContext& ctx, iAllocator& tempAllocator)
					{
						ProfileFunction();

						ctx.BeginEvent_DEBUG("Create Cluster");

						auto  cameraValues    = GetCameraConstants(camera);

						struct
						{
							float4x4_GPU	iproj;
							float4x4		pad;
							uint2			WH;
							uint2			Dim;
							uint			rowPitch;
							uint			slicePitch;
						} constantValues = {
							.iproj		= Inverse(cameraValues.Proj),
							.WH			= WH,
							.Dim		= XY,
							.rowPitch	= XY[0],
							.slicePitch	= XY.Product(),
						};

						auto constantBuffer		= resources.ReserveCB(AlignedSize(sizeof(cameraValues)) + AlignedSize(sizeof(constantValues)));
						auto passConstants		= FlexKit::ConstantBufferDataSet{ constantValues, constantBuffer };
						auto cameraConstants	= FlexKit::ConstantBufferDataSet{ cameraValues, constantBuffer };

						static const auto clusterState		= resources.GetPipelineState(CREATECLUSTERBUFFER, tempAllocator);
						static const auto clusterInterface	= clusterState->GetInterface();
						static const auto clusterDSLayout   = clusterInterface->GetDescriptorSetLayout(0);

						DescriptorSet heap;
						heap.Init2(ctx, clusterDSLayout, 10, tempAllocator);
						heap.SetUAVStructured(ctx, 0, resources.UAV(data.clusterBuffer, ctx), sizeof(GPUCluster));
						heap.SetCBV(ctx, 8, passConstants);
						heap.NullFill(ctx, 10);


						ctx.AddAliasingBarrier(overlap, resource);
						ctx.SetComputeDescriptorSet(0, heap);
						ctx.DiscardResource(resources.GetResource(data.clusterBuffer));
						ctx.Dispatch(clusterState, { dim, 24 });

						ctx.EndEvent_DEBUG();
					});
			};
	}


	/************************************************************************************************/


	void ClusteredRender::MarkClusters_Pass(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								CameraHandle					camera,
								ResourceHandle					renderTarget,
								GatherPassesTask&				passes,
								iAllocator*						allocator)
	{
		auto getStaticPass		= [&passTable = passes.GetData()] { return passTable.GetPass(GBufferStaticPassID); };
		
		
		PassDescription<MarkClustersPass, const BrushEntry> staticPass =
		{
			.sharedData = {
				.camera				= camera,
			},
			.getPVS = getStaticPass,
		};

		auto setup	= 
			[&](FrameGraphNodeBuilder& builder, MarkClustersPass& data)
			{
				const uint2 WH = (builder.GetRenderSystem().GetResourceWH(renderTarget) / 32) + 1;

				data.clustersObject = builder.AcquireVirtualResource(
					GPUResourceDesc::UAVTexture(WH, DeviceFormat::R32_UINT), 
					DeviceAccessState::DASUAV, VirtualResourceScope::Frame);
			};

		auto draw	=
			[](const auto begin, const auto end, std::span<const BrushEntry> drawList, MarkClustersPass& data, FrameResources& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				//auto markClusters1 = resources.GetPipelineState(0); // Static meshes
				//auto rootSignature = resources.GetPipelineStateRootSig(0);
				
				ctx.SetRenderTargets({}, false);

				//auto& brushConstantBuffer	= data.entityConstants.GetConstantBuffer();
				//auto brushConstants			= CreateCBIterator<Brush::VConstantsLayout>(brushConstantBuffer);

				for(const auto& draw : std::span<const BrushEntry>{ begin, end })
				{
					for(auto&& [idx, mesh] : enumerate(draw.brush->meshes))
					{
						const auto triMesh 	= GetMeshResource(mesh);
						auto lodLevel 		= triMesh->lods[(size_t)idx];
						//ctx.SetGraphicsConstantBufferView(0, brushConstants[draw.submissionID]);
					}
				}
			};

		frameGraph.AddPass(staticPass, setup, draw);
	}


	/************************************************************************************************/

	
	struct alignas(16) BVH_Node
	{
		float4 MinPoint;
		float4 MaxPoint;

		uint32_t Offset;
		uint32_t Count; // max child count is 16
		uint32_t Leaf;
		uint32_t Padding;
	};

	constexpr size_t sizeofBVH_Node		= sizeof(BVH_Node);
	constexpr size_t BVH_ELEMENT_COUNT	= 32;

	LightBufferUpdate& ClusteredRender::UpdateLightBuffers(
		UpdateDispatcher&					dispatcher,
		FrameGraph&							frameGraph,
		const CameraHandle					camera,
		const Scene&						scene,
		const GatherVisibleLightsTask&		visibleLightsTask,
		ResourceHandle						depthBuffer,
		iAllocator*							tempMemory,
		bool								releaseTemporaries)
	{
		PassDrivenResourceAllocation allocationDesc
		{
			.getPass				= [&]() -> std::span<const LightHandle>
			{
				return visibleLightsTask.GetData().lights;
			},
			.initializeResources	= [](std::span<const LightHandle> visibleLights, std::span<const FrameResourceHandle> resourceHandles, auto& transferCtx, iAllocator& allocator)
			{
				Vector<float4x4_GPU> shadowMaps{ allocator };
				shadowMaps.resize(visibleLights.size());

				auto& lights = LightComponent::GetComponent();

				for (auto [idx, lightHandle] : enumerate(visibleLights))
				{
					auto& light = lights[lightHandle];
					switch (light.type)
					{
					case LightType::Direction:
					case LightType::SpotLight:
					case LightType::SpotLightBasicShadows:
					{
						const float3		position	= GetPositionW(light.node);
						const Quaternion	Q			= GetOrientation(light.node);

						const auto [PV, view] = CalculateSpotLightMatrices(position, Q, light.R, light.outerAngle);

						shadowMaps[idx] = PV;
					}	break;
					case LightType::PointLight:
						break;
					}
				}

				transferCtx.CreateResource(resourceHandles[0], shadowMaps);
			},

			.layout		= DeviceLayout::Common,
			.access		= DeviceAccessState::DASPixelShaderResource,
			.max		= 1,
			.pool		= nullptr,
			.dependency = visibleLightsTask
		};

		const ResourceAllocation& allocation = frameGraph.AllocateResourceSet(allocationDesc);

		auto WH = frameGraph.GetRenderSystem().GetResourceWH(depthBuffer);
		auto& lightBufferData = frameGraph.AddNode<LightBufferUpdate>(
			LightBufferUpdate{
					.visableLights	= visibleLightsTask.GetData().lights,
					.shadowMatrices	= allocation.handles[0],
					.camera			= camera,
					.indirectLayout	= dispatch
			},
			[&, this](FrameGraphNodeBuilder& builder, LightBufferUpdate& data)
			{
				auto& renderSystem			= frameGraph.GetRenderSystem();

				// Output Objects
				data.clusterBufferObject	= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(1 * MEGABYTE), DASUAV);
				data.lightLists				= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(2 * MEGABYTE), DASUAV, VirtualResourceScope::Frame);
				data.indexBufferObject		= builder.AcquireVirtualResource(GPUResourceDesc::UAVTexture({ WH }, DeviceFormat::R32_UINT), DASUAV, VirtualResourceScope::Frame);
				data.lightListBuffer		= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(1024 * KILOBYTE), DASUAV, VirtualResourceScope::Frame);
				data.lightBufferObject		= builder.AcquireVirtualResource(GPUResourceDesc::StructuredResource(512 * KILOBYTE), DASNonPixelShaderResource, VirtualResourceScope::Frame);

				// Temporaries
				data.lightBVH				= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(512 * KILOBYTE),	DASUAV);
				data.lightLookupObject		= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(512 * KILOBYTE),	DASUAV);
				data.lightCounterObject		= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(512),				DASUAV);
				data.lightResolutionObject	= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(64 * KILOBYTE),	DASUAV);
				data.counterObject			= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(512), DASUAV);
				data.argumentBufferObject	= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(512), DASUAV);

				data.depthBufferObject		= builder.DepthTarget(depthBuffer);
				data.camera					= camera;

				/*
				if (readBackBuffers.size())
					data.readBackHandle = readBackBuffers.pop_front();
				else
					data.readBackHandle = InvalidHandle;
				*/

				builder.SetDebugName(data.clusterBufferObject,		"ClusterBufferObject");
				builder.SetDebugName(data.lightLists,				"lightLists");
				builder.SetDebugName(data.indexBufferObject,		"indexBufferObject");
				builder.SetDebugName(data.lightListBuffer,			"lightListBuffer");
				builder.SetDebugName(data.lightBufferObject,		"lightBufferObject");
				builder.SetDebugName(data.lightBVH,					"lightBVH");
				builder.SetDebugName(data.lightLookupObject,		"lightLookupObject");
				builder.SetDebugName(data.lightCounterObject,		"lightCounterObject");
				builder.SetDebugName(data.lightResolutionObject,	"lightResolutionObject");
				builder.SetDebugName(data.counterObject,			"counterObject");
				builder.SetDebugName(data.argumentBufferObject,		"argumentBufferObject");

				builder.AddNodeDependency(allocation);
				//builder.AddDataDependency(sceneDescription.lights);
				//builder.AddDataDependency(sceneDescription.cameras);

				builder.Requires(CREATECLUSTERS);
				builder.Requires(CLEARCOUNTERSPSO);
				builder.Requires(CREATELIGHTBVH_PHASE1);
				builder.Requires(CREATELIGHTBVH_PHASE2);
				builder.Requires(CREATECLUSTERLIGHTLISTS);
				builder.Requires(CREATELIGHTLISTARGS_PSO);
				builder.Requires(RESOLUTIONMATCHSHADOWMAPS);
				builder.Requires(CLEARSHADOWRESOLUTIONBUFFER);
			},
			[this, XY = WH / 32](LightBufferUpdate& data, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				ProfileFunction();

				ctx.BeginEvent_DEBUG("Update Light Buffers");

				static auto* CreateClusters				= resources.GetPipelineState(CREATECLUSTERS, allocator);
				static auto* ClearCounters				= resources.GetPipelineState(CLEARCOUNTERSPSO, allocator);
				static auto* CreateBVH_Phase1			= resources.GetPipelineState(CREATELIGHTBVH_PHASE1, allocator);
				static auto* CreateBVH_Phase2			= resources.GetPipelineState(CREATELIGHTBVH_PHASE2, allocator);
				static auto* CreateLightLists			= resources.GetPipelineState(CREATECLUSTERLIGHTLISTS, allocator);
				static auto* CreateLightListArguments	= resources.GetPipelineState(CREATELIGHTLISTARGS_PSO, allocator);
				static auto* resolutionMatchShadowsMaps	= resources.GetPipelineState(RESOLUTIONMATCHSHADOWMAPS, allocator);
				static auto* clearShadowMapBuffer		= resources.GetPipelineState(CLEARSHADOWRESOLUTIONBUFFER, allocator);

				const auto  cameraConstants		= GetCameraConstants(data.camera);
				const auto  lightCount			= data.visableLights.size();

				struct ConstantsLayout
				{
					float4x4_GPU	iproj;
					float4x4_GPU	view;
					uint2			lightMapWidthHeight;
					uint32_t		lightCount;

					uint32_t nodeCount;
					uint32_t nodeOffset;
				}constantsValues = {
					.iproj					= Inverse(cameraConstants.Proj),
					.view					= cameraConstants.View,
					.lightMapWidthHeight	= { 0, 0 },
					.lightCount				= (uint32_t)lightCount
				};

				LightComponent& pointLights = LightComponent::GetComponent();

				const uint32_t nodeReservation = uint32_t(ceilf(std::logf(float(lightCount)) / std::logf(BVH_ELEMENT_COUNT)));

				CBPushBuffer    constantBuffer = resources.ReserveCB(
					AlignedSize( sizeof(FlexKit::GPULight) * data.visableLights.size() ) +
					AlignedSize<ConstantsLayout>() * (1 + nodeReservation) +
					AlignedSize<Camera::ConstantBuffer>());

				auto constantBuffer2ReserveSize = AlignedSize<ConstantsLayout>() * (1 + nodeReservation);
				CBPushBuffer    constantBuffer2 = resources.ReserveCB(constantBuffer2ReserveSize);

				const ConstantBufferDataSet constants				{ constantsValues, constantBuffer };
				const ConstantBufferDataSet cameraConstantsBuffer	{ cameraConstants, constantBuffer };

				Vector<FlexKit::GPULight> lightValues{ &allocator };

				for (const auto lightHandle : data.visableLights)
				{
					const Light& light				= pointLights[lightHandle];
					const float3 WS_position		= GetPositionW(light.node);
					const Quaternion WS_orientation = GetOrientation(light.node);

					lightValues.emplace_back(
						GPULight{
							.KI					= { light.K, light.I },
							.PositionR			= { WS_position, light.R },
							.directionSpread	= { WS_orientation * float3{ 0, 0, 1 }, light.outerAngle },
							.typeExtra			= { (uint32_t)light.type, light.GetExtra() }
						});
				}

				const uint32_t uploadSize = (uint32_t)lightValues.size() * sizeof(GPULight);
				const ConstantBufferDataSet pointLights_GPU{ (char*)lightValues.data(), uploadSize, constantBuffer };

				resources.UAV(data.counterObject, ctx);
				resources.UAV(data.indexBufferObject, ctx);

				ctx.ClearUAVTextureUint(resources.GetResource(data.indexBufferObject), uint4{(uint)-1, (uint)-1, (uint)-1, (uint)-1 });

				ctx.CopyBufferRegion(
					resources.CopyDest(data.lightBufferObject, ctx),
					resources.GetDeviceResource(pointLights_GPU.Handle()),
					uploadSize,
					0,
					pointLights_GPU.Offset());

				auto clearDSLayout = CreateClusters->GetDescriptorSetLayout(0);
				DescriptorSet clearHeap;
				clearHeap.Init(ctx, clearDSLayout, allocator);
				clearHeap.SetUAVStructured(ctx, 2, resources.GetResource(data.counterObject), sizeof(uint32_t), 0);
				clearHeap.NullFill(ctx);


				ctx.SetComputeDescriptorSet(0, clearHeap);
				ctx.Dispatch(ClearCounters, uint3{ 1, 1, 1 });
				ctx.AddUAVBarrier(resources[data.counterObject]);


				DescriptorSet clusterCreationResources;
				clusterCreationResources.Init(ctx, CreateBVH_Phase1->GetDescriptorSetLayout(0), allocator);

				// UAVs start at 0
				clusterCreationResources.SetUAVStructured(ctx, 0, resources.UAV(data.clusterBufferObject, ctx), resources.UAV(data.counterObject, ctx), sizeof(GPUCluster), 0);
				clusterCreationResources.SetUAVTexture(ctx, 1, resources.UAV(data.indexBufferObject, ctx));

				// SRV's start at 4
				clusterCreationResources.SetSRV(ctx, 4, resources.NonPixelShaderResource(data.depthBufferObject, ctx), DeviceFormat::R32_FLOAT);

				// CBV's start at 8
				clusterCreationResources.SetCBV(ctx, 8, cameraConstantsBuffer);
				clusterCreationResources.SetCBV(ctx, 9, constants);
				clusterCreationResources.NullFill(ctx);

				//ctx.TimeStamp(timeStats, 2);

				const auto threadsWH = uint2{ (Vect2{ resources.GetTextureWH(data.depthBufferObject) } / 32.0f).Ceil() };
				ctx.SetComputeDescriptorSet(0, clusterCreationResources);
				ctx.Dispatch(CreateClusters, uint3{ threadsWH, 1 });
				ctx.AddUAVBarrier(resources[data.lightBVH]);

				//ctx.TimeStamp(timeStats, 3);

				// Create light BVH
				// TODO: allow for more than 1024 point lights
				//          move sorting of lights to a separate pass
				//          then pull sorted light list into the two pass BVH construct
				DescriptorSet BVH_Phase1_Resources;
				BVH_Phase1_Resources.Init(ctx, CreateBVH_Phase1->GetDescriptorSetLayout(0), allocator);
				BVH_Phase1_Resources.SetUAVStructured		(ctx, 0, resources.UAV(data.lightBVH, ctx), sizeof(BVH_Node), 0);
				BVH_Phase1_Resources.SetUAVStructured		(ctx, 1, resources.UAV(data.lightLookupObject, ctx), sizeof(uint), 0);
				BVH_Phase1_Resources.SetStructuredResource	(ctx, 4, resources.NonPixelShaderResource(data.lightBufferObject, ctx), sizeof(GPULight));
				BVH_Phase1_Resources.SetCBV(ctx, 8, constants);

				ctx.BeginEvent_DEBUG("Build BVH");

				//ctx.TimeStamp(timeStats, 6);
				ctx.SetComputeDescriptorSet(0, BVH_Phase1_Resources);
				ctx.Dispatch(CreateBVH_Phase1, { 1, 1, 1 }); // Two dispatches to sync across calls

				auto Phase2_Pass =
					[&](const uint32_t nodeOffset, const uint32_t nodeCount)
					{
						struct ConstantsLayout
						{
							float4x4_GPU	iproj;
							float4x4_GPU	view;
							uint2			LightMapWidthHeight;
							uint32_t		lightCount;

							uint32_t nodeCount;
							uint32_t nodeOffset;
						}constantValues = {
							Inverse(cameraConstants.Proj),
							cameraConstants.View,
							{ 0, 0 },
							(uint32_t)lightCount,
							nodeCount,
							nodeOffset
						};

						const ConstantBufferDataSet constantSet{ constantValues, constantBuffer2 };


						DescriptorSet BVH_Phase2_Resources;
						BVH_Phase2_Resources.Init(ctx, CreateBVH_Phase2->GetDescriptorSetLayout(0), allocator);
						BVH_Phase2_Resources.SetUAVStructured(ctx, 0,		resources.UAV(data.lightBVH, ctx), sizeof(BVH_Node), 0);
						BVH_Phase2_Resources.SetStructuredResource(ctx, 4,	resources.NonPixelShaderResource(data.lightBufferObject, ctx), sizeof(GPULight));
						BVH_Phase2_Resources.SetCBV(ctx, 8, constantSet);

						ctx.BeginEvent_DEBUG("BVH Phase2");

						ctx.SetComputeDescriptorSet(0, BVH_Phase2_Resources);
						ctx.Dispatch(CreateBVH_Phase2, { 1, 1, 1 });

						ctx.AddUAVBarrier();

						ctx.EndEvent_DEBUG();
					};

				uint32_t offset				= 0;
				uint32_t nodeCount			= uint32_t(std::ceilf(float(lightCount) / BVH_ELEMENT_COUNT));
				const uint32_t passCount	= uint32_t(std::floor(std::log(lightCount) / std::log(BVH_ELEMENT_COUNT)));

				for (uint32_t I = 0; I < passCount; I++)
				{
					Phase2_Pass(offset, nodeCount);
					offset		+= nodeCount;
					nodeCount	= uint32_t(std::ceilf(float(nodeCount) / BVH_ELEMENT_COUNT));
				}

				ctx.EndEvent_DEBUG();

				DescriptorSet createArgumentResources;
				createArgumentResources.Init(ctx, CreateLightListArguments->GetDescriptorSetLayout(0), allocator);
				createArgumentResources.SetUAVStructured(ctx, 0, resources.UAV(data.argumentBufferObject, ctx), sizeof(uint4), 0);
				createArgumentResources.SetUAVStructured(ctx, 1, resources.UAV(data.lightCounterObject, ctx), sizeof(uint32_t), 0);
				createArgumentResources.SetStructuredResource(ctx, 4, resources.PixelShaderResource(data.counterObject, ctx), sizeof(uint32_t));
				createArgumentResources.NullFill(ctx);

				ctx.BeginEvent_DEBUG("Create Light Lists");

				ctx.AddUAVBarrier();
				ctx.SetComputeDescriptorSet(0, createArgumentResources);
				ctx.Dispatch(CreateLightListArguments, { 1, 1, 1 });
				ctx.AddUAVBarrier();

				struct LightListConstructionConstants
				{
					float4x4_GPU	View;
					uint32_t		rootNode;
				} lightListConstants {
					cameraConstants.View,
					offset
				};

				// Build Light Lists
				CBPushBuffer constantBuffer3 = resources.ReserveCB(AlignedSize<LightListConstructionConstants>());

				ConstantBufferDataSet   lightListConstantSet{ lightListConstants, constantBuffer3 };

				DescriptorSet createLightList_ShaderResources;
				createLightList_ShaderResources.Init2(ctx, CreateLightLists->GetDescriptorSetLayout(0), 4, allocator);
				createLightList_ShaderResources.SetStructuredResource(ctx, 0, resources.NonPixelShaderResource(data.lightBVH,				ctx), sizeofBVH_Node);
				createLightList_ShaderResources.SetStructuredResource(ctx, 1, resources.NonPixelShaderResource(data.lightLookupObject,		ctx), sizeof(uint32_t));
				createLightList_ShaderResources.SetStructuredResource(ctx, 2, resources.NonPixelShaderResource(data.lightBufferObject,		ctx), sizeof(GPULight));
				createLightList_ShaderResources.SetStructuredResource(ctx, 3, resources.NonPixelShaderResource(data.clusterBufferObject,	ctx), sizeof(GPUCluster), 0);

				DescriptorSet createLightList_UAVResources;
				createLightList_UAVResources.Init2(ctx, CreateLightLists->GetDescriptorSetLayout(1), 3, allocator);
				createLightList_UAVResources.SetUAVStructured(ctx, 0, resources.NonPixelShaderResource(data.lightLists,				ctx), sizeof(uint2), 0);
				createLightList_UAVResources.SetUAVStructured(ctx, 1, resources.NonPixelShaderResource(data.lightListBuffer,		ctx), sizeof(uint32_t), 0);
				createLightList_UAVResources.SetUAVStructured(ctx, 2, resources.NonPixelShaderResource(data.lightCounterObject,		ctx), sizeof(uint32_t), 0);

				ctx.SetPipelineState(CreateLightLists);

				ctx.SetComputeConstantBufferView(0, lightListConstantSet);
				ctx.SetComputeConstantBufferView(1, resources.NonPixelShaderResource(data.counterObject, ctx), 0, 256);

				ctx.SetComputeDescriptorSet(0, createLightList_ShaderResources);
				ctx.SetComputeDescriptorSet(1, createLightList_UAVResources);

				ctx.ExecuteIndirect(resources.IndirectArgs(data.argumentBufferObject, ctx), data.indirectLayout);

				//ctx.TimeStamp(timeStats, 7);

				ctx.EndEvent_DEBUG();

				if(data.readBackHandle != InvalidHandle && false)
				{
					/*
					ctx.BeginEvent_DEBUG("Resolution Match Shadow Maps");
					FK_LOG_INFO("ReadBack Buffer : %u", data.readBackHandle.to_uint());

					struct Constants
					{
						float FOV;
						uint2 WH;
					} constants{
						cameraConstants.FOV,
						resources.GetResourceWH(data.depthBufferObject)
					};

					// Build Light Lists
					CBPushBuffer constantBuffer4 = data.reserveCB(AlignedSize<Constants>());
					ConstantBufferDataSet   lightListConstantSet{ constants, constantBuffer4 };

					DescriptorSet resolutionMatchShadowMaps;
					resolutionMatchShadowMaps.Init(ctx, resources.renderSystem().Library.ComputeSignature.GetDescriptorSetLayout(0), &allocator);

					resolutionMatchShadowMaps.SetUAVStructured(ctx, 0,		resources.UAV(data.lightResolutionObject,	ctx), 4, 0);
					resolutionMatchShadowMaps.SetStructuredResource(ctx, 4,	resources.NonPixelShaderResource(data.clusterBufferObject,	ctx), sizeof(GPUCluster), 0);
					resolutionMatchShadowMaps.SetStructuredResource(ctx, 5,	resources.NonPixelShaderResource(data.lightListBuffer,		ctx), sizeof(uint32_t), 0);
					resolutionMatchShadowMaps.SetStructuredResource(ctx, 6,	resources.NonPixelShaderResource(data.lightBufferObject,	ctx), sizeof(GPUPointLight));
					resolutionMatchShadowMaps.SetStructuredResource(ctx, 7,	resources.NonPixelShaderResource(data.counterObject,		ctx), sizeof(uint32_t));

					resolutionMatchShadowMaps.SetCBV(ctx, 8, lightListConstantSet);

					resolutionMatchShadowMaps.NullFill(ctx);

					ctx.SetComputeDescriptorSet(0, resolutionMatchShadowMaps);
					ctx.Dispatch(clearShadowMapBuffer, { 1, 1, 1 });

					ctx.AddUAVBarrier(resources.GetResource(data.lightResolutionObject));

					ctx.SetPipelineState(resolutionMatchShadowsMaps);
					ctx.ExecuteIndirect(resources.IndirectArgs(data.argumentBufferObject, ctx), data.indirectLayout);

					// Write out
					ctx.CopyBufferRegion(
						{ resources.GetDeviceResource(resources.CopySrc(data.lightResolutionObject, ctx)) }, // Sources Offsets
						{ 0 },  // Source Offsets
						{ resources.GetDeviceResource(data.readBackHandle) }, // Destination
						{ 0 },  // Destination Offsets
						{ 64 * KILOBYTE },
						{ DASCopyDest },
						{ DASCopyDest });

					if(false)
					ctx.QueueReadBack(data.readBackHandle,
						[&, &readBackBuffers = readBackBuffers, &renderSystem = *ctx.renderSystem](ReadBackResourceHandle readBack)
						{
							auto [buffer, bufferSize] = renderSystem.OpenReadBackBuffer(readBack);

							auto temp = malloc(bufferSize);
							memcpy(temp, buffer, bufferSize);

							readBackBuffers.push_back(readBack);
						});
					*/

					ctx.EndEvent_DEBUG();
				}

				ctx.EndEvent_DEBUG();
			});

		return lightBufferData;
	}


	/************************************************************************************************/


	const FlexKit::IPipelineState* GetDrawPSO(ClusterDrawMode mode, FrameResources& resources, iAllocator& allocator) 
	{
        switch (mode)
        {
        case ClusterDrawMode::Normal:
			return resources.GetPipelineState(GBUFFERPASSSTATIC, allocator);
        case ClusterDrawMode::Wireframe:
			return resources.GetPipelineState(GBUFFERPASSSTATICWIREFRAME, allocator);
        }
		return nullptr;
	}


	/************************************************************************************************/


	GBufferPass& ClusteredRender::FillGBuffer1(
		UpdateDispatcher&				dispatcher,
		FrameGraph&						frameGraph,
		GatherPassesTask&				passes,
		UpdateTask&						constantsUpdate,
		const CameraHandle				camera,
		GBuffer&						gbuffer,
		ResourceHandle					depthTarget,
		PassHistory*					passHistory,
		const ResourceAllocation&		animationResources,
		iAllocator*						allocator)
	{
		using std::views::zip;
		using std::views::iota;


		UpdateTask* occlusionIDUpdate = nullptr;
		if (passHistory)
		{
			struct GetQueryIds
			{
				PassHistory* history;
			};
			occlusionIDUpdate = dispatcher.Add<GetQueryIds>(
				[&](DependencyBuilder& builder, GetQueryIds& data)
				{
					builder.AddInput(passes);
					data.history = passHistory;
				},
				[&passes](GetQueryIds& data, iAllocator& temporary)
				{
					OcclusionQueries& currHistory = data.history->Current();

					auto pass = passes.GetData().GetPass(GBufferStaticPassID);

					for (auto& object : pass)
						currHistory.GetQueryIdx(object->brushID);
				});
		}

		PassDescription<GBufferPass, const BrushEntry> pass{
			.sharedData{
				    .gbuffer	= gbuffer,
					.passes		= passes,
					.history	= passHistory
				},
			.getPVS =
				[&passes]()
				{
					return passes.GetData().GetPass(GBufferStaticPassID);
				}
		};

		auto setup =
			[&](FrameGraphNodeBuilder& builder, GBufferPass& data)
			{
				builder.Requires(GBUFFERPASSSTATIC);

				if (occlusionIDUpdate)
					builder.AddDataDependency(*occlusionIDUpdate);
				builder.AddDataDependency(passes);
				builder.AddDataDependency(constantsUpdate);
				builder.AddNodeDependency(animationResources.node);

				data.occlusionIDUpdate	= occlusionIDUpdate;
				data.camera				= camera;
				data.animationResources = &animationResources;
				data.history			= passHistory;

				data.AlbedoTargetObject = builder.RenderTarget(gbuffer.albedo);
				data.NormalTargetObject = builder.RenderTarget(gbuffer.normal);
				data.MRIATargetObject	= builder.RenderTarget(gbuffer.MRIA);

				data.depthBufferTargetObject	= builder.DepthTarget(depthTarget);
				data.predicateBufferObject		= passHistory ? builder.IndirectArgs(passHistory->PreviousHistory().occlusionResults) : InvalidHandle;
			    data.nodeHandle					= builder.GetNodeHandle();
			};


		using iter_t = std::span<const BrushEntry>::iterator;
		auto draw =
			[mode = this->mode](iter_t begin, iter_t end, std::span<const BrushEntry> pvs, GBufferPass& shared, FrameResources& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				ProfileFunction();
			    static const std::chrono::high_resolution_clock Clock;
				const auto Before = Clock.now();

				ProfileFunction();
				EXITSCOPE(ctx.SetPredicate(false));

				struct ForwardDrawConstants
				{
					float LightCount;
					float t;
					uint2 WH;
				};

				constexpr size_t passBufferSize =
					AlignedSize<Camera::ConstantBuffer>() +
					AlignedSize<ForwardDrawConstants>();

				auto passConstantBuffer		= resources.ReserveCB(passBufferSize);
				auto t						= GetCameraConstants(shared.camera);
				auto camPos					= GetCameraNode(shared.camera);
				const auto cameraConstants	= ConstantBufferDataSet{ t, passConstantBuffer };

				static auto* gpass = resources.GetPipelineState(GBUFFERPASSSTATIC, allocator);

			    ctx.SetPipelineState(mode == ClusterDrawMode::Normal ? gpass : GetDrawPSO(mode, resources, allocator));
				ctx.SetInputPrimitive(INPUTPRIMITIVETRIANGLELIST);

				// Setup pipeline resources
				ctx.SetScissorAndViewports(
					{
						shared.gbuffer.albedo,
						shared.gbuffer.MRIA,
						shared.gbuffer.normal,
					});

				RenderTargetList renderTargets = {
					shared.gbuffer.albedo,
					shared.gbuffer.MRIA,
					shared.gbuffer.normal,
				};

				ctx.SetRenderTargets(
					renderTargets,
					true,
					resources.GetResource(shared.depthBufferTargetObject));

				// Setup Constants
				const uint2 WH = resources.GetTextureWH(shared.AlbedoTargetObject);
				ctx.SetGraphicsConstantBufferView(0, cameraConstants);
				ctx.SetGraphicsConstantValue(4, 
				    ForwardDrawConstants{ 
				            .LightCount = 1, 
				            .t			= 0, 
				            .WH			= WH }, 24);

				ctx.BeginEvent_DEBUG("G-Buffer Pass");

				//ctx.TimeStamp(timeStats, 0);
				MaterialComponent& materials = MaterialComponent::GetComponent();

				OcclusionQueries* currHistory = nullptr;
				OcclusionQueries* prevHistory = nullptr;

				if (shared.history)
				{
					currHistory = &shared.history->Current();
					prevHistory = &shared.history->PreviousHistory();
				}
				else
					ctx.SetPredicate(false);

				ctx.BeginEvent_DEBUG("Static Objects");

				TriMesh* prevMesh = nullptr;
				const TriMesh::LOD_Runtime* prevLOD = nullptr;

			    for (auto&& [I, brush] : enumerate(std::span{ begin, end }))
				{
					if (!brush->meshes.size())
						continue;

					const auto& material = materials.GetRef(brush->material);
					const size_t meshCount = brush->meshes.size();
					const auto brushID = brush->brushID;

					uint32_t queryIdx;

					if (currHistory)
					{
						auto prev = prevHistory->occlusionResults;
						auto occlusionIDRes = prevHistory->drawableOffsetMappings.find(brushID);
						queryIdx = currHistory->GetQueryIdx(brushID);

						ctx.BeginQuery(currHistory->occlusionQueries, queryIdx * 2);

						if (occlusionIDRes)
							ctx.SetPredicate(true, prevHistory->occlusionResults, *occlusionIDRes, PredicateOp::EqualZero);
						else
							ctx.SetPredicate(false);
					}

					const double4x4		wt		= GetWT(brush->node);
					const double3		pos		= ExtractTranslationVector(wt);
					const float4x4_GPU	wtf		= (float4x4)ExtractScaleRotationMatrix(wt);
					const DF			posDF	= GetDF(pos);

					ctx.SetGraphicsConstantValue(16, &wtf);
					ctx.SetGraphicsConstantValue(3, &posDF.high, 16);
					ctx.SetGraphicsConstantValue(3, &posDF.low, 20);

					for (size_t J = 0; J < meshCount; J++)
					{
						auto mesh		= brush->meshes[J];
						auto* triMesh	= GetMeshResource(mesh);
						auto  lodIdx	= brush.LODlevel[J];
						auto  lod		= &triMesh->lods[lodIdx];

						if (triMesh != prevMesh || prevLOD != lod)
						{
							prevMesh = triMesh;
							prevLOD = lod;

							ctx.AddIndexBuffer(triMesh, lodIdx);
							ctx.AddVertexBuffers(
								triMesh,
								lodIdx,
								{
									VERTEXBUFFER_TYPE::POSITION,
									VERTEXBUFFER_TYPE::NORMAL,
									VERTEXBUFFER_TYPE::TANGENT,
									VERTEXBUFFER_TYPE::UV,
								});
						}

						const auto& submeshes = lod->subMeshes;
						const size_t subMeshesEnd = submeshes.size();

						for (size_t K = 0; K < subMeshesEnd; K++)
						{
							auto GetMaterial = [&](size_t idx) -> const MaterialComponentData&
								{
									if (idx < material.subMaterials.size())
										return (subMeshesEnd == 1) ? material : materials.GetRef(material.subMaterials[K]);
									else
										return material;
								};

							const auto	subMesh		= submeshes[K];
							const auto& subMaterial = GetMaterial(subMesh.materialIndex);

							if (subMaterial.textureDescriptors.size != 0)
								ctx.SetGraphicsDescriptorSet(0, subMaterial.textureDescriptors);

							const DevicePointer pbrConstants = materials.GetProperty<DevicePointer>(material.handle, PBRConstantsID).value_or(0);
							ctx.SetGraphicsConstantBufferView(1, pbrConstants);

							ctx.DrawIndexed(
								subMesh.IndexCount,
								subMesh.BaseIndex);
						}
					}

					if (currHistory)
						ctx.EndQuery(currHistory->occlusionQueries, queryIdx * 2);
				}

				ctx.SetPredicate(false);
				ctx.EndEvent_DEBUG();
				ctx.EndEvent_DEBUG();
			};

        auto& passObject = frameGraph.AddPass(pass, setup, draw);
		return passObject.shared;
	}


	/************************************************************************************************/


	GBufferPass2& ClusteredRender::FillGBuffer2(
			UpdateDispatcher&			dispatcher,
			FrameGraph&					frameGraph,
			GBufferPass&				pass1,
			OcclusionCullingResults&	occlusionPass,
			iAllocator*					allocator)
	{
		PassDescription<GBufferPass2, const BrushEntry> pass{
			.sharedData = GBufferPass2{
				.pass1				= &pass1,
				.occlusionResults	= &occlusionPass
			},
			.getPVS = [&pass1]() -> std::span<const BrushEntry>
			{
				return pass1.passes.GetData().GetPass(GBufferStaticPassID);
			}
		};

		auto setup =
			[&](FrameGraphNodeBuilder& builder, GBufferPass2& data)
			{
				builder.AddDataDependency(*pass1.occlusionIDUpdate);
				builder.WriteTransition(pass1.depthBufferTargetObject, DASDEPTHBUFFERWRITE);
				builder.WriteTransition(pass1.AlbedoTargetObject, DASRenderTarget);
				builder.WriteTransition(pass1.MRIATargetObject, DASRenderTarget);
				builder.WriteTransition(pass1.NormalTargetObject, DASRenderTarget);
				builder.ReadTransition(occlusionPass.pass2Predicates, DASINDIRECTARGS, { Sync_Compute, Sync_ExecuteIndirect });
			};

		using iter_t = std::span<const BrushEntry>::iterator;
		auto draw =
			[mode = this->mode](iter_t begin, iter_t end, std::span<const BrushEntry> pvs, GBufferPass2& shared, FrameResources& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				ctx.BeginEvent_DEBUG("G-Buffer Pass:2");
				EXITSCOPE(
					ctx.SetPredicate(false);
				    ctx.EndEvent_DEBUG();
				);

				ResourceHandle predicates = resources.GetResource(shared.occlusionResults->pass2Predicates);
				auto& current = shared.occlusionResults->occlusionHistory.Current();
				auto& previous = shared.occlusionResults->occlusionHistory.PreviousHistory();
				MaterialComponent& materials = MaterialComponent::GetComponent();

				struct ForwardDrawConstants
				{
					float LightCount;
					float t;
					uint2 WH;
				};

				constexpr size_t passBufferSize =
					AlignedSize<Camera::ConstantBuffer>();

				auto passConstantBuffer = resources.ReserveCB(passBufferSize);
				const auto cameraConstants = ConstantBufferDataSet{ GetCameraConstants(shared.pass1->camera), passConstantBuffer };

				static auto* gpass = resources.GetPipelineState(GBUFFERPASSSTATIC, allocator);
				ctx.SetPipelineState(mode == ClusterDrawMode::Normal ? gpass : GetDrawPSO(mode, resources, allocator));
				ctx.SetInputPrimitive(INPUTPRIMITIVETRIANGLELIST);

				// Setup pipeline resources
				ctx.SetScissorAndViewports(
					{
						shared.pass1->gbuffer.albedo,
						shared.pass1->gbuffer.MRIA,
						shared.pass1->gbuffer.normal,
					});

				RenderTargetList renderTargets = {
					shared.pass1->gbuffer.albedo,
					shared.pass1->gbuffer.MRIA,
					shared.pass1->gbuffer.normal,
				};

				ctx.SetRenderTargets(
					renderTargets,
					true,
					resources.GetResource(shared.pass1->depthBufferTargetObject));

				// Setup Constants
				const uint2 WH = resources.GetTextureWH(shared.pass1->AlbedoTargetObject);
				ctx.SetGraphicsConstantBufferView(0, cameraConstants);
				ctx.SetGraphicsConstantValue(4,
					ForwardDrawConstants{
							.LightCount = 1,
							.t			= 0,
							.WH			= WH }, 24);


				TriMesh* prevMesh = nullptr;
				const TriMesh::LOD_Runtime* prevLOD = nullptr;

				for (auto& brush : std::span{begin, end})
				{
					if (!brush->meshes.size())
						continue;

					const auto brushID = brush->brushID;

					if (previous.drawableOffsetMappings.find(brushID) == nullptr)
						continue;

					const auto& material	= materials.GetRef(brush->material);
					const size_t meshCount	= brush->meshes.size();

					const uint32_t brushIdx		= brush.brush->brushID;
				    const uint32_t predicateIdx = 2 * current.GetQueryIdx(brushIdx);

					ctx.SetPredicate(true, predicates, predicateIdx, PredicateOp::EqualZero);

					const double4x4 wt		= GetWT(brush->node);
					const double3 pos		= ExtractTranslationVector(wt);
					const float4x4_GPU wtf	= (float4x4)ExtractScaleRotationMatrix(wt);
					const DF posDF			= GetDF(pos);

					ctx.SetGraphicsConstantValue(16, &wtf);
					ctx.SetGraphicsConstantValue(3, &posDF.high, 16);
					ctx.SetGraphicsConstantValue(3, &posDF.low, 20);

					for (size_t J = 0; J < meshCount; J++)
					{
						auto	mesh	= brush->meshes[J];
						auto*	triMesh = GetMeshResource(mesh);
						auto	lodIdx	= brush.LODlevel[J];
						auto	lod		= &triMesh->lods[lodIdx];

						if (triMesh != prevMesh || prevLOD != lod)
						{
							prevMesh = triMesh;
							prevLOD = lod;

							ctx.AddIndexBuffer(triMesh, lodIdx);
							ctx.AddVertexBuffers(
								triMesh,
								lodIdx,
								{
									VERTEXBUFFER_TYPE::POSITION,
									VERTEXBUFFER_TYPE::NORMAL,
									VERTEXBUFFER_TYPE::TANGENT,
									VERTEXBUFFER_TYPE::UV,
								});
						}

						const auto&		submeshes		= lod->subMeshes;
						const size_t	subMeshesEnd	= submeshes.size();

						for (size_t K = 0; K < subMeshesEnd; K++)
						{

							auto GetMaterial = [&](size_t idx) -> const MaterialComponentData&
								{
									if (idx < material.subMaterials.size())
										return (subMeshesEnd == 1) ? material : materials.GetRef(material.subMaterials[K]);
									else
										return material;
								};

							const auto	subMesh		= submeshes[K];
							const auto& subMaterial = GetMaterial(subMesh.materialIndex);

							if (subMaterial.textureDescriptors.size != 0)
								ctx.SetGraphicsDescriptorSet(0, subMaterial.textureDescriptors);

							const DevicePointer pbrConstants = GetProperty<DevicePointer>(material, PBRConstantsID).value_or(0);
							ctx.SetGraphicsConstantBufferView(1, pbrConstants);

							ctx.DrawIndexed(
								subMesh.IndexCount,
								subMesh.BaseIndex);
						}
					}
				}
			};

		auto& passObject = frameGraph.AddPass(pass, setup, draw);

		return passObject.shared;
	}


	/************************************************************************************************/

	
	OcclusionCullingResults& ClusteredRender::OcclusionCulling(
				UpdateDispatcher&				dispatcher,
				FrameGraph&						frameGraph,
				GBufferPass&					gbufferPass,
				PassHistoryTable&				occlusionTable,
				ResourceHandle					depthBuffer,
				ThreadSafeAllocator&			temporary)
	{
		auto* history = occlusionTable.GetHistory(frameGraph.GetRenderSystem(), gbufferPass.camera);
		FK_ASSERT(history != nullptr);

		PassDescription<OcclusionCullingResults, const BrushEntry> pass{
			.sharedData =
				{
					.passes				= gbufferPass.passes,
					.occlusionHistory	= *occlusionTable.GetHistory(frameGraph.GetRenderSystem(),	gbufferPass.camera),
				},
			.getPVS =
				[&gbufferPass]()
				{
					return gbufferPass.passes.GetData().GetPass(GBufferStaticPassID);
				}
		};

		auto setupFN =
			[&](FrameGraphNodeBuilder& builder, OcclusionCullingResults& data)
			{
				builder.Requires(OCCLUSIONQUERYPSO);
				builder.Requires(OCCLUSIONINSTANCEDQUERYPSO);
				builder.AddNodeDependency(gbufferPass.nodeHandle);
				builder.AddDataDependency(*gbufferPass.occlusionIDUpdate);

				data.occlusionPrev	= builder.IndirectArgs(history->PreviousHistory().occlusionResults);
				data.depthBuffer	= builder.WriteTransition(builder.GetHandle(depthBuffer), DASDEPTHBUFFER, { Sync_DepthStencil, Sync_DepthStencil });
				data.nodeHandle		= builder.GetNodeHandle();
			};

		auto drawFN =
			[camera = gbufferPass.camera](
				const auto								begin,
				const auto								end,
				std::span<const BrushEntry>				pvs,
				OcclusionCullingResults& data,
				[[maybe_unused]] const FrameResources& resources,
				IDirectContext& ctx,
				iAllocator& threadLocalAllocator)
			{
				ctx.BeginEvent_DEBUG("Occlusion Queries");

				ctx.SetPredicate(false);

				auto&					history		= data.occlusionHistory;
				OcclusionQueries&		current		= history.Current();
				OcclusionQueries&		prev		= history.PreviousHistory();
				QueryHandle				query		= current.occlusionQueries;

				const float4x4			PV			= GetCameraConstants(camera).PV;
				const double3			camPOS		= GetPositionW(GetCameraNode(camera));
				const ResourceHandle	depthBuffer	= resources.GetResource(data.depthBuffer);

				ctx.SetGraphicsPipelineState(OCCLUSIONQUERYPSO, threadLocalAllocator);
				ctx.SetRenderTargets({}, true, depthBuffer);
				ctx.SetScissorAndViewports({ depthBuffer });
				ctx.SetPredicate(false);


				for (auto&& [idx, draw] : enumerate(std::span(begin, end)))
				{
					const uint32_t brushID = draw->brushID;
					const uint32_t queryID = current.GetQueryIdx(brushID);

					uint32_t previousID;
					if (auto res = history.QueryPrevious(brushID); !res)
					{
						ctx.BeginQuery(query, queryID * 2 + 1);
						ctx.EndQuery(query, queryID * 2 + 1);
						continue;
					}
					else
						previousID = res.value();


					AABB aabb{};

					for (TriMeshHandle meshHndl : draw.brush->meshes)
					{
						const TriMesh* meshResource = GetMeshResource(meshHndl);
						aabb += meshResource->aabb;
					}

					const double3		posW	= GetPositionW(draw.brush->node);
					const float3		span	= aabb.Span();
					const float3		mp		= aabb.MidPoint();
					const float4x4_GPU	PVT		= (PV * TranslationMatrix(mp + (float3)(posW - camPOS)) * ScaleMatrix(span * 0.5f));

					ctx.SetGraphicsConstantValue(16, &PVT);
					ctx.SetPredicate(true, prev.occlusionResults, previousID, PredicateOp::NotEqualZero);
					
				    ctx.BeginQuery(query, queryID * 2 + 1);
					ctx.Draw(36, 0, 0);
					ctx.EndQuery(query, queryID * 2 + 1);
				}

				ctx.SetPredicate(false);
				ctx.EndEvent_DEBUG();
			};

		auto& passResults = frameGraph.AddPass(pass, setupFN, drawFN);

		if (history)
		    frameGraph.AddNode2(
			    [&, history](FrameGraphNodeBuilder& builder)
			    {
					builder.Requires(OCCLUSIONQUERYREDUCEPSO);
					auto out = history->Current().occlusionResults;

					struct ReduceStage
					{
						FrameResourceHandle tmp;
						FrameResourceHandle occlusionResults;
					} staging {
						.tmp				= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE * 4), DASCopyDest, VirtualResourceScope::Frame),
						.occlusionResults	= builder.UnorderedAccess(out),
					};

					passResults.shared.pass2Predicates = staging.tmp;

					builder.AddNodeDependency(passResults.shared.nodeHandle);
					builder.DepthRead(depthBuffer);
					builder.SetResourceOutState(staging.tmp, DASUAV);

					return staging;
			    },
			    [&, history](const auto& staging, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			    {
					ctx.BeginEvent_DEBUG("Merge Occlusion Queries");
				    const OcclusionQueries&	current = history->Current();
				    const QueryHandle		query	= current.occlusionQueries;

					ctx.ResolveQuery(query, 0, current.counter * 2, resources.GetResource(staging.tmp));
					ctx.SetComputePipelineState(OCCLUSIONQUERYREDUCEPSO, allocator);
					ctx.SetComputeConstantValue(1, current.counter);
					ctx.SetComputeUnorderedAccessView(0, resources.UAV(staging.tmp, ctx, DeviceSyncPoint::Sync_Copy, Sync_Compute));
					ctx.SetComputeUnorderedAccessView(1, resources.UAV(staging.occlusionResults, ctx, DeviceSyncPoint::Sync_Copy, Sync_Compute));

					uint32_t x = (current.counter / 32) + (current.counter % 32 != 0);
					ctx.Dispatch({ x, 1, 1 });
					ctx.EndEvent_DEBUG();
			    });


		return passResults.shared;
	}


	/************************************************************************************************/


	ClusteredDeferredShading& ClusteredRender::ClusteredShading(
		UpdateDispatcher&				dispatcher,
		FrameGraph&						frameGraph,
		ShadowMapPassData&				lightShadowMaps,
		LightGatherTask&				lightGather,
		GBufferPass&					gbufferPass,
		ResourceHandle					depthTarget,
		ResourceHandle					renderTarget,
		LightBufferUpdate&				lightPass,
		float							t,
		iAllocator*						allocator)
	{
		auto& pass = frameGraph.AddNode<ClusteredDeferredShading>(
			ClusteredDeferredShading{
				.gbuffer	= gbufferPass,
				.lights		= lightGather,
				.lightPass	= lightPass,
				.shadowPass	= lightShadowMaps,
			},
			[&](FrameGraphNodeBuilder& builder, ClusteredDeferredShading& data)
			{
				builder.AddNodeDependency(lightShadowMaps.multiPass);
				builder.AddDataDependency(lightGather);

				auto& renderSystem = frameGraph.GetRenderSystem();

				for (const auto shadowMap : lightShadowMaps.acquireMaps)
					builder.ReadTransition(shadowMap, DASPixelShaderResource, { Sync_All, Sync_PixelShader });

				data.pointLightHandles			= &lightGather.GetData().lights;
				data.AlbedoTargetObject			= builder.Common(gbufferPass.gbuffer.albedo);
				data.NormalTargetObject			= builder.Common(gbufferPass.gbuffer.normal);
				data.MRIATargetObject			= builder.Common(gbufferPass.gbuffer.MRIA);
				data.depthBufferTargetObject	= builder.PixelShaderResource(depthTarget);
				data.lightMapObject				= builder.ReadTransition(lightPass.indexBufferObject,		DASPixelShaderResource);
				data.lightListBuffer			= builder.ReadTransition(lightPass.lightListBuffer,			DASPixelShaderResource);
				data.lightLists					= builder.ReadTransition(lightPass.lightLists,				DASPixelShaderResource);

				data.renderTargetObject			= builder.AcquireVirtualResource(
													GPUResourceDesc::UAVTexture(
														builder.GetRenderSystem().GetResourceWH(renderTarget),
														DeviceFormat::R16G16B16A16_FLOAT, true), FlexKit::DASRenderTarget, VirtualResourceScope::Frame);

				data.pointLightBufferObject		= builder.ReadTransition(lightPass.lightBufferObject,		DASPixelShaderResource);

				data.passConstants				= builder.ReserveCB(128 * KILOBYTE);
				data.passVertices				= builder.ReserveVB(sizeof(float4) * 6);

				builder.ReadTransition(lightPass.shadowMatrices, DeviceAccessState::DASPixelShaderResource, { FlexKit::Sync_All, FlexKit::Sync_PixelShader });
				builder.Requires(SHADINGPASS);
				builder.SetDebugName(data.renderTargetObject, "renderTargetObject");
			}, 
			[camera = gbufferPass.camera, renderTarget, t, &shadowMaps = lightShadowMaps.acquireMaps, &gbuffer = gbufferPass.gbuffer]
			(ClusteredDeferredShading& data, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				ProfileFunction();
				static auto shadingPass = resources.GetPipelineState(SHADINGPASS, allocator);

				ctx.BeginEvent_DEBUG("Clustered Shading");

				LightComponent& lightComponent = LightComponent::GetComponent();
				const auto& visableLights = *data.pointLightHandles;

				auto& renderSystem			= resources.renderSystem();
				const auto WH				= resources.renderSystem().GetResourceWH(renderTarget);
				const auto cameraConstants	= GetCameraConstants(camera);
				const auto lightCount		= (uint32_t)visableLights.size();

				ctx.ClearRenderTarget(resources.GetResource({ data.renderTargetObject }));

				if (!lightCount)
				{
					ctx.EndEvent_DEBUG();
					return;
				}

				struct
				{
					float2		WH;
					float2		WH_I;
					float		time;
					uint32_t	lightCount;
					float4		ambientLight;
				}	passConstants =
				{
					{(float)WH[0], (float)WH[1]},
					{1.0f / (float)WH[0], 1.0f / (float)WH[1]},
					t,
					lightCount,
					{ 0.1f, 0.1f, 0.1f, 0 }
				};

				struct
				{
					float4 Position;
				}   vertices[] =
				{
					float4{ 3,  -1, 0, 1 },
					float4{-1,  -1, 0, 1 },
					float4{-1,   3, 0, 1 },
				};

				const size_t descriptorTableSize = 20 + lightCount;

				DescriptorSet descHeap;
				descHeap.Init2(ctx, shadingPass->GetDescriptorSetLayout(0), descriptorTableSize, allocator);
				descHeap.SetSRV(ctx, 0, gbuffer.albedo);
				descHeap.SetSRV(ctx, 1, gbuffer.MRIA);
				descHeap.SetSRV(ctx, 2, gbuffer.normal);
				descHeap.SetSRV(ctx, 4, resources.GetResource(data.depthBufferTargetObject), DeviceFormat::R32_FLOAT);
				descHeap.SetSRV(ctx, 5, resources.GetResource(data.lightMapObject));
				descHeap.SetStructuredResource(ctx, 6, resources.GetResource(data.lightLists), sizeof(uint2));
				descHeap.SetStructuredResource(ctx, 7, resources.GetResource(data.lightListBuffer), sizeof(uint32_t));
				descHeap.SetStructuredResource(ctx, 8, resources.PixelShaderResource(data.pointLightBufferObject, ctx), sizeof(GPULight));
				descHeap.SetStructuredResource(ctx, 9, resources.PixelShaderResource(data.lightPass.shadowMatrices, ctx), sizeof(float4x4));

				for (const auto [shadowMapIdx, handle] : enumerate(visableLights))
				{
					const auto& light		= lightComponent[handle];
					const auto	shadowMap	= resources.GetResource(shadowMaps[shadowMapIdx]);

					if (shadowMap != InvalidHandle)
					{
						switch (light.type)
						{
						case LightType::PointLight:
							descHeap.SetSRVCubemap(ctx, 10 + shadowMapIdx, shadowMap, DeviceFormat::R32_FLOAT);
							break;
						case LightType::SpotLight:
						case LightType::SpotLightBasicShadows:
						case LightType::Direction:
							descHeap.SetSRV(ctx, 10 + shadowMapIdx, shadowMap, DeviceFormat::R32_FLOAT);
							break;
						}
					}
				}

				descHeap.NullFill(ctx, descriptorTableSize);

#if 1

				ctx.SetPipelineState(shadingPass);
				ctx.SetInputPrimitive(INPUTPRIMITIVETRIANGLELIST);

				ctx.SetScissorAndViewports({ renderTarget });
				ctx.SetRenderTargets({ resources.GetResource({ data.renderTargetObject })}, false, {});
				ctx.SetVertexBuffers({ VertexBufferDataSet{ vertices, data.passVertices } });
				ctx.SetGraphicsConstantBufferView(0, ConstantBufferDataSet{ cameraConstants, data.passConstants });
				ctx.SetGraphicsConstantBufferView(1, ConstantBufferDataSet{ passConstants, data.passConstants });
				ctx.SetGraphicsDescriptorSet(0, descHeap);
				ctx.SetGraphicsDescriptorSet(1, descHeap);

				ctx.Draw(3);
#else
				DescriptorSet uavHeap;
				uavHeap.Init2(ctx, resources.renderSystem().Library.RSDefault.GetDescHeap(1), 1, &allocator);
				uavHeap.SetUAVTexture(ctx, 0, resources.UAV(data.renderTargetObject, ctx));

				//ctx.ClearRenderTarget(resources.GetResource({ data.renderTargetObject }));

				ctx.SetComputeRootSignature(resources.renderSystem().Library.RSDefault);
				ctx.SetPipelineState(resources.GetPipelineState(SHADINGPASSCOMPUTE));
				ctx.SetComputeConstantBufferView(0, ConstantBufferDataSet{ cameraConstants, data.passConstants });
				ctx.SetComputeConstantBufferView(1, ConstantBufferDataSet{ passConstants, data.passConstants });
				ctx.SetComputeDescriptorSet(4, descHeap);
				ctx.SetComputeDescriptorSet(5, uavHeap);

				//ctx.TimeStamp(timeStats, 4);
				ctx.Dispatch({ WH[0] / 16, WH[0] / 16, 1 });
				ctx.AddUAVBarrier(resources.GetResource(data.renderTargetObject));
				//ctx.TimeStamp(timeStats, 5);

				//ctx.ResolveQuery(timeStats, 0, 8, resources.GetObjectResource(timingReadBack), 0);
				//ctx.QueueReadBack(timingReadBack);
				ctx.EndEvent_DEBUG();
				ctx.Dispatch({ WH[0] / 16, WH[0] / 16, 1 });
#endif

				//ctx.TimeStamp(timeStats, 4);
				//ctx.TimeStamp(timeStats, 5);

				//ctx.ResolveQuery(timeStats, 0, 8, resources.GetObjectResource(timingReadBack), 0);
				//ctx.QueueReadBack(timingReadBack);
				ctx.EndEvent_DEBUG();
			});

		return pass;
	}


	/************************************************************************************************/


	DEBUGVIS_DrawBVH& ClusteredRender::DEBUGVIS_DrawLightBVH(
		UpdateDispatcher&               dispatcher,
		FrameGraph&                     frameGraph,
		const CameraHandle              camera,
		ResourceHandle                  renderTarget,
		LightBufferUpdate&              lightBufferUpdate,
		ClusterDebugDrawMode            mode,
		iAllocator*                     tempMemory)
	{
		auto& lightBufferData = frameGraph.AddNode<DEBUGVIS_DrawBVH>(
			DEBUGVIS_DrawBVH{
				lightBufferUpdate
			},
			[&, this](FrameGraphNodeBuilder& builder, DEBUGVIS_DrawBVH& data)
			{
				data.lightBVH		= builder.ReadTransition(lightBufferUpdate.lightBVH,              DASNonPixelShaderResource);
				data.clusters		= builder.ReadTransition(lightBufferUpdate.clusterBufferObject,   DASNonPixelShaderResource);
				data.renderTarget	= builder.RenderTarget(renderTarget);
				data.indirectArgs	= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(512), DASUAV);
				data.counterBuffer	= builder.ReadTransition(lightBufferUpdate.counterObject,     DASNonPixelShaderResource);
				data.pointLights	= builder.ReadTransition(lightBufferUpdate.lightBufferObject, DASNonPixelShaderResource);
				data.camera			= camera;

				builder.SetDebugName(data.indirectArgs, "indirectArgs");

				builder.ReleaseVirtualResource(lightBufferUpdate.counterObject);
				builder.ReleaseVirtualResource(lightBufferUpdate.lightBVH);
				builder.ReleaseVirtualResource(lightBufferUpdate.lightLookupObject);
				builder.ReleaseVirtualResource(lightBufferUpdate.lightCounterObject);
				builder.ReleaseVirtualResource(lightBufferUpdate.argumentBufferObject);
			},
			[&, mode = mode](DEBUGVIS_DrawBVH& data, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				ProfileFunction();

				auto debugBVHVISPSO			= resources.GetPipelineState(LIGHTBVH_DEBUGVIS_PSO, allocator);
				auto debugClusterVISPSO		= resources.GetPipelineState(CLUSTER_DEBUGVIS_PSO, allocator);
				auto debugClusterArgsVISPSO	= resources.GetPipelineState(CLUSTER_DEBUGARGSVIS_PSO, allocator);
				auto debugLightVISPSO		= resources.GetPipelineState(CREATELIGHTDEBUGVIS_PSO, allocator);

				const auto cameraConstants = GetCameraConstants(data.camera);

				ctx.SetRenderTargets({ resources.GetResource(data.renderTarget) }, false);
				ctx.SetScissorAndViewports({ resources.GetResource(data.renderTarget) });

				const auto lightCount = data.lightBufferUpdateData.visableLights.size();

				struct ConstantsLayout
				{
					float4x4 proj;
					float4x4 View;
					float4x4 IView;
					uint2    LightMapWidthHeight;
					uint32_t lightCount;
				}constantsValues = {
					cameraConstants.Proj,
					cameraConstants.View,
					cameraConstants.ViewI,
					{ 0, 0 },
					(uint32_t)lightCount
				};

				CBPushBuffer            constantBuffer = resources.ReserveCB(1024);
				ConstantBufferDataSet   constants{ constantsValues, constantBuffer };

				auto getArgs = [&]()
				{
					DescriptorSet descHeap;
					descHeap.Init2(ctx, debugClusterArgsVISPSO->GetDescriptorSetLayout(0), 2, allocator);
					descHeap.SetStructuredResource(ctx, 0, resources.GetResource(data.counterBuffer), sizeof(uint32_t), 0);
					descHeap.NullFill(ctx, 2);

					DescriptorSet UAVHeap;
					UAVHeap.Init2(ctx, debugClusterArgsVISPSO->GetDescriptorSetLayout(1), 2, allocator);
					UAVHeap.SetUAVStructured(ctx, 0, resources.GetResource(data.indirectArgs), sizeof(uint32_t[4]), 0);
					UAVHeap.NullFill(ctx, 2);

					ctx.SetComputeDescriptorSet(4, descHeap);
					ctx.SetComputeDescriptorSet(5, UAVHeap);

					ctx.Dispatch(debugClusterArgsVISPSO, { 1, 1, 1 });
				};

				getArgs();

				DescriptorSet descHeap;
				descHeap.Init2(ctx, debugBVHVISPSO->GetDescriptorSetLayout(0), 3, allocator);
				descHeap.SetStructuredResource(ctx, 0, resources.NonPixelShaderResource(data.lightBVH, ctx), 4, 0);
				descHeap.SetStructuredResource(ctx, 1, resources.NonPixelShaderResource(data.clusters, ctx), sizeof(GPUCluster), 0);
				descHeap.SetStructuredResource(ctx, 2, resources.GetResource(data.pointLights), sizeof(float4[2]), 0);
				descHeap.NullFill(ctx, 2);

				DescriptorSet nullHeap;
				nullHeap.Init2(ctx, debugBVHVISPSO->GetDescriptorSetLayout(1), 2, allocator);
				nullHeap.NullFill(ctx, 2);

				ctx.SetGraphicsConstantBufferView(0, constants);
				ctx.SetGraphicsConstantBufferView(1, constants);
				ctx.SetGraphicsConstantBufferView(2, constants);

				ctx.SetInputPrimitive(INPUTPRIMITIVEPOINTLIST);
				ctx.SetGraphicsDescriptorSet(0, descHeap);
				ctx.SetGraphicsDescriptorSet(1, nullHeap);

				size_t accumlator	= 0u;
				size_t nodeCount	= uint32_t(std::ceilf(float(lightCount) / BVH_ELEMENT_COUNT));

				const uint32_t passCount = uint32_t(std::floor(std::log(lightCount) / std::log(BVH_ELEMENT_COUNT)));

				for (uint32_t I = 0; I < passCount; I++)
				{
					nodeCount    = uint32_t(std::floor(float(nodeCount) / BVH_ELEMENT_COUNT));
					accumlator  += nodeCount;
				}

				switch (mode)
				{
				case ClusterDebugDrawMode::BVH:
					ctx.SetPipelineState(debugBVHVISPSO);
					ctx.Draw(3);
					break;

				case ClusterDebugDrawMode::Clusters:
					ctx.SetPipelineState(debugClusterVISPSO);
					ctx.ExecuteIndirect(resources.IndirectArgs(data.indirectArgs, ctx), draw);
					break;

				case ClusterDebugDrawMode::Lights:
					ctx.SetPipelineState(debugLightVISPSO);
					ctx.Draw(lightCount);
					break;
				}
			});

		return lightBufferData;
	}


	/************************************************************************************************/


	void ClusteredRender::DEBUGVIS_BVH(
			UpdateDispatcher&               dispatcher,
			FrameGraph&                     frameGraph,
			SceneBVH&                       bvh,
			CameraHandle                    camera,
			ResourceHandle                  renderTarget,
			BVHVisMode                      mode,
			iAllocator*                     allocator)
	{
		struct DebugVisDesc
		{
			FrameResourceHandle             renderTargetObject;
		};

		struct Vertex {
			float4 Min;
			float4 Max;
			float3 Color;
		};


		frameGraph.AddNode<DebugVisDesc>(
			DebugVisDesc{},
			[&](FrameGraphNodeBuilder& builder, DebugVisDesc& desc)
			{
				desc.renderTargetObject = builder.RenderTarget(renderTarget);
			},
			[=, &bvh = bvh](DebugVisDesc& desc, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				auto drawElementsState  = resources.GetPipelineState(DEBUG_DrawBVH, allocator);

				const auto vertexCount      = bvh.elements.size() + bvh.nodes.size();
				const auto vertexBufferSize = vertexCount * sizeof(Vertex);
				auto constantBuffer         = resources.ReserveCB(1024);
				auto vertexBuffer           = resources.ReserveVB(vertexBufferSize);
				auto cameraConstants        = GetCameraConstants(camera);

				struct {
					float4x4 proj;
					float4x4 view;
				}   constantData = {
						cameraConstants.Proj,
						cameraConstants.View,
				};

				auto& VisibilityComponent = SceneVisibilityComponent::GetComponent();

				Vector<Vertex> verts{ &allocator };

				for (auto& bv : bvh.elements)
				{
					Vertex v;
					AABB aabb   = VisibilityComponent[bv.handle].GetAABB();
					v.Min       = aabb.Min;
					v.Max       = aabb.Max;
					v.Color     = WHITE;

					if(mode == BVHVisMode::BoundingVolumes || mode == BVHVisMode::Both)
						verts.push_back(v);
				}

				for (auto& bv : bvh.nodes)
				{
					Vertex v;
					auto aabb   = bv.boundingVolume;
					v.Min       = aabb.Min;
					v.Max       = aabb.Max;
					v.Color     = BLUE;

					if (mode == BVHVisMode::BVH || mode == BVHVisMode::Both)
						verts.push_back(v);
				}
				
				auto vertices       = VertexBufferDataSet{ verts.data(), verts.size() * sizeof(Vertex), vertexBuffer };
				auto constants      = ConstantBufferDataSet{ constantData, constantBuffer };
				auto renderTargets  = { resources.GetResource(desc.renderTargetObject) };

				ctx.SetRenderTargets(renderTargets, false);
				ctx.SetScissorAndViewports(renderTargets);

				ctx.SetPipelineState(drawElementsState);

				ctx.SetInputPrimitive(INPUTPRIMITIVEPOINTLIST);
				ctx.SetGraphicsConstantBufferView(0, constants);
				ctx.SetVertexBuffers({ vertices });

				ctx.Draw(verts.size());
			});
	}


	/************************************************************************************************/


	void  ClusteredRender::DEBUGVIS_GBuffer(
		UpdateDispatcher&	dispatcher,
		FrameGraph&			frameGraph,
		GBuffer&			gbuffer,
		ResourceHandle		renderTarget,
		const DepthBuffer&	depthTarget,
		GBufferDebugVisMode	mode,
		iAllocator&			allocator)
	{
		frameGraph.AddNode2(
			[&](FrameGraphNodeBuilder& builder)
			{
				builder.Requires(DEBUG_GBuffer);

				struct 
				{
				} argsOut{};

				builder.RenderTarget(renderTarget);
				builder.PixelShaderResource(gbuffer.MRIA);
				builder.PixelShaderResource(gbuffer.albedo);
				builder.PixelShaderResource(gbuffer.normal);
				builder.PixelShaderResource(depthTarget.Get());

				return argsOut;
			},
			[=, &gbuffer, &depthTarget](auto& args, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				static auto debugState = resources.GetPipelineState(DEBUG_GBuffer, allocator);

				ctx.BeginEvent_DEBUG("Shade_Debug");
				ctx.FlushBarriers(); // makes some warnings go away 
				ctx.SetPipelineState(debugState);
				ctx.SetRenderTargets({ renderTarget }, false);
				ctx.SetScissorAndViewports({ renderTarget });
				ctx.SetGraphicsDescriptorSet(0, gbuffer.GetView());
				ctx.SetGraphicsDescriptorSet(1, depthTarget.GetView());

				ctx.Draw(6);
				ctx.EndEvent_DEBUG();
			});
	}


}   /************************************************************************************************/



/**********************************************************************

Copyright (c) 2014-2026 Robert May

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**********************************************************************/
