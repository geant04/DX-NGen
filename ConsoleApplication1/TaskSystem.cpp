#include "TaskSystem.h"
#include "Pipeline.h"
#include "RootSignature.h"
#include "Mesh.h"
#include "RenderBackend.h"
#include "Settings.h"
#include "Volumetrics.h"
#include <iostream>
#include <windowsx.h>

const bool testIndirectDraw = true;
const bool disableSky = false;
const bool disableShadows = false;
const bool drawVolumetrics = false;
const bool enableFXAA = true;
const bool enableTonemap = true;
const bool enableDebugView = false;
const bool makeLightsMoveHackByUsingFXAA = true;
const bool clusterLights = true;

static void BuildPathtracerTaskSystemInternal( MinimalDXApp* app, Gfx::Texture* inOutTexture, 
	Gfx::Sampler* bilinearSamplerClamp, Gfx::RenderTarget* screenRenderTarget, Gfx::Buffer* cameraDataBuffer, 
	unsigned int screenWidth, unsigned int screenHeight )
{
	std::shared_ptr<ComputeTask> pathTraceTask = std::make_shared<ComputeTask>();
	{
		pathTraceTask->readWriteTextures.push_back( inOutTexture );
		pathTraceTask->constantBuffers.push_back( cameraDataBuffer );

		pathTraceTask->initResources.csAssetName = "csPathTracer.hlsl";
		pathTraceTask->initResources.entryPoint = "CSMain";
		pathTraceTask->initResources.dispatchWidth = ( screenWidth + 7 ) / 8; // hardcoded (8, 8, 1) dims
		pathTraceTask->initResources.dispatchHeight = ( screenHeight + 7 ) / 8;
	}

	if ( !Gfx::CreateComputeTask( app, pathTraceTask.get() ) )
	{
		return;
	}

	app->pathTracingTasks.push_back( pathTraceTask );
	app->pathTracingTasks.push_back( UavToSrv(  inOutTexture ) );
	app->pathTracingTasks.push_back( drawToScreen( app, inOutTexture, bilinearSamplerClamp, cameraDataBuffer, screenRenderTarget ) );
	app->pathTracingTasks.push_back( SrvToUav(  inOutTexture ) );
}

static void BuildTaskSystemInternal( MinimalDXApp* app )
{
	ComPtr<ID3D12Device>& device = app->device;
	Gfx::Resources& resources = app->resources;

	const uint32_t screenTextureMips = 1;
	const uint32_t screenTextureSamples = 1;
	const uint32_t screenWidth = app->windowProperties.mWidth;
	const uint32_t screenHeight = app->windowProperties.mHeight;

	{
		// This is some incredibly dangerous code... that shouldn't really be called here
		app->cameraConstants.invScreenWidth = 1.0f / static_cast<float>( screenWidth );
		app->cameraConstants.invScreenHeight = 1.0f / static_cast<float>( screenHeight );
	}

	const DXGI_FORMAT screenFormat = DXGI_FORMAT_R16G16B16A16_UNORM;
	const DXGI_FORMAT ldrFormat = DXGI_FORMAT_R10G10B10A2_UNORM;

	Gfx::Texture* screenTexture = Gfx::AddTexture( &resources );
	Gfx::Texture* sceneDepthTexture = Gfx::AddTexture( &resources );

	Gfx::Sampler* bilinearSamplerClamp = Gfx::AddSampler( &resources );
	Gfx::Sampler* pcfShadowSampler = Gfx::AddSampler( &resources );
	Gfx::Sampler* pointSampler = Gfx::AddSampler( &resources );
	Gfx::RenderTarget* screenRenderTarget = Gfx::AddRenderTarget( &resources );

	Gfx::Buffer* cameraDataBuffer = Gfx::AddBuffer( &resources );

	{
		// BindRenderTargets should be able to handle outputToBackbuffer, so this stuff below should be unnecessary
		screenRenderTarget->rtvTexture = screenTexture;
		screenRenderTarget->viewportWidth = screenWidth;
		screenRenderTarget->viewportHeight = screenHeight;
		screenRenderTarget->scissorWidth = screenWidth;
		screenRenderTarget->scissorHeight = screenHeight;
	}
	{
		bilinearSamplerClamp->filterMode = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
		bilinearSamplerClamp->addressMode = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;

		pcfShadowSampler->filterMode = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
		pcfShadowSampler->comparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
		pcfShadowSampler->addressMode = D3D12_TEXTURE_ADDRESS_MODE_BORDER;

		pointSampler->filterMode = D3D12_FILTER_MIN_MAG_MIP_POINT;
		pointSampler->addressMode = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	}
	
	resources.globalTestCube.mesh = resources.globalTestCubeMesh;

	Model* testFloorModel = Gfx::AddModel( &resources );
	testFloorModel->mesh = resources.globalTestCube.mesh;

	Model* fullScreenTriangle = Gfx::AddModel( &resources );
	fullScreenTriangle = &resources.globalTestTriangle;

	Gfx::CreateRWTexture( device, screenTexture, &resources, screenWidth, screenHeight, screenFormat, screenTextureMips );
	Gfx::CreateReadTexture( device, screenTexture, &resources, screenWidth, screenHeight, screenFormat, screenTextureMips );
	Gfx::CreateDepthTexture( device, sceneDepthTexture, &resources, screenWidth, screenHeight, DXGI_FORMAT_D32_FLOAT, 1 );
	Gfx::CreateReadTexture( device, sceneDepthTexture, &resources, screenWidth, screenHeight, DXGI_FORMAT_R32_FLOAT, 1 );
	Gfx::CreateConstantBuffer( device, cameraDataBuffer, &resources, &app->cameraConstants, (sizeof(CameraConstants) + 255 & ~255), sizeof( CameraConstants ) );
	Gfx::CreateRTV( device, screenTexture, &resources, screenWidth, screenHeight, screenFormat, screenTextureMips );
	
	cameraDataBuffer->isDynamic = true;
	
	// Scratch buffer used for all sorts of purposes
	Gfx::Texture* outBuffer = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( device, outBuffer, &resources, screenWidth, screenHeight, screenFormat, 1 );
	Gfx::CreateReadTexture( device, outBuffer, &resources, screenWidth, screenHeight, screenFormat, 1 );

	BuildPathtracerTaskSystemInternal( app, 
		screenTexture, 
		bilinearSamplerClamp, 
		screenRenderTarget, 
		cameraDataBuffer, 
		screenWidth, screenHeight );

	const unsigned int shadowMapSize = 2048;
	Gfx::Texture* sunShadowMap = Gfx::AddTexture( &resources );
	Gfx::CreateDepthTexture( device, sunShadowMap, &resources, shadowMapSize, shadowMapSize, DXGI_FORMAT_D32_FLOAT, 1 );
	Gfx::CreateReadTexture( device, sunShadowMap, &resources, shadowMapSize, shadowMapSize, DXGI_FORMAT_R32_FLOAT, 1 );

	const unsigned int esmShadowMapSize = shadowMapSize >> 2;
	Gfx::Texture* esmShadowMap = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( device, esmShadowMap, &resources, esmShadowMapSize, esmShadowMapSize, DXGI_FORMAT_R32_FLOAT, 1 );
	Gfx::CreateReadTexture( device, esmShadowMap, &resources, esmShadowMapSize, esmShadowMapSize, DXGI_FORMAT_R32_FLOAT, 1 );

	MAKE_TASK( DrawTask, drawSky );
	{
		drawSky->model = fullScreenTriangle;
		drawSky->constantBuffers.push_back( cameraDataBuffer );
		drawSky->initResources.vertexShaderName = "vsTriangle.hlsl";
		drawSky->initResources.pixelShaderName = "sky.hlsl";

		drawSky->drawTaskID = 420;

		drawSky->clearRenderTarget = false;
		drawSky->depthTest = false;
		drawSky->outputToBackBuffer = false;
		drawSky->BindRenderTargets( { screenRenderTarget }, nullptr, &resources );
	}

	if ( !Gfx::CreateDrawTask( app, drawSky.get() ) )
	{
		return;
	}

	{
		// Geometry draw
		app->tasks.push_back( SrvToRtv( screenTexture ) );
		
		if ( !disableSky )
		{
			app->tasks.push_back( drawSky );
		}
	}

	// Indirect draws for our world-geometry
	Gfx::Buffer* scenePointLightsBuffer = app->scene.scenePointLights;

	{
		Gfx::Buffer* transformBuffer = Gfx::AddBuffer( &resources );
		transformBuffer->resource = app->scene.transformBuffer;
		transformBuffer->numElements = app->scene.transformCount;
		transformBuffer->structuredByteStride = sizeof( TransformData );
		Gfx::CreateSRVBuffer( device, transformBuffer, &resources );

		Gfx::Buffer* opaqueTransformIndexOffsetBuffer = app->scene.opaquePass.transformIndexOffsets;
		Gfx::Buffer* opaqueIndirectDrawArgsBuffer = app->scene.opaquePass.indirectCommandBuffer;
		Gfx::Buffer* opaqueTransformBatchIdsBuffer = app->scene.opaquePass.transformBatchIds;
		Gfx::Buffer* transTransformIndexOffsetBuffer = app->scene.transparentPass.transformIndexOffsets;
		Gfx::Buffer* transTransformDrawArgsBuffer = app->scene.transparentPass.indirectCommandBuffer;
		Gfx::Buffer* sceneClustersBuffer = app->scene.pointLightClusters;
		Gfx::Buffer* debugBboxBuffer = app->scene.debugBboxClusters;
		unsigned int numBatches = app->scene.opaquePass.commands.size();

		MAKE_TASK( DrawTask, drawShadows );
		{
			Gfx::Buffer* shadowCameraData = Gfx::AddBuffer( &resources );
			Gfx::CreateConstantBuffer( device, shadowCameraData, &resources, 
				&drawShadows->drawConstants, (sizeof(CameraConstants) + 255 & ~255), sizeof( CameraConstants ) );
			shadowCameraData->isDynamic = true;

			drawShadows->pass = &app->scene.shadowPass;
			drawShadows->constantBuffers.push_back( shadowCameraData );
			drawShadows->readBuffers.push_back( transformBuffer );
			drawShadows->readBuffers.push_back( opaqueTransformIndexOffsetBuffer );
			drawShadows->initResources.vertexShaderName = "vsIndirectGeometry.hlsl";
			drawShadows->initResources.pixelShaderName = nullptr;
			drawShadows->clearDepth = true;
			drawShadows->depthTest = true;
			drawShadows->viewportWidth = shadowMapSize;
			drawShadows->viewportHeight = shadowMapSize;
			drawShadows->BindRenderTargets( {}, sunShadowMap, &resources );
		}

		if ( !Gfx::CreateDrawTask( app, drawShadows.get() ) )
		{
			return;
		}

		MAKE_TASK( ComputeTask, buildEsmShadowMap );
		{
			buildEsmShadowMap->readWriteTextures.push_back( esmShadowMap );
			buildEsmShadowMap->readTextures.push_back( sunShadowMap );
			buildEsmShadowMap->staticSamplers.push_back( pointSampler );

			buildEsmShadowMap->initResources.csAssetName = "csEsm.hlsl";
			buildEsmShadowMap->initResources.entryPoint = "main";
			buildEsmShadowMap->initResources.dispatchWidth = ( esmShadowMapSize + 7 ) / 8;
			buildEsmShadowMap->initResources.dispatchHeight = ( esmShadowMapSize + 7 ) / 8;
		}

		if ( !Gfx::CreateComputeTask( app, buildEsmShadowMap.get() ) )
		{
			return;
		}

		MAKE_TASK( ComputeTask, drawOpaqueCull );
		{
			drawOpaqueCull->readBuffers.push_back( transformBuffer );
			drawOpaqueCull->readBuffers.push_back( opaqueTransformBatchIdsBuffer );
			drawOpaqueCull->writeBuffers.push_back( opaqueTransformIndexOffsetBuffer );
			drawOpaqueCull->writeBuffers.push_back( opaqueIndirectDrawArgsBuffer );
			drawOpaqueCull->constantBuffers.push_back( cameraDataBuffer );
			
			unsigned int numElements = app->scene.opaquePass.batchIds.size();
			drawOpaqueCull->initResources.csAssetName = "csCull.hlsl";
			drawOpaqueCull->initResources.entryPoint = "main";
			drawOpaqueCull->initResources.dispatchWidth = ( numElements + 63 ) / 64;
			drawOpaqueCull->initResources.dispatchHeight = 1;
		}

		if ( !Gfx::CreateComputeTask( app, drawOpaqueCull.get() ) )
		{
			return;
		}

		MAKE_TASK( ComputeTask, clusterPointLights );
		{
			clusterPointLights->readBuffers.push_back( scenePointLightsBuffer );
			clusterPointLights->constantBuffers.push_back( cameraDataBuffer );
			clusterPointLights->writeBuffers.push_back( sceneClustersBuffer );
			clusterPointLights->writeBuffers.push_back( debugBboxBuffer );

			const ClusterParams clusterParams = app->scene.clusterParams;

			clusterPointLights->initResources.csAssetName = "csCluster.hlsl";
			clusterPointLights->initResources.entryPoint = "cs_main";
			clusterPointLights->initResources.dispatchWidth = ( clusterParams.numClustersX + 15 ) / 16;
			clusterPointLights->initResources.dispatchHeight = ( clusterParams.numClustersY + 7 ) / 8;;
			clusterPointLights->initResources.dispatchDepth = ( clusterParams.numClustersZ + 1 ) / 2;;
		}

		if ( !Gfx::CreateComputeTask( app, clusterPointLights.get() ) )
		{
			return;
		}

		// WARNING: UNUSED
		std::shared_ptr<DrawTask> drawPrepass = std::make_shared<DrawTask>();
		{
			drawPrepass->pass = &app->scene.opaquePass;
			drawPrepass->constantBuffers.push_back( cameraDataBuffer );
			drawPrepass->readBuffers.push_back( transformBuffer );
			drawPrepass->readBuffers.push_back( opaqueTransformIndexOffsetBuffer );
			drawPrepass->initResources.vertexShaderName = "vsIndirectGeometry.hlsl";
			drawPrepass->initResources.pixelShaderName = nullptr;
			drawPrepass->clearDepth = true;
			drawPrepass->depthTest = true;
			drawPrepass->viewportWidth = screenWidth;
			drawPrepass->viewportHeight = screenHeight;
			drawPrepass->BindRenderTargets( {}, sceneDepthTexture, &resources );
		}

		if ( !Gfx::CreateDrawTask( app, drawPrepass.get() ) )
		{
			return;
		}
		
		MAKE_TASK( DrawTask, drawOpaque );
		{
			drawOpaque->pass = &app->scene.opaquePass;
			drawOpaque->constantBuffers.push_back( cameraDataBuffer );
			drawOpaque->readBuffers.push_back( transformBuffer );
			drawOpaque->readBuffers.push_back( opaqueTransformIndexOffsetBuffer );
			drawOpaque->readBuffers.push_back( scenePointLightsBuffer );
			drawOpaque->readBuffers.push_back( sceneClustersBuffer );
			drawOpaque->readTextures.push_back( sunShadowMap );
			drawOpaque->staticSamplers.push_back( bilinearSamplerClamp );
			drawOpaque->staticSamplers.push_back( pcfShadowSampler );
			drawOpaque->initResources.vertexShaderName = "vsIndirectGeometry.hlsl";
			drawOpaque->initResources.pixelShaderName = "psLitGeometry.hlsl";
			drawOpaque->clearRenderTarget = disableSky;
			drawOpaque->clearDepth = true;
			drawOpaque->depthTest = true;
			drawOpaque->outputToBackBuffer = false;
			drawOpaque->BindRenderTargets( { screenRenderTarget }, sceneDepthTexture, &resources );
		}

		if ( !Gfx::CreateDrawTask( app, drawOpaque.get() ) )
		{
			return;
		}

		// Culling
		if ( true )
		{
			app->tasks.push_back( SrvToUav( opaqueTransformIndexOffsetBuffer ) );
			app->tasks.push_back( IndirectToUav( opaqueIndirectDrawArgsBuffer ) );
			app->tasks.push_back( clearDrawArgs( app, 
				opaqueIndirectDrawArgsBuffer, numBatches ) );
			app->tasks.push_back( UavBarrier( opaqueIndirectDrawArgsBuffer->resource ) );
			app->tasks.push_back( drawOpaqueCull );
			app->tasks.push_back( UavToIndirect( opaqueIndirectDrawArgsBuffer ) );
			app->tasks.push_back( UavToSrv( opaqueTransformIndexOffsetBuffer ) );
		}
		if ( clusterLights )
		{
			app->tasks.push_back( SrvToUav( sceneClustersBuffer ) );
			app->tasks.push_back( clusterPointLights );
			app->tasks.push_back( UavToSrv( sceneClustersBuffer ) );
		}

		if ( !disableShadows )
		{
			app->tasks.push_back( drawShadows );
		}

		app->tasks.push_back( DepthToSrv( sunShadowMap ) );

		if ( !disableShadows )
		{
			app->tasks.push_back( buildEsmShadowMap );

			// Blur pass needs to be moved/shoved somewhere else!!!
			if ( true )
			{
				Gfx::Texture* blurredEsmScratch = Gfx::AddTexture( &app->resources );
				Gfx::CreateRWTexture( app->device, blurredEsmScratch, &app->resources, esmShadowMap->width, esmShadowMap->height, DXGI_FORMAT_R32_FLOAT, 1 );
				Gfx::CreateReadTexture( app->device, blurredEsmScratch, &app->resources, esmShadowMap->width, esmShadowMap->height, DXGI_FORMAT_R32_FLOAT, 1 );

				MAKE_TASK( ComputeTask, blurEsmMapHorizontal );
				{
					blurEsmMapHorizontal->readTextures.push_back( esmShadowMap );
					blurEsmMapHorizontal->readWriteTextures.push_back( blurredEsmScratch );
					blurEsmMapHorizontal->staticSamplers.push_back( bilinearSamplerClamp );
					blurEsmMapHorizontal->initResources.csAssetName = "csBlur.hlsl";
					blurEsmMapHorizontal->initResources.entryPoint = "box_filter_horizontal_pass";
					blurEsmMapHorizontal->initResources.dispatchWidth = ( esmShadowMap->width + 7 ) / 8;
					blurEsmMapHorizontal->initResources.dispatchHeight = ( esmShadowMap->width + 7 ) / 8;
					blurEsmMapHorizontal->initResources.dispatchDepth = 1;
				}

				MAKE_TASK( ComputeTask, blurEsmMapVertical );
				{
					blurEsmMapVertical->readTextures.push_back( blurredEsmScratch );
					blurEsmMapVertical->readWriteTextures.push_back( esmShadowMap );
					blurEsmMapVertical->staticSamplers.push_back( bilinearSamplerClamp );
					blurEsmMapVertical->initResources.csAssetName = "csBlur.hlsl";
					blurEsmMapVertical->initResources.entryPoint = "box_filter_vertical_pass";
					blurEsmMapVertical->initResources.dispatchWidth = ( esmShadowMap->width + 7 ) / 8;
					blurEsmMapVertical->initResources.dispatchHeight = ( esmShadowMap->width + 7 ) / 8;
					blurEsmMapVertical->initResources.dispatchDepth = 1;
				}

				if ( !Gfx::CreateComputeTask( app, blurEsmMapHorizontal.get() ) )
				{
					return;
				}

				if ( !Gfx::CreateComputeTask( app, blurEsmMapVertical.get() ) )
				{
					return;
				}

				app->tasks.push_back( UavToSrv( esmShadowMap ) );
				app->tasks.push_back( blurEsmMapHorizontal );
				app->tasks.push_back( UavToSrv( blurredEsmScratch ) );
				app->tasks.push_back( SrvToUav( esmShadowMap ) );
				app->tasks.push_back( blurEsmMapVertical );
				app->tasks.push_back( SrvToUav( blurredEsmScratch ) );
			}
		}

		app->tasks.push_back( drawOpaque );
	}

	app->tasks.push_back( RtvToSrv( screenTexture ) );

	Gfx::Texture* volumetricsPostCompositeScene = outBuffer;

	PostChain post { app->tasks, screenTexture, outBuffer }; 

	if ( drawVolumetrics )
	{
		app->tasks.push_back( DepthToSrv( sceneDepthTexture ) );

		app->tasks.push_back( UavToSrv( esmShadowMap ) );
		BuildVolumetricsTasks( app, cameraDataBuffer, scenePointLightsBuffer, esmShadowMap, sceneDepthTexture, bilinearSamplerClamp );
		app->tasks.push_back( SrvToUav( esmShadowMap ) );

		post.Begin();

		DrawVolumetrics( 
			app, 
			cameraDataBuffer, 
			nullptr, 
			nullptr, 
			bilinearSamplerClamp, 
			screenRenderTarget, 
			post.in, // SRV
			post.out, // UAV
			sceneDepthTexture );

		post.End();

		app->tasks.push_back( SrvToDepth( sceneDepthTexture ) );
	}

	Pass& volumetricPass = app->scene.transparentPass;
	Gfx::RenderableObject* testFroxel = nullptr; 
	
	if ( volumetricPass.objects.empty() )
	{
		return;
	}

	testFroxel = volumetricPass.objects[0];
	Gfx::VolumetricInfo& volumetricInfo = testFroxel->volumetricInfo;

	Gfx::RenderTarget* debugRenderTarget = Gfx::AddRenderTarget( &resources );

	MAKE_TASK( DrawTask, drawDebugView );
	{
		// Gfx::CreateReadTexture( device, scratchBuffer, &resources, screenWidth, screenHeight, DXGI_FORMAT_R8_UNORM, 1 );
		drawDebugView->model = fullScreenTriangle;
		drawDebugView->initResources.vertexShaderName = "vsTriangle.hlsl";
		drawDebugView->initResources.pixelShaderName = "psDebug.hlsl";

		drawDebugView->clearRenderTarget = false;
		drawDebugView->clearDepth = false;
		drawDebugView->depthTest = false;
		drawDebugView->outputToBackBuffer = true;

		// Gfx::CreateReadTexture( device, sunShadowMap, &resources, screenWidth, screenHeight, DXGI_FORMAT_R32_FLOAT, 1 );
		drawDebugView->readTextures.push_back( volumetricInfo.raymarchedTexture );
		drawDebugView->staticSamplers.push_back( bilinearSamplerClamp );

		debugRenderTarget->rtvTexture = screenTexture;
		debugRenderTarget->viewportWidth = static_cast<unsigned int>( 640.0f * 0.66f );
		debugRenderTarget->viewportHeight = static_cast<unsigned int>( 360.0f * 0.66f );
		debugRenderTarget->scissorWidth = static_cast<unsigned int>( debugRenderTarget->viewportWidth );
		debugRenderTarget->scissorHeight = static_cast<unsigned int>( debugRenderTarget->viewportHeight );

		drawDebugView->BindRenderTargets( { debugRenderTarget }, nullptr, &resources );
	}
		
	if ( !Gfx::CreateDrawTask( app, drawDebugView.get() ) )
	{
		return;
	}

	Gfx::Texture* ldrTextureA = Gfx::AddTexture( &resources );
	Gfx::Texture* ldrTextureB = Gfx::AddTexture( &resources );

	// I didn't know you could do this in a loop! I wonder what costs this may incur.
	for ( Gfx::Texture* texture : { ldrTextureA, ldrTextureB } )
	{
		Gfx::CreateRWTexture( device, texture, &resources, screenWidth, screenHeight, ldrFormat, screenTextureMips );
		Gfx::CreateReadTexture( device, texture, &resources, screenWidth, screenHeight, ldrFormat, screenTextureMips );
	}

	if ( enableTonemap )
	{
		// post.in is HDR by this point, post.out writes to LDR (low dynamic.. range?)
		post.out = ldrTextureA;

		MAKE_TASK( ComputeTask, tonemap );
		{
			tonemap->readWriteTextures.push_back( post.out );
			tonemap->readTextures.push_back( post.in );
			tonemap->staticSamplers.push_back( bilinearSamplerClamp );

			tonemap->initResources.csAssetName = "csTonemap.hlsl";
			tonemap->initResources.entryPoint = "main";
			tonemap->initResources.dispatchWidth = ( screenWidth + 7) / 8;
			tonemap->initResources.dispatchHeight = ( screenHeight + 7) / 8;
		}
		if ( !Gfx::CreateComputeTask( app, tonemap.get() ) )
		{
			return;
		}

		post.Begin();
		app->tasks.push_back( tonemap );
		post.End();

		post.out = ldrTextureB;
	}

	if ( enableFXAA )
	{
		MAKE_TASK( ComputeTask, fxaa );
		{
			fxaa->readWriteTextures.push_back( post.out );
			fxaa->readTextures.push_back( post.in );
			fxaa->constantBuffers.push_back( cameraDataBuffer );

			if ( makeLightsMoveHackByUsingFXAA )
			{
				fxaa->writeBuffers.push_back( scenePointLightsBuffer );
			}

			fxaa->staticSamplers.push_back( bilinearSamplerClamp );

			fxaa->initResources.csAssetName = "csFxaa.hlsl";
			fxaa->initResources.entryPoint = "main";
			fxaa->initResources.dispatchWidth = ( screenWidth + 7) / 8;
			fxaa->initResources.dispatchHeight = ( screenHeight + 7) / 8;
		}

		if ( !Gfx::CreateComputeTask( app, fxaa.get() ) )
		{
			return;
		}

		post.Begin();

		if ( makeLightsMoveHackByUsingFXAA )
		{
			app->tasks.push_back( SrvToUav( scenePointLightsBuffer ) );
		}

		app->tasks.push_back( fxaa );

		if ( makeLightsMoveHackByUsingFXAA )
		{
			app->tasks.push_back( UavToSrv( scenePointLightsBuffer ) );
		}

		post.End();
	}

	app->tasks.push_back( drawToScreen( app, post.in, bilinearSamplerClamp, cameraDataBuffer, screenRenderTarget ) );

	if ( enableDebugView )
	{
		app->tasks.push_back( UavToSrv( volumetricInfo.raymarchedTexture ) );
		app->tasks.push_back( drawDebugView );
		app->tasks.push_back( SrvToUav( volumetricInfo.raymarchedTexture ) );
	}

	app->tasks.push_back( SrvToDepth( sunShadowMap ) );
}

void BuildTaskSystem( MinimalDXApp* app )
{
	BuildTaskSystemInternal( app );
}