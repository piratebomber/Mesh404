#include "mesh404.h"
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <string>
#include <chrono>

// Forward decls
namespace m404 {
    bool init(void* hwnd, int w, int h); void resize(int w,int h); void update(float dt); void render(); void shutdown();
    void set_scene(uint32_t s); void start_cutscene(uint32_t id);
    void set_input(int up,int down,int left,int right); void set_action(int action); void set_look(float dx,float dy);
    int maze_status(); void maze_reset();
    int collect_status(); void collect_reset();
    void start_roomdeck(); int roomdeck_status();
    void set_sandbox(const std::wstring& p); int gen_puzzle_files();
}

extern "C" {
bool M404_Init(void* hwnd, int width, int height) { return m404::init(hwnd,width,height); }
void M404_Resize(int width, int height) { m404::resize(width,height); }
void M404_Update(float dtSeconds) { m404::update(dtSeconds); }
void M404_Render() { m404::render(); }
void M404_Shutdown() { m404::shutdown(); }
void M404_SetScene(uint32_t scene) { m404::set_scene(scene); }
void M404_StartCutscene(uint32_t id) { m404::start_cutscene(id); }
void M404_StartRoomdeck() { m404::start_roomdeck(); }
void M404_SetInputState(int up, int down, int left, int right) { m404::set_input(up,down,left,right); }
void M404_SetAction(int action) { m404::set_action(action); }
void M404_SetLook(float dx, float dy) { m404::set_look(dx,dy); }
int  M404_GetMazeStatus() { return m404::maze_status(); }
void M404_ResetMaze() { m404::maze_reset(); }
int  M404_GetCollectStatus() { return m404::collect_status(); }
void M404_ResetCollect() { m404::collect_reset(); }
int  M404_GetRoomdeckStatus() { return m404::roomdeck_status(); }
void M404_SetSandboxRoot(const wchar_t* pathUtf16) { m404::set_sandbox(pathUtf16?std::wstring(pathUtf16):L""); }
int  M404_GeneratePuzzleFiles() { return m404::gen_puzzle_files(); }
}
