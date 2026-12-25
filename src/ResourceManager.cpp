// ResourceManager.cpp - 贴图解码与缓存
// 加载顺序：优先读取可执行文件同级 res\ 目录下的 PNG 文件（便于替换皮肤/二次开发）；
//           若文件不存在，则回退到内嵌在 exe 中的资源（RCDATA），保证 exe 可独立运行。
#include "ResourceManager.h"
#include "resource.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

#include <fstream>

namespace tb {

namespace {

// stb_image 回调：从内存读取
struct MemReader {
    const unsigned char* data;
    int size;
    int pos;
};

int MemRead(void* user, char* out, int size) {
    MemReader* r = static_cast<MemReader*>(user);
    int n = (r->pos + size <= r->size) ? size : (r->size - r->pos);
    if (n <= 0) return 0;
    memcpy(out, r->data + r->pos, n);
    r->pos += n;
    return n;
}
void MemSkip(void* user, int n) {
    MemReader* r = static_cast<MemReader*>(user);
    r->pos += n;
    if (r->pos > r->size) r->pos = r->size;
}
int MemEof(void* user) {
    MemReader* r = static_cast<MemReader*>(user);
    return r->pos >= r->size;
}

// 把内存中的 PNG 数据解码为 32 位预乘 alpha 的 BGRA 像素，再封装为 Gdiplus::Bitmap
std::unique_ptr<Gdiplus::Bitmap> DecodePng(const unsigned char* data, int size, std::string* err) {
    if (!data || size <= 0) {
        if (err) *err = "数据为空";
        return nullptr;
    }
    int w = 0, h = 0, comp = 0;
    MemReader reader{ data, size, 0 };
    stbi_io_callbacks cb{ &MemRead, &MemSkip, &MemEof };
    stbi_uc* pixels = stbi_load_from_callbacks(&cb, &reader, &w, &h, &comp, 4);
    if (!pixels) {
        if (err) *err = stbi_failure_reason() ? stbi_failure_reason() : "PNG 解码失败";
        return nullptr;
    }
    // 转为预处理 alpha 的 BGRA（Gdiplus 要求）
    std::vector<unsigned char> bgra(static_cast<size_t>(w) * h * 4);
    for (int i = 0; i < w * h; ++i) {
        unsigned char r = pixels[i * 4 + 0], g = pixels[i * 4 + 1], b = pixels[i * 4 + 2], a = pixels[i * 4 + 3];
        bgra[i * 4 + 0] = static_cast<unsigned char>((b * a + 127) / 255);
        bgra[i * 4 + 1] = static_cast<unsigned char>((g * a + 127) / 255);
        bgra[i * 4 + 2] = static_cast<unsigned char>((r * a + 127) / 255);
        bgra[i * 4 + 3] = a;
    }
    stbi_image_free(pixels);

    Gdiplus::Bitmap* bmp = new Gdiplus::Bitmap(w, h, PixelFormat32bppPARGB);
    Gdiplus::Rect rc(0, 0, w, h);
    Gdiplus::BitmapData bd{};
    if (bmp->LockBits(&rc, Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &bd) != Gdiplus::Ok) {
        delete bmp;
        if (err) *err = "LockBits 失败";
        return nullptr;
    }
    for (int y = 0; y < h; ++y) {
        memcpy(static_cast<unsigned char*>(bd.Scan0) + static_cast<size_t>(y) * bd.Stride,
               bgra.data() + static_cast<size_t>(y) * w * 4, static_cast<size_t>(w) * 4);
    }
    bmp->UnlockBits(&bd);
    return std::unique_ptr<Gdiplus::Bitmap>(bmp);
}

// 从磁盘文件加载 PNG
std::unique_ptr<Gdiplus::Bitmap> LoadPngFile(const std::wstring& path, std::string* err) {
    // MSVC 的 ifstream 提供 const wchar_t* 构造重载，可直接打开 Unicode 路径
    std::ifstream ifs(path.c_str(), std::ios::binary);
    if (!ifs) {
        if (err) *err = "无法打开文件";
        return nullptr;
    }
    std::vector<unsigned char> buf((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    return DecodePng(buf.data(), static_cast<int>(buf.size()), err);
}

// 从内嵌资源（RCDATA）加载 PNG
std::unique_ptr<Gdiplus::Bitmap> LoadPngResource(HINSTANCE hInst, int resId, std::string* err) {
    HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) {
        if (err) *err = "未找到内嵌资源";
        return nullptr;
    }
    DWORD size = SizeofResource(hInst, hRes);
    HGLOBAL hGlobal = LoadResource(hInst, hRes);
    const void* pData = hGlobal ? LockResource(hGlobal) : nullptr;
    if (!pData || size == 0) {
        if (err) *err = "资源为空";
        return nullptr;
    }
    return DecodePng(static_cast<const unsigned char*>(pData), static_cast<int>(size), err);
}

// 文件名 -> 内嵌资源 ID 映射
int NameToResourceId(const std::wstring& name) {
    struct Entry { const wchar_t* file; int id; };
    static const Entry kTable[] = {
        { L"ground.png", IDR_IMG_GROUND },
        { L"menu_background.png", IDR_IMG_MENU_BACKGROUND },
        { L"tank_player1.png", IDR_IMG_TANK_PLAYER1 },
        { L"tank_player2.png", IDR_IMG_TANK_PLAYER2 },
        { L"tank_bot.png", IDR_IMG_TANK_BOT },
        { L"bullet.png", IDR_IMG_BULLET },
        { L"explosion.png", IDR_IMG_EXPLOSION },
        { L"wall_steel.png", IDR_IMG_WALL_STEEL },
        { L"wall_brick.png", IDR_IMG_WALL_BRICK },
        { L"wall_brick_cracked.png", IDR_IMG_WALL_BRICK_CRACKED },
    };
    for (const auto& e : kTable) {
        if (name == e.file) return e.id;
    }
    return 0;
}

} // namespace

CResourceManager& CResourceManager::Instance() {
    // 故意使用堆分配且不释放：保证贴图对象的析构发生在 GdiplusShutdown 之前，
    // 避免进程退出时在 GDI+ 关闭后再析构 Bitmap 导致崩溃。
    static CResourceManager* inst = new CResourceManager();
    return *inst;
}

bool CResourceManager::LoadAll() {
    static const wchar_t* kNames[] = {
        L"ground.png", L"menu_background.png", L"tank_player1.png", L"tank_player2.png", L"tank_bot.png",
        L"bullet.png", L"explosion.png", L"wall_steel.png", L"wall_brick.png", L"wall_brick_cracked.png",
    };
    // 若未显式设置资源目录，则以可执行文件所在目录下的 res\ 为准
    if (m_baseDir.empty()) {
        wchar_t exePath[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring dir(exePath);
        size_t pos = dir.find_last_of(L"\\/");
        dir = (pos == std::wstring::npos) ? L"" : dir.substr(0, pos + 1);
        m_baseDir = dir + L"res\\";
    }
    bool ok = true;
    for (const wchar_t* name : kNames) {
        if (!Get(name)) ok = false;
    }
    return ok;
}

Gdiplus::Bitmap* CResourceManager::Get(const std::wstring& name) {
    auto it = m_images.find(name);
    if (it != m_images.end()) return it->second.get();

    std::string err;
    // 1) 优先从 res 目录文件加载
    std::unique_ptr<Gdiplus::Bitmap> bmp = LoadPngFile(m_baseDir + name, &err);
    // 2) 文件不存在时回退到内嵌资源
    if (!bmp) {
        int resId = NameToResourceId(name);
        HINSTANCE hInst = GetModuleHandleW(nullptr);
        if (resId != 0 && hInst) bmp = LoadPngResource(hInst, resId, &err);
    }
    if (!bmp) {
        char msg[512];
        snprintf(msg, sizeof(msg), "[ResourceManager] load failed: %ls (%s)\n", name.c_str(), err.c_str());
        OutputDebugStringA(msg);
        fputs(msg, stderr);
    }
    Gdiplus::Bitmap* raw = bmp.get();
    m_images[name] = std::move(bmp);
    return raw;
}

} // namespace tb
