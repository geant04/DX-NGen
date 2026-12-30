#ifndef __VOLUMETRICS_UTIL_HLSLI__
#define __VOLUMETRICS_UTIL_HLSLI__

#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

#define GLOBAL_CLOUD_HEIGHT 70.0f
#define GLOBAL_CLOUD_BOUNDS_X 3000.0f
#define GLOBAL_CLOUD_BOUNDS_Y 40.0f
#define GLOBAL_CLOUD_BOUNDS_Z 3000.0f

#define GLOBAL_FOG_HEIGHT 7.0f
#define GLOBAL_FOG_BOUNDS_X 50.0f
#define GLOBAL_FOG_BOUNDS_Z 50.0f

#define GLOBAL_CLOUD_ESM_EXPONENT 4.0f

static const float3 globalSunColor = float3( 1.0f, 0.95f, 0.85f ) * 10.0f;
static const float3 globalSunAmbient = float3( 0.25f, 0.3f, 0.4f ) * 0.65f;

float VolumeDensity( float3 worldPosition, VolumetricData volumetric )
{
	// volumetric is useless!!! global fog for simplicity
	return 1.0f;
}

float GetVolumeFogDensity( float3 worldPosition )
{
	// VolumetricData volumetric, for now, is rather irrelevant
	VolumetricData adHocData;
	adHocData.worldPosition = 0.0f;
	adHocData.scaleDims = float3( GLOBAL_FOG_BOUNDS_X, GLOBAL_FOG_HEIGHT, GLOBAL_FOG_BOUNDS_Z );
	
	float fogThickness = 1.0f;
	const float volumeDensity = 0.075f;
	
	const float fogBaseHeight = 0.0f;	// height where fog is at full density
	const float heightFalloff = 0.06f;	// higher = fog hugs the ground tighter
	float heightFactor = exp( -heightFalloff * max( worldPosition.y - fogBaseHeight, 0.0f ) );
	
	return fogThickness * heightFactor * volumeDensity; // fogThickness * VolumeDensity( worldPosition, adHocData ) * heightFactor;
}

float HenyeyGreensteinPhase( float cosTheta, float g )
{
	 // g = anistotropy
	float g2 = g * g;
	float denom = 1.0f + g2 - 2 * g * cosTheta;
	return ( 1.0f - g2 ) / ( 4.0f * 3.14159265f * pow( denom, 1.5f ) );
}

float IGN( int pixelX, int pixelY )
{
	return fmod( 52.9829189f * fmod( 0.06711056f * float( pixelX ) + 0.00583715f * float( pixelY ), 1.0f ), 1.0f );
}

float GetIGNJitter( uint frameIndex )
{
	return IGN( frameIndex & 1023, 0);
}

// src: https://www.shadertoy.com/view/4sfGzS
float Hash( float3 p )
{
	p = frac( p * 0.3183099f + 0.1f ) * 17.0f;
	return frac( p.x * p.y * p.z * ( p.x + p.y + p.z ) );
}

// TODO: Move this to a compute texture? We'll do this later when it becomes a real concern
float ValueNoise( float3 p )
{
	float3 i = floor( p ), f = frac( p );
	f = f * f * ( 3.0f - 2.0f * f );
	float a = lerp( Hash( i ), Hash( i + float3( 1, 0, 0 ) ), f.x );
	float b = lerp( Hash( i + float3( 0, 1, 0 ) ), Hash( i + float3( 1, 1, 0 ) ), f.x );
	float c = lerp( Hash( i + float3( 0, 0, 1 ) ), Hash( i + float3( 1, 0, 1 ) ), f.x );
	float d = lerp( Hash( i + float3( 0, 1, 1 ) ), Hash( i + float3( 1, 1, 1 ) ), f.x );
	return lerp( lerp( a, b, f.y ), lerp( c, d, f.y ), f.z );
}

float GetRaymarchDensity( float3 p )
{
#if 0
	float density = 0.0f;
	
	// Temporary bounds checks
	{
		float cloudDensity = 0.025f;
		
		cloudDensity *= ( worldPosition.x > -GLOBAL_CLOUD_BOUNDS_X && worldPosition.x < GLOBAL_CLOUD_BOUNDS_X );
		cloudDensity *= ( worldPosition.y > ( GLOBAL_CLOUD_HEIGHT - GLOBAL_CLOUD_BOUNDS_Y ) && worldPosition.y < ( GLOBAL_CLOUD_HEIGHT + GLOBAL_CLOUD_BOUNDS_Y ) );
		cloudDensity *= ( worldPosition.z > -GLOBAL_CLOUD_BOUNDS_Z && worldPosition.z < GLOBAL_CLOUD_BOUNDS_Z );
		
		density += cloudDensity;
	}
	
	return density;
#endif
	
	const float bottom = GLOBAL_CLOUD_HEIGHT - GLOBAL_CLOUD_BOUNDS_Y;
	float h = ( p.y - bottom ) / ( 2.0f * GLOBAL_CLOUD_BOUNDS_Y ); // 0 = base, 1 = top
	if ( h < 0.0f || h > 1.0f || abs( p.x ) > GLOBAL_CLOUD_BOUNDS_X || abs( p.z ) > GLOBAL_CLOUD_BOUNDS_Z )
		return 0.0f;

	float3 q = p * 0.06f; // cloud size
	
	// Octaves of noise
	float noise = ( ValueNoise( q ) * 4.0f + ValueNoise( q * 2.03f ) * 2.0f + ValueNoise( q * 4.01f ) ) / 7.0f;
	float profile = saturate( h / 0.15f ) * saturate( ( 1.0f - h ) / 0.6f ); // flat base, soft top

	const float coverage = 0.6f;
	
	return saturate( ( noise * profile - ( 1.0f - coverage ) ) / coverage ) * 0.15f;
}

float GetGlobalDensity( float3 worldPosition )
{
	float cloudDensity = GetRaymarchDensity( worldPosition );
	float fogDensity = GetVolumeFogDensity( worldPosition );
	
	return cloudDensity + fogDensity;
}

// cosTheta being that of the viewDirection and the sunDirection
float RockstarPhaseFunction( float g, float cosTheta, float sampleExtinction )
{
	const float	lobeWeight0 = 0.7f;
	const float lobeWeight1 = 0.3f;
	float hg1 = HenyeyGreensteinPhase( cosTheta, g );
	
	const uint octaves = 2;
	float hgOctaveSum = 0.0f;
	float anisotropyStrength = 0.666f * g;
	
	for ( int octave = 0; octave < octaves; octave++ )
	{
		// Lowering anisotropy per octave
		hgOctaveSum += HenyeyGreensteinPhase( cosTheta, anisotropyStrength );
		
		anisotropyStrength *= 0.666f;
	}
	
	float phaseOutput = 0.0f;
	phaseOutput += hg1 * lobeWeight0;
	phaseOutput += hgOctaveSum * ( lobeWeight1 * sampleExtinction / ( octaves - 1 ) );
	
	// TODO: Add "Plausible back-scattering effect"
	
	return phaseOutput;
}

float CloudRaymarchVisibility( float3 worldPosition, float3 dirToSun ) // remove this? unused code
{
	float visibility = 0.0f;
	float arbitraryDistance = 1.0f;
	float density = GetRaymarchDensity( worldPosition + dirToSun * arbitraryDistance );
	
	return exp( -density * arbitraryDistance );
}

float SunOpticalDepth( float3 p, float3 toSun )
{
	float tau = 0.0f, dist = 0.0f, dt = 2.0f;
	for ( uint i = 0; i < 6; i++ )
	{
		tau  += GetRaymarchDensity( p + toSun * ( dist + 0.5f * dt ) ) * dt;
		dist += dt;
		dt   *= 1.6f;
	}
	return tau;
}

float3 GetRaymarchInScattering( float3 worldPosition, float3 viewDir, float3 dirToSun, float sampleExtinction )
{
	// Use the same equation from the RDR2 Rockstar talk
	// Mathematically, then, this is: sum of all lights do: PhaseFunc(g, thetaI) * Visibility(i, x) * Light(i, x)
	// Where i is the step position, x is the position, I think...
	float3 outColor = 0.0f;
	float cosTheta = dot( viewDir, dirToSun );
	
	float phase = RockstarPhaseFunction( 0.8f, cosTheta, sampleExtinction );
	float visibility = exp( -SunOpticalDepth( worldPosition, dirToSun ) ); // CloudRaymarchVisibility( worldPosition, dirToSun );
	float3 sunRadiance = 1.0f;
	
	outColor += phase * visibility * sunRadiance;
	outColor += globalSunAmbient;
	
	return outColor;
}

float3 GetVolumetricFogInScattering( float3 worldPosition, float3 viewDir, float3 dirToSun, float3 sampleExtinction )
{
	return 1.0f;
}

float3 GetVolumetricFogVisibility( float3 worldPosition, float4x4 lightViewProj, Texture2D<float> esmShadowMap, SamplerState bilinearSampler )
{
	float4 lightDepthPosition = mul( lightViewProj, float4( worldPosition, 1.0f ) );
	float4 ndcLightPosition = ( lightDepthPosition ) / lightDepthPosition.w;
	
	const float2 lightUV = float2( 0.5f, -0.5f ) * ndcLightPosition.xy + float2( 0.5f, 0.5f );
	float visibility = 1.0f;
	
	if ( all( lightUV >= 0.0f ) && all( lightUV <= 1.0f ) )
	{
		const float occluder = esmShadowMap.SampleLevel( bilinearSampler, lightUV, 0.0f );
		const float receiver = exp( ndcLightPosition.z * ESM_EXPONENT );
		
		visibility = saturate( occluder / receiver );
	}
	
	// Returns a shadow value
	return visibility;
}

float GetCloudVisibility( float3 samplePos, float4x4 lightViewProj, Texture2D<float> cloudEsmShadowMap, SamplerState bilinearSampler )
{
	float cloudShadowVisibility = 1.0f;
	
	float4 clipPosition = mul( lightViewProj, float4( samplePos, 1.0f ) );
	float2 uv = float2( 0.5f, -0.5f ) * clipPosition.xy + 0.5f;
			
	if ( all( uv >= 0.0f ) && all( uv <= 1.0f ) )
	{
		float occluder = cloudEsmShadowMap.SampleLevel( bilinearSampler, uv, 0.0f );
		float receiver = clipPosition.z * ( 150.0f - 0.1f ) + 300.0f;

		const float sharpness = 0.1f;
		cloudShadowVisibility = saturate( exp( -sharpness * ( receiver - occluder ) ) );
	}
			
	return cloudShadowVisibility;
}

float3 GetGlobalInScattering( float3 worldPosition, float3 viewDir, float3 dirToSun, float3 sampleExtinction, float temporaryVisibilityValue )
{
	float3 outColor = 0.0f;
	float cosTheta = dot( viewDir, dirToSun );
	
	float3 sunRadiance = 2.0f;
	float3 sunAmbient = 1.0f;
	
	float fogDensity = GetVolumeFogDensity( worldPosition );
	float cloudDensity = GetRaymarchDensity( worldPosition );
	float totalDensity = fogDensity + cloudDensity;
	
	if ( totalDensity <= 0.0f )
	{
		return 0.0f;
	}
	
	float phaseFog = HenyeyGreensteinPhase( cosTheta, 0.90f );
	float phaseCloud = RockstarPhaseFunction( 0.8f, cosTheta, cloudDensity );
	
	float fogVisibility = temporaryVisibilityValue;
	float cloudVisibility = 1.0f;
	
	float3 fogInScattering = phaseFog * fogVisibility * sunRadiance;
	float3 cloudInScattering = phaseCloud * cloudVisibility * sunRadiance;
	
	// separate ambient lighting functions for raymarch and froxel
	
	return lerp( fogInScattering, cloudInScattering, cloudDensity / totalDensity );
}

#endif // #ifndef __VOLUMETRICS_UTIL_HLSLI__