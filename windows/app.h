#pragma once
#include "ui.h"
inline Output chart(const Frame &f) {
    double ar = double(f.w) / f.h;
    int w = std::clamp(int(1600 * ar), 800, 1450), h = std::clamp(int(w / ar), 460, 1600), W = w * 2 + 60,
        H = (h + 100) * 2 + 150;
    Output img{W, H, Bytes(size_t(W) * H * 4)};
    gd::Bitmap bmp(W, H, W * 4, PixelFormat32bppARGB, img.bgra.data());
    Canvas c(&bmp, 1);
    c.g.Clear(rgb(bg));
    c.label(L"cqdslight    /    手机亮度对照", 26, 0, W - 52, 120, 50, accent, true);
    for (int i = 0; i < 4; ++i) {
        auto o = process(f, presets[i], false);
        int x = 20 + (i % 2) * (w + 20), y = 125 + (i / 2) * (h + 100);
        int dw = std::max(1, std::min(w, int(h * ar))), dh = std::max(1, std::min(h, int(w / ar)));
        photo(c.g, o, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh);
        c.label(wstring(1, L'A' + i) + L"  " + titles[i], x + 4, y + h, 285, 96, 45, accent, true);
        c.label(evText(presets[i].ev) + L"    暗部 +" + to_wstring(presets[i].shadows), x + 290, y + h,
                w - 294, 96, 35, text);
    }
    return img;
}
inline int command(int argc, wchar_t **argv) {
    try {
        if (argc < 4)
            return 1;
        bool sheet = wstring(argv[1]) == L"--chart";
        fs::path dest = argv[3];
        auto ext = dest.extension().wstring();
        for (auto &c : ext)
            c = towlower(c);
        if ((ext != L".jpg" && ext != L".jpeg" && ext != L".png") || (sheet && ext == L".png"))
            return 1;
        auto frame = load(argv[2], sheet ? 1800 : 0);
        int i = argc > 4 ? int(argv[4][0] - L'A') : 2;
        if (i < 0 || i > 3)
            return 1;
        bool png = ext == L".png";
        encode(sheet ? chart(frame) : process(frame, presets[i], png), dest, png);
        return 0;
    } catch (const wchar_t *msg) {
        OutputDebugStringW(msg);
        return 2;
    } catch (...) {
        return 3;
    }
}
inline bool validFolder(const Settings &o) {
    return o.valid() && (o.location != 1 || (o.name.size() < 200 && o.name.front() != L'.' &&
                                             o.name.find_first_of(L"\r\n\t") == wstring::npos));
}
inline fs::path folder(const Settings &o, fs::path file) {
    if (o.location == 2)
        return o.other;
    fs::path parent = file.parent_path();
    if (file.empty()) {
        wchar_t p[MAX_PATH]{};
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_MYPICTURES, nullptr, 0, p)))
            return {};
        parent = p;
    }
    return o.location == 1 ? parent / o.name : parent;
}
inline fs::path outputFile(const Settings &o, const fs::path &file, bool sheet) {
    auto dir = folder(o, file);
    if (dir.empty() || !validFolder(o))
        throw L"请选择有效的文件夹";
    if (o.location == 1) {
        std::error_code ec;
        fs::create_directory(dir, ec);
        if (ec || (GetFileAttributesW(dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT))
            throw L"无法创建子文件夹";
    }
    if (!fs::is_directory(dir))
        throw L"导出文件夹不存在";
    bool png = !sheet && o.png;
    auto frame = load(file, sheet ? 1800 : 0);
    auto result = sheet ? chart(frame) : process(frame, o.adj, png);
    GUID id{};
    if (FAILED(CoCreateGuid(&id)))
        throw L"无法生成文件名";
    wchar_t name[48];
    StringFromGUID2(id, name, 48);
    auto temp = dir / (wstring(L".cqdslight-") + name + L".tmp");
    auto base =
        (file.empty() ? wstring(L"山间湖畔") : file.stem().wstring()) + (sheet ? L"-手机对照" : L"-手机");
    encode(result, temp, png);
    struct Clean {
        fs::path p;
        ~Clean() { DeleteFileW(p.c_str()); }
    } clean{temp};
    for (int i = 1; i < 100000; ++i) {
        auto dest = dir / (base + (i == 1 ? L"" : L"-" + to_wstring(i)) + (png ? L".png" : L".jpg"));
        if (MoveFileW(temp.c_str(), dest.c_str()))
            return dest;
        auto code = GetLastError();
        if (code != ERROR_FILE_EXISTS && code != ERROR_ALREADY_EXISTS)
            break;
    }
    throw L"无法保存，请检查目录权限或文件名长度";
}
inline void preferences(Settings &opt, bool save = false, bool tone = false) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\cqdslight", 0, nullptr, 0, KEY_READ | KEY_WRITE,
                        nullptr, &key, nullptr))
        return;
    auto number = [&](const wchar_t *n, int &val, int low, int high) {
        DWORD x = val, size = 4;
        if (save)
            RegSetValueExW(key, n, 0, REG_DWORD, (BYTE *)&x, 4);
        else if (RegGetValueW(key, nullptr, n, RRF_RT_REG_DWORD, nullptr, &x, &size) == ERROR_SUCCESS)
            val = std::clamp(int(x), low, high);
    };
    auto string = [&](const wchar_t *n, wstring &str) {
        if (save)
            RegSetValueExW(key, n, 0, REG_SZ, (const BYTE *)str.c_str(), DWORD((str.size() + 1) * 2));
        else {
            wchar_t buf[4096]{};
            DWORD size = sizeof(buf);
            if (!RegGetValueW(key, nullptr, n, RRF_RT_REG_SZ, nullptr, buf, &size))
                str = buf;
        }
    };
    if (!save || tone) {
        number(L"EV", opt.adj.ev, -50, 150);
        number(L"Shadows", opt.adj.shadows, 0, 40);
    }
    if (!save || !tone) {
        number(L"Location", opt.location, 0, 2);
        string(L"FolderName", opt.name);
        wstring dir = opt.other;
        string(L"Custom", dir);
        opt.other = dir;
    }
    RegCloseKey(key);
}
