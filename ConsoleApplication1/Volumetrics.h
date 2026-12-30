#pragma once

#include "ResourceManager.h"

struct MinimalDXApp;

#define FROXEL_X_RESOLUTION 160
#define FROXEL_Y_RESOLUTION 90
#define FROXEL_Z_RESOLUTION 64


// Functions below to be called from Scene.cpp, as part of the scene preparation phase
// Overall plan based on the AC 2014 SIGGRAPH volumetric fog stuff, can be found here: 
// https://bartwronski.com/wp-content/uploads/2014/08/bwronski_volumetric_fog_siggraph2014.pdf
void BuildVolumetrics( MinimalDXApp* app, Gfx::RenderableObject* parent );

void BuildVolumetricsTasks( 
	MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Buffer* pointLights, 
	Gfx::Texture* esmShadowMap, 
	Gfx::Texture* depthTexture,
	Gfx::Sampler* bilinearSampler
);

void DrawVolumetrics( MinimalDXApp* app, 
	Gfx::Buffer* cameraDataBuffer, 
	Gfx::Buffer* transformBuffer, 
	Gfx::Buffer* transTransformIndexOffsetBuffer,
	Gfx::Sampler* bilinearSamplerClamp,
	Gfx::RenderTarget* screenRenderTarget,
	Gfx::Texture* sceneTexture,
	Gfx::Texture* outTexture,
	Gfx::Texture* sceneDepthTexture
);

// Motivating blurb down below for myself... to keep track of what I'm doing and what not.
// Note: this IS a technique from like... 12 years go. I'm only going off of this because
//		 it kind of seems like its usages are still relevant, somewhat, today? like, that's
//		 only based on the VBOIT presentation from last year, but this is still a cool/rad excuse
//		 to get into volumetrics in a neat way that's more sophisticated than simple raymarching on world-cooridnates
// 
// The plan:
// 1. Prepare empty 3D volumetric texture. For the sake of quick prototyping (and I wonder if it's faster as well),
//	  we'll do a first-pass compute call to populate the texture with random 3D density data
// 2. Call a froxel population pass, converting 3D volumetric density data into froxel data (passing in camera data)
// 3. Call a froxel lighting pass
// 4. Call a froxel scattering solve pass (brute-force "raymarched" integral accumulation solve)
// 5. Add support for epic volumetric compositing in the scene, which the presentation says is trivial to solve for, or something...
//	  the presentation itself only provided frag shader code, but my guess is that you'd render to render a box or something to render the volumetrics
// 
// Some things to look out for:
// There are some considerations for early-culling in the volumetrics, right? like, for example, we terminate a search if we hit depth information...
// so this means that we need to pass in depth-buffer and then manually stop density population, maybe even adding a special marker to stop the march
// And then of course, there's the other story of how we're even going to render this 3D volume in the first place! 
// The 3D box solution seems like the easiest solution... and let's not overcomplicate rendering multiple volumetrics scattered throughout the scene
// Also, we need to get some shadows in there at some point as well. They note using "exponential shadow maps" which I think can mathematically approximate shadow
// occlusion without doing a pcf-filter, which is awesome. but that's a later problem.