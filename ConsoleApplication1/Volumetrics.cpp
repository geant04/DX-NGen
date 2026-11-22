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

	XMMATRIX model = XMLoadFloat4x4( &parent->transform.model );
	volumetricInfo.width = XMVectorGetX( XMVector3Length( model.r[0] ) );
	volumetricInfo.height = XMVectorGetX( XMVector3Length( model.r[1] ) );
	volumetricInfo.depth = XMVectorGetX( XMVector3Length( model.r[2] ) );
	volumetricInfo.worldOrigin = XMFLOAT3( parent->transform.model._41, parent->transform.model._42, parent->transform.model._43 );

	volumetricInfo.densityTexture = densityVolumetricData;
	volumetricInfo.accumulationTexture = accumulatedVolumetricData;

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

void BuildVolumetricsTasks( MinimalDXApp* app, Gfx::Buffer* cameraDataBuffer, Gfx::Buffer* pointLights )
{
	Pass& volumetricPass = app->scene.transparentPass;
	Gfx::RenderableObject* testFroxel = nullptr; 
	
	if ( volumetricPass.objects.empty() )
	{
		return;
	}

	testFroxel = volumetricPass.objects[0];
	Gfx::VolumetricInfo& volumetricInfo = testFroxel->volumetricInfo;

	std::shared_ptr<ComputeTask> gatherVolumetricDensity = std::make_shared<ComputeTask>();
	{
		gatherVolumetricDensity->constantBuffers.push_back( cameraDataBuffer );
		gatherVolumetricDensity->readBuffers.push_back( testFroxel->volumetricInfo.gpuDataBuffer ); // VolumetricData buffer
		gatherVolumetricDensity->readBuffers.push_back( pointLights );
		gatherVolumetricDensity->readWriteTextures.push_back( testFroxel->volumetricInfo.densityTexture );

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
	
	std::shared_ptr<ComputeTask> accumulateVolumetricScattering = std::make_shared<ComputeTask>();
	{
		accumulateVolumetricScattering->constantBuffers.push_back( cameraDataBuffer );
		accumulateVolumetricScattering->readBuffers.push_back( testFroxel->volumetricInfo.gpuDataBuffer ); // VolumetricData buffer
		accumulateVolumetricScattering->readWriteTextures.push_back( testFroxel->volumetricInfo.densityTexture );
		accumulateVolumetricScattering->readWriteTextures.push_back( testFroxel->volumetricInfo.accumulationTexture );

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

	app->tasks.push_back( gatherVolumetricDensity );
	app->tasks.push_back( accumulateVolumetricScattering );

	return;
}

void DrawVolumetrics( MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Buffer* transformBuffer, 
	Gfx::Buffer* transTransformIndexOffsetBuffer,
	Gfx::Sampler* bilinearSamplerClamp,
	Gfx::RenderTarget* screenRenderTarget,
	Gfx::Texture* sceneDepthTexture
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

	app->tasks.push_back( DepthToSrv( sceneDepthTexture ) );

	std::shared_ptr<DrawTask> drawTransparent = std::make_shared<DrawTask>();
	{
		drawTransparent->pass = &app->scene.transparentPass;
		drawTransparent->constantBuffers.push_back( cameraDataBuffer );
		drawTransparent->readBuffers.push_back( transformBuffer );
		drawTransparent->readBuffers.push_back( transTransformIndexOffsetBuffer );
		drawTransparent->readBuffers.push_back( testFroxel->volumetricInfo.gpuDataBuffer );
		drawTransparent->readTextures.push_back( volumetricInfo.accumulationTexture );
		drawTransparent->readTextures.push_back( sceneDepthTexture );
		drawTransparent->staticSamplers.push_back( bilinearSamplerClamp );
		drawTransparent->initResources.vertexShaderName = "vsIndirectGeometryShadows.hlsl";
		drawTransparent->initResources.pixelShaderName = "psDebugVolumetrics.hlsl";
		drawTransparent->clearRenderTarget = false;
		drawTransparent->clearDepth = false;
		drawTransparent->depthTest = false;
		drawTransparent->outputToBackBuffer = false;
		drawTransparent->BindRenderTargets( { screenRenderTarget }, nullptr, &app->resources );
	}
		
	if ( !Gfx::CreateDrawTask( app, drawTransparent.get() ) )
	{
		return;
	}
	
	app->tasks.push_back( UavToSrv( volumetricInfo.accumulationTexture ) );
	app->tasks.push_back( drawTransparent );
	app->tasks.push_back( SrvToDepth( sceneDepthTexture ) );
	app->tasks.push_back( SrvToUav( volumetricInfo.accumulationTexture ) );

	return;
}

void DrawDebugFroxelSlice( MinimalDXApp* app, Gfx::RenderableObject* volumetricObject )
{
	Gfx::VolumetricInfo& volumetricInfo = volumetricObject->volumetricInfo;
}