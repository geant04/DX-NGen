#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

struct PSInput
{
	float4 position : SV_POSITION;
	float4 lightPosition : COLOR0;
	float4 worldPosition : COLOR1;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD;
	nointerpolation uint limitCulled : TEXCOORD1;
};

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

Texture3D<float4> accumulatedVolumetricData : register( t0, space0 );
Texture2D<float> depthTexture : register( t1, space0 );
StructuredBuffer<VolumetricData> volumetrics : register( t2, space1 );
SamplerState texSampler : register(s0);

[earlydepthstencil]
float4 PSMain( PSInput input ) : SV_TARGET
{	
	float3 outColor = float3( 1.0f, 0.0f, 0.0f );

	float2 uv = float2( input.position.x * data.invScreenWidth, input.position.y * data.invScreenHeight );
	
	float sceneDepth = depthTexture.Sample( texSampler, uv ).r;
	float normalizedDepth = input.position.z;
	
	float linearViewZ = LinearizeDepth( min( normalizedDepth, sceneDepth ), NEAR_Z, FAR_Z );
	float slice = GetSliceFromViewZ( linearViewZ, FROXEL_DIMS_Z, VOLUME_NEAR_Z, VOLUME_FAR_Z );
	float w = saturate( ( slice - 0.5f ) / FROXEL_DIMS_Z );
	
	float4 accumulatedColorDensity = accumulatedVolumetricData.Sample( texSampler, float3( uv, w ) );
	float4 fog = float4( accumulatedColorDensity.rgb, 1.0f - accumulatedColorDensity.a );
	
	return fog;
}