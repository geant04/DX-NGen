#include "CommonBuffers.hlsli"
#include "CommonUtil.hlsli"

StructuredBuffer<PointLight> pointLights : register(t0, space1);
RWStructuredBuffer<Cluster> clusters : register(u0, space1);
RWStructuredBuffer<ClusterBBOX> clusterBBOX : register(u1, space1);

cbuffer CameraConstants : register(b0)
{
	CameraConstantsData data;
}

#define CS_CLUSTER_PROCESS_X 16
#define CS_CLUSTER_PROCESS_Y 8
#define CS_CLUSTER_PROCESS_Z 2

struct ClusterData
{
	float2 minUV;
	float2 maxUV;
};

bool isLightInCluster( in ClusterBBOX bbox, in PointLight pointLight )
{
	float3 lightViewPosition = mul( data.view, float4( pointLight.worldPosition, 1.0f ) ).xyz;
	float lightRadius = sqrt( pointLight.squaredRadius ); // Oh well!
	
	bool isInX = ( ( bbox.min.x - lightRadius ) < lightViewPosition.x ) 
				&& ( lightViewPosition.x < ( bbox.max.x + lightRadius ) );
	bool isInY = ( ( bbox.min.y - lightRadius ) < lightViewPosition.y ) 
				&& ( lightViewPosition.y < ( bbox.max.y + lightRadius ) );
	bool isInZ = ( ( bbox.min.z - lightRadius ) < lightViewPosition.z ) 
				&& ( lightViewPosition.z < ( bbox.max.z + lightRadius ) );
	
	return isInX && isInY && isInZ;
}

[numthreads( CS_CLUSTER_PROCESS_X, CS_CLUSTER_PROCESS_Y, CS_CLUSTER_PROCESS_Z )]
void cs_main( uint3 dtid : SV_DispatchThreadID )
{
	// Working ex: ( dims: 2 x 2 x 2 )
	// min/max id: [0, 7]
	// 0, 1 - z : 0
	// 2, 3 - z : 0
	// 4, 5 - z : 1
	// 6, 7 - z : 1
	
	// Group pointLights and assign them to clusters
	// Interesting idea: processs by threads, then assign numLights by atomics? hmm...
	uint numClustersX = data.clusterDims.x;
	uint numClustersY = data.clusterDims.y;
	uint numClustersZ = data.clusterDims.z;
	uint clusterId = (dtid.x + dtid.y * numClustersX ) + dtid.z * ( numClustersX * numClustersY );
	
	if ( dtid.x >= numClustersX || dtid.y >= numClustersY || dtid.z >= numClustersZ )
	{
		return;
	}
	
	clusters[clusterId].numLights = 0;
	uint numLights = 0;
	
	ClusterBBOX bbox = GetClusterBBOX( dtid, data.projInverse, data.clusterDims, NEAR_Z, FAR_Z );
	
	for ( uint i = 0 ; i < data.numPointLights && numLights < MAX_LIGHTS_IN_CLUSTER; i++ )
	{	
		if ( isLightInCluster( bbox, pointLights[i] ) )
		{
			clusters[clusterId].pointLightIndices[numLights++] = i;
		}
	}
	
	clusterBBOX[clusterId] = bbox;
	
	clusters[clusterId].numLights = numLights;
}