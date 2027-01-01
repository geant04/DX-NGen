#pragma once

#include "ResourceManager.h"
#include "Task.h"
#include "MinimalDXApp.h"

void RenderPointLightShadow( MinimalDXApp* app, Gfx::Texture* outputShadowMap, Gfx::PointLight pointLight );