#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

RWTexture2D<float> outputShadowTexture : register(u0);
Texture2D<float> inputShadowTexture : register(t0);
SamplerState pointSampler : register(s0);

#define CS_ESM_WIDTH 8
#define CS_ESM_HEIGHT 8

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

[numthreads( CS_ESM_WIDTH, CS_ESM_HEIGHT, 1 )]
void main( uint3 dtid : SV_DispatchThreadID )
{
	const float2 outputShadowMapSize = float2( 512.0f, 512.0f );
	float2 screenPosition = float2( dtid.xy ) / outputShadowMapSize;
	
	// add the check for the position thing later
	float4 accumulatedSamples = 0.0f;
	accumulatedSamples += exp( inputShadowTexture.GatherRed( pointSampler, screenPosition, uint2( 0, 0 ) ) * ESM_EXPONENT );
	accumulatedSamples += exp( inputShadowTexture.GatherRed( pointSampler, screenPosition, uint2( 2, 0 ) ) * ESM_EXPONENT );
	accumulatedSamples += exp( inputShadowTexture.GatherRed( pointSampler, screenPosition, uint2( 0, 2 ) ) * ESM_EXPONENT );
	accumulatedSamples += exp( inputShadowTexture.GatherRed( pointSampler, screenPosition, uint2( 2, 2 ) ) * ESM_EXPONENT );
	
	float downsampledShadowMap = dot( accumulatedSamples, 1 / 16.0f );
	outputShadowTexture[dtid.xy] = downsampledShadowMap;
}