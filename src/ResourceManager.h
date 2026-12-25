// ResourceManager.h - 贴图资源管理器（单例，基于 GDI+ Bitmap 与 stb_image 加载 PNG）
#pragma once
#include "stdafx.h"
#include <unordered_map>

namespace tb {

// 用 GDI+ 从任意格式位图文件构造 Bitmap：PNG 由 stb_image 解码成 32 位 BGRA 像素后交给 Gdiplus
class CResourceManager {
public:
    static CResourceManager& Instance();

    // 设置资源目录（形如 L"res\\"）
    void SetBaseDir(const std::wstring& dir) { m_baseDir = dir; }

    // 预加载全部贴图；全部成功返回 true
    bool LoadAll();

    // 获取一张贴图（不存在时自动尝试加载，失败返回 nullptr）
    Gdiplus::Bitmap* Get(const std::wstring& name);

    int Count() const { return static_cast<int>(m_images.size()); }

private:
    CResourceManager() = default;
    CResourceManager(const CResourceManager&) = delete;
    CResourceManager& operator=(const CResourceManager&) = delete;

    std::wstring m_baseDir;
    std::unordered_map<std::wstring, std::unique_ptr<Gdiplus::Bitmap>> m_images;
};

} // namespace tb
