#include "Volumetrics.h"
#include "RenderBackend.h"
#include "TaskSystem.h"

void BuildVolumetrics( MinimalDXApp* app, Gfx::RenderableObject* parent )
{
	Gfx::Resources& resources = app->resources;
	ComPtr<ID3D12Device>& device = app->device;

	parent->isVolumetric = true;
	Gfx::VolumetricInfo& volumetricInfo = parent->volumetricInfo;

	Gfx::Texture* densityVolumetricData = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( 
		device, densityVolumetricData, &resources, 
		FROXEL_X_RESOLUTION, FROXEL_Y_RESOLUTION, FROXEL_Z_RESOLUTION, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );
	Gfx::CreateReadTexture( 
		device, densityVolumetricData, &resources, 
		FROXEL_X_RESOLUTION, FROXEL_Y_RESOLUTION, FROXEL_Z_RESOLUTION, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );

	Gfx::Texture* accumulatedVolumetricData = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( 
		device, accumulatedVolumetricData, &resources, 
		FROXEL_X_RESOLUTION, FROXEL_Y_RESOLUTION, FROXEL_Z_RESOLUTION, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );
	Gfx::CreateReadTexture( 
		device, accumulatedVolumetricData, &resources, 
		FROXEL_X_RESOLUTION, FROXEL_Y_RESOLUTION, FROXEL_Z_RESOLUTION, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );

	Gfx::Texture* historyVolumetricData = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( 
		device, historyVolumetricData, &resources, 
		FROXEL_X_RESOLUTION, FROXEL_Y_RESOLUTION, FROXEL_Z_RESOLUTION, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );
	Gfx::CreateReadTexture( 
		device, historyVolumetricData, &resources, 
		FROXEL_X_RESOLUTION, FROXEL_Y_RESOLUTION, FROXEL_Z_RESOLUTION, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );

	const unsigned int cloudShadowMapResolution = 512;
	Gfx::Texture* cloudShadowMapEsmTexture = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( 
		device, cloudShadowMapEsmTexture, &resources, 
		cloudShadowMapResolution, cloudShadowMapResolution, 1, DXGI_FORMAT_R16_FLOAT, 1 );
	Gfx::CreateReadTexture( 
		device, cloudShadowMapEsmTexture, &resources, 
		cloudShadowMapResolution, cloudShadowMapResolution, 1, DXGI_FORMAT_R16_FLOAT, 1 );

	// Horrible hack to get the screen dimensions that will definitely bite me in the ass later
	const unsigned int screenWidth = app->windowProperties.mWidth;
	const unsigned int screenHeight = app->windowProperties.mHeight;

	Gfx::Texture* raymarchedTexture = Gfx::AddTexture( &resources );
	Gfx::CreateRWTexture( 
		device, raymarchedTexture, &resources, 
		screenWidth, screenHeight, 1, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );
	Gfx::CreateReadTexture(
		device, raymarchedTexture, &resources,
		screenWidth, screenHeight, 1, DXGI_FORMAT_R16G16B16A16_FLOAT, 1 );

	volumetricInfo.densityTexture = densityVolumetricData;
	volumetricInfo.accumulationTexture = accumulatedVolumetricData;
	volumetricInfo.historyDensityTexture = historyVolumetricData;
	volumetricInfo.raymarchedTexture = raymarchedTexture;
	volumetricInfo.cloudShadowMapEsmTexture = cloudShadowMapEsmTexture;

	XMMATRIX model = XMLoadFloat4x4( &parent->transform.model );
	volumetricInfo.width = XMVectorGetX( XMVector3Length( model.r[0] ) );
	volumetricInfo.height = XMVectorGetX( XMVector3Length( model.r[1] ) );
	volumetricInfo.depth = XMVectorGetX( XMVector3Length( model.r[2] ) );
	volumetricInfo.worldOrigin = XMFLOAT3( parent->transform.model._41, parent->transform.model._42, parent->transform.model._43 );

	std::vector<Gfx::VolumetricGpuData> volumetricGpuData = { 
		{ 
			volumetricInfo.worldOrigin, 
			XMFLOAT3( volumetricInfo.width, volumetricInfo.height, volumetricInfo.depth )
		}
	};

	Gfx::Buffer*& volumetricsGpuDataBuffer = parent->volumetricInfo.gpuDataBuffer;
	volumetricsGpuDataBuffer = Gfx::AddBuffer( &app->resources );

	Gfx::UploadBuffer( 
		app, 
		volumetricsGpuDataBuffer,
		&volumetricGpuData, 
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE );

	Gfx::CreateSRVBuffer( app->device, volumetricsGpuDataBuffer, &resources );

	return;
}

// PLANNING NOTE: 
// (SKIP) 1. First make this task work by populating a texture with dummy noise/cloud density information
// 2. Implement raymarching task with raymarch beginning at camera near Z. Use dummy density information
// 3. Implement composite pass properly, but use half-resolution raymarch buffer onto scene. Replace current composite pass
static void BuildCloudFogMapTasks(
	MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Texture* depthTexture,
	Gfx::Texture* esmShadowMap, 
	Gfx::Sampler* bilinearSampler )
{
	// Stub

	// The purpose of this function is to populate dedicated fog/cloud maps as separate textures
	// These will be used accordingly in raymarching and froxel-volume passes. It is unknown, at least for now, if these will be dynamic.
	// We'll have to just bite the ALU cost for now when we run it every frame. I am OK with that
	Pass& volumetricPass = app->scene.transparentPass;
	Gfx::RenderableObject* testFroxel = nullptr; 
	
	if ( volumetricPass.objects.empty() )
	{
		return;
	}

	testFroxel = volumetricPass.objects[0];
	Gfx::VolumetricInfo& volumetricInfo = testFroxel->volumetricInfo;

	MAKE_TASK( ComputeTask, buildCloudShadowMapEsm );
	{
		buildCloudShadowMapEsm->constantBuffers.push_back( cameraDataBuffer );
		buildCloudShadowMapEsm->readTextures.push_back( depthTexture );
		buildCloudShadowMapEsm->readTextures.push_back( esmShadowMap );
		buildCloudShadowMapEsm->staticSamplers.push_back( bilinearSampler );
		buildCloudShadowMapEsm->readWriteTextures.push_back( volumetricInfo.raymarchedTexture );
		buildCloudShadowMapEsm->readWriteTextures.push_back( volumetricInfo.cloudShadowMapEsmTexture );

		buildCloudShadowMapEsm->initResources.csAssetName = "csAtmosphereRaymarch.hlsl";
		buildCloudShadowMapEsm->initResources.entryPoint = "cs_build_raymarch_shadowmap";
		buildCloudShadowMapEsm->initResources.dispatchWidth = ( volumetricInfo.cloudShadowMapEsmTexture->width + 7 ) / 8;
		buildCloudShadowMapEsm->initResources.dispatchHeight = ( volumetricInfo.cloudShadowMapEsmTexture->height + 7 ) / 8;
		buildCloudShadowMapEsm->initResources.dispatchDepth = 1;
	}
	
	if ( !Gfx::CreateComputeTask( app, buildCloudShadowMapEsm.get() ) )
	{
		return;
	}

	app->tasks.push_back( SrvToUav( volumetricInfo.cloudShadowMapEsmTexture ) );
	app->tasks.push_back( buildCloudShadowMapEsm );
	app->tasks.push_back( UavToSrv( volumetricInfo.cloudShadowMapEsmTexture ) );

	return;
}

static void BuildRaymarchingTasks( 
	MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Texture* depthTexture,
	Gfx::Texture* esmShadowMap, 
	Gfx::Sampler* bilinearSampler )
{
	// Stub
	// The purpose of this function is to perform the raymarch immediately at the start of the froxel-end volume
	// I mean, the reasons for this is pretty obvious - the froxel is really only useful for details up-close. but when I move my camera away,
	// everything sucks because of exponential slices + literally not enough slices to support far details
	// So, unsurprisingly, this will be an incredibly expensive shader rendered at half-resolution and then naively bilinearly sampled to get some fast-ish enough results
	// We can then just use some dithering to make the results look neato. But let's just work with this baby steps, one at a time.
	Pass& volumetricPass = app->scene.transparentPass;
	Gfx::RenderableObject* testFroxel = nullptr; 
	
	if ( volumetricPass.objects.empty() )
	{
		return;
	}

	testFroxel = volumetricPass.objects[0];
	Gfx::VolumetricInfo& volumetricInfo = testFroxel->volumetricInfo;

	MAKE_TASK( ComputeTask, raymarchScene );
	{
		raymarchScene->constantBuffers.push_back( cameraDataBuffer );
		raymarchScene->readTextures.push_back( depthTexture );
		raymarchScene->readTextures.push_back( esmShadowMap );
		raymarchScene->readTextures.push_back( volumetricInfo.cloudShadowMapEsmTexture );
		raymarchScene->staticSamplers.push_back( bilinearSampler );
		raymarchScene->readWriteTextures.push_back( volumetricInfo.raymarchedTexture );

		raymarchScene->initResources.csAssetName = "csAtmosphereRaymarch.hlsl";
		raymarchScene->initResources.entryPoint = "cs_raymarch";
		raymarchScene->initResources.dispatchWidth = ( volumetricInfo.raymarchedTexture->width + 7 ) / 8;
		raymarchScene->initResources.dispatchHeight = ( volumetricInfo.raymarchedTexture->height + 7 ) / 8;
		raymarchScene->initResources.dispatchDepth = 1;
	}
	
	if ( !Gfx::CreateComputeTask( app, raymarchScene.get() ) )
	{
		return;
	}

	app->tasks.push_back( raymarchScene );

	return;
}

static void BuildFroxelVolumeTasks(
	MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer,
	Gfx::Buffer* pointLights, 
	Gfx::Texture* esmShadowMap, 
	Gfx::Sampler* bilinearSampler
)
{
	Pass& volumetricPass = app->scene.transparentPass;
	Gfx::RenderableObject* testFroxel = nullptr; 
	
	if ( volumetricPass.objects.empty() )
	{
		return;
	}

	testFroxel = volumetricPass.objects[0];
	Gfx::VolumetricInfo& volumetricInfo = testFroxel->volumetricInfo;

	MAKE_TASK( ComputeTask, gatherVolumetricDensity );
	{
		gatherVolumetricDensity->constantBuffers.push_back( cameraDataBuffer );
		gatherVolumetricDensity->readBuffers.push_back( testFroxel->volumetricInfo.gpuDataBuffer ); // VolumetricData buffer
		gatherVolumetricDensity->readWriteTextures.push_back( testFroxel->volumetricInfo.densityTexture );
		gatherVolumetricDensity->readTextures.push_back( esmShadowMap );
		gatherVolumetricDensity->readTextures.push_back( testFroxel->volumetricInfo.cloudShadowMapEsmTexture );
		gatherVolumetricDensity->readTextures.push_back( testFroxel->volumetricInfo.historyDensityTexture );
		gatherVolumetricDensity->staticSamplers.push_back( bilinearSampler );

		gatherVolumetricDensity->initResources.csAssetName = "csVolumetrics.hlsl";
		gatherVolumetricDensity->initResources.entryPoint = "cs_density_gather";
		gatherVolumetricDensity->initResources.dispatchWidth = ( FROXEL_X_RESOLUTION + 15 ) / 16;
		gatherVolumetricDensity->initResources.dispatchHeight = ( FROXEL_Y_RESOLUTION + 7 ) / 8;
		gatherVolumetricDensity->initResources.dispatchDepth = ( FROXEL_Z_RESOLUTION + 1 ) / 2;
	}
	
	if ( !Gfx::CreateComputeTask( app, gatherVolumetricDensity.get() ) )
	{
		return;
	}
	
	MAKE_TASK( ComputeTask, accumulateVolumetricScattering );
	{
		accumulateVolumetricScattering->constantBuffers.push_back( cameraDataBuffer );
		accumulateVolumetricScattering->readBuffers.push_back( testFroxel->volumetricInfo.gpuDataBuffer ); // VolumetricData buffer
		accumulateVolumetricScattering->readBuffers.push_back( pointLights );
		accumulateVolumetricScattering->readWriteTextures.push_back( testFroxel->volumetricInfo.densityTexture );
		accumulateVolumetricScattering->readWriteTextures.push_back( testFroxel->volumetricInfo.accumulationTexture );
		accumulateVolumetricScattering->readWriteTextures.push_back( testFroxel->volumetricInfo.historyDensityTexture );

		accumulateVolumetricScattering->initResources.csAssetName = "csVolumetrics.hlsl";
		accumulateVolumetricScattering->initResources.entryPoint = "cs_accumulate_scattering";
		accumulateVolumetricScattering->initResources.dispatchWidth = ( FROXEL_X_RESOLUTION + 15 ) / 16;
		accumulateVolumetricScattering->initResources.dispatchHeight = ( FROXEL_Y_RESOLUTION + 7 ) / 8;
		accumulateVolumetricScattering->initResources.dispatchDepth = 1;
	}
	
	if ( !Gfx::CreateComputeTask( app, accumulateVolumetricScattering.get() ) )
	{
		return;
	}

	app->tasks.push_back( UavToSrv( testFroxel->volumetricInfo.historyDensityTexture ) );
	app->tasks.push_back( gatherVolumetricDensity );
	app->tasks.push_back( accumulateVolumetricScattering );
	app->tasks.push_back( SrvToUav( testFroxel->volumetricInfo.historyDensityTexture ) );

	return;
}

void BuildVolumetricsTasks( 
	MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Buffer* pointLights, 
	Gfx::Texture* esmShadowMap, 
	Gfx::Texture* depthTexture,
	Gfx::Sampler* bilinearSampler
)
{
	BuildCloudFogMapTasks( app, cameraDataBuffer, depthTexture, esmShadowMap, bilinearSampler );
	BuildFroxelVolumeTasks( app, cameraDataBuffer, pointLights, esmShadowMap, bilinearSampler );
	BuildRaymarchingTasks( app, cameraDataBuffer, depthTexture, esmShadowMap, bilinearSampler );

	return;
}

static void DrawVolumetricsNew( 
	MinimalDXApp* app, 
	Gfx::VolumetricInfo& volumetricInfo,
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Texture* sceneTexture,
	Gfx::Texture* sceneDepthTexture,
	Gfx::Texture* outTexture,
	Gfx::Sampler* bilinearSamplerClamp )
{
	MAKE_TASK( ComputeTask, compositeVolumetrics );
	{
		compositeVolumetrics->constantBuffers.push_back( cameraDataBuffer );
		compositeVolumetrics->readTextures.push_back( sceneTexture );
		compositeVolumetrics->readTextures.push_back( volumetricInfo.accumulationTexture );
		compositeVolumetrics->readTextures.push_back( volumetricInfo.raymarchedTexture );
		compositeVolumetrics->readTextures.push_back( sceneDepthTexture );
		compositeVolumetrics->readWriteTextures.push_back( outTexture );
		compositeVolumetrics->staticSamplers.push_back( bilinearSamplerClamp );

		compositeVolumetrics->initResources.csAssetName = "csVolumetricsComposite.hlsl";
		compositeVolumetrics->initResources.entryPoint = "main";
		compositeVolumetrics->initResources.dispatchWidth = ( sceneTexture->width + 7 ) / 8;
		compositeVolumetrics->initResources.dispatchHeight = ( sceneTexture->height + 7 ) / 8;
	}
		
	if ( !Gfx::CreateComputeTask( app, compositeVolumetrics.get() ) )
	{
		return;
	}
	
	app->tasks.push_back( UavToSrv( volumetricInfo.raymarchedTexture ) );
	app->tasks.push_back( UavToSrv( volumetricInfo.accumulationTexture ) );
	app->tasks.push_back( compositeVolumetrics );
	app->tasks.push_back( SrvToUav( volumetricInfo.accumulationTexture ) );
	app->tasks.push_back( SrvToUav( volumetricInfo.raymarchedTexture ) );
}

void DrawVolumetrics( MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Buffer* transformBuffer, 
	Gfx::Buffer* transTransformIndexOffsetBuffer,
	Gfx::Sampler* bilinearSamplerClamp,
	Gfx::RenderTarget* screenRenderTarget,
	Gfx::Texture* sceneTexture,
	Gfx::Texture* outTexture,
	Gfx::Texture* sceneDepthTexture
)
{
	// TODO: This does not need to be a dedicated rendering pass!!!!! this is because the frusum voxel will automatically store data visible within the frustum
	// Similarly, the half-resolution raymarch will do the same thing as well. I can tackle this immediately.
	// On a good note, the infrastructure put in place for transparents isn't wasted, as I can always add ACTUAL transparents building on top of this.
	// This should be a trivial compute-shader composite call or a viewport quad draw call

	Pass& volumetricPass = app->scene.transparentPass;
	Gfx::RenderableObject* testFroxel = nullptr; 
	
	if ( volumetricPass.objects.empty() )
	{
		return;
	}

	testFroxel = volumetricPass.objects[0];
	Gfx::VolumetricInfo& volumetricInfo = testFroxel->volumetricInfo;
	
	DrawVolumetricsNew( app, volumetricInfo, cameraDataBuffer, sceneTexture, sceneDepthTexture, outTexture, bilinearSamplerClamp );

	return;
}

void DrawDebugFroxelSlice( MinimalDXApp* app, Gfx::RenderableObject* volumetricObject )
{
	Gfx::VolumetricInfo& volumetricInfo = volumetricObject->volumetricInfo;
}