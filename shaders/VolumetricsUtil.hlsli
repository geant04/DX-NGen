#ifndef __VOLUMETRICS_UTIL_HLSLI__
#define __VOLUMETRICS_UTIL_HLSLI__

#include "CommonBuffers.hlsli"

#define GLOBAL_CLOUD_HEIGHT 50.0f
#define GLOBAL_CLOUD_BOUNDS_X 50.0f
#define GLOBAL_CLOUD_BOUNDS_Y 20.0f
#define GLOBAL_CLOUD_BOUNDS_Z 50.0f

#define GLOBAL_FOG_HEIGHT 0.0f
#define GLOBAL_FOG_BOUNDS_X 50.0f
#define GLOBAL_FOG_BOUNDS_Z 50.0f

static const float3 globalSunColor = float3( 1.0f, 0.95f, 0.85f ) * 3.0f;
static const float3 globalSunAmbient = float3( 0.15f, 0.2f, 0.3f ) * 0.75f;

float VolumeDensity( float3 worldPosition, VolumetricData volumetric )
{
	float3 q = abs( worldPosition - volumetric.worldPosition) - 0.45f * volumetric.scaleDims;
	float signedDistance = max( q.x, max( q.y, q.z ) );
	float fallOff = 2.5f;
	float density = 0.5f * saturate( 1.0f - signedDistance / fallOff );
	return density;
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

float GetRaymarchDensity( float3 worldPosition )
{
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
}

// cosTheta being that of the viewDirection and the sunDirection
float RockstarPhaseFunction( float g, float cosTheta, float sampleExtinction )
{
	const float	lobeWeight0 = 0.7f;
	const float lobeWeight1 = 0.3f;
	float hg1 = HenyeyGreensteinPhase( cosTheta, g );
	
	const uint octaves = 2;
	float hgOctaveSum = 0.0f;
	for ( int octave = 0; octave < octaves; octave++ )
	{
		// Lowering anisotropy per octave
		hgOctaveSum += HenyeyGreensteinPhase( cosTheta, pow( 0.666f, (float) octave ) * -g );	
	}
	
	float phaseOutput = 0.0f;
	phaseOutput += hg1 * lobeWeight0;
	phaseOutput += hgOctaveSum * ( lobeWeight1 * sampleExtinction / ( octaves - 1 ) );
	
	// TODO: Add "Plausible back-scattering effect"
	
	return phaseOutput;
}

float CloudRaymarchVisibility( float3 worldPosition, float3 dirToSun )
{
	float visibility = 0.0f;
	float arbitraryDistance = 1.0f;
	float density = GetRaymarchDensity( worldPosition + dirToSun * arbitraryDistance );
	
	return exp( -density * arbitraryDistance );
}

// Optical depth from p toward the sun, a few steps with growing size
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

#endif // #ifndef __VOLUMETRICS_UTIL_HLSLI__