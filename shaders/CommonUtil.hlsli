#ifndef __COMMON_UTIL_HLSLI__
#define __COMMON_UTIL_HLSLI__

#include "CommonBuffers.hlsli"

#define FAR_Z 1000.0f
#define NEAR_Z 0.1f

#define VOLUME_FAR_Z 50.0f
#define VOLUME_NEAR_Z 0.2f

#define RAYMARCH_MAX_Z 600.0f

#define ESM_EXPONENT 60.0f

float LinearizeDepth( float depth, float nearZ, float farZ )
{
	return ( nearZ * farZ ) / ( farZ - depth * ( farZ - nearZ ) );
}

float LinearizeDepth01( float depth, float nearZ, float farZ )
{
	return nearZ / ( farZ - depth * ( farZ - nearZ ) );
}

float normalizedDepthToViewZ( float value, float nearZ, float farZ )
{
	return ( farZ - nearZ ) * value + nearZ;
}

float GetViewZFromSlice( float slicePortion, float nearZ, float farZ )
{
	return nearZ * pow( farZ / nearZ, slicePortion );
}

float GetSliceFromViewZ( float linearViewZ, float numSlices, float nearZ, float farZ )
{	
	const float scale = ( numSlices / log( farZ / nearZ ) );
	const float bias = ( ( numSlices * log( nearZ ) ) / log( farZ / nearZ ) );
	float slice = ( log( linearViewZ ) * scale - bias );
	
	return slice;
}

float3 uvToViewRay( float4x4 camProjInverse, float2 uv )
{
	float3 ndc = float3( 2.0f * uv.x - 1.0f, 1.0f - 2.0f * uv.y, 1.0f );
	float4 viewPos = mul( camProjInverse, float4( ndc, 1.0f ) );
	viewPos.xyz /= viewPos.w;
	viewPos.xyz /= viewPos.z; // convert to -tan(fovY/2) * aspect, +tan(fovY/2) * aspect in X at (0,0), (1, 0)?
	return viewPos.xyz;
}

ClusterBBOX GetClusterBBOX( uint3 dtid, float4x4 camProjInverse, uint3 dims, float nearZ, float farZ )
{	
	uint numClustersX = dims.x;
	uint numClustersY = dims.y;
	uint numClustersZ = dims.z;
	
	float invClusterDimsX = 1.0f / float( numClustersX );
	float invClusterDimsY = 1.0f / float( numClustersY );
	float invClusterDimsZ = 1.0f / float( numClustersZ );
		
	float2 uvMin = float2( dtid.x, dtid.y ) / float2( numClustersX, numClustersY );
	float2 uvMax = ( float2( dtid.x, dtid.y ) + 1.0f ) / float2( numClustersX, numClustersY );
	
	float3 viewRays[4];
	viewRays[0] = uvToViewRay( camProjInverse, float2( uvMin.x, uvMin.y ) );
	viewRays[1] = uvToViewRay( camProjInverse, float2( uvMax.x, uvMin.y ) );
	viewRays[2] = uvToViewRay( camProjInverse, float2( uvMin.x, uvMax.y ) );
	viewRays[3] = uvToViewRay( camProjInverse, float2( uvMax.x, uvMax.y ) );
	
	// https://www.aortiz.me/2018/12/21/CG.html
	float slicePortionNear = float( dtid.z ) * invClusterDimsZ;
	float slicePortionFar = float( dtid.z + 1 ) * invClusterDimsZ;
	
	float minZ = GetViewZFromSlice( slicePortionNear, nearZ, farZ );// nearZ * pow( farZ / nearZ, slicePortionNear );
	float maxZ = GetViewZFromSlice( slicePortionFar, nearZ, farZ ); // nearZ * pow( farZ / nearZ, slicePortionFar );
	
	ClusterBBOX bbox;
	bbox.max = float3( -1e30, -1e30, -1e30 );
	bbox.min = -bbox.max;
	
	for ( uint i = 0; i < 4; i++ )
	{
		float3 minPoint = viewRays[i] * minZ; // 0.01f * -tan(fovY/2) * aspect at uv(0, 0)
		float3 maxPoint = viewRays[i] * maxZ; // 1000.0f * -tan(fovY/2) * aspect at uv(0, 0)
		
		bbox.min = min( bbox.min, min( minPoint, maxPoint ) );
		bbox.max = max( bbox.max, max( minPoint, maxPoint ) );
	}
	
	return bbox;
}

float3 GetPointLightIrradiance( in PointLight pointLight, float3 worldPosition, float softness = 0.0001f )
{		
	float3 worldPosToLightPos = pointLight.worldPosition - worldPosition;
	float distToLightSq = dot( worldPosToLightPos, worldPosToLightPos );
	float attenuation = saturate( 1.0f - distToLightSq / pointLight.squaredRadius );
	
	// pointLight.color
	return 0.05f * ( pointLight.color ) * ( pointLight.squaredRadius / ( distToLightSq + softness ) ) * attenuation * attenuation;
}

#endif // #ifndef __COMMON_UTIL_HLSLI__