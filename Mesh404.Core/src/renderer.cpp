#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <random>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

using namespace DirectX;
using Microsoft::WRL::ComPtr;

namespace m404 {
struct Vertex { XMFLOAT3 pos; XMFLOAT3 normal; };

std::mutex g_mutex;
static HWND g_hwnd = nullptr;
static int g_width = 0, g_height = 0;
static uint32_t g_scene = 0;

// input state
static int g_in_up=0,g_in_down=0,g_in_left=0,g_in_right=0;

// maze state
static bool g_maze_complete=false;
static int  g_maze_w=15, g_maze_h=15;
static std::vector<int> g_maze; // 0 empty,1 wall
static XMFLOAT2 g_player{1,1};

// collect state
static bool g_collect_complete=false;
static std::vector<XMFLOAT3> g_shards;
static int g_action=0;

// cutscene
static float g_cut_t=0.f; static bool g_cut_active=false; static uint32_t g_cut_id=0;

// roomdeck
static bool g_room_active=false; static bool g_room_done=false; static float g_room_t=0.f;
static XMFLOAT3 g_cam_pos{0,1.2f,-5.5f}; static float g_cam_yaw=0, g_cam_pitch=0;
struct Figure { XMFLOAT3 p; float t; }; static std::vector<Figure> g_figs;

std::wstring g_sandbox;

static ComPtr<ID3D11Device>           g_device;
static ComPtr<ID3D11DeviceContext>    g_ctx;
static ComPtr<IDXGISwapChain>         g_swap;
static ComPtr<ID3D11RenderTargetView> g_rtv;
static ComPtr<ID3D11DepthStencilView> g_dsv;
static ComPtr<ID3D11Texture2D>        g_ds;
static ComPtr<ID3D11Buffer>           g_vb, g_ib, g_cb;
static UINT g_index_count = 36; // default cube
static ComPtr<ID3D11VertexShader>     g_vs;
static ComPtr<ID3D11PixelShader>      g_ps;
static ComPtr<ID3D11InputLayout>      g_layout;

struct CB { XMMATRIX mvp; XMFLOAT4 color; XMFLOAT4 params0; XMFLOAT4 params1; };
// params0: x=t, y=vignette, z=fogNear, w=fogFar
// params1: x=invW, y=invH, z=unused, w=unused
static float g_time = 0.f;

static const char* VS_SRC = R"(
cbuffer CB0 : register(b0) { float4x4 mvp; float4 color; float4 params0; float4 params1; };
struct VS_IN { float3 pos:POSITION; float3 n:NORMAL; };
struct VS_OUT { float4 pos:SV_POSITION; float3 n:NORMAL; };
VS_OUT main(VS_IN i){ VS_OUT o; o.pos = mul(float4(i.pos,1), mvp); o.n = i.n; return o; }
)";
static const char* PS_SRC = R"(
cbuffer CB0 : register(b0) { float4x4 mvp; float4 color; float4 params0; float4 params1; };
struct PS_IN { float4 pos:SV_POSITION; float3 n:NORMAL; };
float4 main(PS_IN i):SV_Target {
  float t = params0.x;
  float vignette = params0.y;
  float fogN = params0.z;
  float fogF = params0.w;
  float2 invRes = params1.xy;
  float l = saturate(dot(normalize(i.n), normalize(float3(0.3,0.7,0.2))));
  float flicker = 0.5 + 0.5*sin(t*3.7);
  float3 col = color.rgb * (0.2 + 0.8*l) * flicker;
  // fog using SV_Position.z (0..1)
  float fog = saturate((i.pos.z - fogN) / max(1e-4, (fogF - fogN)));
  col = lerp(col, float3(0.01,0.0,0.02), fog);
  // vignette using screen-space
  float2 uv = i.pos.xy * invRes; // 0..1
  float2 d = uv - 0.5;
  float v = 1.0 - vignette * dot(d,d) * 2.5;
  col *= saturate(v);
  return float4(col, 1);
}
)";

static void create_cube(std::vector<Vertex>& verts, std::vector<uint16_t>& idx) {
    const XMFLOAT3 p[] = {
        {-1,-1,-1},{-1, 1,-1},{ 1, 1,-1},{ 1,-1,-1}, // back
        {-1,-1, 1},{-1, 1, 1},{ 1, 1, 1},{ 1,-1, 1}  // front
    };
    const int faces[6][4] = { {0,1,2,3},{7,6,5,4},{4,5,1,0},{3,2,6,7},{4,0,3,7},{1,5,6,2} };
    const XMFLOAT3 nrm[6] = { {0,0,-1},{0,0,1},{-1,0,0},{1,0,0},{0,-1,0},{0,1,0} };
    verts.clear(); idx.clear();
    for(int f=0; f<6; ++f){
        uint16_t base = (uint16_t)verts.size();
        verts.push_back({p[faces[f][0]], nrm[f]});
        verts.push_back({p[faces[f][1]], nrm[f]});
        verts.push_back({p[faces[f][2]], nrm[f]});
        verts.push_back({p[faces[f][3]], nrm[f]});
        idx.push_back(base+0); idx.push_back(base+1); idx.push_back(base+2);
        idx.push_back(base+0); idx.push_back(base+2); idx.push_back(base+3);
    }
}

static bool create_device(HWND hwnd) {
    UINT flags = 0;
#ifdef _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferDesc.Width = g_width; sd.BufferDesc.Height = g_height;
    sd.BufferDesc.RefreshRate.Numerator = 60; sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.OutputWindow = hwnd;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        nullptr, 0, D3D11_SDK_VERSION, &sd, g_swap.GetAddressOf(),
        g_device.GetAddressOf(), &fl, g_ctx.GetAddressOf());
    if(FAILED(hr)) return false;
    return true;
}

static bool create_targets() {
    ComPtr<ID3D11Texture2D> bb;
    if(FAILED(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)bb.GetAddressOf()))) return false;
    if(FAILED(g_device->CreateRenderTargetView(bb.Get(), nullptr, g_rtv.GetAddressOf()))) return false;
    D3D11_TEXTURE2D_DESC d{}; d.Width=g_width; d.Height=g_height; d.MipLevels=1; d.ArraySize=1;
    d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT; d.SampleDesc.Count=1; d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    if(FAILED(g_device->CreateTexture2D(&d, nullptr, g_ds.GetAddressOf()))) return false;
    if(FAILED(g_device->CreateDepthStencilView(g_ds.Get(), nullptr, g_dsv.GetAddressOf()))) return false;
    return true;
}

static bool create_pipeline(){
    ComPtr<ID3DBlob> vsb, psb, err;
    if(FAILED(D3DCompile(VS_SRC, strlen(VS_SRC), nullptr, nullptr, nullptr, "main", "vs_5_0", 0, 0, vsb.GetAddressOf(), err.GetAddressOf()))) return false;
    if(FAILED(D3DCompile(PS_SRC, strlen(PS_SRC), nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, psb.GetAddressOf(), err.GetAddressOf()))) return false;
    if(FAILED(g_device->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, g_vs.GetAddressOf()))) return false;
    if(FAILED(g_device->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, g_ps.GetAddressOf()))) return false;
    D3D11_INPUT_ELEMENT_DESC il[] = {
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0, D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",  0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}
    };
    if(FAILED(g_device->CreateInputLayout(il,2,vsb->GetBufferPointer(), vsb->GetBufferSize(), g_layout.GetAddressOf()))) return false;

    std::vector<Vertex> v; std::vector<uint16_t> i; create_cube(v,i);
    g_index_count = (UINT)i.size();
    D3D11_BUFFER_DESC bd{}; bd.Usage=D3D11_USAGE_DEFAULT; bd.BindFlags=D3D11_BIND_VERTEX_BUFFER; bd.ByteWidth=(UINT)(v.size()*sizeof(Vertex));
    D3D11_SUBRESOURCE_DATA sdv{}; sdv.pSysMem=v.data();
    if(FAILED(g_device->CreateBuffer(&bd, &sdv, g_vb.GetAddressOf()))) return false;
    D3D11_BUFFER_DESC id{}; id.Usage=D3D11_USAGE_DEFAULT; id.BindFlags=D3D11_BIND_INDEX_BUFFER; id.ByteWidth=(UINT)(i.size()*sizeof(uint16_t));
    D3D11_SUBRESOURCE_DATA sdi{}; sdi.pSysMem=i.data();
    if(FAILED(g_device->CreateBuffer(&id, &sdi, g_ib.GetAddressOf()))) return false;
    D3D11_BUFFER_DESC cbd{}; cbd.Usage=D3D11_USAGE_DEFAULT; cbd.BindFlags=D3D11_BIND_CONSTANT_BUFFER; cbd.ByteWidth=sizeof(CB);
    if(FAILED(g_device->CreateBuffer(&cbd, nullptr, g_cb.GetAddressOf()))) return false;
    return true;
}

bool init(void* hwnd, int w, int h){
    std::scoped_lock lk(g_mutex);
    g_hwnd = (HWND)hwnd; g_width=w; g_height=h; g_time=0; g_scene=0;
    if(!create_device(g_hwnd)) return false;
    if(!create_targets()) return false;
    if(!create_pipeline()) return false;
    return true;
}

void resize(int w, int h){
    std::scoped_lock lk(g_mutex);
    if(!g_swap) return; g_width=w; g_height=h;
    g_rtv.Reset(); g_dsv.Reset(); g_ds.Reset();
    g_swap->ResizeBuffers(0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, 0);
    create_targets();
}

static void clear_color(const float c[4]){
    g_ctx->OMSetRenderTargets(1, g_rtv.GetAddressOf(), g_dsv.Get());
    D3D11_VIEWPORT vp{0,0,(FLOAT)g_width,(FLOAT)g_height,0,1};
    g_ctx->RSSetViewports(1,&vp);
    g_ctx->ClearRenderTargetView(g_rtv.Get(), c);
    g_ctx->ClearDepthStencilView(g_dsv.Get(), D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1,0);
}

static void ensure_maze(){
    if(!g_maze.empty()) return;
    g_maze.assign(g_maze_w*g_maze_h, 1);
    // simple DFS carve
    auto idx=[&](int x,int y){return y*g_maze_w+x;};
    std::vector<std::pair<int,int>> stack; stack.emplace_back(1,1); g_maze[idx(1,1)]=0;
    std::mt19937 rng{std::random_device{}()};
    while(!stack.empty()){
        auto [cx,cy]=stack.back();
        std::vector<std::pair<int,int>> dirs={{2,0},{-2,0},{0,2},{0,-2}}; std::shuffle(dirs.begin(),dirs.end(),rng);
        bool carved=false;
        for(auto [dx,dy]:dirs){int nx=cx+dx, ny=cy+dy; if(nx>0&&ny>0&&nx<g_maze_w-1&&ny<g_maze_h-1 && g_maze[idx(nx,ny)]==1){
            g_maze[idx(cx+dx/2, cy+dy/2)]=0; g_maze[idx(nx,ny)]=0; stack.emplace_back(nx,ny); carved=true; break;}}
        if(!carved) stack.pop_back();
    }
    g_player = {1,1}; g_maze_complete=false;
}

static void ensure_shards(){
    if(!g_shards.empty()) return;
    std::mt19937 rng{std::random_device{}()}; std::uniform_real_distribution<float> d(-2.5f,2.5f);
    g_shards.clear(); for(int i=0;i<8;i++) g_shards.emplace_back(d(rng), d(rng)*0.5f, d(rng));
    g_collect_complete=false;
}

void update(float dt){
    std::scoped_lock lk(g_mutex); g_time += dt;
    if(g_cut_active){ g_cut_t += dt; if(g_cut_t>6.0f){ g_cut_active=false; g_scene=1; }}
    if(g_scene==6){ // roomdeck
        if(!g_room_active){ g_room_active=true; g_room_done=false; g_room_t=0; g_figs.clear(); g_cam_pos={0,1.2f,-5.5f}; g_cam_yaw=0; g_cam_pitch=0; }
        g_room_t += dt;
        // spawn figures over time
        if(g_figs.size()<10 && fmodf(g_room_t, 1.2f) < dt){
            std::mt19937 rng{std::random_device{}()}; std::uniform_real_distribution<float> a(0, XM_2PI); std::uniform_real_distribution<float> r(6.0f,10.0f);
            float ang=a(rng), rad=r(rng); Figure f; f.p={rad*sinf(ang),0.0f,rad*cosf(ang)}; f.t=0; g_figs.push_back(f);
        }
        // camera move from input in camera space
        XMVECTOR fwd = XMVectorSet(sinf(g_cam_yaw), 0, cosf(g_cam_yaw), 0);
        XMVECTOR right = XMVector3Cross(fwd, XMVectorSet(0,1,0,0));
        XMVECTOR move = XMVectorZero();
        if(g_in_up) move = XMVectorAdd(move, fwd);
        if(g_in_down) move = XMVectorSubtract(move, fwd);
        if(g_in_right) move = XMVectorAdd(move, right);
        if(g_in_left) move = XMVectorSubtract(move, right);
        XMFLOAT3 m; XMStoreFloat3(&m, XMVector3Normalize(move)); float spd = 3.0f*dt;
        if(m.x==m.x) { g_cam_pos.x += m.x*spd; g_cam_pos.z += m.z*spd; }

        for(auto& f: g_figs){
            f.t += dt; // move towards camera
            XMFLOAT3 dir{ g_cam_pos.x - f.p.x, 0.0f - f.p.y, (g_cam_pos.z+3.0f) - f.p.z };
            float len = sqrtf(dir.x*dir.x + dir.z*dir.z) + 1e-4f; dir.x/=len; dir.z/=len; float sp= 0.6f + 0.5f*sinf(f.t*1.7f);
            f.p.x += dir.x * sp * dt; f.p.z += dir.z * sp * dt;
        }
        // end condition: after 12s
        if(g_room_t>12.0f){ g_room_done=true; }
    } else { g_room_active=false; }
    if(g_scene==3){ // maze
        ensure_maze();
        XMFLOAT2 vel{0,0};
        if(g_in_up) vel.y -= 1; if(g_in_down) vel.y += 1; if(g_in_left) vel.x -= 1; if(g_in_right) vel.x += 1;
        float spd = 3.0f*dt;
        XMFLOAT2 np{ g_player.x + vel.x*spd, g_player.y + vel.y*spd };
        auto cell=[&](int x,int y){ if(x<0||y<0||x>=g_maze_w||y>=g_maze_h) return 1; return g_maze[y*g_maze_w+x]; };
        if(cell((int)np.x,(int)g_player.y)==0) g_player.x=np.x;
        if(cell((int)g_player.x,(int)np.y)==0) g_player.y=np.y;
        if((int)g_player.x==g_maze_w-2 && (int)g_player.y==g_maze_h-2) g_maze_complete=true;
    }
    if(g_scene==5){ // collect
        ensure_shards();
        // wobble
        for(auto& s: g_shards){ s.y = 0.6f + 0.3f*sinf(g_time*2.0f + s.x + s.z); }
        if(g_action){
            // pick shard near origin
            float best=1e9f; int bi=-1; for(int i=0;i<(int)g_shards.size();++i){ auto& p=g_shards[i]; float d= p.x*p.x + p.y*p.y + p.z*p.z; if(d<best){ best=d; bi=i; } }
            if(bi>=0 && best < 0.6f*0.6f){ g_shards.erase(g_shards.begin()+bi); if(g_shards.empty()) g_collect_complete=true; }
        }
    }
}

void render(){
    std::scoped_lock lk(g_mutex);
    if(!g_swap) return;
    if(g_scene==0){ // Splash: purple screen with subtle pulse
        const float c[4] = {0.51f*(0.8f+0.2f*sinf(g_time*2)),0.0f,0.81f,1};
        clear_color(c);
    } else if(g_scene==1 || g_scene==2){
        // Desktop/Cube: creepy spikes made from elongated cubes rotating
        const float c[4] = {0.02f,0.02f,0.03f,1}; clear_color(c);
        UINT stride=sizeof(Vertex), offset=0; g_ctx->IASetVertexBuffers(0,1,g_vb.GetAddressOf(), &stride, &offset);
        g_ctx->IASetIndexBuffer(g_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->IASetInputLayout(g_layout.Get()); g_ctx->VSSetShader(g_vs.Get(), nullptr, 0); g_ctx->PSSetShader(g_ps.Get(), nullptr, 0);
        XMMATRIX proj = XMMatrixPerspectiveFovLH(0.9f, g_width/(float)g_height, 0.1f, 100.f);
        float camR = 5.5f + 0.3f*sinf(g_time*0.7f);
        XMVECTOR eye = XMVectorSet(camR*sinf(g_time*0.2f), 1.8f, -camR*cosf(g_time*0.2f), 0);
        XMMATRIX view = XMMatrixLookAtLH(eye,{0,0,0},{0,1,0});
        int spikes = 24;
        for(int s=0;s<spikes;++s){
            float ang = s*(XM_2PI/spikes) + 0.5f*sinf(g_time*0.9f);
            float tilt = 0.7f*sinf(s*1.7f+g_time*0.6f);
            XMMATRIX world = XMMatrixRotationY(ang) * XMMatrixRotationX(tilt) * XMMatrixScaling(0.1f,0.1f,2.8f);
            CB cb; cb.mvp = XMMatrixTranspose(world*view*proj); cb.color = (g_scene==2? XMFLOAT4{0.9f,0.1f,0.1f,1}: XMFLOAT4{0.5f,0.3f,0.9f,1}); cb.params0={g_time, 0.45f, 0.2f, 0.95f}; cb.params1={1.0f/g_width, 1.0f/g_height, 0,0};
            g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr, &cb,0,0);
            g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf());
            g_ctx->DrawIndexed(g_index_count,0,0);
        }
    } else if(g_scene==3){
        // Maze scene: top-down camera drawing wall cubes
        const float c[4] = {0.01f,0.01f,0.015f,1}; clear_color(c);
        ensure_maze();
        UINT stride=sizeof(Vertex), offset=0; g_ctx->IASetVertexBuffers(0,1,g_vb.GetAddressOf(), &stride, &offset);
        g_ctx->IASetIndexBuffer(g_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->IASetInputLayout(g_layout.Get()); g_ctx->VSSetShader(g_vs.Get(), nullptr, 0); g_ctx->PSSetShader(g_ps.Get(), nullptr, 0);
        float scale=0.5f; XMMATRIX proj = XMMatrixPerspectiveFovLH(1.2f, g_width/(float)g_height, 0.1f, 100.f);
        XMMATRIX view = XMMatrixLookAtLH({0,10,0},{0,0,0},{0,0,-1});
        for(int y=0;y<g_maze_h;y++) for(int x=0;x<g_maze_w;x++) if(g_maze[y*g_maze_w+x]){
            XMMATRIX world = XMMatrixScaling(scale,scale,scale) * XMMatrixTranslation((x-g_maze_w/2.f)*scale*2,0,(y-g_maze_h/2.f)*scale*2);
            CB cb; cb.mvp = XMMatrixTranspose(world*view*proj); cb.color = XMFLOAT4{0.2f,0.6f,0.8f,1}; cb.params0={g_time,0.4f,0.1f,0.9f}; cb.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&cb,0,0);
            g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf());
            g_ctx->DrawIndexed(g_index_count,0,0);
        }
        // player marker (red)
        XMMATRIX pw = XMMatrixScaling(scale*0.6f,scale*0.6f,scale*0.6f) * XMMatrixTranslation((g_player.x-g_maze_w/2.f)*scale*2,0,(g_player.y-g_maze_h/2.f)*scale*2);
        CB pcb; pcb.mvp = XMMatrixTranspose(pw*view*proj); pcb.color = XMFLOAT4{0.9f,0.1f,0.1f,1}; pcb.params0={g_time,0.4f,0.1f,0.9f}; pcb.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&pcb,0,0);
        g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->DrawIndexed(g_index_count,0,0);
    } else if(g_scene==4){
        // Cutscene: spikes close in and screen pulses
        const float c[4] = {0.02f+0.02f*sinf(g_time*5),0.0f,0.05f,1}; clear_color(c);
        UINT stride=sizeof(Vertex), offset=0; g_ctx->IASetVertexBuffers(0,1,g_vb.GetAddressOf(), &stride, &offset);
        g_ctx->IASetIndexBuffer(g_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->IASetInputLayout(g_layout.Get()); g_ctx->VSSetShader(g_vs.Get(), nullptr, 0); g_ctx->PSSetShader(g_ps.Get(), nullptr, 0);
        XMMATRIX proj = XMMatrixPerspectiveFovLH(1.0f, g_width/(float)g_height, 0.1f, 100.f);
        float t = g_cut_t; float camR = 6.5f - 2.5f*(t/6.0f);
        XMMATRIX view = XMMatrixLookAtLH({0,1.2f,-camR},{0,0,0},{0,1,0});
        int spikes=36; for(int s=0;s<spikes;++s){ float ang=s*(XM_2PI/spikes); float rad = 1.0f + 0.5f*sinf(t*2+ang*3);
            XMMATRIX world = XMMatrixRotationY(ang+t*1.5f) * XMMatrixScaling(0.08f,0.08f,2.5f+rad);
            CB cb; cb.mvp=XMMatrixTranspose(world*view*proj); cb.color=XMFLOAT4{0.8f,0.0f,0.2f,1}; cb.params0={g_time,0.6f,0.2f,0.95f}; cb.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&cb,0,0);
            g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->DrawIndexed(g_index_count,0,0);
        }
    } else if(g_scene==5){
        // Collect: camera fixed, shards around origin; vignette stronger
        const float c[4] = {0.01f,0.01f,0.02f,1}; clear_color(c);
        ensure_shards();
        UINT stride=sizeof(Vertex), offset=0; g_ctx->IASetVertexBuffers(0,1,g_vb.GetAddressOf(), &stride, &offset);
        g_ctx->IASetIndexBuffer(g_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->IASetInputLayout(g_layout.Get()); g_ctx->VSSetShader(g_vs.Get(), nullptr, 0); g_ctx->PSSetShader(g_ps.Get(), nullptr, 0);
        XMMATRIX proj = XMMatrixPerspectiveFovLH(0.9f, g_width/(float)g_height, 0.1f, 100.f);
        XMMATRIX view = XMMatrixLookAtLH({0,1.2f,-5.5f},{0,0.6f,0},{0,1,0});
        for(auto& p : g_shards){
            XMMATRIX w = XMMatrixScaling(0.2f,0.2f,0.2f) * XMMatrixRotationY(g_time*2) * XMMatrixTranslation(p.x,p.y,p.z);
            CB cb; cb.mvp=XMMatrixTranspose(w*view*proj); cb.color=XMFLOAT4{0.9f,0.9f,0.9f,1}; cb.params0={g_time,0.7f,0.2f,0.95f}; cb.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&cb,0,0);
            g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->DrawIndexed(g_index_count,0,0);
        }
        // center lure object
        XMMATRIX w = XMMatrixScaling(0.15f,0.15f,0.6f) * XMMatrixRotationX(1.2f) * XMMatrixTranslation(0,0.4f,0);
        CB cb; cb.mvp=XMMatrixTranspose(w*view*proj); cb.color=XMFLOAT4{0.7f,0.2f,0.9f,1}; cb.params0={g_time,0.7f,0.2f,0.95f}; cb.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&cb,0,0);
        g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->DrawIndexed(g_index_count,0,0);
    } else if(g_scene==6){
        // Roomdeck: free cam, ground plane, figures appear then blackout
        float blackout = g_room_t>10.5f ? (g_room_t-10.5f)/1.5f : 0.f; blackout = blackout<0?0: (blackout>1?1:blackout);
        const float c[4] = {0.01f*(1-blackout),0.01f*(1-blackout),0.015f*(1-blackout),1}; clear_color(c);
        UINT stride=sizeof(Vertex), offset=0; g_ctx->IASetVertexBuffers(0,1,g_vb.GetAddressOf(), &stride, &offset);
        g_ctx->IASetIndexBuffer(g_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->IASetInputLayout(g_layout.Get()); g_ctx->VSSetShader(g_vs.Get(), nullptr, 0); g_ctx->PSSetShader(g_ps.Get(), nullptr, 0);
        // camera from yaw/pitch
        XMVECTOR fwd = XMVector3Normalize(XMVectorSet(cosf(g_cam_pitch)*sinf(g_cam_yaw), sinf(g_cam_pitch), cosf(g_cam_pitch)*cosf(g_cam_yaw),0));
        XMVECTOR eye = XMVectorSet(g_cam_pos.x, g_cam_pos.y, g_cam_pos.z, 0);
        XMMATRIX view = XMMatrixLookToLH(eye, fwd, XMVectorSet(0,1,0,0));
        XMMATRIX proj = XMMatrixPerspectiveFovLH(0.9f, g_width/(float)g_height, 0.05f, 200.f);
        // ground
        XMMATRIX gw = XMMatrixScaling(20,0.1f,20) * XMMatrixTranslation(0,-1,0);
        CB cb; cb.mvp=XMMatrixTranspose(gw*view*proj); cb.color=XMFLOAT4{0.2f,0.2f,0.25f,1}; cb.params0={g_time,0.5f,0.05f,0.98f}; cb.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&cb,0,0);
        g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->DrawIndexed(g_index_count,0,0);
        // figures
        for(auto& f: g_figs){ XMMATRIX w = XMMatrixScaling(0.4f,2.2f,0.4f) * XMMatrixTranslation(f.p.x,0.1f,f.p.z);
            CB c2; c2.mvp=XMMatrixTranspose(w*view*proj); c2.color=XMFLOAT4{0.05f,0.05f,0.07f,1}; c2.params0={g_time,0.8f,0.05f,0.98f}; c2.params1={1.0f/g_width,1.0f/g_height,0,0}; g_ctx->UpdateSubresource(g_cb.Get(),0,nullptr,&c2,0,0);
            g_ctx->VSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->PSSetConstantBuffers(0,1,g_cb.GetAddressOf()); g_ctx->DrawIndexed(g_index_count,0,0);
        }
    }
    }
    g_swap->Present(1,0);
}

void shutdown(){ std::scoped_lock lk(g_mutex); g_cb.Reset(); g_ib.Reset(); g_vb.Reset(); g_layout.Reset(); g_ps.Reset(); g_vs.Reset(); g_dsv.Reset(); g_ds.Reset(); g_rtv.Reset(); g_swap.Reset(); g_ctx.Reset(); g_device.Reset(); }

void set_scene(uint32_t s){ std::scoped_lock lk(g_mutex); g_scene = s; }

void start_cutscene(uint32_t id){ std::scoped_lock lk(g_mutex); g_cut_id=id; g_cut_t=0; g_cut_active=true; g_scene=4; }

void set_input(int up,int down,int left,int right){ std::scoped_lock lk(g_mutex); g_in_up=up; g_in_down=down; g_in_left=left; g_in_right=right; }
void set_action(int action){ std::scoped_lock lk(g_mutex); g_action=action; }
void set_look(float dx,float dy){ std::scoped_lock lk(g_mutex); g_cam_yaw += dx*0.003f; g_cam_pitch += dy*0.003f; g_cam_pitch = std::clamp(g_cam_pitch, -1.2f, 1.2f); }

int maze_status(){ std::scoped_lock lk(g_mutex); return g_maze_complete?1:0; }

void maze_reset(){ std::scoped_lock lk(g_mutex); g_maze.clear(); g_player={1,1}; g_maze_complete=false; }

int collect_status(){ std::scoped_lock lk(g_mutex); return g_collect_complete?1:0; }
void collect_reset(){ std::scoped_lock lk(g_mutex); g_shards.clear(); g_collect_complete=false; }

void start_roomdeck(){ std::scoped_lock lk(g_mutex); g_scene=6; g_room_active=false; g_room_done=false; }
int roomdeck_status(){ std::scoped_lock lk(g_mutex); return g_room_done?1:0; }

void set_sandbox(const std::wstring& p){ std::scoped_lock lk(g_mutex); g_sandbox = p; }

} // namespace m404
