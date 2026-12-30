#include "CommonBuffers.hlsli"

RWTexture2D<float4> outputTexture : register(u0);
Texture2D<float4> inputTexture : register(t0);
SamplerState texSampler : register(s0);

#define CS_TONEMAP_WIDTH 8
#define CS_TONEMAP_HEIGHT 8

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

float GetLinearLuma( float3 linearRGB )
{
	// encode luma based on Rec.709 primaries
	return dot( linearRGB, float3( 0.2126, 0.7152, 0.0722 ) );
}

float GetPerceptualLuma( float3 linearRGB )
{
	return sqrt( GetLinearLuma( linearRGB ) );
}

float3 ACESNarkowicz( float3 linearRGB )
{
	const float exposure = 0.5f;
	
	const float3 x = linearRGB * exposure;
	
	const float a = 2.51f;
	const float b = 0.03f;
	const float c = 2.43f;
	const float d = 0.59f;
	const float e = 0.14f;
	
	return ( x * ( a * x + b ) ) / ( x * ( c * x + d ) + e );
}

float3 PerceptualTosRGB( float3 perceptualRGB )
{
	return perceptualRGB <= 0.0031308 ? 12.92f * perceptualRGB : 1.055f * pow( perceptualRGB, 1.0f / 2.4f ) - 0.055f;
}

float3 PerceptualTosRGBApproximate( float3 perceptualRGB )
{
	return pow( perceptualRGB, 1.0f / 2.2f );
}

[numthreads( CS_TONEMAP_WIDTH, CS_TONEMAP_HEIGHT, 1 )]
void main( uint3 dtid : SV_DispatchThreadID )
{
	// Input texture is in R11G11B10 linear "HDR" space
	// Output texture should be outputted to sRGB space
	// I think it's its own problem to make stuff look good in sRGB space, and then deal with how my laptop stretches the untreated sRGB values to P3 primaries
	// I think, though, that this is just a matrix multiplication to convert sRGB to P3
	
	float3 linearInput = inputTexture[dtid.xy];
	
	float3 linearTonemapped = ACESNarkowicz( linearInput );
	
	float3 convertedsRGB = PerceptualTosRGBApproximate( linearTonemapped );
	
	outputTexture[dtid.xy] = float4( convertedsRGB, 1.0f );
}