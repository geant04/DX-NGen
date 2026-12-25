#pragma once
#include "Common.h"

#include "Task.h"
#include "Pipeline.h"
#include <iostream>

namespace Tools
{

inline void ReloadShaders( ComPtr<ID3D12Device>& device, std::vector<std::shared_ptr<Task>>& tasks )
{
	for ( auto& task : tasks )
	{
		bool isDraw = task->getType() == Draw;
		bool isCompute = task->getType() == Compute;

		if ( !isDraw && !isCompute )
		{
			continue;
		}

		ComPtr<ID3D12PipelineState> prevPso = task->pipelineState;
		task->pipelineState = nullptr;

		if ( isDraw )
		{
			Gfx::CreatePSO( device, std::dynamic_pointer_cast<DrawTask>( task ).get() );
		}
		else
		{
			auto computeTask = std::dynamic_pointer_cast<ComputeTask>( task ).get();

			Gfx::CreateComputePSO( device, computeTask->rootSignature, computeTask->pipelineState, 
				computeTask->initResources.csAssetName, computeTask->initResources.entryPoint );
		}

		if ( !task->pipelineState )
		{
			task->pipelineState = prevPso;
			std::cout << "[ERROR]: Shader Reload failed, returned to previous PSO" << std::endl;
		}
	}
}

}