#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

Texture2D<float> inputTexture : register( t0 );
RWTexture2D<float> outputTexture : register( u0 );

SamplerState bilinearSampler : register( s0 );

#define CS_GAUSSIAN_BLUR_X 8
#define CS_GAUSSIAN_BLUR_Y 8

#define CS_BOX_BLUR_X CS_GAUSSIAN_BLUR_X
#define CS_BOX_BLUR_Y CS_GAUSSIAN_BLUR_Y

#define KERNEL_WIDTH 11
#define KERNEL_HALF_WIDTH ( KERNEL_WIDTH + 1 ) / 2

static const float GAUSSIAN_WEIGHTS[KERNEL_HALF_WIDTH] = { 
	0.09461172151436463f, 0.20023097066826712f, 0.2760751120037518f, 0.24804559825032563f, 0.14521459357563646f, 0.035822003987654526f };

static const float GAUSSIAN_OFFSETS[KERNEL_HALF_WIDTH] = { 
	-4.378621204796657f, -2.431625915613778f, -0.4862426846689485f, 1.4588111840004858f, 3.4048471718931532f, 5.0f };

void GaussianFilter( uint2 inputCoord, in uint2 blurDirection )
{	
	uint2 textureDimensions;
	inputTexture.GetDimensions( textureDimensions.x, textureDimensions.y );
	
	float2 dxdy = 1.0f / (float2) textureDimensions;
	float2 uvCenter = ( (float2) inputCoord.xy + 0.5f ) * dxdy;
	float output = 0.0f;
	
	for ( uint i = 0; i < KERNEL_HALF_WIDTH; i++ )
	{
		float weight = GAUSSIAN_WEIGHTS[i];
		float offset = GAUSSIAN_OFFSETS[i];
		float2 uv = uvCenter + offset * (float2)blurDirection * dxdy;
		
		output += weight * inputTexture.SampleLevel( bilinearSampler, uv, 0.0f ).r;
	}
	
	outputTexture[inputCoord] = output;
}

void BoxFilter( uint2 inputCoord, in uint2 blurDirection )
{	
	uint2 textureDimensions;
	inputTexture.GetDimensions( textureDimensions.x, textureDimensions.y );
	
	float2 dxdy = 1.0f / (float2) textureDimensions;
	float2 uvCenter = ( (float2) inputCoord.xy + 0.5f ) * dxdy;

	// (-5, -4), (-3, -2), (-1, 0), (1, 2), (3, 4), 5
	// (-2, 1), (0, 1), 2
	const float offsets[2] = { -1.5f, 0.5f };
	float output = 0.0f;
	
	for ( uint i = 0; i < 2; i++ )
	{
		float offset = offsets[i];
		float2 uv = uvCenter + offset * (float2)blurDirection * dxdy;
		
		output += 2.0f * inputTexture.SampleLevel( bilinearSampler, uv, 0.0f ).r;
	}
	
	output += inputTexture.SampleLevel( bilinearSampler, uvCenter + 2.0f * (float2)blurDirection * dxdy, 0.0f ).r;
	
	outputTexture[inputCoord] = output / 5.0f;
}

[numthreads( CS_GAUSSIAN_BLUR_X, CS_GAUSSIAN_BLUR_Y, 1 )]
void gaussian_horizontal_pass( uint3 dtid : SV_DispatchThreadID )
{
	GaussianFilter( dtid.xy, uint2( 1, 0 ) );
}

[numthreads( CS_GAUSSIAN_BLUR_X, CS_GAUSSIAN_BLUR_Y, 1 )]
void gaussian_vertical_pass( uint3 dtid : SV_DispatchThreadID )
{
	GaussianFilter( dtid.xy, uint2( 0, 1 ) );
}

[numthreads( CS_BOX_BLUR_X, CS_BOX_BLUR_Y, 1 )]
void box_filter_horizontal_pass( uint3 dtid : SV_DispatchThreadID )
{
	BoxFilter( dtid.xy, uint2( 1, 0 ) );
}

[numthreads( CS_BOX_BLUR_X, CS_BOX_BLUR_Y, 1 )]
void box_filter_vertical_pass( uint3 dtid : SV_DispatchThreadID )
{
	BoxFilter( dtid.xy, uint2( 0, 1 ) );
}