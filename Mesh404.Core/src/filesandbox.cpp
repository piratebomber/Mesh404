#include <windows.h>
#include <string>
#include <filesystem>
#include <fstream>
#include <vector>
#include <chrono>
#include <random>
#include <mutex>

namespace fs = std::filesystem;

namespace m404 {
extern std::wstring g_sandbox; // from renderer.cpp
extern std::mutex g_mutex;     // from renderer.cpp

static std::wstring timestamp() {
    using namespace std::chrono;
    auto now = system_clock::now();
    auto t = system_clock::to_time_t(now);
    struct tm tmBuf{}; localtime_s(&tmBuf, &t);
    wchar_t buf[64]; wcsftime(buf, 64, L"%Y%m%d_%H%M%S", &tmBuf);
    return buf;
}

static std::wstring creepy_line() {
    static const wchar_t* lines[] = {
        L"mesh... not... found.",
        L"who deleted the vertex?",
        L"triangles whisper when you sleep.",
        L"the purple void is hungry.",
        L"UVs peel like skin",
    };
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<size_t> d(0, std::size(lines)-1);
    return lines[d(rng)];
}

int gen_puzzle_files(){
    std::scoped_lock lk(g_mutex);
    if(g_sandbox.empty()) return 0;
    fs::create_directories(g_sandbox);
    int count = 0;
    for(int i=0;i<5;i++){
        auto path = fs::path(g_sandbox) / (L"clue_" + timestamp() + L"_" + std::to_wstring(i) + L".txt");
        std::wofstream f(path);
        if(f){
            f << L"MESH404 PROTOCOL\n";
            f << creepy_line() << L"\n";
            f << L"key fragment: " << (wchar_t)(L'A'+i) << L"-" << (13*i+7) << L"\n";
            f.close();
            ++count;
        }
    }
    return count;
}

} // namespace m404
