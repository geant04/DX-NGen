#ifndef __COMMON_BUFFERS_HLSLI__
#define __COMMON_BUFFERS_HLSLI__

#define NULL_ID 0xFFFFFFFF

struct CameraConstantsData
{
	float4x4 modelViewProj;
	float4x4 viewProjInverse;
	float4x4 prevViewProj;
	float4x4 lightViewProj;
	float4x4 lightProjInverse;
	float4x4 lightViewInverse;
	float4x4 projInverse;
	float4x4 view;
	float4x4 viewInverse;
	float4 cameraPosition;
	float3 sunDirection;
	uint frameNumber;
	bool resetPathTracer;
	float invScreenWidth;
	float invScreenHeight;
	uint numTransforms;
	uint numPointLights;
	uint3 clusterDims;
};

struct TransformData
{
	float4x4 model;
};

struct IndirectCommand
{
	uint vertexCountPerInstance;
	uint instanceCount;
	uint startVertexLocation;
	uint startInstanceLocation;
};

struct PointLight
{
	float3 worldPosition;
	float squaredRadius;
	float3 color;
};

#define MAX_LIGHTS_IN_CLUSTER 128

#define FROXEL_DIMS_X 160
#define FROXEL_DIMS_Y 90
#define FROXEL_DIMS_Z 64

struct Cluster
{
	uint pointLightIndices[MAX_LIGHTS_IN_CLUSTER];
	uint numLights;
};

struct ClusterBBOX
{
	float3 min;
	float3 max;
};

struct VolumetricData
{
	float3 worldPosition;
	float3 scaleDims;
};

#endif // #ifndef __COMMON_BUFFERS_HLSLI__