#pragma once

#include "FrameGraph.hpp"
#include "OcclusionCulling.hpp"
#include "Scene.hpp"
#include "ShadowMapping.hpp"


namespace FlexKit
{   /************************************************************************************************/


	struct AnimationPoseUpload;
	struct BrushConstants;


	/************************************************************************************************/


	class GBuffer
	{
	public:
		GBuffer(const uint2 WH, IRenderSystem& RS_IN);

		~GBuffer();

		void			Resize(const uint2 WH);
		uint32_t		GetBufferedIdx() const noexcept;
		DescriptorRange	GetView() const noexcept;

		ResourceHandle albedo;	 // rgba_UNORM, Albedo + Metal
		ResourceHandle MRIA;	 // rgba_UNORM, Metal + roughness + IOR + ANISO
		ResourceHandle normal;	 // float16_RGBA

		DescriptorRange descriptors[3];
	};


	void ClearGBuffer(FrameGraph& frameGraph, GBuffer& gbuffer);


	/************************************************************************************************/


	struct GPUPointLightLayout
	{
		float4 KI;	// Color + intensity in W
		float4 P;	//
	};

	struct RG16LightMap
	{
		uint16_t offset = 0;
		uint16_t count = 0;
	};


	struct GPULight
	{
		float4 KI;
		float4 PositionR;
		float4 directionSpread;
		uint4  typeExtra;
	};

	struct GPUCluster
	{
		float3 Min;
		float3 Max;
	};


	struct LighBufferCPUUpdate
	{
		struct visableLightEntry
		{
			uint2				pixel;
			LightHandle	light;
			uint32_t			ID(uint2 wh) { return pixel[0] + pixel[1] * wh[0]; };
		};

		Vector<visableLightEntry> samples;

		uint2			viewSplits;
		float2			splitSpan;
		size_t			sceneLightCount;
		CameraHandle	camera;
		Scene*			scene;

		TextureBuffer				lightMapBuffer;
		Vector<uint32_t>			lightLists;
		Vector<GPUPointLightLayout>	pointLights;

		StackAllocator	tempMemory;
	};


	/************************************************************************************************/


	struct ComputeClusteredDeferredShadingDesc
	{
		LightGatherTask&	pointLightGather;
		GBuffer&			gbuffer;
		ResourceHandle		depthTarget;
		ResourceHandle		renderTarget;

		CameraHandle		activeCamera;
		iAllocator*			allocator;
	};


	/************************************************************************************************/


	struct ComputeTiledPass
	{
		ReserveConstantBufferFunction	constantBufferAllocator;
		LightGatherTask&				pointLights;

		uint3               dispatchDims;
		uint2               WH;
		CameraHandle        activeCamera;

		FrameResourceHandle albedoObject;
		FrameResourceHandle MRIAObject;
		FrameResourceHandle normalObject;
		FrameResourceHandle depthBufferObject;

		FrameResourceHandle lightBitBucketObject;
		FrameResourceHandle lightBuffer;

		FrameResourceHandle renderTargetObject;
		FrameResourceHandle tempBufferObject;

	};

	struct GBufferPass
	{
		GBuffer&					gbuffer;
		GatherPassesTask&			passes;
		UpdateTask*					occlusionIDUpdate = nullptr;
	    CameraHandle				camera;

		const ResourceAllocation*	animationResources;
		PassHistory*				history;

		FrameResourceHandle AlbedoTargetObject;		// RGBA8
		FrameResourceHandle NormalTargetObject;		// RGBA16Float
		FrameResourceHandle MRIATargetObject;

		FrameResourceHandle depthBufferTargetObject;
		FrameResourceHandle predicateBufferObject;

		FrameGraphNodeHandle nodeHandle;
	};

	struct GBufferPass2
	{
		GBufferPass*					pass1				= nullptr;
		struct OcclusionCullingResults*	occlusionResults	= nullptr;
	};

	struct LightBufferUpdate 
	{
		~LightBufferUpdate()
		{
			ProfileFunction();
		}

		const Vector<LightHandle>&	visableLights;
		FrameResourceHandle			shadowMatrices;

		CameraHandle				camera;
		IndirectLayout&				indirectLayout;

		const size_t counterOffset = 0;

		FrameResourceHandle	lightLists;

		FrameResourceHandle	lightListBuffer;
		FrameResourceHandle	lightBufferObject;
		FrameResourceHandle	lightBVH;
		FrameResourceHandle	lightLookupObject;
		FrameResourceHandle	lightCounterObject;
		FrameResourceHandle	lightResolutionObject;

		ReadBackResourceHandle  readBackHandle;

		FrameResourceHandle	clusterBufferObject;

		FrameResourceHandle	counterObject;
		FrameResourceHandle	depthBufferObject;
		FrameResourceHandle	indexBufferObject;
		FrameResourceHandle argumentBufferObject;
	};


	struct ClusteredDeferredShading
	{
		GBufferPass&			gbuffer;
		const LightGatherTask&	lights;
		LightBufferUpdate&		lightPass;
		ShadowMapPassData&		shadowPass;

		const Vector<LightHandle>* pointLightHandles;

		CBPushBuffer            passConstants;
		VBPushBuffer            passVertices;

		FrameResourceHandle     AlbedoTargetObject;     // RGBA8
		FrameResourceHandle     NormalTargetObject;     // RGBA16Float
		FrameResourceHandle     MRIATargetObject;
		FrameResourceHandle     depthBufferTargetObject;
		FrameResourceHandle     lightMapObject;
		FrameResourceHandle     lightListBuffer;
		FrameResourceHandle     lightLists;

		FrameResourceHandle		pointLightBufferObject;
		FrameResourceHandle     renderTargetObject;
	};


	struct DEBUGVIS_DrawBVH
	{
		LightBufferUpdate&              lightBufferUpdateData;

		FrameResourceHandle	            lightBVH;
		FrameResourceHandle	            clusters;
		FrameResourceHandle             renderTarget;
		FrameResourceHandle	            pointLights;

		FrameResourceHandle             indirectArgs;
		FrameResourceHandle             counterBuffer;

		CameraHandle			        camera;
	};


	/************************************************************************************************/


	struct BrushConstants;

	struct MarkClustersPass
	{
		//BrushConstants&					entityConstants;
		CameraHandle					camera;
		FrameResourceHandle				clustersObject;
	};


	/************************************************************************************************/


	struct OcclusionCullingResults
	{
		const GatherPassesTask&	passes;
		PassHistory&			occlusionHistory;

		FrameResourceHandle	occlusionPrev;
		FrameResourceHandle	occlusionStaging;
		FrameResourceHandle	depthBuffer;

		FrameResourceHandle		pass2Predicates = InvalidHandle;
		FrameGraphNodeHandle	nodeHandle;
	};


	/************************************************************************************************/


	constexpr PSOHandle LIGHTPREPASS                    = PSOHandle(GetTypeGUID(LIGHTPREPASS));
	constexpr PSOHandle CREATECLUSTERS                  = PSOHandle(GetTypeGUID(CREATECLUSTERS));
	constexpr PSOHandle CREATECLUSTERBUFFER             = PSOHandle(GetTypeGUID(CREATECLUSTERBUFFER));
	constexpr PSOHandle CLEARCOUNTERSPSO                = PSOHandle(GetTypeGUID(CLEARCOUNTERSPSO));
	constexpr PSOHandle CREATECLUSTERLIGHTLISTS         = PSOHandle(GetTypeGUID(CREATECLUSTERLIGHTLISTS));

	constexpr PSOHandle CREATELIGHTBVH_PHASE1           = PSOHandle(GetTypeGUID(CREATELIGHTPVH1123));
	constexpr PSOHandle CREATELIGHTBVH_PHASE2           = PSOHandle(GetTypeGUID(CREATELIGHTPVH2));
	constexpr PSOHandle LIGHTBVH_DEBUGVIS_PSO           = PSOHandle(GetTypeGUID(LIGHTBVH_DEBUGVIS_PSO));
	constexpr PSOHandle CLUSTER_DEBUGVIS_PSO            = PSOHandle(GetTypeGUID(CLUSTER_DEBUGVIS_PSO));
	constexpr PSOHandle CLUSTER_DEBUGARGSVIS_PSO        = PSOHandle(GetTypeGUID(CLUSTER_DEBUGARGSVIS_PSO));
	constexpr PSOHandle CREATELIGHTLISTARGS_PSO         = PSOHandle(GetTypeGUID(CREATELIGHTLISTARGS_POS));
	constexpr PSOHandle CREATELIGHTDEBUGVIS_PSO         = PSOHandle(GetTypeGUID(CREATELIGHTDEBUGVIS_PSO));
	constexpr PSOHandle RESOLUTIONMATCHSHADOWMAPS       = PSOHandle(GetTypeGUID(RESOLUTIONMATCHSHADOWMAPS));
	constexpr PSOHandle CLEARSHADOWRESOLUTIONBUFFER     = PSOHandle(GetTypeGUID(CLEARSHADOWRESOLUTIONBUFFER));
	constexpr PSOHandle COMPUTETILEDSHADINGPASS         = PSOHandle(GetTypeGUID(COMPUTETILEDSHADINGPASS));

	constexpr PSOHandle GBUFFERPASSSTATIC               = PSOHandle(GetTypeGUID(GBUFFERPASSSTATIC));
	constexpr PSOHandle GBUFFERPASSSKINNED				= PSOHandle(GetTypeGUID(GBUFFERPASSSKINNED));
	constexpr PSOHandle SHADINGPASS                     = PSOHandle(GetTypeGUID(SHADINGPASS));
	constexpr PSOHandle SHADINGPASSCOMPUTE              = PSOHandle(GetTypeGUID(SHADINGPASSCOMPUTE));

	constexpr PSOHandle GBUFFERPASSSTATICWIREFRAME		= PSOHandle(GetTypeGUID(GBUFFERPASSSTATICWIREFRAME));

	constexpr PSOHandle DEBUG_DrawBVH					= PSOHandle(GetTypeGUID(DEBUG_DrawBVH1));
	constexpr PSOHandle DEBUG_GBuffer					= PSOHandle(GetTypeGUID(DEBUG_GBuffer));

	constexpr PSOHandle OCCLUSIONQUERYREDUCEPSO			= PSOHandle(GetTypeGUID(OCCLUSIONQUERYREDUCEPSO));
	constexpr PSOHandle OCCLUSIONQUERYPSO				= PSOHandle(GetTypeGUID(OCCLUSIONQUERYPSO));
	constexpr PSOHandle OCCLUSIONINSTANCEDQUERYPSO		= PSOHandle(GetTypeGUID(OCCLUSIONINSTANCEDQUERYPSO));


	/************************************************************************************************/


	enum class ClusterDrawMode
	{
	    Normal, 
		Wireframe,
	};

	enum class ClusterDebugDrawMode
	{
		BVH,
		Lights,
		Clusters
	};

	enum class BVHVisMode
	{
		Both,
		BVH,
		BoundingVolumes
	};

	enum class DebugVisMode
	{
		Disabled,
		ClusterVIS,
		BVHVIS
	};

	enum class GBufferDebugVisMode
	{
		Disabled,
		Normals,
		Position,
		Clusters
	};


	constexpr PassHandle GBufferStaticPassID		= PassHandle{ GetCRCGUID(PBR_CLUSTERED_DEFERRED_STATIC) };
	constexpr PassHandle GBufferAnimatedPassID		= PassHandle{ GetCRCGUID(PBR_CLUSTERED_DEFERRED_ANIMATED) };


	/************************************************************************************************/


	

	class ClusteredRender
	{
	public:

		ClusteredRender(IRenderSystem&, iAllocator& persistent);


		TypeErasedCallable<void (FrameGraph&), 64>
			CreateClusterBuffer(IRenderSystem&					renderSystem,
								uint2							WH,
								CameraHandle					camera,
				                PoolAllocatorInterface&			UAVPool);


		GBufferPass& FillGBuffer1(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								GatherPassesTask&				passes,
                                UpdateTask&						constantsUpdate,
								const CameraHandle				camera,
								GBuffer&						gbuffer,
								ResourceHandle					depthTarget,
								PassHistory*					passHistory,
								const ResourceAllocation&		animationResources,
								iAllocator*						allocator);

		
		OcclusionCullingResults& OcclusionCulling(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
			                    GBufferPass&					gbufferPass,
								PassHistoryTable&				occlusionTable,
								ResourceHandle					depthBuffer,
								ThreadSafeAllocator&			temporary);


		GBufferPass2& FillGBuffer2(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								GBufferPass&					pass1,
			                    OcclusionCullingResults&		occlusionPass,
								iAllocator*						allocator);


		void MarkClusters_Pass(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								CameraHandle					camera,
								ResourceHandle					renderTarget,
								GatherPassesTask&				passes,
								iAllocator*						allocator);


		LightBufferUpdate& UpdateLightBuffers(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						graph,
								const CameraHandle				camera,
								const Scene&					scene,
								const GatherVisibleLightsTask&	visibleLights,
								ResourceHandle					depthBuffer,
								iAllocator*						tempMemory,
								bool							releaseTemporaries = true);


		ClusteredDeferredShading& ClusteredShading(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								ShadowMapPassData&				shadowMaps,
								LightGatherTask&				lightGather,
								GBufferPass&					gbufferPass,
								ResourceHandle					depthTarget,
								ResourceHandle					renderTarget,
								LightBufferUpdate&				lightPass,
								float							t,
								iAllocator*						allocator);


		DEBUGVIS_DrawBVH& DEBUGVIS_DrawLightBVH(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								const CameraHandle				camera,
								ResourceHandle					renderTarget,
								LightBufferUpdate&				lightBufferUpdate,
								ClusterDebugDrawMode			mode,
								iAllocator*						tempMemory);


		void DEBUGVIS_BVH(
								UpdateDispatcher&				dispatcher,
								FrameGraph&						frameGraph,
								SceneBVH&						bvh,
								CameraHandle					camera,
								ResourceHandle					renderTarget,
								BVHVisMode						mode,
								iAllocator*						allocator);


		void DEBUGVIS_GBuffer(
			                    UpdateDispatcher&	dispatcher,
			                    FrameGraph&			frameGraph,
			                    GBuffer&			gbuffer,
			                    ResourceHandle		renderTarget,
			                    const struct DepthBuffer& depthTarget,
			                    GBufferDebugVisMode	mode,
			                    iAllocator&			allocator);

		ClusterDrawMode mode = ClusterDrawMode::Normal;

	private:
		const IPipelineInterface*	rootSignature;
		const IPipelineInterface* 	markClustersSignature;


		ResourceHandle	clusterBuffer = InvalidHandle;
		IndirectLayout	dispatch;
		IndirectLayout	gather;
		IndirectLayout	draw;


		static LoadPipelineStateRes CreateLightPassPSO                  (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateGBufferPassPSO				(IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateGBufferWireframePassPSO		(IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateGBufferSkinnedPassPSO         (IRenderSystem& RS, iAllocator&);
			   LoadPipelineStateRes CreateDeferredShadingPassPSO        (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateDeferredShadingPassComputePSO (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateComputeTiledDeferredPSO       (IRenderSystem& RS, iAllocator&);

		static LoadPipelineStateRes CreateOcclusionQueryPSO				(IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateOcclusionQueryInstancedPSO	(IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateOcclusionCullingReducePSO		(IRenderSystem& RS, iAllocator&);

		static LoadPipelineStateRes CreateLight_DEBUGARGSVIS_PSO    (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateLightBVH_PHASE1_PSO       (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateLightBVH_PHASE2_PSO       (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateLightBVH_DEBUGVIS_PSO     (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateLightListArgs_PSO         (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateCluster_DEBUGVIS_PSO      (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateCluster_DEBUGARGSVIS_PSO  (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateClusterLightListsPSO      (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateResolutionMatch_PSO       (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateClearResolutionMatch_PSO  (IRenderSystem& RS, iAllocator&);

		static LoadPipelineStateRes CreateClustersPSO               (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateClusterBufferPSO          (IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateClearClusterCountersPSO   (IRenderSystem& RS, iAllocator&);

		static LoadPipelineStateRes CreateBVHDEBUG					(IRenderSystem& RS, iAllocator&);
		static LoadPipelineStateRes CreateGBufferDEBUG              (IRenderSystem& RS, iAllocator&);
	};
}


/**********************************************************************

Copyright (c) 2014-2022 Robert May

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
