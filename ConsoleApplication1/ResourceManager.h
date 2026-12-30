#pragma once

#include "Common.h"
#include "ResourceHandles.h"
#include "Mesh.h"
#include "Model.h"
#include <vector>

#define SWAPCHAIN_COUNT 2
#define CLUSTERS_LIMIT 2048
#define MAX_LIGHTS_IN_CLUSTER 128
#define VOLUMETRICS_LIMIT 1
#define NUM_OBJECTS 100
#define NUM_LIGHTS 100

namespace Gfx
{
	// DX12 resource management scheme, handles everything from an arbitrary amount of RTs, SRV/UAV/CBVs, etc.

	enum HeapType
	{
		RTV_HEAP, DSV_HEAP, SHADER_RESOURCE_HEAP, SAMPLER_HEAP
	};

	struct DescriptorHeap
	{
		ComPtr<ID3D12DescriptorHeap> descriptorHeapPtr = nullptr;
		uint32_t descriptorSize = 0;
		uint32_t handleIndex = 0;

		// We can probably create a ring-buffer of some sort for easy insert/free
		uint32_t capacity;

		D3D12_CPU_DESCRIPTOR_HANDLE GetCpuHandle()
		{
			D3D12_CPU_DESCRIPTOR_HANDLE cpuDescriptorHandle = descriptorHeapPtr->GetCPUDescriptorHandleForHeapStart();
			cpuDescriptorHandle.ptr += handleIndex * descriptorSize;
		
			return cpuDescriptorHandle;
		}

		D3D12_GPU_DESCRIPTOR_HANDLE GetGpuHandle()
		{
			D3D12_GPU_DESCRIPTOR_HANDLE gpuDescriptorHandle = descriptorHeapPtr->GetGPUDescriptorHandleForHeapStart();
			gpuDescriptorHandle.ptr += handleIndex * descriptorSize;

			return gpuDescriptorHandle;
		}
	};

	struct GlobalDescriptorHeaps
	{
		DescriptorHeap rtvGlobalHeap = {};
		DescriptorHeap dsvGlobalHeap = {};
		DescriptorHeap shaderResourceGlobalHeap = {};
		DescriptorHeap samplerGlobalHeap = {};
	};

	struct Texture
	{
		ComPtr<ID3D12Resource> resource;

		DXGI_FORMAT format;
		DXGI_FORMAT srvFormat;

		uint32_t mips;

		DescriptorIndex srv;
		DescriptorIndex uav;
		DescriptorIndex rtv;
		DescriptorIndex dsv;

		unsigned int textureId;
		unsigned int width;
		unsigned int height;
		unsigned int depth = 1;
	};

	struct RenderTarget
	{
		Texture* rtvTexture;

		int viewportWidth;
		int viewportHeight;
		int scissorWidth;
		int scissorHeight;
	};

	struct Buffer
	{
		ComPtr<ID3D12Resource> resource;
		ComPtr<ID3D12Resource> upload;

		UINT sizeInBytes;
		UINT cpuDataSize;

		UINT numElements;
		UINT structuredByteStride;

		UINT8* mappedBufferData;
		void* cpuBufferData;

		DescriptorIndex srv;
		DescriptorIndex uav;
		DescriptorIndex cbv;

		bool isDynamic = false;
	};

	struct Sampler
	{
		D3D12_FILTER filterMode;
		D3D12_TEXTURE_ADDRESS_MODE addressMode;
		D3D12_COMPARISON_FUNC comparisonFunc = D3D12_COMPARISON_FUNC_NONE;
	};

	template<typename T, int size>
	struct ResourceBuffer
	{
		ResourceBuffer()
			: buffer( size ), maxSize( size )
		{
		}

		std::vector<T> buffer;
		int count = 0;
		int maxSize = 0;
	};

	struct VolumetricGpuData
	{
		XMFLOAT3 worldPosition = { -2.0f, -2.0f, -2.0f };
		XMFLOAT3 scaleDims = {  2.0f,  2.0f,  2.0f };
	};

	struct VolumetricInfo
	{
		uint32_t width;
		uint32_t height;
		uint32_t depth;

		XMFLOAT3 worldOrigin;

		Gfx::Texture* densityTexture;
		Gfx::Texture* historyDensityTexture;
		Gfx::Texture* accumulationTexture;
		Gfx::Texture* raymarchedTexture;
		Gfx::Texture* cloudShadowMapEsmTexture;
		Gfx::Buffer* gpuDataBuffer; // in the future, it would make sense to have a global volumetrics buffer
	};

	struct RenderableObject
	{
		Transform transform = {};
		Mesh* mesh;
		uint32_t materialId = 0;
		bool isOpaque = false;
		bool isShadowCaster = false;
		bool isVolumetric = false;

		VolumetricInfo volumetricInfo = {};
	};

	struct PointLight
	{
		XMFLOAT3 worldPosition = {};
		float squaredRadius = 0.0f;
		XMFLOAT3 color = {};
	};

	struct Cluster
	{
		int lightIndices[MAX_LIGHTS_IN_CLUSTER];
		int numLights = 0;
	};

	struct ClusterBBOX
	{
		XMFLOAT3 min;
		XMFLOAT3 max;
	};

	struct Resources
	{
		GlobalDescriptorHeaps globalDescriptorHeap;

		DescriptorHeap* GetDescriptorFromType( HeapType type )
		{
			switch( type )
			{
				case RTV_HEAP:
					return &globalDescriptorHeap.rtvGlobalHeap;
				case DSV_HEAP:
					return &globalDescriptorHeap.dsvGlobalHeap;
				case SHADER_RESOURCE_HEAP:
					return &globalDescriptorHeap.shaderResourceGlobalHeap;
				case SAMPLER_HEAP:
					return &globalDescriptorHeap.samplerGlobalHeap;
				default:
					return nullptr;
			}
		}

		D3D12_CPU_DESCRIPTOR_HANDLE GetCpuHandle( const DescriptorIndex& descriptorIndex, HeapType type )
		{
			DescriptorHeap* descriptorHeap = GetDescriptorFromType( type );
			if ( descriptorHeap == nullptr )
			{
				return {};
			}

			D3D12_CPU_DESCRIPTOR_HANDLE cpuDescriptorHandle = 
				descriptorHeap->descriptorHeapPtr->GetCPUDescriptorHandleForHeapStart();
		
			cpuDescriptorHandle.ptr += descriptorIndex.index * descriptorHeap->descriptorSize;
		
			return cpuDescriptorHandle;
		}

		D3D12_GPU_DESCRIPTOR_HANDLE GetGpuHandle( const DescriptorIndex& descriptorIndex, HeapType type )
		{
			DescriptorHeap* descriptorHeap = GetDescriptorFromType( type );
			if ( descriptorHeap == nullptr )
			{
				return {};
			}

			D3D12_GPU_DESCRIPTOR_HANDLE gpuDescriptorHandle =
				descriptorHeap->descriptorHeapPtr->GetGPUDescriptorHandleForHeapStart();

			gpuDescriptorHandle.ptr += descriptorIndex.index * descriptorHeap->descriptorSize;

			return gpuDescriptorHandle;
		}

		// Global resources
		Texture swapChainTextures[SWAPCHAIN_COUNT];
		Texture* swapChainOutputTexture;
		
		// TODO: Move these resources to the heap via my template solution
		RenderTarget renderTargets[10];
		Texture textures[100];
		Buffer buffers[100];
		Sampler samplers[100];
		Model models[10];
		Mesh meshes[10];

		// It's probably worth adding some "scene-loading" feature at some point,
		// but if you want the true shabang, render: 2000000# of renderableObjects
		// Stress scene params:
		// RenderableObjects: 1000000
		// PointLights: 1024
		ResourceBuffer<RenderableObject, NUM_OBJECTS + 3> renderableObjects;
		ResourceBuffer<PointLight, NUM_LIGHTS> pointLights;
		ResourceBuffer<Cluster, CLUSTERS_LIMIT> pointLightClusters;
		ResourceBuffer<ClusterBBOX, CLUSTERS_LIMIT> debugClusterBBOX;
		ResourceBuffer<VolumetricGpuData, 10> volumetrics;

		uint32_t textureCount = 0;
		uint32_t bufferCount = 0;
		uint32_t samplerCount = 0;
		uint32_t meshCount = 0;
		uint32_t modelCount = 0;
		uint32_t renderTargetCount = 0;

		Mesh* globalFullScreenTriangleMesh;
		Mesh* globalTestCubeMesh;

		Model globalTestTriangle;
		Model globalTestCube;
		Model globalTestFloor;
	};


	// Build global descriptor heaps
	// - Allocate a global amount of resources that we can re-use
	// - global samplers
	// - global RTVs
	// - global DSVs
	// - global shader resources
	void CreateGlobalDescriptorHeaps( ComPtr<ID3D12Device> device, GlobalDescriptorHeaps &globalDescriptorHeaps );
	
	// Allocate funcs
	bool AllocateRenderTargetView( ComPtr<ID3D12Device> device, const DescriptorHeap *rtvGlobalHeap, Texture* texture );
	bool AllocateDepthStencilView( ComPtr<ID3D12Device> device, DescriptorHeap *dsvGlobalheap, Texture* texture );
	bool AllocateShaderResourceView( ComPtr<ID3D12Device> device, const DescriptorHeap *shaderResourceHeap, Texture* texture );

	// General purpose resource creation functions
	void CreateSwapChainRTVs( ComPtr<ID3D12Device> device, ComPtr<IDXGISwapChain4> swapChain, Resources* resources, uint32_t frameCount );

	bool CreateReadTexture( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, uint32_t depth, DXGI_FORMAT format, uint32_t mips );

	bool CreateReadTexture( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, DXGI_FORMAT format, uint32_t mips );

	bool CreateRTV( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, DXGI_FORMAT format, uint32_t mips );

	bool CreateRWTexture( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, uint32_t depth, DXGI_FORMAT format, uint32_t mips );

	bool CreateRWTexture( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, DXGI_FORMAT format, uint32_t mips );

	bool CreateConstantBuffer( ComPtr<ID3D12Device> device, Buffer* buffer, Resources* resources, void* data, const UINT sizeInBytes, const UINT cpuDataSize );

	bool CreateSRVBuffer( ComPtr<ID3D12Device> device, Buffer* buffer, Resources* resources );

	bool CreateUAVBuffer( ComPtr<ID3D12Device> device, Buffer* buffer, Resources* resources );

	bool CreateDepthTexture( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, DXGI_FORMAT format, uint32_t mips );

	bool CreateStencilTexture( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, uint32_t width, uint32_t height, DXGI_FORMAT format, uint32_t mips );

	bool CreateTextureFromImage( ComPtr<ID3D12Device> device, Texture* texture, Resources* resources, const char* file );

	Texture* AddTexture( Resources* resources );
	Buffer* AddBuffer( Resources* resources );
	Sampler* AddSampler( Resources* resources );
	Mesh* AddMesh( Resources* resources );
	Model* AddModel( Resources* resources );
	RenderTarget* AddRenderTarget( Resources* resources );
	// RenderableObject* AddRenderableObject( Resources* resources );

	template<typename T, int size>
	T* AddToResourceBuffer( ResourceBuffer<T, size>* resourceBuffer )
	{
		return &resourceBuffer->buffer[resourceBuffer->count++];
	}

} // namespace ResourceManager