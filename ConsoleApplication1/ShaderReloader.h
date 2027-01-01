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

		// Technically barriers don't have pipelines, but I want to enforce this check here to
		// be more explicit as to when pipelines change across all tasks?
		if ( !isDraw && !isCompute )
		{
			continue;
		}

		ComPtr<ID3D12PipelineState> prevPso = task->pipelineState;
		task->pipelineState = nullptr;

		if ( !task->RebuildPSO( device ) )
		{
			task->pipelineState = prevPso;
			std::cout << "[ERROR]: Shader Reload failed, returned to previous PSO" << std::endl;
		}
	}
}

}