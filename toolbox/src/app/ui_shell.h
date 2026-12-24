#pragma once
#include "app/app_state.h"

namespace slick {

void RenderAppShell(AppState& state);
bool IsPointInTitlebarControls(float x, float y, float winWidth);

// Individual views
void RenderViewHome(AppState& state);
void RenderViewTweaks(AppState& state);
void RenderViewCleaner(AppState& state);
void RenderViewGpu(AppState& state);
void RenderViewInstallers(AppState& state);
void RenderViewBios(AppState& state);
void RenderViewAffinity(AppState& state);
void RenderViewSettings(AppState& state);

} // namespace slick
