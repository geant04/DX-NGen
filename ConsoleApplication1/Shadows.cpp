#include "Shadows.h"
#include "RenderBackend.h"

void RenderPointLightShadow( 
	MinimalDXApp* app, 
	Gfx::Texture* outputShadowMap, 
	Gfx::PointLight* pointLight, 
	Gfx::Buffer* transformBuffer,
	Gfx::Buffer* opaqueTransformIndexOffsetBuffer )
{
#if 0
	Gfx::Resources& resources = app->resources;
	ComPtr<ID3D12Device>& device = app->device;

	if ( outputShadowMap->width != outputShadowMap->height )
	{
		return;
	}

	const unsigned int shadowMapSize = outputShadowMap->width;

	// Render static opaques ONLY first
	// Setup new camera view, rotating 6 times for each shadowmap face
	
	for ( unsigned int view = 0; view < 6; view++ )
	{
		// Need logic to re-orient face
		// need to pass data for the view

		MAKE_TASK( DrawTask, drawShadowPointLightPass );
		{
			drawShadowPointLightPass->pass = &app->scene.shadowPass;
			drawShadowPointLightPass->constantBuffers.push_back( shadowCameraData );
			drawShadowPointLightPass->readBuffers.push_back( transformBuffer );
			drawShadowPointLightPass->readBuffers.push_back( opaqueTransformIndexOffsetBuffer );
			drawShadowPointLightPass->initResources.vertexShaderName = "vsIndirectGeometry.hlsl"; // need modified point shadowmap vs
			drawShadowPointLightPass->initResources.pixelShaderName = nullptr; // need modified point shadowmap ps
			drawShadowPointLightPass->clearDepth = true;
			drawShadowPointLightPass->depthTest = true;
			drawShadowPointLightPass->viewportWidth = shadowMapSize;
			drawShadowPointLightPass->viewportHeight = shadowMapSize;
			drawShadowPointLightPass->BindRenderTargets( {}, outputShadowMap, &resources );
		}

		if ( !Gfx::CreateDrawTask( app, drawShadowPointLightPass.get() ) )
		{
			return;
		}

		app->tasks.push_back( drawShadowPointLightPass );
	}

#endif
}