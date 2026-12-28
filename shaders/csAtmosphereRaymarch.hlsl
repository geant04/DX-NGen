#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"
#include "VolumetricsUtil.hlsli"

RWTexture2D<float4> outRaymarchedResult : register( u0, space0 );

Texture2D<float> depthTexture : register( t0, space0 );

SamplerState bilinearSampler : register( s0 );

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

#define CS_ATMOSPHERE_RAYMARCH_X 8
#define CS_ATMOSPHERE_RAYMARCH_Y 8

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
	
	for ( uint stepIndex = 0; stepIndex < MAX_STEPS && t < maxZ; stepIndex++ )
	{	
		float stepLen = min( stepDistance, maxZ - t );   // clip the last step at the surface
		float3 samplePos = info.origin + info.direction * ( t + 0.5f * stepLen );
		
		float density = GetGlobalDensity( samplePos ); // GetRaymarchDensity( samplePos );
		float sigmaExtinction = density * stepLen;
		
		// float3 scatteredLighting = GetRaymarchInScattering( samplePos, normalize( info.direction ), normalize( -sunDirection ), sigmaExtinction );
		float3 scatteredLighting = GetGlobalInScattering( samplePos, normalize( info.direction ), normalize( -sunDirection ), sigmaExtinction, 1.0f );
		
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
	info.origin += info.direction * 0.5f * offset;
	
	float sceneDepth = depthTexture[screenPos].r;
	float linearViewZ = LinearizeDepth( sceneDepth, NEAR_Z, FAR_Z ); // camera depth bounds
	float forwardZ = abs( viewSpaceRay.z );
	
	info.minZ = VOLUME_FAR_Z / forwardZ;
	info.maxZ = min( linearViewZ / forwardZ, RAYMARCH_MAX_Z );
	
	outRaymarchedResult[screenPos] = InternalRaymarch( info );
}