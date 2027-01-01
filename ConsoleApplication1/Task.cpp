#include "Task.h"
#include "Pipeline.h"

#include <iostream>


void DrawTask::BindPipeline( ID3D12GraphicsCommandList* cmd )
{
	// Bind the root signature and PSO before binding any descriptor tables against them
	cmd->SetGraphicsRootSignature( rootSignature.Get() );
	cmd->SetPipelineState( pipelineState.Get() );

	// First time lambda... so excited...
	auto uploadBuffer { []( std::vector<Gfx::Buffer*>& buffers ) 
		{
			for ( Gfx::Buffer* buffer : buffers )
			{
				if ( buffer->isDynamic )
				{
					memcpy( buffer->mappedBufferData, buffer->cpuBufferData, buffer->cpuDataSize );
				}
			}
		}
	};

	uploadBuffer( constantBuffers );
	uploadBuffer( readBuffers );
	uploadBuffer( writeBuffers );

	if ( descriptorHeap == nullptr || descriptorHeap->descriptorHeapPtr == nullptr )
	{
		return;
	}

	int bindingSlot = 0;
	auto bind { [&]( PreparedDescriptorTable& table )
		{
			if ( table.descriptorCount > 0 )
			{
				cmd->SetGraphicsRootDescriptorTable( bindingSlot++, table.gpuHandle );
			}
		}
	};

	bind( bindings.readTextures );
	bind( bindings.readBuffers );
	bind( bindings.readWriteTextures );
	bind( bindings.writeBuffers );
	bind( bindings.constantBuffers );
}

bool DrawTask::SetOutputs( ID3D12GraphicsCommandList* cmd, Gfx::Resources* resources )
{
	if ( ( renderTargetHandles.empty() && !outputToBackBuffer ) && !depthStencilTarget )
	{
		std::cout << "ERROR: empty render and depth targets!" << std::endl;
		return false;
	}

	if ( renderTargetHandles.size() != renderTargets.size() )
	{
		std::cout << "ERROR: mismatch numRenderTargetHandles and numRenderTargetTextures!" << std::endl;
		return false;
	}

	D3D12_CPU_DESCRIPTOR_HANDLE swapChainHandle = resources->GetCpuHandle( resources->swapChainOutputTexture->rtv, Gfx::RTV_HEAP );

	D3D12_CPU_DESCRIPTOR_HANDLE* rtvHandlePtr = ( renderTargetHandles.size() > 0 ) ? &renderTargetHandles[0] : nullptr;
	
	rtvHandlePtr = outputToBackBuffer ? &swapChainHandle : rtvHandlePtr;
	
	D3D12_CPU_DESCRIPTOR_HANDLE* depthStencilHandlePtr = nullptr;

	if ( clearRenderTarget )
	{
		FLOAT clearColor[] = { 0.0f, 0.0f, 0.0f, 0.0f };
		if ( outputToBackBuffer )
		{
			cmd->ClearRenderTargetView( *rtvHandlePtr, clearColor, 0, nullptr);
		}
		else
		{
			for ( D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle : renderTargetHandles )
			{
				cmd->ClearRenderTargetView( rtvHandle, clearColor, 0, nullptr);
			}
		}
	}

	if ( depthStencilTarget != nullptr )
	{
		depthStencilHandlePtr = &depthStencilHandle;
	}

	if ( ( clearDepth || clearStencil ) && ( depthTest || stencilTest ) )
	{
		float depthClear = 1.0f;
		UINT8 stencilClear = 0;

		D3D12_CLEAR_FLAGS clearFlags = ( clearDepth ) ? D3D12_CLEAR_FLAG_DEPTH : D3D12_CLEAR_FLAG_STENCIL;
		if ( clearDepth && clearStencil )
		{
			clearFlags = D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL;
		}

		cmd->ClearDepthStencilView( depthStencilHandle, clearFlags, depthClear, stencilClear, 0, nullptr );
	}

	int numRenderTargets = renderTargetHandles.size();
	
	if ( outputToBackBuffer )
	{
		numRenderTargets = 1;
	}

	cmd->OMSetRenderTargets( numRenderTargets, rtvHandlePtr, FALSE, depthStencilHandlePtr );

	return true;
}

void DrawTask::SetViewPorts( ID3D12GraphicsCommandList* cmd )
{
	std::vector<D3D12_VIEWPORT> viewports;
	std::vector<D3D12_RECT> scissorRects;

	for ( unsigned int i = 0; i < renderTargets.size(); i++ )
	{
		Gfx::RenderTarget* renderTarget = renderTargets[i];

		viewports.push_back( { 0.0f, 0.0f, static_cast<float>( renderTarget->viewportWidth ), static_cast<float>( renderTarget->viewportHeight ), 0.0f, 1.0f } );
		scissorRects.push_back( { 0, 0, renderTarget->scissorWidth, renderTarget->scissorHeight } );
	}

	if ( renderTargets.empty() )
	{
		viewports.push_back( { 0.0f, 0.0f, static_cast<float>( viewportWidth ), static_cast<float>( viewportHeight ), 0.0f, 1.0f } );
		scissorRects.push_back( { 0, 0, static_cast<LONG>( viewportWidth ), static_cast<LONG>( viewportHeight ) } );
	}

	cmd->RSSetViewports( static_cast<UINT>( viewports.size() ), &viewports[0] );
	cmd->RSSetScissorRects( static_cast<UINT>( scissorRects.size() ), &scissorRects[0] );
}

void DrawTask::IssueDraws( ID3D12GraphicsCommandList* cmd )
{
	cmd->IASetPrimitiveTopology( D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST );
	cmd->IASetVertexBuffers( 0, 1, &vertexBufferView );

	if ( pass )
	{
		cmd->ExecuteIndirect( 
			pass->commandSignature.Get(),
			pass->batchCount,
			pass->indirectCommandBuffer->resource.Get(), 
			0, 
			nullptr,
			0 );
	}
	else
	{
		cmd->DrawInstanced( model->mesh->vertexCount, 1, 0, 0 );
	}
}

void DrawTask::execute(
	ComPtr<ID3D12GraphicsCommandList> commandList, 
	ComPtr<ID3D12CommandAllocator> commandAllocator,
    Gfx::Resources *resources
)
{
	BindPipeline( commandList.Get() );
	SetViewPorts( commandList.Get() );
	if ( !SetOutputs( commandList.Get(), resources ) )
	{
		return;
	}
	IssueDraws( commandList.Get() );
}

void MultiViewDrawTask::execute(
		ComPtr<ID3D12GraphicsCommandList> commandList, 
		ComPtr<ID3D12CommandAllocator> commandAllocator,
		Gfx::Resources *resources
)
{

}

bool DrawTask::BindRenderTargets( std::vector<Gfx::RenderTarget*> renderTargets, Gfx::Texture* depthStencilTarget, Gfx::Resources* resources )
{
	bool isEmptyRenderTargets = renderTargets.empty() && !outputToBackBuffer;
	if ( isEmptyRenderTargets && !depthStencilTarget )
	{
		// Need at least one render/depth target!
		std::cout << "ERROR: no render target or depth target! and NOT output to swapchain" << std::endl;
		return false;
	}

	this->renderTargets = renderTargets;

	for ( Gfx::RenderTarget* renderTarget : renderTargets )
	{
		if ( !renderTarget )
		{
			std::cout << "ERROR: encountered a null renderTarrget in BindRenderTargets!";
			return false;
		}

		renderTargetHandles.push_back( resources->GetCpuHandle( renderTarget->rtvTexture->rtv, Gfx::RTV_HEAP ) );
	}
	
	if ( depthStencilTarget != nullptr )
	{
		this->depthStencilTarget = depthStencilTarget;
		this->depthStencilHandle = resources->GetCpuHandle( depthStencilTarget->dsv, Gfx::DSV_HEAP );
	}

	return true;
}

void BarrierTask::execute(
	ComPtr<ID3D12GraphicsCommandList> commandList, 
	ComPtr<ID3D12CommandAllocator> commandAllocator,
	Gfx::Resources *resources
)
{
	// Barrier transition from PS to UA
	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Type = type;

	if ( type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION )
	{
		if ( type == D3D12_RESOURCE_BARRIER_TYPE_UAV )
		{
			barrier.UAV.pResource = resource;
		}
	}
	else
	{
		barrier = CD3DX12_RESOURCE_BARRIER::Transition(
			resource,
			stateBefore,
			stateAfter
		);
	}

	// std::cout << "Transition: " << resource << std::endl;
	commandList->ResourceBarrier(1, &barrier);
}

void ComputeTask::execute(
	ComPtr<ID3D12GraphicsCommandList> commandList, 
	ComPtr<ID3D12CommandAllocator> commandAllocator,
	Gfx::Resources *resources
)
{
	// Memcpy update info from CPU to GPU?
	for ( Gfx::Buffer* buffer : constantBuffers )
	{
		if ( buffer->isDynamic )
		{
			memcpy( buffer->mappedBufferData, buffer->cpuBufferData, buffer->cpuDataSize );
		}
	}

	commandList->SetComputeRootSignature(rootSignature.Get());
	commandList->SetPipelineState(pipelineState.Get());

	// PSO and root signature setup
	if ( descriptorHeap != nullptr && descriptorHeap->descriptorHeapPtr != nullptr )
	{
		int bindingSlot = 0;
		if ( bindings.readTextures.descriptorCount > 0 )
		{
			commandList->SetComputeRootDescriptorTable(bindingSlot++, bindings.readTextures.gpuHandle);
		}
		if ( bindings.readBuffers.descriptorCount > 0 )
		{
			commandList->SetComputeRootDescriptorTable(bindingSlot++, bindings.readBuffers.gpuHandle);
		}
		if ( bindings.readWriteTextures.descriptorCount > 0 )
		{
			commandList->SetComputeRootDescriptorTable(bindingSlot++, bindings.readWriteTextures.gpuHandle);
		}
		if ( bindings.writeBuffers.descriptorCount > 0 )
		{
			commandList->SetComputeRootDescriptorTable(bindingSlot++, bindings.writeBuffers.gpuHandle);
		}
		if ( bindings.constantBuffers.descriptorCount > 0 )
		{
			commandList->SetComputeRootDescriptorTable(bindingSlot++, bindings.constantBuffers.gpuHandle);
		}
	}

	commandList->Dispatch( initResources.dispatchWidth, initResources.dispatchHeight, initResources.dispatchDepth );
}

bool ComputeTask::RebuildPSO( ComPtr<ID3D12Device>& device )
{
	Gfx::CreateComputePSO( device, this->rootSignature, this->pipelineState, 
		this->initResources.csAssetName, this->initResources.entryPoint );

	return pipelineState != nullptr;
}

bool DrawTask::RebuildPSO( ComPtr<ID3D12Device>& device )
{
	Gfx::CreatePSO( device, this );

	return pipelineState != nullptr;
}