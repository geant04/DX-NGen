#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

StructuredBuffer<VolumetricData> volumetrics : register( t0, space1 );
StructuredBuffer<PointLight> lights : register( t1, space1 );

RWTexture3D<float4> froxelData : register( u0, space0 );
RWTexture3D<float4> accumulatedFroxelData : register( u1, space0 );

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

#define CS_VOLUMETRICS_PROCESS_X 16
#define CS_VOLUMETRICS_PROCESS_Y 8
#define CS_VOLUMETRICS_PROCESS_Z 2

float VolumeDensity( float3 worldPosition, VolumetricData volumetric )
{
	float3 q = abs( worldPosition - volumetric.worldPosition) - 0.5f * volumetric.scaleDims;
	float signedDistance = max( q.x, max( q.y, q.z ) );
	return 0.5f * saturate( 1.0f - signedDistance );
}

// Also gets lighting (in-scattering)/density data... will rename later
float4 GetDensity( in ClusterBBOX froxel, in VolumetricData volumetric )
{
	float3 froxelCenter = 0.5f * ( froxel.min + froxel.max );
	float3 froxelWorldCenter = mul( data.viewInverse, float4( froxelCenter, 1.0f ) ).xyz;
	
	float fogThickness = 0.12f;
	float extinction = fogThickness * VolumeDensity( froxelWorldCenter, volumetric );
	float sliceThickness = froxel.max.z - froxel.min.z;
	float density = extinction * sliceThickness;
	
	float3 outColor = 0.0f;
	// Grab arbitrary light source
	for ( uint i = 0; i < data.numPointLights; i++ )
	{
		PointLight light = lights[i];
		float3 irradiance = GetPointLightIrradiance( light, froxelWorldCenter );		
		outColor += irradiance;
	}
	
	outColor += 0.4f; // ambient sky color
	
	outColor *= density;
	
	return float4( outColor, density );
}

[numthreads( CS_VOLUMETRICS_PROCESS_X, CS_VOLUMETRICS_PROCESS_Y, CS_VOLUMETRICS_PROCESS_Z )]
void cs_density_gather( uint3 dtid : SV_DispatchThreadID )
{
	// Gathering density itself works very similarly to the clustered lights setup
	// Derive X/Y bbox bounds for storing density, we need to check if there is an intersection
	// Z is exponential based on dtid.z
	
	uint numFroxelsX = FROXEL_DIMS_X;
	uint numFroxelsY = FROXEL_DIMS_Y;
	uint numFroxelsZ = FROXEL_DIMS_Z;
	
	if ( dtid.x >= numFroxelsX || dtid.y >= numFroxelsY || dtid.z >= numFroxelsZ )
	{
		return;
	}
	
	ClusterBBOX bbox = GetClusterBBOX( dtid, data.projInverse, uint3( numFroxelsX, numFroxelsY, numFroxelsZ ), VOLUME_NEAR_Z, VOLUME_FAR_Z );
	
	// Goal: Per each froxel, derive the density of the world-space density of a 3D voxel block, then write to it	
	froxelData[dtid] = GetDensity( bbox, volumetrics[0] );
}

void WriteOutput( in uint3 pos, in float4 colorAndDensity )
{
	float4 finalValue = float4( colorAndDensity.rgb, exp( -colorAndDensity.a ) );
	accumulatedFroxelData[pos].rgba = finalValue;
}

float4 AccumulateScattering( float4 frontColorAndDensity, float4 backColorAndDensity )
{
	// I don't really understand this logic for lighitng that was shown in the SIGGRAPH talk
	float3 accumulatedColorTransmittance = frontColorAndDensity.rgb + saturate( exp( -frontColorAndDensity.a ) ) * backColorAndDensity.rgb;
	return float4( accumulatedColorTransmittance, frontColorAndDensity.a + backColorAndDensity.a );
}

[numthreads( CS_VOLUMETRICS_PROCESS_X, CS_VOLUMETRICS_PROCESS_Y, 1 )]
void cs_accumulate_scattering( uint3 dtid : SV_DispatchThreadID )
{
	// Gathering density itself works very similarly to the clustered lights setup
	// Derive X/Y bbox bounds for storing density, we need to check if there is an intersection
	// Z is exponential based on dtid.z
	
	uint numFroxelsX = FROXEL_DIMS_X;
	uint numFroxelsY = FROXEL_DIMS_Y;
	
	if ( dtid.x >= numFroxelsX || dtid.y >= numFroxelsY )
	{
		return;
	}
	
	// Each thread handles a chunk in our 2D, loop for our FROXEL_DIMS_Z
	// Raymarching code begins now
	{
		float4 currentSliceValue = froxelData[uint3(dtid.xy, 0)].rgba;
		WriteOutput( uint3( dtid.xy, 0 ), currentSliceValue );
		
		for ( uint z = 1; z < FROXEL_DIMS_Z; z++ )
		{
			float4 nextSliceValue = froxelData[uint3(dtid.xy, z)].rgba;
			currentSliceValue = AccumulateScattering( currentSliceValue, nextSliceValue );
			WriteOutput( uint3( dtid.xy, z ), currentSliceValue );
		}
	}
}