#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"
#include "VolumetricsUtil.hlsli"

StructuredBuffer<VolumetricData> volumetrics : register( t0, space1 );
StructuredBuffer<PointLight> lights : register( t1, space1 );
Texture2D<float> esmShadowMap : register( t0, space0 );
Texture2D<float> cloudEsmShadowMap : register( t1, space0 );
Texture3D<float4> historyFroxelData : register( t2, space0 );
SamplerState bilinearSampler : register( s0 );

RWTexture3D<float4> froxelData : register( u0, space0 );
RWTexture3D<float4> accumulatedFroxelData : register( u1, space0 );
RWTexture3D<float4> outHistoryFroxelData : register( u2, space0 );

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

#define CS_VOLUMETRICS_PROCESS_X 16
#define CS_VOLUMETRICS_PROCESS_Y 8
#define CS_VOLUMETRICS_PROCESS_Z 2

// Also gets lighting (in-scattering)/density data... will rename later
float4 GetDensity( in ClusterBBOX froxel, in VolumetricData volumetric, float3 jitter )
{
	float3 froxelCenter = 0.5f * ( froxel.min + froxel.max );
	froxelCenter += ( jitter - 0.5f ) * ( froxel.max - froxel.min );
	
	float3 froxelWorldCenter = mul( data.viewInverse, float4( froxelCenter, 1.0f ) ).xyz;
	
	float sliceThickness = froxel.max.z - froxel.min.z;
	float nearFade = smoothstep( 0.0001f, VOLUME_FAR_Z * 0.75f, froxelCenter.z );
	float density = GetVolumeFogDensity( froxelWorldCenter ) * nearFade;
	
	float3 outColor = 0.0f;
	
	// ESM shadow sample
	float visibility = GetVolumetricFogVisibility( froxelWorldCenter, data.lightViewProj, esmShadowMap, bilinearSampler );
	visibility *= GetCloudVisibility( froxelWorldCenter, data.lightViewProj, cloudEsmShadowMap, bilinearSampler );
	
	float3 viewDir = normalize( froxelWorldCenter - data.cameraPosition.xyz );
	float3 inScattering = GetGlobalInScattering( froxelWorldCenter, -viewDir, 
		normalize( data.sunDirection ), density, visibility );
		
	outColor = inScattering * ( 1.0f - exp( -density ) );
	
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
	// float3 jitter = FroxelJitter( float2( dtid.xy ), data.frameNumber );
	float3 jitter = float3( GetIGNJitter( data.frameNumber + 37 ), GetIGNJitter( data.frameNumber + 61 ), GetIGNJitter( data.frameNumber ) );
	float4 scatteringDensity = GetDensity( bbox, volumetrics[0], jitter );
	
	// Weird wacky temporal stuff because I said so
	float3 froxelViewPos = 0.5f * ( bbox.min + bbox.max );
	float3 worldPosition = mul( data.viewInverse, float4( froxelViewPos, 1.0f ) ).xyz;
	
	float4 currdClipPos = mul( data.modelViewProj, float4( worldPosition, 1.0f ) ).xyzw;
	float4 prevClipPos = mul( data.prevViewProj, float4( worldPosition, 1.0f ) ).xyzw;
	
	float3 currUVW = ( float3( dtid ) + 0.5f ) / float3( FROXEL_DIMS_X, FROXEL_DIMS_Y, FROXEL_DIMS_Z );
	float3 prevUVW = currUVW;
	bool isValidPrevFroxel = false;
	
	// Shrimple previous compute calculation business stufferoni
	if ( prevClipPos.w > 0.0f && currdClipPos.w > 0.0f )
	{
		float2 currUV = float2( 0.5f, -0.5f ) * ( currdClipPos.xy / currdClipPos.w ) + 0.5f;
		float2 prevUV = float2( 0.5f, -0.5f ) * ( prevClipPos.xy / prevClipPos.w ) + 0.5f;
		
		float currSlice = GetSliceFromViewZ( currdClipPos.w, FROXEL_DIMS_Z, VOLUME_NEAR_Z, VOLUME_FAR_Z );
		float prevSlice = GetSliceFromViewZ( prevClipPos.w, FROXEL_DIMS_Z, VOLUME_NEAR_Z, VOLUME_FAR_Z );
		
		float3 delta = float3( prevUV - currUV, ( prevSlice - currSlice ) / FROXEL_DIMS_Z );
		prevUVW = currUVW + delta;
		isValidPrevFroxel = all( prevUVW >= 0.0f ) && all( prevUVW <= 1.0f );
	}
	
	if ( isValidPrevFroxel )
	{
		float4 prevFroxelSample = historyFroxelData.SampleLevel( bilinearSampler, prevUVW, 0.0f );
		float motion = length( ( currUVW - prevUVW ) * float3( FROXEL_DIMS_X, FROXEL_DIMS_Y, FROXEL_DIMS_Z ) );
		float alpha = lerp( 0.1f, 0.6f, saturate( motion / 2.0f ) );
		scatteringDensity.rgba = lerp( prevFroxelSample.rgba, scatteringDensity.rgba, alpha );
	}
	// scatteringDensity.rgb *= ( 1.0f - exp( -scatteringDensity.a ) );
	
	froxelData[dtid] = scatteringDensity;
}

float3 GetPointLightInScattering( uint3 pos )
{	
	ClusterBBOX bbox = GetClusterBBOX( pos, data.projInverse, 
		uint3( FROXEL_DIMS_X, FROXEL_DIMS_Y, FROXEL_DIMS_Z ), VOLUME_NEAR_Z, VOLUME_FAR_Z );
	
	// Compensate with the slice thickness to somehow reduce flickering?
	float softness = max( 1.0f, bbox.max.z - bbox.min.z );
	
	float3 worldPosition = mul( data.viewInverse, float4( 0.5f * ( bbox.min + bbox.max ), 1.0f ) ).xyz;
	float3 viewDir = normalize( worldPosition - data.cameraPosition.xyz );
	
	float3 inScattering = 0.0f;
	
	for ( uint i = 0; i < data.numPointLights; i++ )
	{
		PointLight light = lights[i];
		float3 lightToFroxel = worldPosition - light.worldPosition;
		
		float phaseCos = dot( normalize( lightToFroxel ), -viewDir );
		float pointPhase = HenyeyGreensteinPhase( phaseCos, 0.30f );
		
		const float fogBoost = 50.0f;
		
		inScattering.rgb += ( fogBoost * pointPhase * GetPointLightIrradiance( light, worldPosition, softness ) );
	}
	
	return inScattering;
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
		float4 currentSliceValue = froxelData[uint3( dtid.xy, 0 )].rgba;
		outHistoryFroxelData[uint3( dtid.xy, 0 )].rgba = currentSliceValue;
		
		float3 pointLightInScattering = GetPointLightInScattering( uint3( dtid.xy, 0 ) );
		currentSliceValue.rgb += pointLightInScattering * ( 1.0f - exp( -currentSliceValue.a ) );
		
		WriteOutput( uint3( dtid.xy, 0 ), currentSliceValue );
		
		for ( uint z = 1; z < FROXEL_DIMS_Z; z++ )
		{
			float4 nextSliceValue = froxelData[uint3( dtid.xy, z )].rgba;
			outHistoryFroxelData[uint3( dtid.xy, z )].rgba = nextSliceValue;
			
			float3 pointLightInScattering = GetPointLightInScattering( uint3( dtid.xy, z ) );
			nextSliceValue.rgb += pointLightInScattering * ( 1.0f - exp( -nextSliceValue.a ) );
			
			currentSliceValue = AccumulateScattering( currentSliceValue, nextSliceValue );
			WriteOutput( uint3( dtid.xy, z ), currentSliceValue );
		}
	}
}