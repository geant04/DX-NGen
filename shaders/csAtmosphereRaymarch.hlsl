#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"
#include "VolumetricsUtil.hlsli"

RWTexture2D<float4> outRaymarchedResult : register( u0, space0 );
RWTexture2D<float> outCloudShadowMapEsm : register( u1, space0 );

Texture2D<float> depthTexture : register( t0, space0 );
Texture2D<float> esmShadowMap : register( t1, space0 );
Texture2D<float> cloudEsmShadowMap : register( t2, space0 );

SamplerState bilinearSampler : register( s0 );

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

#define CS_ATMOSPHERE_RAYMARCH_X 8
#define CS_ATMOSPHERE_RAYMARCH_Y 8

#define CLOUD_SHADOWMAP_RESOLUTION 512
#define INV_CLOUD_SHADOWMAP_RESOLUTION 1.0f / CLOUD_SHADOWMAP_RESOLUTION

struct RaymarchInfo
{
	float3 origin;
	float3 direction;
	
	float minZ;
	float maxZ;
};


float4 InternalRaymarch( in RaymarchInfo info )
{
	const uint MAX_STEPS = 64;
	const float stepDistance = 3.125f;
	
	float3 rayPosition = info.origin;
	const float minZ = info.minZ;
	const float maxZ = info.maxZ;
	
	rayPosition += info.direction * minZ;
	
	if ( maxZ <= minZ )
	{
		return float4( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	
	float4 accumulatedScattered = 0.0f;
	float transmittance = 1.0f;
	float t = minZ;
	
	const float3 fixedCameraPosition = data.cameraPosition.xyz;
	const float3 sunDirection = data.sunDirection;
	
	for ( uint stepIndex = 0; stepIndex < MAX_STEPS && t < maxZ && transmittance >= 0.01f; stepIndex++ )
	{	
		float stepLen = min( stepDistance, maxZ - t );   // clip the last step at the surface
		float3 samplePos = info.origin + info.direction * ( t + 0.5f * stepLen );
		
		float density = GetGlobalDensity( samplePos ); // GetRaymarchDensity( samplePos );
		float sigmaExtinction = density * stepLen;
		
		// float3 scatteredLighting = GetRaymarchInScattering( samplePos, normalize( info.direction ), normalize( -sunDirection ), sigmaExtinction );
		float visibility = GetVolumetricFogVisibility( samplePos, data.lightViewProj, esmShadowMap, bilinearSampler );
		float cloudShadowVisibility = GetCloudVisibility( samplePos, data.lightViewProj, cloudEsmShadowMap, bilinearSampler );
		
		visibility *= cloudShadowVisibility;
		
		float3 scatteredLighting = GetGlobalInScattering( samplePos, normalize( info.direction ), normalize( -sunDirection ), sigmaExtinction, visibility );
		
		float stepTransmittance = exp( -sigmaExtinction );

		accumulatedScattered.rgb += transmittance * scatteredLighting * ( 1.0f - stepTransmittance );
		transmittance *= stepTransmittance;
		
		t += stepLen;
	}
	
	return float4( accumulatedScattered.rgb, transmittance );
}

[numthreads( CS_ATMOSPHERE_RAYMARCH_X, CS_ATMOSPHERE_RAYMARCH_Y, 1 )]
void cs_raymarch( uint3 dtid : SV_DispatchThreadID )
{
	// Derive the ray from the dtid
	uint2 screenPos = dtid.xy;
	
	float2 screenUV = ( float2( screenPos ) + 0.5f ) * float2( data.invScreenWidth, data.invScreenHeight );
	screenUV.y = 1.0f - screenUV.y;
	
	float2 ndcScreenPos = 2.0f * screenUV - 1.0f;
	float4 viewSpaceRay = mul( data.projInverse, float4( ndcScreenPos, 1.0f, 1.0f ) );
	viewSpaceRay.xyz = normalize( viewSpaceRay.xyz / viewSpaceRay.w );
	
	RaymarchInfo info;	
	info.direction = normalize( mul( ( float3x3 )data.viewInverse,  viewSpaceRay.xyz ) );
	info.origin = data.cameraPosition.xyz;
	
	// It would be at this point that we would offset the origin by some noise
	float offset = IGN( dtid.x, dtid.y );
	info.origin += info.direction * 4.0f * offset;
	
	float sceneDepth = depthTexture[screenPos].r;
	float linearViewZ = LinearizeDepth( sceneDepth, NEAR_Z, FAR_Z ); // camera depth bounds
	float forwardZ = abs( viewSpaceRay.z );
	
	info.minZ = VOLUME_FAR_Z / forwardZ;
	info.maxZ = min( linearViewZ / forwardZ, RAYMARCH_MAX_Z );
	
	outRaymarchedResult[screenPos] = InternalRaymarch( info );
}

[numthreads( CS_ATMOSPHERE_RAYMARCH_X, CS_ATMOSPHERE_RAYMARCH_Y, 1)]
void cs_build_raymarch_shadowmap( uint3 dtid : SV_DispatchThreadID )
{
	// Note: this doesn't have to necessarily run every frame
	// Additional note: there's supposed to be a post-process on this shadowmap to blur + mipmap chain it
	// I think this common practice that actually should've been done for the sun ESM, 
	// but... I'm lazy and don't want to figure that out right now.
	
	// Goal: from the perspective of the sun, raymarch from the clouds and write "depth" once the transmittance reaches a certain threshold...?
	uint2 screenPos = dtid.xy;
	float2 screenUV = ( float2( screenPos ) + 0.5f ) * float2( INV_CLOUD_SHADOWMAP_RESOLUTION, INV_CLOUD_SHADOWMAP_RESOLUTION  );
	screenUV.y = 1.0f - screenUV.y;
	
	float2 screenNDC = 2.0f * screenUV - 1.0f;
	float4 viewSpaceRay = mul( data.lightProjInverse, float4( screenNDC, 0.0f, 1.0f ) );
	float3 rayOrigin = mul( data.lightViewInverse, float4( viewSpaceRay.xyz / viewSpaceRay.w, 1.0f ) ).xyz;
	
	RaymarchInfo info;
	info.direction = normalize( data.sunDirection );
	info.origin = rayOrigin - info.direction * 300.0f;
	
	// shadowmap is ESM maybe?
	const float maxDepth = 1000.0f;
	const float stepDistance = 3.125f;
	
	float transmittance = 1.0f;
	float depth = maxDepth;
	
	float t = 0.0f;
	while ( t < maxDepth && transmittance > 0.01f )
	{
		float density = GetRaymarchDensity( info.origin + info.direction * t );
		
		// follow Beer's law once again
		transmittance *= exp( -density * stepDistance );
		depth = lerp( depth, t, pow( transmittance, GLOBAL_CLOUD_ESM_EXPONENT ) );
		
		t += stepDistance;
	}
	
	outCloudShadowMapEsm[screenPos] = depth;
}