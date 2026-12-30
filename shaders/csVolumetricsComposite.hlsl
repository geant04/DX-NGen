#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

RWTexture2D<float4> outputTexture : register( u0 );
Texture2D<float4> inputTexture : register( t0, space0 );
Texture3D<float4> accumulatedVolumetricData : register( t1, space0 );
Texture2D<float4> accumulatedRaymarchTexture : register( t2, space0 );
Texture2D<float> depthTexture : register( t3, space0 );

SamplerState bilinearSampler : register(s0);

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

#define CS_VOLUMETRIC_COMPOSITE_WIDTH 8
#define CS_VOLUMETRIC_COMPOSITE_HEIGHT 8

#define DEBUG_RAYMARCHER_AREA 1
#define DEBUG_FROXEL_AREA 1

[numthreads( CS_VOLUMETRIC_COMPOSITE_WIDTH, CS_VOLUMETRIC_COMPOSITE_HEIGHT, 1 )]
void main( uint3 dtid : SV_DispatchThreadID )
{
	uint2 screenPos = dtid.xy;
	float2 uv = ( float2( screenPos) + 0.5f ) * float2( data.invScreenWidth, data.invScreenHeight );
	
	float sceneDepth = depthTexture[screenPos].r;
	
	float linearViewZ = LinearizeDepth( sceneDepth, NEAR_Z, FAR_Z );
	float slice = GetSliceFromViewZ( linearViewZ, FROXEL_DIMS_Z, VOLUME_NEAR_Z, VOLUME_FAR_Z );
	float w = saturate( ( slice - 0.5f ) / FROXEL_DIMS_Z );
	
	float4 accumulatedColorDensity = accumulatedVolumetricData.SampleLevel( bilinearSampler, float3( uv, w ), 0.0f );
	float3 inScattering = accumulatedColorDensity.rgb;
	float transmittance = accumulatedColorDensity.a;
	
	float4 accumulatedRaymarchDensity = accumulatedRaymarchTexture.SampleLevel( bilinearSampler, uv, 0.0f );
	float3 raymarchInScattering = accumulatedRaymarchDensity.rgb;
	float raymarchTransmittance = accumulatedRaymarchDensity.a;	
	
#if DEBUG_RAYMARCHER_AREA
	raymarchInScattering *= 0.85; // float3( 0.0f, 0.0f, 0.0f );
#endif
	
#if DEBUG_FROXEL_AREA
	inScattering *= 0.90f;
#endif
	
	float3 sceneColor = inputTexture[screenPos].rgb;
	float3 outColor = sceneColor;
	
	outColor = outColor.rgb * raymarchTransmittance.xxx + raymarchInScattering.rgb;
	outColor = outColor.rgb * transmittance.xxx + inScattering.rgb;
	
	outputTexture[screenPos] = float4( outColor, 1.0f );
}