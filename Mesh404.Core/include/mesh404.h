#pragma once
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

// Initialize renderer with host window handle and size
__declspec(dllexport) bool M404_Init(void* hwnd, int width, int height);
__declspec(dllexport) void M404_Resize(int width, int height);
__declspec(dllexport) void M404_Update(float dtSeconds);
__declspec(dllexport) void M404_Render();
__declspec(dllexport) void M404_Shutdown();

// Scene control
enum M404_Scene : uint32_t {
    M404_SCENE_SPLASH = 0,
    M404_SCENE_DESKTOP_BG = 1,
    M404_SCENE_CUBE = 2,
    M404_SCENE_MAZE = 3,
    M404_SCENE_CUTSCENE = 4,
    M404_SCENE_COLLECT = 5,
    M404_SCENE_ROOMDECK = 6
};
__declspec(dllexport) void M404_SetScene(uint32_t scene);
__declspec(dllexport) void M404_StartCutscene(uint32_t id);
__declspec(dllexport) void M404_StartRoomdeck();

// Input for minigames
__declspec(dllexport) void M404_SetInputState(int up, int down, int left, int right);
__declspec(dllexport) void M404_SetAction(int action);
__declspec(dllexport) void M404_SetLook(float dx, float dy);
__declspec(dllexport) int  M404_GetMazeStatus(); // 0=not complete,1=complete
__declspec(dllexport) void M404_ResetMaze();
__declspec(dllexport) int  M404_GetCollectStatus();
__declspec(dllexport) void M404_ResetCollect();
__declspec(dllexport) int  M404_GetRoomdeckStatus();

// File sandboxing and puzzles
__declspec(dllexport) void M404_SetSandboxRoot(const wchar_t* pathUtf16);
__declspec(dllexport) int  M404_GeneratePuzzleFiles(); // returns count of files created

#ifdef __cplusplus
}
#endif
